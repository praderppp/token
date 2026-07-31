#include "mmio.h"

uint32_t mmio_read32(uint32_t addr)
{
    return *(volatile uint32_t *)addr;
}

void mmio_write32(uint32_t addr, uint32_t value)
{
    *(volatile uint32_t *)addr = value;
}

uint16_t mmio_read16(uint32_t addr)
{
    return *(volatile uint16_t *)addr;
}
