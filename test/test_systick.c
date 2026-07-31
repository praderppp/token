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
