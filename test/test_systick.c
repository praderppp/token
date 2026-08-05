#include "unity.h"
#include "module/systick.h"
#include "Mockmmio.h"

#define SYST_CSR_ADDR 0xE000E010u
#define SYST_RVR_ADDR 0xE000E014u
#define SYST_CVR_ADDR 0xE000E018u

#define SYSTICK_POLL_TIMEOUT 20000000u

void setUp(void) {}
void tearDown(void) {}

void test_systick_start_reload_zero_is_invalid(void)
{
    TEST_ASSERT_EQUAL_INT(SYSTICK_ERR_INVALID_RELOAD, systick_start(0u));
}

void test_systick_start_reload_first_invalid_past_24bit_max(void)
{
    TEST_ASSERT_EQUAL_INT(SYSTICK_ERR_INVALID_RELOAD, systick_start(0x01000000u));
}

void test_systick_start_reload_min_valid_boundary(void)
{
    mmio_write32_Expect(SYST_RVR_ADDR, 1u);
    mmio_write32_Expect(SYST_CVR_ADDR, 0u);
    mmio_write32_Expect(SYST_CSR_ADDR, 0x00000005u); /* ENABLE | CLKSOURCE */

    TEST_ASSERT_EQUAL_INT(SYSTICK_OK, systick_start(1u));
}

void test_systick_start_reload_max_valid_boundary(void)
{
    mmio_write32_Expect(SYST_RVR_ADDR, 0x00FFFFFFu);
    mmio_write32_Expect(SYST_CVR_ADDR, 0u);
    mmio_write32_Expect(SYST_CSR_ADDR, 0x00000005u);

    TEST_ASSERT_EQUAL_INT(SYSTICK_OK, systick_start(0x00FFFFFFu));
}

void test_systick_wait_period_not_started(void)
{
    mmio_read32_ExpectAndReturn(SYST_CSR_ADDR, 0x00000000u); /* ENABLE clear */

    TEST_ASSERT_EQUAL_INT(SYSTICK_ERR_NOT_STARTED, systick_wait_period());
}

void test_systick_wait_period_countflag_set_on_first_poll(void)
{
    mmio_read32_ExpectAndReturn(SYST_CSR_ADDR, 0x00000005u);  /* ENABLE check */
    mmio_read32_ExpectAndReturn(SYST_CSR_ADDR, 0x00010005u);  /* COUNTFLAG set */

    TEST_ASSERT_EQUAL_INT(SYSTICK_OK, systick_wait_period());
}

void test_systick_wait_period_countflag_set_after_several_polls(void)
{
    mmio_read32_ExpectAndReturn(SYST_CSR_ADDR, 0x00000005u); /* ENABLE check */
    for (int i = 0; i < 4; i++) {
        mmio_read32_ExpectAndReturn(SYST_CSR_ADDR, 0x00000005u); /* not yet */
    }
    mmio_read32_ExpectAndReturn(SYST_CSR_ADDR, 0x00010005u); /* now set */

    TEST_ASSERT_EQUAL_INT(SYSTICK_OK, systick_wait_period());
}

static uint32_t always_enabled_never_counted(uint32_t addr, int cmock_num_calls)
{
    (void)addr;
    (void)cmock_num_calls;
    return 0x00000005u; /* ENABLE set, COUNTFLAG never sets */
}

void test_systick_wait_period_timeout_when_countflag_never_sets(void)
{
    mmio_read32_StubWithCallback(always_enabled_never_counted);

    TEST_ASSERT_EQUAL_INT(SYSTICK_ERR_TIMEOUT, systick_wait_period());
}

void test_systick_period_elapsed_null_arg_rejected(void)
{
    TEST_ASSERT_EQUAL_INT(SYSTICK_ERR_NULL_ARG, systick_period_elapsed(0));
}

void test_systick_period_elapsed_not_started(void)
{
    int elapsed = 42;
    mmio_read32_ExpectAndReturn(SYST_CSR_ADDR, 0x00000000u); /* ENABLE clear */

    TEST_ASSERT_EQUAL_INT(SYSTICK_ERR_NOT_STARTED, systick_period_elapsed(&elapsed));
    TEST_ASSERT_EQUAL_INT(42, elapsed); /* left unmodified on error */
}

void test_systick_period_elapsed_reports_zero_before_boundary(void)
{
    int elapsed = 42;
    mmio_read32_ExpectAndReturn(SYST_CSR_ADDR, 0x00000005u); /* enabled, no flag */

    TEST_ASSERT_EQUAL_INT(SYSTICK_OK, systick_period_elapsed(&elapsed));
    TEST_ASSERT_EQUAL_INT(0, elapsed);
}

void test_systick_period_elapsed_reports_one_on_boundary(void)
{
    int elapsed = 0;
    mmio_read32_ExpectAndReturn(SYST_CSR_ADDR, 0x00010005u); /* COUNTFLAG set */

    TEST_ASSERT_EQUAL_INT(SYSTICK_OK, systick_period_elapsed(&elapsed));
    TEST_ASSERT_EQUAL_INT(1, elapsed);
}

void test_systick_period_elapsed_reads_csr_once_per_call(void)
{
    /*
     * COUNTFLAG clears on read, so a second read inside one call would discard
     * a period boundary. Exactly one read per call is the contract.
     */
    int elapsed = 0;
    mmio_read32_ExpectAndReturn(SYST_CSR_ADDR, 0x00010005u);
    TEST_ASSERT_EQUAL_INT(SYSTICK_OK, systick_period_elapsed(&elapsed));
    TEST_ASSERT_EQUAL_INT(1, elapsed);

    mmio_read32_ExpectAndReturn(SYST_CSR_ADDR, 0x00000005u);
    TEST_ASSERT_EQUAL_INT(SYSTICK_OK, systick_period_elapsed(&elapsed));
    TEST_ASSERT_EQUAL_INT(0, elapsed);
}
