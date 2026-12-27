// Your own presets and PCs, as written in PRESETS.TXT (see firmware/README.md for how it looks).
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "brands.h"

#define PRESETS_MAX       16
#define PCS_MAX           8
#define STEPS_MAX         64      // keys in one action. A letter of a text is one
#define LINE_MAX_CHARS    160
#define PRESETS_TEXT_MAX  4000    // fits one 4 KB sector of flash

typedef enum { PRESS_LEFT, PRESS_RIGHT, PRESS_KNOB, PRESS_COUNT } press_t;

typedef struct { uint8_t mods, key; } step_t;   // both 0: wait a moment

typedef struct {
    uint8_t count;               // 0 = does nothing
    char label[17];              // how it was written, as much as fits the display
    step_t steps[STEPS_MAX];
} action_t;

typedef struct {
    char name[9];
    action_t on[PRESS_COUNT];
} preset_t;

typedef struct {
    int preset_count, pc_count;
    preset_t presets[PRESETS_MAX];
    char pc_names[PCS_MAX][9];
    brand_t pcs[PCS_MAX];
} presets_t;

extern const char presets_default[];

// Returns 0, or the number of the line that's wrong and why, in up to 16 characters
int presets_parse(presets_t *p, const char *text, size_t length, const char **why);
