// The brands on the knob, and the keys each one uses. To add one, add a line to brands.c.
#pragma once
#include <stdint.h>

#define MAX_KEYS 3

typedef struct {
    const char *name;           // up to 8 characters: shown big
    const char *models;         // up to 16 characters: which of its PCs
    uint8_t setup[MAX_KEYS];    // USB key codes that open the BIOS, tapped in turn. 0 = no more
    uint8_t menu[MAX_KEYS];     // the same for the boot menu
} brand_t;

extern const brand_t brands[];
extern const int brand_count;

// With your own PCs after them
void brands_add(const brand_t *own, int count);
int brand_total(void);
const brand_t *brand_at(int i);

// "DEL", "F2", "ESC"...
const char *key_name(uint8_t key);
