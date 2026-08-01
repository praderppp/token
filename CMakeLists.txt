cmake_minimum_required(VERSION 3.20)

project(blinky C ASM)

# STM32_Programmer_CLI's -w/-d rejects files without a recognized extension
# (.bin/.hex/.elf/...), so the built executable itself needs a .elf suffix.
set(CMAKE_EXECUTABLE_SUFFIX ".elf")

# Selects inc/boards/<board>.h via inc/board.h's dispatcher (see there).
# Override with e.g. `cmake -DBOARD=NUCLEO_C011K4 ..`.
set(BOARD "STM32C0116_DK" CACHE STRING "Target board (see inc/boards/)")

# Per-board part properties. FLASH_SIZE sizes the linker script, so a
# smaller-flash part rejects an oversized image at link time instead of
# appearing to build and then failing when flashed.
if(BOARD STREQUAL "BREADBOARD_C011F4P6")
    set(FLASH_SIZE 0x4000)          # STM32C011F4P6: 16 KB
    set(PART_DEFINE STM32C011F4Px)
else()
    set(FLASH_SIZE 0x8000)          # STM32C011F6xx: 32 KB
    set(PART_DEFINE STM32C011F6Ux)
endif()

configure_file(
    ${CMAKE_SOURCE_DIR}/linker/STM32C0_FLASH.ld.in
    ${CMAKE_BINARY_DIR}/STM32C0_FLASH.ld
    @ONLY
)

add_executable(blinky
    src/main.c
    src/startup_stm32c0.c
    src/mmio.c
    src/module/gpio.c
    src/module/adc.c
    src/module/systick.c
    src/module/syscfg.c
    src/module/uart.c
)

target_include_directories(blinky PRIVATE inc)

target_compile_definitions(blinky PRIVATE -D${PART_DEFINE} -DBOARD_${BOARD})

target_link_options(blinky PRIVATE
    -T${CMAKE_BINARY_DIR}/STM32C0_FLASH.ld
    -Wl,-Map=blinky.map
)

# Relink when the linker script is regenerated (e.g. after a BOARD change).
set_target_properties(blinky PROPERTIES
    LINK_DEPENDS ${CMAKE_BINARY_DIR}/STM32C0_FLASH.ld
)

add_custom_command(TARGET blinky POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:blinky> blinky.bin
    COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:blinky> blinky.hex
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:blinky>
)
