#include <stdint.h>

#include "board.h"
#include "module/gpio.h"

static void delay(volatile uint32_t count)
{
    while (count--) {
        __asm__ volatile("nop");
    }
}

static void trap_error(void)
{
    while (1) {
        /* halt: peripheral init failed */
    }
}

int main(void)
{
    if (gpio_clock_enable(LED_PORT) != GPIO_OK ||
        gpio_set_mode(LED_PORT, LED_PIN, GPIO_MODE_OUTPUT) != GPIO_OK) {
        trap_error();
    }

    while (1) {
        gpio_set(LED_PORT, LED_PIN);   /* LED off (active-low) */
        delay(200000);
        gpio_clear(LED_PORT, LED_PIN); /* LED on (active-low) */
        delay(200000);
    }
}
