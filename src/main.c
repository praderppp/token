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

#if defined(UART2_PORT)
/* Second bus, on boards that break one out. Nothing is transmitted on it
 * yet; it is drained each loop so a peer talking to it cannot leave the
 * receiver parked in permanent overrun. */
static volatile uint32_t rx2_count;
static volatile uint32_t rx2_last;
static volatile uint32_t rx2_errors;
#endif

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

/*
 * Only needed on packages that do not bond out PA9/PA10, and then only
 * because the UART is placed there. Boards that put their USARTs on directly
 * bonded pins leave BOARD_NEEDS_PA11_PA12_REMAP undefined and skip this.
 */
static void uart_remap_init(void)
{
#if defined(BOARD_NEEDS_PA11_PA12_REMAP)
    /* Without this the UART pins reach no package pad and the link is
     * silently dead, so treat a failure here as fatal like any other init. */
    if (syscfg_clock_enable() != SYSCFG_OK ||
        syscfg_remap_pa11_pa12() != SYSCFG_OK) {
        trap_error();
    }
#endif
}

/*
 * Putting a pin on a USART takes both calls: the alternate function number
 * selects which peripheral, and the mode switch actually routes the pin to
 * it. The two USARTs can sit on different alternate functions, so `af` is
 * per-bus rather than a single board-wide constant.
 */
static void uart_pins_init(gpio_port_t port, uint32_t tx_pin, uint32_t rx_pin,
                           uint32_t af)
{
    if (gpio_clock_enable(port) != GPIO_OK ||
        gpio_set_alternate_function(port, tx_pin, af) != GPIO_OK ||
        gpio_set_alternate_function(port, rx_pin, af) != GPIO_OK ||
        gpio_set_mode(port, tx_pin, GPIO_MODE_ALTERNATE) != GPIO_OK ||
        gpio_set_mode(port, rx_pin, GPIO_MODE_ALTERNATE) != GPIO_OK) {
        trap_error();
    }
}

/* Consume everything the peer has sent on `uart` since the last poll. */
static void drain_rx(uart_id_t uart, volatile uint32_t *count,
                     volatile uint32_t *last, volatile uint32_t *errors)
{
    uint8_t byte;
    for (;;) {
        int err = uart_read_byte(uart, &byte);
        if (err == UART_OK) {
            *last = byte;
            (*count)++;
        } else if (err == UART_ERR_NO_DATA) {
            return;
        } else {
            (*errors)++;
            return;
        }
    }
}

/* Drain every configured bus once. */
static void drain_all_rx(void)
{
    drain_rx(UART_ID_1, &rx_count, &rx_last, &rx_errors);
#if defined(UART2_PORT)
    drain_rx(UART_ID_2, &rx2_count, &rx2_last, &rx2_errors);
#endif
}

int main(void)
{
    if (led_init() != GPIO_OK ||
        adc_init() != ADC_OK) {
        trap_error();
    }

    uart_remap_init();

    uart_pins_init(UART1_PORT, UART1_TX_PIN, UART1_RX_PIN, UART1_AF);

    /*
     * USART1 is on APB2 and USART2 on APB1, but neither prescaler is
     * configured away from its reset default, so both are fed at the core
     * clock.
     */
    if (uart_init(UART_ID_1, CORE_CLOCK_HZ, UART1_BAUD) != UART_OK) {
        trap_error();
    }

#if defined(UART2_PORT)
    uart_pins_init(UART2_PORT, UART2_TX_PIN, UART2_RX_PIN, UART2_AF);

    if (uart_init(UART_ID_2, CORE_CLOCK_HZ, UART2_BAUD) != UART_OK) {
        trap_error();
    }
#endif

    if (systick_start(CORE_CLOCK_HZ - 1u) != SYSTICK_OK) {
        trap_error();
    }

    while (1) {
        adc_read_vdda_mv((uint32_t *)&vdda_mv);

        /* Both boards run this same firmware, so each is the other's peer. */
        if (uart_write_byte(UART_ID_1, (uint8_t)tx_count) == UART_OK) {
            tx_count++;
        }

        led_write(0);
        systick_wait_period();
        drain_all_rx();

        led_write(1);
        systick_wait_period();
        drain_all_rx();
    }
}
