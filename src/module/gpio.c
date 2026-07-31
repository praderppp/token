#include "module/gpio.h"

#define RCC_BASE   0x40021000u
#define RCC_IOPENR (*(volatile uint32_t *)(RCC_BASE + 0x34u))

#define GPIOA_BASE 0x50000000u
#define GPIOB_BASE 0x50000400u

#define GPIO_MODER_OFFSET (0x00u / 4u)
#define GPIO_BSRR_OFFSET  (0x18u / 4u)

#define GPIO_PIN_COUNT 16u

static int gpio_base(gpio_port_t port, volatile uint32_t **base)
{
    switch (port) {
    case GPIO_PORT_A:
        *base = (volatile uint32_t *)GPIOA_BASE;
        return GPIO_OK;
    case GPIO_PORT_B:
        *base = (volatile uint32_t *)GPIOB_BASE;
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

    RCC_IOPENR |= iopenr_bit[port];
    return GPIO_OK;
}

int gpio_set_mode(gpio_port_t port, uint32_t pin, gpio_mode_t mode)
{
    volatile uint32_t *base;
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

    volatile uint32_t *moder = base + GPIO_MODER_OFFSET;
    *moder &= ~(0x3u << (pin * 2u));
    *moder |= ((uint32_t)mode << (pin * 2u));
    return GPIO_OK;
}

int gpio_set(gpio_port_t port, uint32_t pin)
{
    volatile uint32_t *base;
    int err = gpio_base(port, &base);
    if (err != GPIO_OK) {
        return err;
    }
    if (pin >= GPIO_PIN_COUNT) {
        return GPIO_ERR_INVALID_PIN;
    }

    volatile uint32_t *bsrr = base + GPIO_BSRR_OFFSET;
    *bsrr = (1u << pin);
    return GPIO_OK;
}

int gpio_clear(gpio_port_t port, uint32_t pin)
{
    volatile uint32_t *base;
    int err = gpio_base(port, &base);
    if (err != GPIO_OK) {
        return err;
    }
    if (pin >= GPIO_PIN_COUNT) {
        return GPIO_ERR_INVALID_PIN;
    }

    volatile uint32_t *bsrr = base + GPIO_BSRR_OFFSET;
    *bsrr = (1u << (pin + 16u));
    return GPIO_OK;
}
