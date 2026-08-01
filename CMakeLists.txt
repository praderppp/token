cmake_minimum_required(VERSION 3.20)

project(blinky C ASM)

# STM32_Programmer_CLI's -w/-d rejects files without a recognized extension
# (.bin/.hex/.elf/...), so the built executable itself needs a .elf suffix.
set(CMAKE_EXECUTABLE_SUFFIX ".elf")

# Selects inc/boards/<board>.h via inc/board.h's dispatcher (see there).
# Override with e.g. `cmake -DBOARD=NUCLEO_C011K4 ..`.
set(BOARD "STM32C0116_DK" CACHE STRING "Target board (see inc/boards/)")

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

target_compile_definitions(blinky PRIVATE -DSTM32C011F6Ux -DBOARD_${BOARD})

target_link_options(blinky PRIVATE
    -T${CMAKE_SOURCE_DIR}/linker/STM32C0_FLASH.ld
    -Wl,-Map=blinky.map
)

add_custom_command(TARGET blinky POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:blinky> blinky.bin
    COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:blinky> blinky.hex
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:blinky>
)
