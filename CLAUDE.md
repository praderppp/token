# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Code style

- Use `#pragma once` for header guards, not `#ifndef`/`#define`/`#endif`.

## Architecture

- `src/module/` and `inc/module/` contain peripheral-level code (GPIO, ADC, etc.). All register addresses, bitfield offsets, and register read/write *decisions* live here, behind a small function API (e.g. `gpio_set_mode()`, `gpio_set()`).
- `src/main.c` and `inc/board.h` must never touch a peripheral register directly. `main.c` only calls functions from `inc/module/*.h`. `board.h` only defines board wiring (which pin/port a signal is on), expressed in terms of the module-level types (e.g. `gpio_port_t`).
- When adding a new peripheral, add `inc/module/<peripheral>.h` + `src/module/<peripheral>.c` following the same pattern as `gpio.h`/`gpio.c`, and register the new `.c` file in `CMakeLists.txt`.
- Peripheral modules must not dereference register addresses directly (no `*(volatile uint32_t *)addr`); route every read/write through `mmio_read32()`/`mmio_write32()`/`mmio_read16()` (`inc/mmio.h`). This is what makes the module testable — see "Unit tests" below. `mmio.h`/`mmio.c` sit alongside `board.h`, not inside `inc/module/`: it's a shared primitive peripheral modules build on, not a peripheral itself, and (an address+value pair having no meaningful invalid-argument case) it's exempt from the int-error-code convention below.
- Polling loops that wait on a hardware condition (a register bit, a flag) must be bounded with a fixed iteration timeout and a corresponding error code — never an unbounded `while`. Size the bound with real margin above the longest legitimate wait (see `systick.c`'s `SYSTICK_POLL_TIMEOUT` for the reasoning), not copied from another module's constant.
- Putting a pin on a peripheral takes **two** calls, not one: `gpio_set_alternate_function()` picks which function (writing AFRL/AFRH), and `gpio_set_mode(..., GPIO_MODE_ALTERNATE)` switches the pin to it (writing MODER). Doing only the second leaves the pin on alternate function 0 — usually the wrong peripheral, with no error reported.

## Package pin remapping (PA9/PA10)

- **The STM32C011F6U6 is UFQFPN20, which does not bond out PA9 or PA10.** Their signals — including USART1 TX/RX — only reach a pad after `syscfg_remap_pa11_pa12()` routes them onto the physical PA11/PA12 pads. The remap is **off at reset**, and skipping it produces no error anywhere: the peripheral configures normally and is simply, silently dead. Suspect this first when a PA9/PA10 peripheral does nothing.
- This is a property of the *package*, not of the Discovery board, so it applies equally to a bare chip on a breadboard in the same package. Boards declare the need with `BOARD_NEEDS_PA11_PA12_REMAP` in their `inc/boards/*.h`; larger packages that bond PA9/PA10 directly leave it undefined.
- The remap is only needed when a board actually *places a peripheral on* PA9/PA10. `breadboard_c011f4p6.h` puts USART1 on PA0/PA1 and USART2 on PA4/PA5, all bonded out on TSSOP-20, so it leaves `BOARD_NEEDS_PA11_PA12_REMAP` undefined even though its package shares the constraint — and `SYSCFG_CFGR1` correctly reads `0` there. Don't read a zero on that board as a failed remap.
- To confirm over SWD that it actually took effect, read `SYSCFG_CFGR1` at `0x40010000` and check bits 3 and 4 are set.

## Board selection

- `inc/boards/` has one header per physical board (e.g. `stm32c0116_dk.h`, `nucleo_c011k4.h`), each defining that board's wiring (`LED_PORT`/`LED_PIN`, and other peripheral pin assignments as they're added) in terms of module-level types, same as `board.h`'s old role.
- `inc/board.h` is a dispatcher: it `#include`s the right `inc/boards/*.h` based on which `BOARD_<NAME>` preprocessor macro is defined, and `#error`s if none is. The macro comes from `CMakeLists.txt`'s `BOARD` cache variable (default `STM32C0116_DK`), which is translated into `-DBOARD_${BOARD}`. Override at configure time, e.g. `cmake -DBOARD=NUCLEO_C011K4 ..`.
- When adding a new board, add `inc/boards/<name>.h` and a matching `#elif defined(BOARD_<NAME>)` branch in `inc/board.h`.
- `LED_PORT`/`LED_PIN` are **optional**: a board with no LED fitted (e.g. a bare chip on a breadboard) leaves them undefined and `main.c` compiles the heartbeat out. Boards whose LED is active-low also define `LED_ACTIVE_LOW`; polarity lives in the board header, never in `main.c`.
- Boards on a part with less than 32 KB flash must add a `BOARD`-keyed branch in `CMakeLists.txt` setting `FLASH_SIZE` (and `PART_DEFINE`). That value is substituted into `linker/STM32C0_FLASH.ld.in`, so the linker fails with `region FLASH overflowed` rather than producing an image too large for the real part. Edit the `.ld.in` template, never the copy generated into the build directory.
- Pin *numbers* are package-specific and must not be carried between packages: the STM32C011 TSSOP-20 and UFQFPN-20 parts share signal order but their numbering origin differs (UFQFPN pin N = TSSOP pin ((N+1) mod 20)+1). Record the pin map in the board header, as `inc/boards/breadboard_c011f4p6.h` does.

## Public function API conventions

- `uart.h`'s functions all take a `uart_id_t` (`UART_ID_1`/`UART_ID_2`) as their first argument and validate it before any other argument, returning `UART_ERR_INVALID_ID`. Board headers name their buses `UART1_*`/`UART2_*`; a board that breaks out only one leaves `UART2_PORT` undefined and `main.c` compiles the second link out. Note the two buses can need **different** alternate functions (on TSSOP-20: USART1 is AF4 on PA0/PA1, USART2 is AF1 on PA4/PA5), so AF is per-bus, never board-wide.
- Every public function declared in `inc/module/*.h` returns `int` as an error code: `0` for success, a negative module-specific code for failure (e.g. invalid argument, null pointer). Define the codes as `#define <MODULE>_OK 0` / `#define <MODULE>_ERR_... -N` in that module's header, following `gpio.h`'s `GPIO_OK`/`GPIO_ERR_*` pattern. Validate arguments (enum range, pointer non-null, etc.) at the top of the function and return the matching error code instead of acting on bad input.
- Every public function declared in `inc/module/*.h` gets a comment directly above its prototype stating what it does, each parameter, and what the return value means (success value and every error code it can return). Follow the style already used in `gpio.h`.

## Unit tests

- Host-native tests live under `test/` (`test_<module>.c` per `inc/module/*.h`), built and run with Ceedling (Unity + CMock), configured in `project.yml`. Run the full suite with `ceedling test:all` from the repo root — this is a separate, host-compiled build (Apple clang) from the ARM firmware build (`stm32c0 build`/`CMakeLists.txt`); they don't share a build system or artifacts.
- Every public `inc/module/*.h` function needs tests covering: its happy path, every error code it can return (including validation-order edge cases like "which invalid argument wins when several are invalid"), and any pin/value boundary conditions (e.g. min/max valid pin, min/max valid enum value).
- Tests mock `inc/mmio.h` (`#include "Mockmmio.h"`, auto-generated by CMock — note the exact case: `mmio.h` stays lowercase to match this repo's header naming, so the mock is `Mockmmio.h`/`Mockmmio.c`, not the capitalized `MockMmio.h` some other Ceedling projects use) to assert exact register read/write sequences and to drive polling-loop behavior via stacked `_ExpectAndReturn` calls (`:enforce_strict_ordering: TRUE`). For a bounded-timeout exhaustion test where stacking every iteration individually would be impractical (a very large timeout constant), use `_StubWithCallback` instead (the `:callback` CMock plugin is enabled in `project.yml` for this).
- `project.yml`'s `CMOCK_MEM_DYNAMIC` test define switches CMock's expectation-queue allocator to the heap — needed because some tests stack 100k+ expectations to exercise a module's real bounded-timeout constant exactly; don't remove it without re-checking those tests still fit in CMock's small default static arena.
- Before building the ARM firmware (`stm32c0 build`) for any change touching `inc/module/`, `src/module/`, or `inc/mmio.h`/`src/mmio.c`, run `ceedling test:all` first and confirm all tests pass. Don't build/flash on top of a red or stale test suite.

## Observability / dual-board SWD monitoring

- Prefer reading firmware state over SWD to printing over the ST-LINK virtual COM port. The VCP is a UART bridge on the *ST-LINK*, not a USB peripheral on the target — the STM32C011 has no USB at all — so using it costs one of the MCU's only two USARTs. SWD costs none. Expose state as a file-scope `static volatile` variable (like `vdda_mv` in `src/main.c`) and read it live.
- **Multiple ST-LINKs require ST-LINK server plus the `shared` flag.** Without them `STM32_Programmer_CLI` enumerates only one probe and rejects the other with `Error: Serial number not found`, which looks exactly like a hardware fault and is easy to misdiagnose. Start `/usr/local/bin/stlink-server` (bundled with STM32CubeIDE), then pass `shared` alongside `sn=<serial>`:
  `STM32_Programmer_CLI -c port=SWD shared sn=<SN> mode=HOTPLUG -r32 <addr> 1`
  Use `mode=HOTPLUG` to attach without resetting a running target. Note `STM32_Programmer_CLI -l` still lists only one probe even when the server is up — to enumerate all of them use `ST-LINK_gdbserver -q -t -cp <cubeclt>/STM32CubeProgrammer/bin`.
- `tools/monitor_boards.py` wraps all of the above: it starts the server, auto-discovers probes, resolves symbol addresses from the ELF with `arm-none-eabi-nm` (never hardcode them — they move when the firmware is relaid out), polls every board in parallel, and retries transient failures. Run `tools/monitor_boards.py` for the defaults, or e.g. `-s vdda_mv -s tx_count -i 1` to watch several variables faster.
- If a probe starts failing intermittently (`Cannot identify the device`, `unknown or unsupported device (DevID = 0x0000)`), suspect a wedged probe before suspecting the hardware — a stray `ST-LINK_gdbserver` process leaving a probe in a bad state caused exactly this. `pkill -f ST-LINK_gdbserver; pkill -f stlink-server` and retry before swapping cables.
- **Known limitation:** `ST-LINK_gdbserver` cannot open a session on the STM32C011 (`Error: Unknown MCU found on target`) in any tried combination of shared/direct, attach/reset, or solo/concurrent — even though flashing and memory reads work fine. GDB-based debugging and SWO/SWV printf-tracing are therefore unavailable on this part; use variable polling instead of sinking time into them.
