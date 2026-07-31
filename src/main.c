#include <stdint.h>

#include "board.h"

static void delay(volatile uint32_t count)
{
    while (count--) {
        __asm__ volatile("nop");
    }
}

int main(void)
{
    RCC_IOPENR |= RCC_IOPENR_GPIOBEN;

    /* MODER: 2 bits per pin, 01 = general purpose output */
    GPIOB_MODER &= ~(0x3u << (LED_PIN * 2u));
    GPIOB_MODER |= (0x1u << (LED_PIN * 2u));

    while (1) {
        GPIOB_BSRR = (1u << LED_PIN);         /* set PB6 high: LED off (active-low) */
        delay(200000);
        GPIOB_BSRR = (1u << (LED_PIN + 16u)); /* reset PB6 low: LED on (active-low) */
        delay(200000);
    }
}
