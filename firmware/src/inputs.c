#include "inputs.h"

#include <string.h>

#define STEADY_MS 5

void inputs_init(inputs_t *in) {
    memset(in, 0, sizeof *in);
    in->knob_was = 3;
}

void inputs_look(inputs_t *in, bool a, bool b, const bool key_pin[IN_COUNT], uint16_t hold_ms) {
    // Both contacts are open (high) at every click of the knob. Turning right closes A first. A bouncing
    // contact goes back and forth between two neighbors, which adds up to nothing.
    static const int8_t move[16] = {
        // from BA = 00, 01, 10, 11 (rows) to 00, 01, 10, 11
        0, 1, -1, 0,  -1, 0, 0, 1,  1, 0, 0, -1,  0, -1, 1, 0};
    uint8_t is = (uint8_t)(b << 1 | a);
    in->knob_moved += move[in->knob_was << 2 | is];
    in->knob_was = is;
    if (is == 3) {   // at a click: count it if it went most of the way
        if (in->knob_moved >= 2) in->steps++;
        if (in->knob_moved <= -2) in->steps--;
        in->knob_moved = 0;
    }

    for (int i = 0; i < IN_COUNT; i++) {
        bool down = !key_pin[i];
        if (down != in->key[i].down) {
            if (++in->key[i].count < STEADY_MS) continue;
            in->key[i].down = down;
            if (down) {
                in->key[i].held = false;
                in->key[i].ms = 0;
            } else if (!in->key[i].held) {
                in->key[i].pressed = true;   // a short press counts when it's let go
            }
        }
        in->key[i].count = 0;
        if (in->key[i].down && !in->key[i].held && ++in->key[i].ms >= hold_ms) {
            in->key[i].held = true;
            in->key[i].hold = true;
        }
    }
}
