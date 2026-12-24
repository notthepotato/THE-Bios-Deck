// The 0.91" 128x32 OLED (SSD1306), on whichever way round its two wires are.
#pragma once
#include <stdbool.h>

#include "screen.h"

bool display_find(void);                       // looks for it and sets it up; can be called again
bool display_found(void);
void display_brightness(int level);            // 0 off, 1 dim, 2 normal
// Sends one row that changed, if any (about 3 ms). False if there was nothing to send.
bool display_update(const screen_t s);
