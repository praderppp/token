#pragma once

#include <stdint.h>

/* STM32C0116-DK: user LED LD3 is on PB6, active-low (write 0 to light it). */
#define LED_PIN 6u

#define RCC_BASE   0x40021000u
#define RCC_IOPENR (*(volatile uint32_t *)(RCC_BASE + 0x34u))
#define RCC_IOPENR_GPIOBEN (1u << 1)

#define GPIOB_BASE  0x50000400u
#define GPIOB_MODER (*(volatile uint32_t *)(GPIOB_BASE + 0x00u))
#define GPIOB_BSRR  (*(volatile uint32_t *)(GPIOB_BASE + 0x18u))
