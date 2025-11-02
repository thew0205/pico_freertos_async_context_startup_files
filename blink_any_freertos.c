#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/async_context.h"
#include "pico/async_context_freertos.h"
#include "FreeRTOS.h"
#include "task.h"

#ifdef CYW43_WL_GPIO_LED_PIN
#include "pico/cyw43_arch.h"
#endif
#define LED_PIN CYW43_WL_GPIO_LED_PIN
#define BUTTON_PIN 14
// Perform initialisation
int pico_led_init(void)
{
#if defined(PICO_DEFAULT_LED_PIN)
    // A device like Pico that uses a GPIO for the LED will define PICO_DEFAULT_LED_PIN
    // so we can use normal GPIO functionality to turn the led on and off
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
    return PICO_OK;
#elif defined(CYW43_WL_GPIO_LED_PIN)
    // For Pico W devices we need to initialise the driver etc
    return cyw43_arch_init();
#endif
}

// Turn the led on or off
void pico_set_led(bool led_on)
{
#if defined(PICO_DEFAULT_LED_PIN)
    // Just set the GPIO on or off
    gpio_put(PICO_DEFAULT_LED_PIN, led_on);
#elif defined(CYW43_WL_GPIO_LED_PIN)
    // Ask the wifi "driver" to set the GPIO on or off
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led_on);
#endif
}
/* async_at_time_worker_t holds the periodic callback state */
static async_when_pending_worker_t led_pending_worker;
static async_at_time_worker_t led_at_time_worker;

static volatile bool led_active = false;
static async_context_freertos_t freertos_ctx;

static void led_pending_worker_fn(async_context_t *context,
                                  async_when_pending_worker_t *worker)
{

    // Re-schedule itself after 200 ms
    async_context_add_at_time_worker_in_ms(context, &led_at_time_worker, 0);
}

static void led_blink_worker_fn(async_context_t *context,
                                async_at_time_worker_t *worker)
{
    static bool led_on = false;

    if (!led_active)
    {
        led_on = false;
        pico_set_led(led_on);

        return; // stop if button released
    }

    led_on = !led_on;
    pico_set_led(led_on);

    // Re-schedule itself after 200 ms
    async_context_add_at_time_worker_in_ms(context, worker, 200);
}

static void button_irq(uint gpio, uint32_t events)
{
    // Read current button state (active low with pull-up)
    bool pressed = gpio_get(BUTTON_PIN) == 0;
    led_active = pressed;

    // Schedule immediate blink start
    async_context_set_work_pending(&freertos_ctx.core,
                                   &led_pending_worker);
    async_context_add_at_time_worker_in_ms(&freertos_ctx.core, &led_at_time_worker, 0);

}

/* Task that owns the FreeRTOS-backed async context */
static void blink_task(void *unused)
{
    (void)unused;

    // Create and initialise the FreeRTOS async context
    if (!async_context_freertos_init_with_defaults(&freertos_ctx))
    {
        printf("Failed to init async context\n");
        vTaskDelete(NULL);
        return;
    }

    async_context_t *ctx = &freertos_ctx.core;

    pico_led_init();
    // Set up button input with pull-up and IRQ on both edges
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, false);
    gpio_pull_up(BUTTON_PIN);
    gpio_set_irq_enabled_with_callback(
        BUTTON_PIN,
        GPIO_IRQ_EDGE_FALL | GPIO_IRQ_EDGE_RISE,
        true,
        &button_irq);

    // Register the first run of the worker immediately
    led_pending_worker.do_work = led_pending_worker_fn;
    led_at_time_worker.do_work = led_blink_worker_fn;
    // async_context_add_at_time_worker_in_ms(ctx, &led_pending_worker, 0);
    // Schedule immediate blink start
    async_context_add_when_pending_worker(&freertos_ctx.core,
                                          &led_pending_worker);
    // The async context provides its own FreeRTOS task that runs
    // the scheduler for our workers, so we just block here forever.
    for (;;)
        vTaskDelay(portMAX_DELAY);
}

int main(void)
{
    stdio_init_all();

    // Create our blink task
    xTaskCreate(blink_task,
                "BlinkTask",
                1024, // stack words
                NULL,
                tskIDLE_PRIORITY + 1,
                NULL);

    // Start FreeRTOS scheduler
    vTaskStartScheduler();

    // We should never get here
    for (;;)
        tight_loop_contents();
}
