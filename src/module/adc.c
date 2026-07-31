#include "module/adc.h"

#define RCC_BASE      0x40021000u
#define RCC_APBENR2   (*(volatile uint32_t *)(RCC_BASE + 0x40u))
#define RCC_ADCEN     (1u << 20)

#define ADC_BASE   0x40012400u
#define ADC_ISR    (*(volatile uint32_t *)(ADC_BASE + 0x00u))
#define ADC_CR     (*(volatile uint32_t *)(ADC_BASE + 0x08u))
#define ADC_CFGR2  (*(volatile uint32_t *)(ADC_BASE + 0x10u))
#define ADC_SMPR   (*(volatile uint32_t *)(ADC_BASE + 0x14u))
#define ADC_CHSELR (*(volatile uint32_t *)(ADC_BASE + 0x28u))
#define ADC_DR     (*(volatile uint32_t *)(ADC_BASE + 0x40u))
#define ADC_CCR    (*(volatile uint32_t *)(ADC_BASE + 0x308u))

#define ADC_ISR_ADRDY  (1u << 0)
#define ADC_ISR_EOC    (1u << 2)
#define ADC_ISR_CCRDY  (1u << 13)

#define ADC_CR_ADEN     (1u << 0)
#define ADC_CR_ADSTART  (1u << 2)
#define ADC_CR_ADVREGEN (1u << 28)
#define ADC_CR_ADCAL    (1u << 31)

#define ADC_CFGR2_CKMODE_SYNC_PCLK_DIV2 (0x1u << 30)

#define ADC_CCR_VREFEN (1u << 22)

#define ADC_VREFINT_CHANNEL 10u

#define VREFINT_CAL_ADDR    ((const uint16_t *)0x1FFF756Au)
#define VREFINT_CAL_VREF_MV 3000u

#define ADC_POLL_TIMEOUT 100000u

static int poll_until(volatile uint32_t *reg, uint32_t mask, uint32_t set)
{
    uint32_t timeout = ADC_POLL_TIMEOUT;
    while (((*reg & mask) != 0u) != (set != 0u)) {
        if (--timeout == 0u) {
            return -1;
        }
    }
    return 0;
}

static void adc_startup_delay(volatile uint32_t count)
{
    while (count--) {
        __asm__ volatile("nop");
    }
}

int adc_init(void)
{
    RCC_APBENR2 |= RCC_ADCEN;

    ADC_CFGR2 = (ADC_CFGR2 & ~(0x3u << 30)) | ADC_CFGR2_CKMODE_SYNC_PCLK_DIV2;

    ADC_CR |= ADC_CR_ADVREGEN;
    ADC_CCR |= ADC_CCR_VREFEN;
    adc_startup_delay(5000u);

    ADC_CR |= ADC_CR_ADCAL;
    if (poll_until(&ADC_CR, ADC_CR_ADCAL, 0u) != 0) {
        return ADC_ERR_CAL_TIMEOUT;
    }

    ADC_CR |= ADC_CR_ADEN;
    if (poll_until(&ADC_ISR, ADC_ISR_ADRDY, ADC_ISR_ADRDY) != 0) {
        return ADC_ERR_NOT_READY;
    }
    ADC_ISR = ADC_ISR_ADRDY;

    ADC_SMPR = 0x7u;

    ADC_CHSELR = (1u << ADC_VREFINT_CHANNEL);
    if (poll_until(&ADC_ISR, ADC_ISR_CCRDY, ADC_ISR_CCRDY) != 0) {
        return ADC_ERR_NOT_READY;
    }
    ADC_ISR = ADC_ISR_CCRDY;

    return ADC_OK;
}

int adc_read_vdda_mv(uint32_t *vdda_mv)
{
    if (vdda_mv == 0) {
        return ADC_ERR_NULL_ARG;
    }

    ADC_CR |= ADC_CR_ADSTART;
    if (poll_until(&ADC_ISR, ADC_ISR_EOC, ADC_ISR_EOC) != 0) {
        return ADC_ERR_CONV_TIMEOUT;
    }

    uint32_t raw = ADC_DR & 0xFFFu;
    ADC_ISR = ADC_ISR_EOC;

    *vdda_mv = (VREFINT_CAL_VREF_MV * (uint32_t)(*VREFINT_CAL_ADDR)) / raw;
    return ADC_OK;
}
