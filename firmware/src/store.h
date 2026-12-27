// Remembers the brand, and whether we're waiting for a restart, in the last bit of the flash.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t brand;
    bool boot_menu, ready;
    bool presets;       // it showed the presets, not the BIOS keys
    uint8_t preset;
} saved_t;

saved_t store_load(void);
void store_save(saved_t s);    // only writes if something changed. Can take 50 ms
