#pragma once

#include "module/gpio.h"

/* NUCLEO-C011K4 (Nucleo-32, MB1180 reference design per UM1956): user LED
 * LD4 is on PA5, active-high (write 1 to light it), so LED_ACTIVE_LOW is
 * deliberately not defined here. Pin assignment not yet verified against
 * physical hardware — no board of this type on hand. */
#define LED_PORT GPIO_PORT_A
#define LED_PIN  5u

/*
 * USART1 on PA9/PA10 (alternate function 1). The STM32C011K4 is a 32-pin
 * package that bonds PA9/PA10 directly, so no PA11/PA12 remap is needed --
 * hence no BOARD_NEEDS_PA11_PA12_REMAP here. Not verified against physical
 * hardware; no board of this type on hand.
 */
#define UART1_PORT   GPIO_PORT_A
#define UART1_TX_PIN 9u
#define UART1_RX_PIN 10u
#define UART1_AF     1u
#define UART1_BAUD   115200u
