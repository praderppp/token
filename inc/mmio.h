#pragma once

#include <stdint.h>

/*
 * Direct memory-mapped I/O access, used internally by the inc/module
 * peripheral drivers instead of dereferencing register addresses
 * directly. This lets a host-side test build substitute a mock (see
 * test/) to verify register access without real hardware.
 *
 * Not a "peripheral" module: an address+value pair has no meaningful
 * invalid-argument case, so unlike the inc/module headers these are
 * exempt from the int-error-code convention (see CLAUDE.md).
 */

uint32_t mmio_read32(uint32_t addr);
void     mmio_write32(uint32_t addr, uint32_t value);
uint16_t mmio_read16(uint32_t addr);
