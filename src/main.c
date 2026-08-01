#include <stdint.h>

#include "board.h"
#include "module/adc.h"
#include "module/gpio.h"
#include "module/syscfg.h"
#include "module/systick.h"
#include "module/uart.h"

/* Reset-default HSISYS = HSI48 / 4 (HSIDIV default); no clock-tree
 * configuration exists in this project yet. */
#define CORE_CLOCK_HZ 12000000u

/* Inspect these over SWD, e.g. with tools/monitor_boards.py. */
static volatile uint32_t vdda_mv;   /* latest measured VDDA, mV */
static volatile uint32_t tx_count;  /* bytes transmitted to the peer */
static volatile uint32_t rx_count;  /* bytes received from the peer */
static volatile uint32_t rx_last;   /* most recently received byte */
static volatile uint32_t rx_errors; /* receive errors, e.g. overruns */

static void trap_error(void)
{
    while (1) {
        /* halt: peripheral init failed */
    }
}

/*
 * Boards with no LED fitted simply leave LED_PORT undefined, and the
 * heartbeat compiles away to nothing. LED_ACTIVE_LOW selects polarity, since
 * that differs between boards.
 */
#if defined(LED_PORT)
static int led_init(void)
{
    int err = gpio_clock_enable(LED_PORT);
    if (err != GPIO_OK) {
        return err;
    }
    return gpio_set_mode(LED_PORT, LED_PIN, GPIO_MODE_OUTPUT);
}

static void led_write(int on)
{
#if defined(LED_ACTIVE_LOW)
    on = !on;
#endif
    if (on) {
        gpio_set(LED_PORT, LED_PIN);
    } else {
        gpio_clear(LED_PORT, LED_PIN);
    }
}
#else
static int led_init(void)
{
    return GPIO_OK;
}

static void led_write(int on)
{
    (void)on;
}
#endif

static void uart_pins_init(void)
{
#if defined(BOARD_NEEDS_PA11_PA12_REMAP)
    /* Without this the UART pins reach no package pad and the link is
     * silently dead, so treat a failure here as fatal like any other init. */
    if (syscfg_clock_enable() != SYSCFG_OK ||
        syscfg_remap_pa11_pa12() != SYSCFG_OK) {
        trap_error();
    }
#endif

    if (gpio_clock_enable(UART_PORT) != GPIO_OK ||
        gpio_set_alternate_function(UART_PORT, UART_TX_PIN, UART_AF) != GPIO_OK ||
        gpio_set_alternate_function(UART_PORT, UART_RX_PIN, UART_AF) != GPIO_OK ||
        gpio_set_mode(UART_PORT, UART_TX_PIN, GPIO_MODE_ALTERNATE) != GPIO_OK ||
        gpio_set_mode(UART_PORT, UART_RX_PIN, GPIO_MODE_ALTERNATE) != GPIO_OK) {
        trap_error();
    }
}

/* Consume everything the peer has sent since the last poll. */
static void drain_rx(void)
{
    uint8_t byte;
    for (;;) {
        int err = uart_read_byte(&byte);
        if (err == UART_OK) {
            rx_last = byte;
            rx_count++;
        } else if (err == UART_ERR_NO_DATA) {
            return;
        } else {
            rx_errors++;
            return;
        }
    }
}

int main(void)
{
    if (led_init() != GPIO_OK ||
        adc_init() != ADC_OK) {
        trap_error();
    }

    uart_pins_init();

    if (uart_init(CORE_CLOCK_HZ, UART_BAUD) != UART_OK ||
        systick_start(CORE_CLOCK_HZ - 1u) != SYSTICK_OK) {
        trap_error();
    }

    while (1) {
        adc_read_vdda_mv((uint32_t *)&vdda_mv);

        /* Both boards run this same firmware, so each is the other's peer. */
        if (uart_write_byte((uint8_t)tx_count) == UART_OK) {
            tx_count++;
        }

        led_write(0);
        systick_wait_period();
        drain_rx();

        led_write(1);
        systick_wait_period();
        drain_rx();
    }
}
