# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Code style

- Use `#pragma once` for header guards, not `#ifndef`/`#define`/`#endif`.

## Architecture

- `src/module/` and `inc/module/` contain peripheral-level code (GPIO, ADC, etc.). All register addresses, bitfield offsets, and direct register reads/writes live here, behind a small function API (e.g. `gpio_set_mode()`, `gpio_set()`).
- `src/main.c` and `inc/board.h` must never touch a peripheral register directly. `main.c` only calls functions from `inc/module/*.h`. `board.h` only defines board wiring (which pin/port a signal is on), expressed in terms of the module-level types (e.g. `gpio_port_t`).
- When adding a new peripheral, add `inc/module/<peripheral>.h` + `src/module/<peripheral>.c` following the same pattern as `gpio.h`/`gpio.c`, and register the new `.c` file in `CMakeLists.txt`.

## Public function API conventions

- Every public function declared in `inc/module/*.h` returns `int` as an error code: `0` for success, a negative module-specific code for failure (e.g. invalid argument, null pointer). Define the codes as `#define <MODULE>_OK 0` / `#define <MODULE>_ERR_... -N` in that module's header, following `gpio.h`'s `GPIO_OK`/`GPIO_ERR_*` pattern. Validate arguments (enum range, pointer non-null, etc.) at the top of the function and return the matching error code instead of acting on bad input.
- Every public function declared in `inc/module/*.h` gets a comment directly above its prototype stating what it does, each parameter, and what the return value means (success value and every error code it can return). Follow the style already used in `gpio.h`.
