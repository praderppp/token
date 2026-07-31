#include "unity.h"
#include "module/gpio.h"
#include "Mockmmio.h"

#define RCC_IOPENR_ADDR 0x40021034u

#define GPIOA_MODER_ADDR 0x50000000u
#define GPIOA_BSRR_ADDR  0x50000018u
#define GPIOB_MODER_ADDR 0x50000400u
#define GPIOB_BSRR_ADDR  0x50000418u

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
