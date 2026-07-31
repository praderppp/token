#pragma once

#include <stdint.h>

#define ADC_OK                   0
#define ADC_ERR_NULL_ARG        -1
#define ADC_ERR_CAL_TIMEOUT     -2
#define ADC_ERR_NOT_READY       -3
#define ADC_ERR_CONV_TIMEOUT    -4
#define ADC_ERR_INVALID_READING -5

/*
 * Powers up, clocks, calibrates, and configures the ADC to sample the
 * internal VREFINT reference channel. Must be called once, successfully,
 * before adc_read_vdda_mv().
 *
 * Returns ADC_OK on success, ADC_ERR_CAL_TIMEOUT if self-calibration
 * does not complete in time, or ADC_ERR_NOT_READY if the ADC does not
 * report ready after being enabled or after channel selection.
 */
int adc_init(void);

/*
 * Measures the analog supply voltage (VDDA) by sampling the internal
 * VREFINT channel and comparing it against its factory calibration
 * value.
 *
 * vdda_mv: out-parameter set to the measured VDDA, in millivolts, on
 *          success. Left unmodified on failure.
 *
 * Returns ADC_OK on success, ADC_ERR_NULL_ARG if `vdda_mv` is NULL,
 * ADC_ERR_CONV_TIMEOUT if the conversion does not complete in time, or
 * ADC_ERR_INVALID_READING if the raw conversion result is 0 (which
 * would otherwise divide by zero). adc_init() must have been called
 * successfully first.
 */
int adc_read_vdda_mv(uint32_t *vdda_mv);
