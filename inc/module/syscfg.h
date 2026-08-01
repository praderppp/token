#pragma once

#include <stdint.h>

#define SYSCFG_OK 0

/*
 * Enables the SYSCFG peripheral clock. Must be called successfully before
 * any other function in this module, since SYSCFG registers do not respond
 * while its clock is gated.
 *
 * Returns SYSCFG_OK on success.
 */
int syscfg_clock_enable(void);

/*
 * Routes the physical PA11/PA12 pads to act as PA9/PA10.
 *
 * On small packages (UFQFPN20, TSSOP20, SO8N, WLCSP12) PA9 and PA10 are not
 * bonded out; their signals -- including USART1 TX/RX -- are only reachable
 * by remapping them onto the PA11/PA12 pads. The remap is off at reset, and
 * without it those peripherals appear simply dead, with no other symptom.
 *
 * Returns SYSCFG_OK on success.
 */
int syscfg_remap_pa11_pa12(void);
