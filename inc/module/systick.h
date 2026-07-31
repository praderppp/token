#pragma once

#include <stdint.h>

#define SYSTICK_OK                 0
#define SYSTICK_ERR_INVALID_RELOAD -1
#define SYSTICK_ERR_NOT_STARTED    -2

/*
 * Configures and starts the Cortex-M0+ SysTick timer as a free-running
 * periodic counter, clocked from the processor clock. No interrupt is
 * enabled; use systick_wait_period() to poll for period boundaries.
 *
 * reload_ticks: number of processor clock cycles per period. Must be
 *               nonzero and fit in the 24-bit reload register
 *               (<= 0x00FFFFFF).
 *
 * Returns SYSTICK_OK on success, or SYSTICK_ERR_INVALID_RELOAD if
 * `reload_ticks` is 0 or exceeds 0x00FFFFFF.
 */
int systick_start(uint32_t reload_ticks);

/*
 * Blocks until the SysTick timer completes one full period, i.e. until
 * it has counted down from its reload value to 0 and wrapped.
 *
 * Returns SYSTICK_OK once a period has elapsed, or
 * SYSTICK_ERR_NOT_STARTED if systick_start() has not been called.
 */
int systick_wait_period(void);
