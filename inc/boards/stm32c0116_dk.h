#pragma once

#include "module/gpio.h"

/* STM32C0116-DK: user LED LD3 is on PB6, active-low (write 0 to light it). */
#define LED_PORT       GPIO_PORT_B
#define LED_PIN        6u
#define LED_ACTIVE_LOW 1

/*
 * The STM32C011F6U6 is UFQFPN20, where PA9/PA10 are not bonded out: their
 * signals are only reachable by remapping them onto the PA11/PA12 pads.
 * Applies to the bare chip too, e.g. on a breadboard, since this is a
 * property of the package rather than of the Discovery board.
 */
#define BOARD_NEEDS_PA11_PA12_REMAP 1

/* USART1 on PA9/PA10 (alternate function 1), reached via the remap above.
 * No USART2 pins are broken out on this board, so UART2_PORT is left
 * undefined and main.c compiles the second link out. */
#define UART1_PORT    GPIO_PORT_A
#define UART1_TX_PIN  9u
#define UART1_RX_PIN  10u
#define UART1_AF      1u
#define UART1_BAUD    115200u
