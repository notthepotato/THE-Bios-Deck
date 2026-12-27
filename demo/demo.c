// The firmware's own logic, brands and screens, for the web page (demo/page.html). See build.py.
#include <string.h>

#include "brands.h"
#include "screen.h"

#define EXPORT(name) __attribute__((export_name(#name)))

static deck_t deck;
static screen_t screen;
static presets_t own;

EXPORT(start) void start(int brand, uint32_t now) {
    const char *why;
    deck_init(&deck, brand, false, false, now);
    presets_parse(&own, presets_default, strlen(presets_default), &why);
    deck_use(&deck, &own);
}
EXPORT(turn) void turn(int steps, uint32_t now) { deck_turn(&deck, steps, now); }
EXPORT(press) void press(int what, uint32_t now) { deck_press(&deck, (press_t)what, now); }   // 0 left, 1 right, 2 knob
EXPORT(hold) void hold(int what, uint32_t now) { deck_hold(&deck, (press_t)what, now); }
EXPORT(found) void found(uint32_t now) { deck_usb_found(&deck, now); }
EXPORT(lost) void lost(uint32_t now) { deck_usb_lost(&deck, now); }
EXPORT(host_is) void host_is(int bios, uint32_t now) { deck_host_is(&deck, bios ? HOST_BIOS : HOST_OS, now); }

// Returns the key that's down, and draws the display
EXPORT(tick) int tick(uint32_t now) {
    uint8_t key = deck_tick(&deck, now);
    screen_draw(screen, &deck, key, now);
    return key;
}
EXPORT(pixels) const uint8_t *pixels(void) { return screen; }
EXPORT(state) int state(void) { return deck.state; }

// What a preset has just typed, or 0
EXPORT(played) const char *played(void) {
    if (deck.play < 0) return 0;
    const char *label = own.presets[deck.preset].on[deck.play].label;
    deck.play = -1;
    return label;
}

EXPORT(brands) int brands_here(void) { return brand_count; }
EXPORT(brand_name) const char *brand_name(int i) { return brands[i].name; }
EXPORT(brand_models) const char *brand_models(int i) { return brands[i].models; }
// 1: the key opens this brand's BIOS, 2: its boot menu, 0: neither
EXPORT(opens) int opens(int brand, int key) {
    for (int i = 0; i < MAX_KEYS; i++) {
        if (key && brands[brand].setup[i] == key) return 1;
        if (key && brands[brand].menu[i] == key) return 2;
    }
    return 0;
}
EXPORT(key_label) const char *key_label(int key) { return key_name((uint8_t)key); }
