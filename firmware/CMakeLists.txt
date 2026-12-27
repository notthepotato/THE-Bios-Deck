# The BIOS Deck's firmware, for the Waveshare RP2040-Zero. See README.md in this folder.
cmake_minimum_required(VERSION 3.13)
set(PICO_BOARD waveshare_rp2040_zero CACHE STRING "Board")
include(pico_sdk_import.cmake)
project(bios-deck C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_executable(bios-deck src/main.c src/deck.c src/brands.c src/screen.c src/display.c src/inputs.c src/store.c
    src/presets.c src/presets_store.c src/drive.c
    src/usb_descriptors.c)
pico_generate_pio_header(bios-deck ${CMAKE_CURRENT_LIST_DIR}/src/led.pio)
target_include_directories(bios-deck PRIVATE src)
target_compile_options(bios-deck PRIVATE -Wall -Wextra)
target_compile_definitions(bios-deck PRIVATE
    PICO_XOSC_STARTUP_DELAY_MULTIPLIER=64)   # some RP2040-Zeros' crystals are slow starters
target_link_libraries(bios-deck pico_stdlib pico_unique_id pico_bootrom tinyusb_device
    hardware_flash hardware_pio hardware_sync)
pico_enable_stdio_usb(bios-deck 0)
pico_enable_stdio_uart(bios-deck 0)
pico_add_extra_outputs(bios-deck)
