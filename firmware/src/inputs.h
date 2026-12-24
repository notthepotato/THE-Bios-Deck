// The knob and the keys: takes a look every millisecond, and says what happened.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { IN_KNOB, IN_LEFT, IN_RIGHT, IN_COUNT } input_t;

typedef struct {
    int8_t knob_moved;              // quarter steps since the last click
    uint8_t knob_was;
    int steps;                      // clicks nobody has asked for yet
    struct {
        uint8_t count;
        bool down, held;
        uint16_t ms;
        bool pressed, hold;         // the same, for presses
    } key[IN_COUNT];
} inputs_t;

void inputs_init(inputs_t *in);
// Once a millisecond. True = the pin is high (keys are pressed when low)
void inputs_look(inputs_t *in, bool knob_a, bool knob_b, const bool key_pin[IN_COUNT], uint16_t hold_ms);
