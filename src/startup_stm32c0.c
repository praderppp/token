#include <stdint.h>

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
extern int main(void);

void Reset_Handler(void);
void Default_Handler(void);

#define WEAK_ALIAS __attribute__((weak, alias("Default_Handler")))

void NMI_Handler(void) WEAK_ALIAS;
void HardFault_Handler(void) WEAK_ALIAS;
void SVC_Handler(void) WEAK_ALIAS;
void PendSV_Handler(void) WEAK_ALIAS;
void SysTick_Handler(void) WEAK_ALIAS;

/* IRQ numbers below are taken verbatim from STMicroelectronics_CMSIS_SVD/STM32C011.svd
 * (highest NVIC IRQ = 28, USART2). Do not reorder without re-checking that file. */
void WWDG_IRQHandler(void) WEAK_ALIAS;                          /* IRQ0 */
void PVM_IRQHandler(void) WEAK_ALIAS;                           /* IRQ1 */
void RTC_IRQHandler(void) WEAK_ALIAS;                           /* IRQ2 */
void FLASH_IRQHandler(void) WEAK_ALIAS;                         /* IRQ3 */
void RCC_IRQHandler(void) WEAK_ALIAS;                           /* IRQ4 */
void EXTI0_1_IRQHandler(void) WEAK_ALIAS;                       /* IRQ5 */
void EXTI2_3_IRQHandler(void) WEAK_ALIAS;                       /* IRQ6 */
void EXTI4_15_IRQHandler(void) WEAK_ALIAS;                      /* IRQ7 */
/* IRQ8 reserved */
void DMA1_Channel1_IRQHandler(void) WEAK_ALIAS;                 /* IRQ9 */
void DMA1_Channel2_3_IRQHandler(void) WEAK_ALIAS;               /* IRQ10 */
void DMAMUX_DMA1_Channel4_5_IRQHandler(void) WEAK_ALIAS;        /* IRQ11 */
void ADC_IRQHandler(void) WEAK_ALIAS;                           /* IRQ12 */
void TIM1_BRK_UP_TRG_COM_IRQHandler(void) WEAK_ALIAS;           /* IRQ13 */
void TIM1_CC_IRQHandler(void) WEAK_ALIAS;                       /* IRQ14 */
/* IRQ15 reserved */
void TIM3_IRQHandler(void) WEAK_ALIAS;                          /* IRQ16 */
/* IRQ17, IRQ18 reserved */
void TIM14_IRQHandler(void) WEAK_ALIAS;                         /* IRQ19 */
/* IRQ20 reserved */
void TIM16_IRQHandler(void) WEAK_ALIAS;                         /* IRQ21 */
void TIM17_IRQHandler(void) WEAK_ALIAS;                         /* IRQ22 */
void I2C1_IRQHandler(void) WEAK_ALIAS;                          /* IRQ23 */
/* IRQ24 reserved */
void SPI1_IRQHandler(void) WEAK_ALIAS;                          /* IRQ25 */
/* IRQ26 reserved */
void USART1_IRQHandler(void) WEAK_ALIAS;                        /* IRQ27 */
void USART2_IRQHandler(void) WEAK_ALIAS;                        /* IRQ28 */

typedef void (*VectorEntry)(void);

/* Cortex-M0+ core vectors (16 entries, positions 0-15) followed by IRQ0-28
 * (29 entries, positions 16-44). Reserved core/IRQ slots are 0 per the ARM
 * Cortex-M0+ vector table convention (no MemManage/BusFault/UsageFault/DebugMon
 * on this core). */
__attribute__((section(".isr_vector"), used))
const VectorEntry g_pfnVectors[45] = {
    (VectorEntry)&_estack,          /* 0: initial stack pointer */
    Reset_Handler,                   /* 1 */
    NMI_Handler,                     /* 2 */
    HardFault_Handler,                /* 3 */
    0, 0, 0, 0, 0, 0, 0,              /* 4-10: reserved */
    SVC_Handler,                      /* 11 */
    0, 0,                             /* 12-13: reserved */
    PendSV_Handler,                   /* 14 */
    SysTick_Handler,                  /* 15 */
    WWDG_IRQHandler,                  /* 16 = IRQ0 */
    PVM_IRQHandler,                   /* 17 = IRQ1 */
    RTC_IRQHandler,                   /* 18 = IRQ2 */
    FLASH_IRQHandler,                 /* 19 = IRQ3 */
    RCC_IRQHandler,                   /* 20 = IRQ4 */
    EXTI0_1_IRQHandler,               /* 21 = IRQ5 */
    EXTI2_3_IRQHandler,               /* 22 = IRQ6 */
    EXTI4_15_IRQHandler,              /* 23 = IRQ7 */
    0,                                /* 24 = IRQ8, reserved */
    DMA1_Channel1_IRQHandler,         /* 25 = IRQ9 */
    DMA1_Channel2_3_IRQHandler,       /* 26 = IRQ10 */
    DMAMUX_DMA1_Channel4_5_IRQHandler,/* 27 = IRQ11 */
    ADC_IRQHandler,                   /* 28 = IRQ12 */
    TIM1_BRK_UP_TRG_COM_IRQHandler,   /* 29 = IRQ13 */
    TIM1_CC_IRQHandler,               /* 30 = IRQ14 */
    0,                                /* 31 = IRQ15, reserved */
    TIM3_IRQHandler,                  /* 32 = IRQ16 */
    0, 0,                             /* 33-34 = IRQ17-18, reserved */
    TIM14_IRQHandler,                 /* 35 = IRQ19 */
    0,                                /* 36 = IRQ20, reserved */
    TIM16_IRQHandler,                 /* 37 = IRQ21 */
    TIM17_IRQHandler,                 /* 38 = IRQ22 */
    I2C1_IRQHandler,                  /* 39 = IRQ23 */
    0,                                /* 40 = IRQ24, reserved */
    SPI1_IRQHandler,                  /* 41 = IRQ25 */
    0,                                /* 42 = IRQ26, reserved */
    USART1_IRQHandler,                /* 43 = IRQ27 */
    USART2_IRQHandler,                /* 44 = IRQ28 */
};

void Reset_Handler(void)
{
    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;
    while (dst < &_edata) {
        *dst++ = *src++;
    }
    for (dst = &_sbss; dst < &_ebss; dst++) {
        *dst = 0;
    }
    main();
    while (1) { }
}

void Default_Handler(void)
{
    while (1) { }
}
