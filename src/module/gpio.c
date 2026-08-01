#include "module/gpio.h"

#include "mmio.h"

#define RCC_BASE       0x40021000u
#define RCC_IOPENR_ADDR (RCC_BASE + 0x34u)

#define GPIOA_BASE 0x50000000u
#define GPIOB_BASE 0x50000400u

#define GPIO_MODER_OFFSET 0x00u
#define GPIO_BSRR_OFFSET  0x18u
#define GPIO_AFRL_OFFSET  0x20u
#define GPIO_AFRH_OFFSET  0x24u

#define GPIO_PIN_COUNT 16u
#define GPIO_AF_MAX    15u

/* AFRL covers pins 0-7, AFRH pins 8-15; 4 bits per pin in each. */
#define GPIO_AFR_PINS_PER_REG 8u

static int gpio_base(gpio_port_t port, uint32_t *base)
{
    switch (port) {
    case GPIO_PORT_A:
        *base = GPIOA_BASE;
        return GPIO_OK;
    case GPIO_PORT_B:
        *base = GPIOB_BASE;
        return GPIO_OK;
    default:
        return GPIO_ERR_INVALID_PORT;
    }
}

int gpio_clock_enable(gpio_port_t port)
{
    static const uint32_t iopenr_bit[] = {
        [GPIO_PORT_A] = (1u << 0),
        [GPIO_PORT_B] = (1u << 1),
    };

    if (port != GPIO_PORT_A && port != GPIO_PORT_B) {
        return GPIO_ERR_INVALID_PORT;
    }

    mmio_write32(RCC_IOPENR_ADDR, mmio_read32(RCC_IOPENR_ADDR) | iopenr_bit[port]);
    return GPIO_OK;
}

int gpio_set_mode(gpio_port_t port, uint32_t pin, gpio_mode_t mode)
{
    uint32_t base;
    int err = gpio_base(port, &base);
    if (err != GPIO_OK) {
        return err;
    }
    if (pin >= GPIO_PIN_COUNT) {
        return GPIO_ERR_INVALID_PIN;
    }
    if (mode > GPIO_MODE_ANALOG) {
        return GPIO_ERR_INVALID_MODE;
    }

    uint32_t moder_addr = base + GPIO_MODER_OFFSET;
    uint32_t moder = mmio_read32(moder_addr);
    moder &= ~(0x3u << (pin * 2u));
    moder |= ((uint32_t)mode << (pin * 2u));
    mmio_write32(moder_addr, moder);
    return GPIO_OK;
}

int gpio_set_alternate_function(gpio_port_t port, uint32_t pin, uint32_t af)
{
    uint32_t base;
    int err = gpio_base(port, &base);
    if (err != GPIO_OK) {
        return err;
    }
    if (pin >= GPIO_PIN_COUNT) {
        return GPIO_ERR_INVALID_PIN;
    }
    if (af > GPIO_AF_MAX) {
        return GPIO_ERR_INVALID_AF;
    }

    uint32_t afr_addr = base + ((pin < GPIO_AFR_PINS_PER_REG) ? GPIO_AFRL_OFFSET
                                                              : GPIO_AFRH_OFFSET);
    uint32_t shift = (pin % GPIO_AFR_PINS_PER_REG) * 4u;

    uint32_t afr = mmio_read32(afr_addr);
    afr &= ~(0xFu << shift);
    afr |= (af << shift);
    mmio_write32(afr_addr, afr);
    return GPIO_OK;
}

int gpio_set(gpio_port_t port, uint32_t pin)
{
    uint32_t base;
    int err = gpio_base(port, &base);
    if (err != GPIO_OK) {
        return err;
    }
    if (pin >= GPIO_PIN_COUNT) {
        return GPIO_ERR_INVALID_PIN;
    }

    mmio_write32(base + GPIO_BSRR_OFFSET, (1u << pin));
    return GPIO_OK;
}

int gpio_clear(gpio_port_t port, uint32_t pin)
{
    uint32_t base;
    int err = gpio_base(port, &base);
    if (err != GPIO_OK) {
        return err;
    }
    if (pin >= GPIO_PIN_COUNT) {
        return GPIO_ERR_INVALID_PIN;
    }

    mmio_write32(base + GPIO_BSRR_OFFSET, (1u << (pin + 16u)));
    return GPIO_OK;
}
