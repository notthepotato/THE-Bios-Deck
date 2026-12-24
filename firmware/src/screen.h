// Draws the Deck's state for the 128x32 display.
#pragma once
#include "deck.h"

#define SCREEN_W 128
#define SCREEN_H 32

// In the SSD1306's own layout: 4 rows of 128 bytes, each byte 8 dots tall, the top one in bit 0
typedef uint8_t screen_t[SCREEN_W * SCREEN_H / 8];

void screen_draw(screen_t s, const deck_t *d, uint8_t key_down, uint32_t now);
