#include "unity.h"
#include "module/syscfg.h"
#include "Mockmmio.h"

#define RCC_APBENR2_ADDR  0x40021040u
#define SYSCFG_CFGR1_ADDR 0x40010000u

void setUp(void) {}
void tearDown(void) {}

void test_syscfg_clock_enable_sets_syscfgen_bit0(void)
{
    mmio_read32_ExpectAndReturn(RCC_APBENR2_ADDR, 0x00000000u);
    mmio_write32_Expect(RCC_APBENR2_ADDR, 0x00000001u);

    TEST_ASSERT_EQUAL_INT(SYSCFG_OK, syscfg_clock_enable());
}

void test_syscfg_clock_enable_preserves_other_bits(void)
{
    /* USART1EN (bit 14) must survive enabling SYSCFG. */
    mmio_read32_ExpectAndReturn(RCC_APBENR2_ADDR, (1u << 14));
    mmio_write32_Expect(RCC_APBENR2_ADDR, (1u << 14) | (1u << 0));

    TEST_ASSERT_EQUAL_INT(SYSCFG_OK, syscfg_clock_enable());
}

void test_syscfg_remap_sets_pa11_and_pa12_bits(void)
{
    mmio_read32_ExpectAndReturn(SYSCFG_CFGR1_ADDR, 0x00000000u);
    mmio_write32_Expect(SYSCFG_CFGR1_ADDR, (1u << 3) | (1u << 4));

    TEST_ASSERT_EQUAL_INT(SYSCFG_OK, syscfg_remap_pa11_pa12());
}

void test_syscfg_remap_preserves_mem_mode_bits(void)
{
    /* MEM_MODE[1:0] reflects boot configuration and must not be disturbed. */
    mmio_read32_ExpectAndReturn(SYSCFG_CFGR1_ADDR, 0x00000003u);
    mmio_write32_Expect(SYSCFG_CFGR1_ADDR, 0x00000003u | (1u << 3) | (1u << 4));

    TEST_ASSERT_EQUAL_INT(SYSCFG_OK, syscfg_remap_pa11_pa12());
}
