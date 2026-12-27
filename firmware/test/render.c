// Draws the screens as text, for test/render.py.
#include <stdio.h>
#include <string.h>

#include "brands.h"
#include "screen.h"

static void show(const char *name, const deck_t *d, uint8_t key, uint32_t now) {
    screen_t s;
    screen_draw(s, d, key, now);
    printf("%s\n", name);
    for (int y = 0; y < SCREEN_H; y++) {
        for (int x = 0; x < SCREEN_W; x++) putchar(s[y / 8 * SCREEN_W + x] >> (y & 7) & 1 ? '#' : '.');
        putchar('\n');
    }
}

int main(void) {
    deck_t d;
    char name[64];
    for (int i = 0; i < brand_count; i++) {
        deck_init(&d, i, false, false, 0);
        for (int k = 0; k < 2; k++) {
            snprintf(name, sizeof name, "menu-%02d%s", i, k ? "-boot" : "");
            show(name, &d, 0, k * 2000 + 100);
        }
    }
    deck_init(&d, 1, false, true, 0);
    show("ready", &d, 0, 100);
    d.boot_menu = true;
    show("ready-boot", &d, 0, 100);
    d.boot_menu = false;
    d.just_powered = false;
    deck_usb_found(&d, 0);
    deck_host_is(&d, HOST_BIOS, 0);
    show("tapping", &d, deck_tick(&d, 9 * 130 + 20), 9 * 130 + 20);
    show("tapping-between", &d, deck_tick(&d, 9 * 130 + 100), 9 * 130 + 100);
    d.state = DECK_DONE;
    d.end = END_TIME;
    show("done", &d, 0, 100);
    d.end = END_OS_STARTED;
    show("missed", &d, 0, 100);

    static presets_t own;
    const char *why;
    presets_parse(&own, presets_default, strlen(presets_default), &why);
    deck_use(&d, &own);
    d.state = DECK_TOP;
    for (int i = 0; i < TOP_COUNT; i++) {
        d.top = (top_t)i;
        snprintf(name, sizeof name, "top-%d", i);
        show(name, &d, 0, 100);
    }
    d.state = DECK_PRESETS;
    for (d.preset = 0; d.preset < own.preset_count; d.preset++) {
        for (int k = 0; k < 2; k++) {
            snprintf(name, sizeof name, "preset-%d%s", d.preset, k ? "-knob" : "");
            show(name, &d, 0, k * 2000 + 100);
        }
    }
    d.state = DECK_EDIT;
    show("edit", &d, 0, 100);
    d.edit = EDIT_SAVED;
    show("saved", &d, 0, 100);
    d.edit = EDIT_WRONG;
    d.edit_line = 7;
    d.edit_why = "unknown key";
    show("wrong", &d, 0, 100);
    return 0;
}
