/**
 * Async-context demo:
 *   – Press button -> start LED blinking
 *   – Release button -> stop blinking
 *
 * Build with:  pico_sdk_init() etc.
 */

#include "pico/stdlib.h"
#include "pico/async_context.h"
#include "pico/async_context_threadsafe_background.h"
#include "hardware/gpio.h"
#ifdef CYW43_WL_GPIO_LED_PIN
#include "pico/cyw43_arch.h"
#endif
#define LED_PIN CYW43_WL_GPIO_LED_PIN
#define BUTTON_PIN 14

// Async worker object for LED blinking
static async_at_time_worker_t led_worker;
// Flag to indicate blinking state
static volatile bool led_active = false;

/* -------------------------------------------------------------------------- */
/* Worker function: called at scheduled times                                  */
/* -------------------------------------------------------------------------- */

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

static void led_blink_worker(async_context_t *context,
                             async_at_time_worker_t *worker)
{
    static bool led_on = false;

    if (!led_active)
        return; // stop if button released

    led_on = !led_on;
    pico_set_led(led_on);

    // Re-schedule itself after 200 ms
    async_context_add_at_time_worker_in_ms(context, worker, 200);
}

/* -------------------------------------------------------------------------- */
/* GPIO interrupt callback: start/stop blinking                                */
/* -------------------------------------------------------------------------- */

async_context_threadsafe_background_t context;
static void button_irq(uint gpio, uint32_t events)
{
    // Read current button state (active low with pull-up)
    bool pressed = gpio_get(BUTTON_PIN) == 0;
    led_active = pressed;

    if (pressed)
    {
        // Schedule immediate blink start
        async_context_add_at_time_worker_in_ms(&context.core,
                                               &led_worker, 0);
    }
    else
    {
        // Turn LED off when released
        pico_set_led(false);
    }
}

/* -------------------------------------------------------------------------- */
int main()
{
    stdio_init_all();
    async_context_threadsafe_background_init_with_defaults(&context);

    // Set up LED
    // gpio_init(LED_PIN);
    // gpio_set_dir(LED_PIN, true);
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

    // Prepare the async worker
    led_worker.do_work = led_blink_worker;

    // The default async context is already running in the SDK
    // Nothing else to do: all action is event-driven
    while (true)
    {
        // You can sleep forever; async_context handles scheduling
        __wfi();
    }
}
