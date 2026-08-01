#pragma once

#include "module/gpio.h"

/*
 * Bare STM32C011F4P6 (TSSOP-20 on a DIP adapter) on a breadboard, driven by
 * an external ST-LINK. 16 KB flash, 6 KB RAM -- see FLASH_SIZE in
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
 *    4  VDD/VDDA                17  PA12 [PA10]  USART1_RX after remap
 *    5  VSS/VSSA                16  PA11 [PA9]   USART1_TX after remap
 *    6  PF2-NRST                15  PA8
 *    7  PA0                     14  PA7
 *    8  PA1                     13  PA6
 *    9  PA2   USART2_TX         12  PA5
 *   10  PA3   USART2_RX         11  PA4
 *
 * Bring-up notes for a bare chip:
 * - VDD and VDDA are the same pin (4), as are VSS/VSSA (5): one decoupling
 *   pair, no separate analog supply to feed.
 * - BOOT0 shares pin 19 with SWCLK. There is no dedicated BOOT0 pin, so the
 *   level on that pin at reset can send the part into the system bootloader
 *   instead of running flash.
 * - PA4-PA7 (pins 11-14) are the cleanest choices if an LED or other I/O is
 *   added later: no debug, boot, or reset conflict.
 */

/*
 * No LED is fitted. LED_PORT/LED_PIN are deliberately left undefined, which
 * compiles the heartbeat out of main.c; liveness is observed over SWD
 * instead (see tools/monitor_boards.py).
 */

/*
 * TSSOP-20 does not bond out PA9/PA10 -- pins 16/17 are PA11/PA12 until the
 * SYSCFG remap routes them. Same package-level constraint as the DK's
 * UFQFPN-20 part.
 */
#define BOARD_NEEDS_PA11_PA12_REMAP 1

/* USART1 on PA9/PA10 (alternate function 1), reached via the remap above. */
#define UART_PORT   GPIO_PORT_A
#define UART_TX_PIN 9u
#define UART_RX_PIN 10u
#define UART_AF     1u
#define UART_BAUD   115200u
