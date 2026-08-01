#include "module/syscfg.h"

#include "mmio.h"

#define RCC_BASE          0x40021000u
#define RCC_APBENR2_ADDR (RCC_BASE + 0x40u)
#define RCC_SYSCFGEN      (1u << 0)

#define SYSCFG_BASE        0x40010000u
#define SYSCFG_CFGR1_ADDR (SYSCFG_BASE + 0x00u)

#define SYSCFG_CFGR1_PA11_RMP (1u << 3)
#define SYSCFG_CFGR1_PA12_RMP (1u << 4)

int syscfg_clock_enable(void)
{
    mmio_write32(RCC_APBENR2_ADDR, mmio_read32(RCC_APBENR2_ADDR) | RCC_SYSCFGEN);
    return SYSCFG_OK;
}

int syscfg_remap_pa11_pa12(void)
{
    uint32_t cfgr1 = mmio_read32(SYSCFG_CFGR1_ADDR);
    cfgr1 |= (SYSCFG_CFGR1_PA11_RMP | SYSCFG_CFGR1_PA12_RMP);
    mmio_write32(SYSCFG_CFGR1_ADDR, cfgr1);
    return SYSCFG_OK;
}
