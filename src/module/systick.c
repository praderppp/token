#include "module/systick.h"

#define SYST_CSR (*(volatile uint32_t *)0xE000E010u)
#define SYST_RVR (*(volatile uint32_t *)0xE000E014u)
#define SYST_CVR (*(volatile uint32_t *)0xE000E018u)

#define SYST_CSR_ENABLE    (1u << 0)
#define SYST_CSR_CLKSOURCE (1u << 2)
#define SYST_CSR_COUNTFLAG (1u << 16)

#define SYST_RELOAD_MAX 0x00FFFFFFu

int systick_start(uint32_t reload_ticks)
{
    if (reload_ticks == 0u || reload_ticks > SYST_RELOAD_MAX) {
        return SYSTICK_ERR_INVALID_RELOAD;
    }

    SYST_RVR = reload_ticks;
    SYST_CVR = 0u;
    SYST_CSR = SYST_CSR_ENABLE | SYST_CSR_CLKSOURCE;
    return SYSTICK_OK;
}

int systick_wait_period(void)
{
    if ((SYST_CSR & SYST_CSR_ENABLE) == 0u) {
        return SYSTICK_ERR_NOT_STARTED;
    }

    while ((SYST_CSR & SYST_CSR_COUNTFLAG) == 0u) {
        /* wait for one full period */
    }
    return SYSTICK_OK;
}
