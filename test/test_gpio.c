#include "unity.h"
#include "module/gpio.h"
#include "Mockmmio.h"

#define RCC_IOPENR_ADDR 0x40021034u

#define GPIOA_MODER_ADDR 0x50000000u
#define GPIOA_BSRR_ADDR  0x50000018u
#define GPIOA_AFRL_ADDR  0x50000020u
#define GPIOA_AFRH_ADDR  0x50000024u
#define GPIOB_MODER_ADDR 0x50000400u
#define GPIOB_BSRR_ADDR  0x50000418u
#define GPIOB_AFRL_ADDR  0x50000420u

void setUp(void) {}
void tearDown(void) {}

void test_gpio_clock_enable_port_a_sets_bit0(void)
{
    mmio_read32_ExpectAndReturn(RCC_IOPENR_ADDR, 0x00000000u);
    mmio_write32_Expect(RCC_IOPENR_ADDR, 0x00000001u);

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_clock_enable(GPIO_PORT_A));
}

void test_gpio_clock_enable_port_b_sets_bit1_and_preserves_other_bits(void)
{
    mmio_read32_ExpectAndReturn(RCC_IOPENR_ADDR, 0x00000004u);
    mmio_write32_Expect(RCC_IOPENR_ADDR, 0x00000006u);

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_clock_enable(GPIO_PORT_B));
}

void test_gpio_clock_enable_invalid_port_touches_no_registers(void)
{
    TEST_ASSERT_EQUAL_INT(GPIO_ERR_INVALID_PORT, gpio_clock_enable((gpio_port_t)99));
}

void test_gpio_set_mode_output_pin6_port_b(void)
{
    mmio_read32_ExpectAndReturn(GPIOB_MODER_ADDR, 0x00000000u);
    mmio_write32_Expect(GPIOB_MODER_ADDR, (0x1u << 12));

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_set_mode(GPIO_PORT_B, 6u, GPIO_MODE_OUTPUT));
}

void test_gpio_set_mode_pin_boundary_15_analog_port_a(void)
{
    mmio_read32_ExpectAndReturn(GPIOA_MODER_ADDR, 0xFFFFFFFFu);
    mmio_write32_Expect(GPIOA_MODER_ADDR, 0xFFFFFFFFu);

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_set_mode(GPIO_PORT_A, 15u, GPIO_MODE_ANALOG));
}

void test_gpio_set_mode_pin_boundary_0_input(void)
{
    mmio_read32_ExpectAndReturn(GPIOA_MODER_ADDR, 0x00000003u);
    mmio_write32_Expect(GPIOA_MODER_ADDR, 0x00000000u);

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_set_mode(GPIO_PORT_A, 0u, GPIO_MODE_INPUT));
}

void test_gpio_set_mode_invalid_port_checked_first(void)
{
    TEST_ASSERT_EQUAL_INT(GPIO_ERR_INVALID_PORT, gpio_set_mode((gpio_port_t)99, 999u, (gpio_mode_t)99));
}

void test_gpio_set_mode_pin_16_first_invalid_pin(void)
{
    TEST_ASSERT_EQUAL_INT(GPIO_ERR_INVALID_PIN, gpio_set_mode(GPIO_PORT_A, 16u, GPIO_MODE_OUTPUT));
}

void test_gpio_set_mode_mode_4_first_invalid_mode(void)
{
    TEST_ASSERT_EQUAL_INT(GPIO_ERR_INVALID_MODE, gpio_set_mode(GPIO_PORT_A, 0u, (gpio_mode_t)4));
}

void test_gpio_set_pin0_port_a(void)
{
    mmio_write32_Expect(GPIOA_BSRR_ADDR, 0x00000001u);

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_set(GPIO_PORT_A, 0u));
}

void test_gpio_set_pin15_port_b(void)
{
    mmio_write32_Expect(GPIOB_BSRR_ADDR, (1u << 15));

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_set(GPIO_PORT_B, 15u));
}

void test_gpio_set_invalid_pin_touches_no_registers(void)
{
    TEST_ASSERT_EQUAL_INT(GPIO_ERR_INVALID_PIN, gpio_set(GPIO_PORT_A, 16u));
}

void test_gpio_clear_pin0_port_a(void)
{
    mmio_write32_Expect(GPIOA_BSRR_ADDR, (1u << 16));

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_clear(GPIO_PORT_A, 0u));
}

void test_gpio_clear_pin15_port_b(void)
{
    mmio_write32_Expect(GPIOB_BSRR_ADDR, (1u << 31));

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_clear(GPIO_PORT_B, 15u));
}

void test_gpio_clear_invalid_port_touches_no_registers(void)
{
    TEST_ASSERT_EQUAL_INT(GPIO_ERR_INVALID_PORT, gpio_clear((gpio_port_t)5, 0u));
}

void test_gpio_set_alternate_function_pin9_uses_afrh(void)
{
    /* PA9 = USART1_TX (AF1): AFRH nibble 1, i.e. bits [7:4]. */
    mmio_read32_ExpectAndReturn(GPIOA_AFRH_ADDR, 0x00000000u);
    mmio_write32_Expect(GPIOA_AFRH_ADDR, (1u << 4));

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_set_alternate_function(GPIO_PORT_A, 9u, 1u));
}

void test_gpio_set_alternate_function_pin10_uses_afrh(void)
{
    /* PA10 = USART1_RX (AF1): AFRH nibble 2, i.e. bits [11:8]. */
    mmio_read32_ExpectAndReturn(GPIOA_AFRH_ADDR, 0x00000000u);
    mmio_write32_Expect(GPIOA_AFRH_ADDR, (1u << 8));

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_set_alternate_function(GPIO_PORT_A, 10u, 1u));
}

void test_gpio_set_alternate_function_pin7_is_last_afrl_pin(void)
{
    mmio_read32_ExpectAndReturn(GPIOA_AFRL_ADDR, 0x00000000u);
    mmio_write32_Expect(GPIOA_AFRL_ADDR, (0xFu << 28));

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_set_alternate_function(GPIO_PORT_A, 7u, 15u));
}

void test_gpio_set_alternate_function_pin8_is_first_afrh_pin(void)
{
    mmio_read32_ExpectAndReturn(GPIOA_AFRH_ADDR, 0x00000000u);
    mmio_write32_Expect(GPIOA_AFRH_ADDR, 0x00000003u);

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_set_alternate_function(GPIO_PORT_A, 8u, 3u));
}

void test_gpio_set_alternate_function_pin0_uses_afrl(void)
{
    mmio_read32_ExpectAndReturn(GPIOB_AFRL_ADDR, 0x00000000u);
    mmio_write32_Expect(GPIOB_AFRL_ADDR, 0x00000002u);

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_set_alternate_function(GPIO_PORT_B, 0u, 2u));
}

void test_gpio_set_alternate_function_clears_previous_nibble_only(void)
{
    /* Pin 9's nibble must be replaced, its neighbours left untouched. */
    mmio_read32_ExpectAndReturn(GPIOA_AFRH_ADDR, 0xFFFFFFFFu);
    mmio_write32_Expect(GPIOA_AFRH_ADDR, 0xFFFFFF1Fu);

    TEST_ASSERT_EQUAL_INT(GPIO_OK, gpio_set_alternate_function(GPIO_PORT_A, 9u, 1u));
}

void test_gpio_set_alternate_function_invalid_port_touches_no_registers(void)
{
    TEST_ASSERT_EQUAL_INT(GPIO_ERR_INVALID_PORT,
                          gpio_set_alternate_function((gpio_port_t)99, 9u, 1u));
}

void test_gpio_set_alternate_function_pin_16_is_invalid(void)
{
    TEST_ASSERT_EQUAL_INT(GPIO_ERR_INVALID_PIN,
                          gpio_set_alternate_function(GPIO_PORT_A, 16u, 1u));
}

void test_gpio_set_alternate_function_af_16_is_invalid(void)
{
    TEST_ASSERT_EQUAL_INT(GPIO_ERR_INVALID_AF,
                          gpio_set_alternate_function(GPIO_PORT_A, 9u, 16u));
}
