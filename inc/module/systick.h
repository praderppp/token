#pragma once

#include <stdint.h>

#define SYSTICK_OK                 0
#define SYSTICK_ERR_INVALID_RELOAD -1
#define SYSTICK_ERR_NOT_STARTED    -2
#define SYSTICK_ERR_TIMEOUT        -3
#define SYSTICK_ERR_NULL_ARG       -4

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
 * it has counted down from its reload value to 0 and wrapped, or until
 * a bounded number of polls have elapsed without that happening.
 *
 * Returns SYSTICK_OK once a period has elapsed, SYSTICK_ERR_NOT_STARTED
 * if systick_start() has not been called, or SYSTICK_ERR_TIMEOUT if the
 * period never completes (e.g. the timer stopped counting).
 */
int systick_wait_period(void);

/*
 * Non-blocking counterpart to systick_wait_period(): reports whether a period
 * boundary has passed since the last call, without waiting for one.
 *
 * Reading COUNTFLAG clears it, so each elapsed period is reported exactly
 * once. A caller polling faster than the period sees `elapsed` set on the
 * first call after each boundary; a caller slower than the period loses the
 * excess, so size the period well above the loop's worst-case iteration.
 *
 * elapsed: out-parameter, set to 1 if a period completed since the previous
 *          call and 0 otherwise. Left unmodified on error.
 *
 * Returns SYSTICK_OK on success, SYSTICK_ERR_NULL_ARG if `elapsed` is NULL,
 * or SYSTICK_ERR_NOT_STARTED if systick_start() has not been called.
 */
int systick_period_elapsed(int *elapsed);
