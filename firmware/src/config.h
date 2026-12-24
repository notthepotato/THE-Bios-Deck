// The BIOS Deck Lite v1.0 board, and a few things to taste.
#pragma once

// Set to 1 if turning the knob right goes to the previous brand
#define KNOB_REVERSED     0
// Set to 1 if the display is upside down
#define DISPLAY_FLIPPED   0

#define PIN_DISPLAY_A     12   // SDA and SCL. The firmware finds out by itself which is which,
#define PIN_DISPLAY_B     13   // because Lite v1.0 has them swapped at the display (Q1).
#define PIN_KNOB_PRESS    14
#define PIN_KNOB_A        15
#define PIN_KNOB_B        26
#define PIN_KEY_LEFT      27   // S4
#define PIN_KEY_RIGHT     28   // S5
#define PIN_LED           16   // the RP2040-Zero's own RGB LED

#define HOLD_MS           700
#define DIM_AFTER_MS      60000    // the display lasts longer when it's not always bright
#define OFF_AFTER_MS      600000

#define VERSION_MAJOR     1
#define VERSION_MINOR     0
