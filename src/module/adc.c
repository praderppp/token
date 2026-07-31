#include "module/adc.h"

#include "mmio.h"

#define RCC_BASE          0x40021000u
#define RCC_APBENR2_ADDR (RCC_BASE + 0x40u)
#define RCC_ADCEN         (1u << 20)

#define ADC_BASE        0x40012400u
#define ADC_ISR_ADDR    (ADC_BASE + 0x00u)
#define ADC_CR_ADDR     (ADC_BASE + 0x08u)
#define ADC_CFGR2_ADDR  (ADC_BASE + 0x10u)
#define ADC_SMPR_ADDR   (ADC_BASE + 0x14u)
#define ADC_CHSELR_ADDR (ADC_BASE + 0x28u)
#define ADC_DR_ADDR     (ADC_BASE + 0x40u)
#define ADC_CCR_ADDR    (ADC_BASE + 0x308u)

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

#define VREFINT_CAL_ADDR    0x1FFF756Au
#define VREFINT_CAL_VREF_MV 3000u

#define ADC_POLL_TIMEOUT 100000u

static int poll_until(uint32_t addr, uint32_t mask, uint32_t set)
{
    uint32_t timeout = ADC_POLL_TIMEOUT;
    while (((mmio_read32(addr) & mask) != 0u) != (set != 0u)) {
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
    mmio_write32(RCC_APBENR2_ADDR, mmio_read32(RCC_APBENR2_ADDR) | RCC_ADCEN);

    uint32_t cfgr2 = mmio_read32(ADC_CFGR2_ADDR);
    cfgr2 = (cfgr2 & ~(0x3u << 30)) | ADC_CFGR2_CKMODE_SYNC_PCLK_DIV2;
    mmio_write32(ADC_CFGR2_ADDR, cfgr2);

    mmio_write32(ADC_CR_ADDR, mmio_read32(ADC_CR_ADDR) | ADC_CR_ADVREGEN);
    mmio_write32(ADC_CCR_ADDR, mmio_read32(ADC_CCR_ADDR) | ADC_CCR_VREFEN);
    adc_startup_delay(5000u);

    mmio_write32(ADC_CR_ADDR, mmio_read32(ADC_CR_ADDR) | ADC_CR_ADCAL);
    if (poll_until(ADC_CR_ADDR, ADC_CR_ADCAL, 0u) != 0) {
        return ADC_ERR_CAL_TIMEOUT;
    }

    mmio_write32(ADC_CR_ADDR, mmio_read32(ADC_CR_ADDR) | ADC_CR_ADEN);
    if (poll_until(ADC_ISR_ADDR, ADC_ISR_ADRDY, ADC_ISR_ADRDY) != 0) {
        return ADC_ERR_NOT_READY;
    }
    mmio_write32(ADC_ISR_ADDR, ADC_ISR_ADRDY);

    mmio_write32(ADC_SMPR_ADDR, 0x7u);

    mmio_write32(ADC_CHSELR_ADDR, (1u << ADC_VREFINT_CHANNEL));
    if (poll_until(ADC_ISR_ADDR, ADC_ISR_CCRDY, ADC_ISR_CCRDY) != 0) {
        return ADC_ERR_NOT_READY;
    }
    mmio_write32(ADC_ISR_ADDR, ADC_ISR_CCRDY);

    return ADC_OK;
}

int adc_read_vdda_mv(uint32_t *vdda_mv)
{
    if (vdda_mv == 0) {
        return ADC_ERR_NULL_ARG;
    }

    mmio_write32(ADC_CR_ADDR, mmio_read32(ADC_CR_ADDR) | ADC_CR_ADSTART);
    if (poll_until(ADC_ISR_ADDR, ADC_ISR_EOC, ADC_ISR_EOC) != 0) {
        return ADC_ERR_CONV_TIMEOUT;
    }

    uint32_t raw = mmio_read32(ADC_DR_ADDR) & 0xFFFu;
    mmio_write32(ADC_ISR_ADDR, ADC_ISR_EOC);

    if (raw == 0u) {
        return ADC_ERR_INVALID_READING;
    }

    uint32_t cal = mmio_read16(VREFINT_CAL_ADDR);
    *vdda_mv = (VREFINT_CAL_VREF_MV * cal) / raw;
    return ADC_OK;
}
