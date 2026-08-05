#include "module/systick.h"

#include "mmio.h"

#define SYST_CSR_ADDR 0xE000E010u
#define SYST_RVR_ADDR 0xE000E014u
#define SYST_CVR_ADDR 0xE000E018u

#define SYST_CSR_ENABLE    (1u << 0)
#define SYST_CSR_CLKSOURCE (1u << 2)
#define SYST_CSR_COUNTFLAG (1u << 16)

#define SYST_RELOAD_MAX 0x00FFFFFFu

/*
 * Bound on poll iterations while waiting for COUNTFLAG. Sized well
 * above the longest legitimate wait (SYST_RELOAD_MAX processor-clock
 * cycles at a 1:1 worst case of one poll per cycle), so a real, still
 * in-progress period is never mistaken for a stuck timer.
 */
#define SYSTICK_POLL_TIMEOUT 20000000u

int systick_start(uint32_t reload_ticks)
{
    if (reload_ticks == 0u || reload_ticks > SYST_RELOAD_MAX) {
        return SYSTICK_ERR_INVALID_RELOAD;
    }

    mmio_write32(SYST_RVR_ADDR, reload_ticks);
    mmio_write32(SYST_CVR_ADDR, 0u);
    mmio_write32(SYST_CSR_ADDR, SYST_CSR_ENABLE | SYST_CSR_CLKSOURCE);
    return SYSTICK_OK;
}

int systick_wait_period(void)
{
    if ((mmio_read32(SYST_CSR_ADDR) & SYST_CSR_ENABLE) == 0u) {
        return SYSTICK_ERR_NOT_STARTED;
    }

    uint32_t timeout = SYSTICK_POLL_TIMEOUT;
    while ((mmio_read32(SYST_CSR_ADDR) & SYST_CSR_COUNTFLAG) == 0u) {
        if (--timeout == 0u) {
            return SYSTICK_ERR_TIMEOUT;
        }
    }
    return SYSTICK_OK;
}

int systick_period_elapsed(int *elapsed)
{
    if (elapsed == 0) {
        return SYSTICK_ERR_NULL_ARG;
    }

    /*
     * One read serves both checks: COUNTFLAG is cleared by the read, so
     * reading CSR twice here would risk discarding a period boundary.
     */
    uint32_t csr = mmio_read32(SYST_CSR_ADDR);

    if ((csr & SYST_CSR_ENABLE) == 0u) {
        return SYSTICK_ERR_NOT_STARTED;
    }

    *elapsed = ((csr & SYST_CSR_COUNTFLAG) != 0u) ? 1 : 0;
    return SYSTICK_OK;
}
