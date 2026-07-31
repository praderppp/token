#include "unity.h"
#include "module/adc.h"
#include "Mockmmio.h"

#define RCC_APBENR2_ADDR 0x40021040u

#define ADC_ISR_ADDR    0x40012400u
#define ADC_CR_ADDR     0x40012408u
#define ADC_CFGR2_ADDR  0x40012410u
#define ADC_SMPR_ADDR   0x40012414u
#define ADC_CHSELR_ADDR 0x40012428u
#define ADC_DR_ADDR     0x40012440u
#define ADC_CCR_ADDR    0x40012708u

#define VREFINT_CAL_ADDR 0x1FFF756Au

#define ADC_POLL_TIMEOUT 100000u

void setUp(void) {}
void tearDown(void) {}

/* Drives adc_init() up through (but not including) the ADCAL poll loop,
 * i.e. the common prefix shared by the happy path and every adc_init()
 * timeout test. */
static void expect_adc_init_prefix_through_adcal_set(void)
{
    mmio_read32_ExpectAndReturn(RCC_APBENR2_ADDR, 0x00000000u);
    mmio_write32_Expect(RCC_APBENR2_ADDR, 0x00100000u);

    mmio_read32_ExpectAndReturn(ADC_CFGR2_ADDR, 0x00000000u);
    mmio_write32_Expect(ADC_CFGR2_ADDR, 0x40000000u);

    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x00000000u);
    mmio_write32_Expect(ADC_CR_ADDR, 0x10000000u); /* ADVREGEN */

    mmio_read32_ExpectAndReturn(ADC_CCR_ADDR, 0x00000000u);
    mmio_write32_Expect(ADC_CCR_ADDR, 0x00400000u); /* VREFEN */

    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x10000000u);
    mmio_write32_Expect(ADC_CR_ADDR, 0x90000000u); /* ADVREGEN | ADCAL */
}

void test_adc_init_happy_path(void)
{
    expect_adc_init_prefix_through_adcal_set();

    /* poll ADCAL clears: still-set, then cleared */
    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x90000000u);
    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x10000000u);

    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x10000000u);
    mmio_write32_Expect(ADC_CR_ADDR, 0x10000001u); /* ADVREGEN | ADEN */

    /* poll ADRDY: not ready, then ready */
    mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00000000u);
    mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00000001u);
    mmio_write32_Expect(ADC_ISR_ADDR, 0x00000001u); /* clear ADRDY */

    mmio_write32_Expect(ADC_SMPR_ADDR, 0x00000007u);

    mmio_write32_Expect(ADC_CHSELR_ADDR, 0x00000400u); /* channel 10 */

    /* poll CCRDY: not ready, then ready */
    mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00000000u);
    mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00002000u);
    mmio_write32_Expect(ADC_ISR_ADDR, 0x00002000u); /* clear CCRDY */

    TEST_ASSERT_EQUAL_INT(ADC_OK, adc_init());
}

void test_adc_init_calibration_timeout(void)
{
    expect_adc_init_prefix_through_adcal_set();

    for (uint32_t i = 0; i < ADC_POLL_TIMEOUT; i++) {
        mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x90000000u); /* ADCAL never clears */
    }

    TEST_ASSERT_EQUAL_INT(ADC_ERR_CAL_TIMEOUT, adc_init());
}

void test_adc_init_adrdy_timeout(void)
{
    expect_adc_init_prefix_through_adcal_set();

    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x90000000u);
    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x10000000u);

    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x10000000u);
    mmio_write32_Expect(ADC_CR_ADDR, 0x10000001u);

    for (uint32_t i = 0; i < ADC_POLL_TIMEOUT; i++) {
        mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00000000u); /* ADRDY never sets */
    }

    TEST_ASSERT_EQUAL_INT(ADC_ERR_NOT_READY, adc_init());
}

void test_adc_init_ccrdy_timeout(void)
{
    expect_adc_init_prefix_through_adcal_set();

    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x90000000u);
    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x10000000u);

    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x10000000u);
    mmio_write32_Expect(ADC_CR_ADDR, 0x10000001u);

    mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00000000u);
    mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00000001u);
    mmio_write32_Expect(ADC_ISR_ADDR, 0x00000001u);

    mmio_write32_Expect(ADC_SMPR_ADDR, 0x00000007u);
    mmio_write32_Expect(ADC_CHSELR_ADDR, 0x00000400u);

    for (uint32_t i = 0; i < ADC_POLL_TIMEOUT; i++) {
        mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00000000u); /* CCRDY never sets */
    }

    TEST_ASSERT_EQUAL_INT(ADC_ERR_NOT_READY, adc_init());
}

void test_adc_read_vdda_mv_null_arg_touches_no_registers(void)
{
    TEST_ASSERT_EQUAL_INT(ADC_ERR_NULL_ARG, adc_read_vdda_mv(0));
}

void test_adc_read_vdda_mv_happy_path(void)
{
    uint32_t vdda_mv = 0;

    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x00000000u);
    mmio_write32_Expect(ADC_CR_ADDR, 0x00000004u); /* ADSTART */

    mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00000000u);
    mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00000004u); /* EOC */

    mmio_read32_ExpectAndReturn(ADC_DR_ADDR, 0x00000800u); /* raw = 2048 */
    mmio_write32_Expect(ADC_ISR_ADDR, 0x00000004u);        /* clear EOC */

    mmio_read16_ExpectAndReturn(VREFINT_CAL_ADDR, 1500u);

    TEST_ASSERT_EQUAL_INT(ADC_OK, adc_read_vdda_mv(&vdda_mv));
    TEST_ASSERT_EQUAL_UINT32((3000u * 1500u) / 2048u, vdda_mv);
}

void test_adc_read_vdda_mv_dr_upper_bits_masked_at_max_raw(void)
{
    uint32_t vdda_mv = 0;

    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x00000000u);
    mmio_write32_Expect(ADC_CR_ADDR, 0x00000004u);

    mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00000004u);

    mmio_read32_ExpectAndReturn(ADC_DR_ADDR, 0xFFFFFFFFu); /* raw masked to 0xFFF = 4095 */
    mmio_write32_Expect(ADC_ISR_ADDR, 0x00000004u);

    mmio_read16_ExpectAndReturn(VREFINT_CAL_ADDR, 1500u);

    TEST_ASSERT_EQUAL_INT(ADC_OK, adc_read_vdda_mv(&vdda_mv));
    TEST_ASSERT_EQUAL_UINT32((3000u * 1500u) / 4095u, vdda_mv);
}

void test_adc_read_vdda_mv_conversion_timeout(void)
{
    uint32_t vdda_mv = 0;

    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x00000000u);
    mmio_write32_Expect(ADC_CR_ADDR, 0x00000004u);

    for (uint32_t i = 0; i < ADC_POLL_TIMEOUT; i++) {
        mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00000000u); /* EOC never sets */
    }

    TEST_ASSERT_EQUAL_INT(ADC_ERR_CONV_TIMEOUT, adc_read_vdda_mv(&vdda_mv));
}

void test_adc_read_vdda_mv_raw_zero_returns_invalid_reading(void)
{
    uint32_t vdda_mv = 0;

    mmio_read32_ExpectAndReturn(ADC_CR_ADDR, 0x00000000u);
    mmio_write32_Expect(ADC_CR_ADDR, 0x00000004u);

    mmio_read32_ExpectAndReturn(ADC_ISR_ADDR, 0x00000004u);

    mmio_read32_ExpectAndReturn(ADC_DR_ADDR, 0x00000000u); /* raw = 0 */
    mmio_write32_Expect(ADC_ISR_ADDR, 0x00000004u);

    /* no mmio_read16 expected: function returns before reading VREFINT_CAL */

    TEST_ASSERT_EQUAL_INT(ADC_ERR_INVALID_READING, adc_read_vdda_mv(&vdda_mv));
}
