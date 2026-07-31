#pragma once

/*
 * Selects the board-specific header from inc/boards/ based on which
 * BOARD_<NAME> preprocessor macro the build defines (see CMakeLists.txt's
 * BOARD cache variable). Each board header defines that board's wiring
 * (LED_PORT/LED_PIN, and other peripheral pin assignments as they're
 * added) in terms of module-level types (e.g. gpio_port_t).
 */
#if defined(BOARD_STM32C0116_DK)
#include "boards/stm32c0116_dk.h"
#elif defined(BOARD_NUCLEO_C011K4)
#include "boards/nucleo_c011k4.h"
#else
#error "No board selected. Set the BOARD CMake variable (see inc/boards/ for available boards)."
#endif
