/* main_freertos_async.c
   Build with FreeRTOS + pico SDK + pico_async_context.
*/

#include <stdio.h>
#include "pico/stdlib.h"

/* Pico async context headers */
#include "pico/async_context.h"
#include "pico/async_context_freertos.h"

/* Wi-Fi / lwIP headers */
#include "pico/cyw43_arch.h"
#include "pico/lwip_freertos.h"    // lwip_freertos_init
#include "lwip/netif.h"

/* FreeRTOS */
#include "FreeRTOS.h"
#include "task.h"

/* Pin defs */
#define LED_PIN 25

/* Async worker: blink LED every 200ms while active */
static async_at_time_worker_t led_worker;
static volatile bool led_on = false;

static void led_worker_fn(async_context_t *context, async_at_time_worker_t *worker) {
    (void)context;
    led_on = !led_on;
    gpio_put(LED_PIN, led_on);
    async_context_add_at_time_worker_in_ms(context, worker, 200);
}

/* Task that owns the async_context_freertos instance.
   It initializes the context, lwIP/driver and schedules the LED worker.
*/
static void wifi_and_async_task(void *pv) {
    (void)pv;

    /* 1) Create and initialize an async_context_freertos instance */
    static async_context_freertos_t my_context; // static so stays in RAM
    if (!async_context_freertos_init_with_defaults(&my_context)) {
        printf("async_context_freertos init failed\n");
        vTaskDelete(NULL);
        return;
    }
    async_context_t *ctx = &my_context.base; // pointer to generic async_context

    /* 2) Initialize hardware/stdio inside the task (optional) */
    stdio_init_all();

    /* 3) Initialize lwIP FOR FreeRTOS using this context (NO_SYS = 0) */
    if (!lwip_freertos_init(ctx)) {
        printf("lwip_freertos_init failed\n");
        async_context_deinit(ctx);
        vTaskDelete(NULL);
        return;
    }

    /* 4) Initialize cyw43 (WLAN) -- must be done from a task when using freertos async context */
    if (cyw43_arch_init()) {
        printf("cyw43 init failed\n");
        lwip_freertos_deinit();
        async_context_deinit(ctx);
        vTaskDelete(NULL);
        return;
    }

    /* 5) Connect to Wi-Fi (blocking call with timeout) */
    cyw43_arch_enable_sta_mode();
    printf("Connecting to Wi-Fi...\n");
    if (cyw43_arch_wifi_connect_timeout_ms(WIFI_SSID, WIFI_PASSWORD,
                                           CYW43_AUTH_WPA2_AES_PSK, 30000)) {
        printf("Wi-Fi connect failed\n");
        cyw43_arch_deinit();
        lwip_freertos_deinit();
        async_context_deinit(ctx);
        vTaskDelete(NULL);
        return;
    }
    printf("Connected.\n");

    /* 6) Configure LED pin and schedule worker on this context */
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    led_worker.do_work = led_worker_fn;
    async_context_add_at_time_worker_in_ms(ctx, &led_worker, 0);

    /* 7) Now the context task will service async work. This task can optionally
       block on something else or simply park here. We'll block until Wi-Fi disconnects. */
    while (cyw43_wifi_link_status(&cyw43_state, CYW43_ITF_STA) != CYW43_LINK_DOWN) {
        /* We are in FreeRTOS task context — do not busy-loop. Sleep a while. */
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    /* 8) Cleanup */
    cyw43_arch_disable_sta_mode();
    cyw43_arch_deinit();
    lwip_freertos_deinit();
    async_context_deinit(ctx);

    vTaskDelete(NULL);
}

/* Entrypoint: create the FreeRTOS task and start scheduler */
int main(void) {
    /* Minimal stdio init if needed before scheduler start */
    stdio_init_all();

    /* Create our worker/task (stack & priority should be tuned to your app) */
    BaseType_t ok = xTaskCreate(
        wifi_and_async_task,      // task function
        "wifi_async",             // name
        4096/sizeof(StackType_t), // stack size in words (example)
        NULL,                     // param
        tskIDLE_PRIORITY+1,       // priority
        NULL);                    // task handle

    if (ok != pdPASS) {
        printf("Failed to create wifi_async task\n");
        while(1) tight_loop_contents();
    }

    /* Start FreeRTOS scheduler - this does not return */
    vTaskStartScheduler();

    /* should never reach here */
    for (;;) tight_loop_contents();
    return 0;
}
