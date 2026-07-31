#include <stdint.h>

#include "board.h"
#include "module/adc.h"
#include "module/gpio.h"
#include "module/systick.h"

/* Reset-default HSISYS = HSI48 / 4 (HSIDIV default); no clock-tree
 * configuration exists in this project yet. */
#define CORE_CLOCK_HZ 12000000u

static volatile uint32_t vdda_mv; /* latest measured VDDA, mV; inspect via debugger */

static void trap_error(void)
{
    while (1) {
        /* halt: peripheral init failed */
    }
}

int main(void)
{
    if (gpio_clock_enable(LED_PORT) != GPIO_OK ||
        gpio_set_mode(LED_PORT, LED_PIN, GPIO_MODE_OUTPUT) != GPIO_OK ||
        adc_init() != ADC_OK ||
        systick_start(CORE_CLOCK_HZ - 1u) != SYSTICK_OK) {
        trap_error();
    }

    while (1) {
        adc_read_vdda_mv((uint32_t *)&vdda_mv);
        gpio_set(LED_PORT, LED_PIN);   /* LED off (active-low) */
        systick_wait_period();
        gpio_clear(LED_PORT, LED_PIN); /* LED on (active-low) */
        systick_wait_period();
    }
}
