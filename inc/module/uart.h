#pragma once

#include <stdint.h>

/*
 * The two USARTs the STM32C011 provides. Which pins each one reaches is a
 * board property, not a peripheral one -- see the headers in inc/boards.
 */
typedef enum {
    UART_ID_1,  /* USART1 */
    UART_ID_2,  /* USART2 */
} uart_id_t;

#define UART_OK                0
#define UART_ERR_NULL_ARG     -1
#define UART_ERR_INVALID_BAUD -2
#define UART_ERR_TX_TIMEOUT   -3
#define UART_ERR_NO_DATA      -4
#define UART_ERR_OVERRUN      -5
#define UART_ERR_INVALID_ID   -6

/*
 * Configures a USART for 8 data bits, no parity, 1 stop bit, no flow control,
 * and enables the transmitter and receiver.
 *
 * The caller is responsible for putting the TX/RX pins into their alternate
 * function beforehand (see gpio_set_mode() and gpio_set_alternate_function()),
 * and on small packages for remapping PA11/PA12 (see syscfg_remap_pa11_pa12())
 * when the chosen pins are PA9/PA10.
 *
 * uart:     which USART to configure.
 * pclk_hz:  frequency of the clock feeding that USART, in Hz. Passed in rather
 *           than assumed so the driver makes no assumption about clock setup.
 * baud:     desired baud rate, e.g. 115200.
 *
 * Returns UART_OK on success, UART_ERR_INVALID_ID if `uart` is not a
 * recognized uart_id_t value, or UART_ERR_INVALID_BAUD if `pclk_hz` or `baud`
 * is 0, or if the combination yields a baud rate divisor outside the
 * hardware's usable range of 16 to 65535 (which would otherwise silently
 * produce a wrong baud rate).
 */
int uart_init(uart_id_t uart, uint32_t pclk_hz, uint32_t baud);

/*
 * Transmits one byte, waiting for the transmit register to drain first.
 *
 * uart: which USART to transmit on.
 * byte: the byte to send.
 *
 * Returns UART_OK on success, UART_ERR_INVALID_ID if `uart` is not a
 * recognized uart_id_t value, or UART_ERR_TX_TIMEOUT if the transmit data
 * register does not become empty in time (e.g. the peripheral is not
 * actually enabled or clocked).
 */
int uart_write_byte(uart_id_t uart, uint8_t byte);

/*
 * Reads one received byte if one is waiting. Does not block: callers polling
 * from a superloop can call this every iteration without stalling.
 *
 * uart: which USART to read from.
 * byte: out-parameter set to the received byte on success. Left unmodified
 *       otherwise.
 *
 * Returns UART_OK if a byte was read, UART_ERR_INVALID_ID if `uart` is not a
 * recognized uart_id_t value, UART_ERR_NULL_ARG if `byte` is NULL,
 * UART_ERR_NO_DATA if nothing has been received, or UART_ERR_OVERRUN if a
 * byte was lost because it was not read in time (the overrun flag is cleared
 * before returning, so reception resumes on the next call).
 */
int uart_read_byte(uart_id_t uart, uint8_t *byte);
