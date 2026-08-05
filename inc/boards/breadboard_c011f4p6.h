#pragma once

#include "module/gpio.h"

/*
 * Bare STM32C011F4P6 (TSSOP-20 on a DIP adapter) on a breadboard, driven by
 * an external SWD probe. 16 KB flash, 6 KB RAM -- see FLASH_SIZE in
 * CMakeLists.txt, which sizes the linker script to match.
 *
 * TSSOP-20 pinout. Note this is NOT the same numbering as the UFQFPN-20 part
 * on the STM32C0116-DK: the signal order matches, but the origin is rotated
 * (UFQFPN pin N = TSSOP pin ((N + 1) mod 20) + 1), so pin numbers must not be
 * carried across between the two packages.
 *
 *    1  PB7                     20  PB6
 *    2  PC14-OSC_IN             19  PA14  SWCLK / BOOT0
 *    3  PC15-OSC_OUT            18  PA13  SWDIO
 *    4  VDD/VDDA                17  PA12
 *    5  VSS/VSSA                16  PA11
 *    6  PF2-NRST                15  PA8
 *    7  PA0   USART1_TX (AF4)   14  PA7
 *    8  PA1   USART1_RX (AF4)   13  PA6
 *    9  PA2                     12  PA5   USART2_RX (AF1)
 *   10  PA3                     11  PA4   USART2_TX (AF1)
 *
 * Bring-up notes for a bare chip:
 * - VDD and VDDA are the same pin (4), as are VSS/VSSA (5): one decoupling
 *   pair, no separate analog supply to feed.
 * - BOOT0 shares pin 19 with SWCLK. There is no dedicated BOOT0 pin, so the
 *   level on that pin at reset can send the part into the system bootloader
 *   instead of running flash.
 * - PA6/PA7 (pins 13/14) are the cleanest remaining choices if an LED or
 *   other I/O is added later: no debug, boot, reset, or USART conflict.
 *
 * Both USARTs sit on pins this package bonds out directly, so unlike the
 * UFQFPN-20 boards this one needs no PA9/PA10 remap and deliberately leaves
 * BOARD_NEEDS_PA11_PA12_REMAP undefined. PA2/PA3 (pins 9/10) are USART2's
 * other possible pins and are left free.
 */

/*
 * No LED is fitted. LED_PORT/LED_PIN are deliberately left undefined, which
 * compiles the heartbeat out of main.c; liveness is observed over SWD
 * instead (see tools/monitor_boards.py).
 */

/* USART1 on PA0/PA1, alternate function 4. */
#define UART1_PORT   GPIO_PORT_A
#define UART1_TX_PIN 0u
#define UART1_RX_PIN 1u
#define UART1_AF     4u
#define UART1_BAUD   115200u

/* USART2 on PA4/PA5, alternate function 1 -- a different AF to USART1. */
#define UART2_PORT   GPIO_PORT_A
#define UART2_TX_PIN 4u
#define UART2_RX_PIN 5u
#define UART2_AF     1u
#define UART2_BAUD   115200u
