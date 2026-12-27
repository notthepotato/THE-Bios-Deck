// Keeps PRESETS.TXT in the flash. New firmware leaves it alone.
#pragma once
#include <stddef.h>

const char *presets_store_load(size_t *length);              // NULL if there's none
void presets_store_save(const char *text, size_t length);    // can take 100 ms
