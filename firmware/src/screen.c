#include "screen.h"

#include <stdio.h>
#include <string.h>

#include "brands.h"
#include "font8x8.h"

static void dot(screen_t s, int x, int y, bool on) {
    if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H) return;
    uint8_t bit = 1u << (y & 7);
    if (on) s[y / 8 * SCREEN_W + x] |= bit;
    else s[y / 8 * SCREEN_W + x] &= ~bit;
}

static void box(screen_t s, int x, int y, int w, int h, bool on) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) dot(s, i, j, on);
}

static bool glyph(char c, int x, int y) {
    if (c < ' ' || c > '~' || x < 0 || y < 0 || x > 7 || y > 7) return false;
    return font8x8[c - ' '][y] >> x & 1;
}

static void small(screen_t s, int x, int y, const char *t) {
    for (; *t; t++, x += 8)
        for (int j = 0; j < 8; j++)
            for (int i = 0; i < 8; i++)
                if (glyph(*t, i, j)) dot(s, x + i, y + j, true);
}

// Twice the size, with the diagonals smoothed (the Scale2x rule)
static void big(screen_t s, int x, int y, const char *t, bool on) {
    for (; *t; t++, x += 16)
        for (int j = 0; j < 8; j++)
            for (int i = 0; i < 8; i++) {
                bool p = glyph(*t, i, j), a = glyph(*t, i, j - 1), b = glyph(*t, i + 1, j), c = glyph(*t, i - 1, j), d = glyph(*t, i, j + 1);
                bool q[4] = {p, p, p, p};
                if (a != d && c != b) {
                    if (c == a) q[0] = a;
                    if (a == b) q[1] = b;
                    if (d == c) q[2] = c;
                    if (b == d) q[3] = d;
                }
                for (int k = 0; k < 4; k++)
                    if (q[k]) dot(s, x + 2 * i + (k & 1), y + 2 * j + (k >> 1), on);
            }
}

static void centered(screen_t s, int y, const char *t) { small(s, (SCREEN_W - 8 * (int)strlen(t)) / 2, y, t); }

// "DEL/F2"
static void key_list(char *out, size_t size, const uint8_t *keys) {
    *out = 0;
    for (int i = 0; i < MAX_KEYS && keys[i]; i++) {
        size_t n = strlen(out);
        snprintf(out + n, size - n, "%s%s", i ? "/" : "", key_name(keys[i]));
    }
}

void screen_draw(screen_t s, const deck_t *d, uint8_t key_down, uint32_t now) {
    const brand_t *b = brand_at(d->brand);
    char keys[16], line[24];
    memset(s, 0, sizeof(screen_t));
    uint32_t t = (int32_t)(now - d->state_ms) > 0 ? now - d->state_ms : 0;
    switch (d->state) {
        case DECK_MENU: {
            big(s, 0, 0, b->name, true);
            small(s, 0, 16, b->models);
            bool boot = t / 2000 % 2;   // both keys, one after the other
            key_list(keys, sizeof keys, boot ? b->menu : b->setup);
            snprintf(line, sizeof line, "%s: %s", boot ? "Boot" : "BIOS", keys);
            small(s, 0, 24, line);
            break;
        }
        case DECK_READY:
            big(s, 24, 0, "READY", true);
            key_list(keys, sizeof keys, deck_keys(d));
            snprintf(line, sizeof line, "%s %s", d->boot_menu ? "Boot" : "BIOS", keys);
            centered(s, 16, line);
            if (t / 700 % 4 != 3) centered(s, 24, "Restart the PC");
            break;
        case DECK_TAPPING: {
            static uint8_t last;   // between two presses, the one that was
            if (key_down) last = key_down;
            const char *k = key_name(key_down || (last && t > TAP_DOWN_MS) ? last : deck_keys(d)[0]);
            int w = 16 * (int)strlen(k);
            if (key_down) box(s, 0, 0, w + 4, 20, true);
            big(s, 2, 2, k, !key_down);
            small(s, SCREEN_W - 8 * (int)strlen(b->name), 2, b->name);
            const char *what = d->boot_menu ? "Boot" : "BIOS";
            small(s, SCREEN_W - 8 * (int)strlen(what), 12, what);
            int32_t left = (int32_t)(d->until_ms - now), all = (int32_t)(d->until_ms - d->state_ms);
            if (left > 0 && all > 0) box(s, 0, 27, (int)((int64_t)SCREEN_W * left / all), 4, true);
            break;
        }
        case DECK_TOP: {
            static const char *const names[] = {"BIOS", "PRESETS", "EDIT"};
            static const char *const about[] = {"Get into a BIOS", "Keys of your own", "Change on a PC"};
            big(s, 0, 0, names[d->top], true);
            small(s, 0, 16, about[d->top]);
            for (int i = 0; i < TOP_COUNT; i++) box(s, i * 44, 28, 40, (int)d->top == i ? 4 : 1, true);
            break;
        }
        case DECK_PRESETS: {
            if (!d->own || !d->own->preset_count) {
                big(s, 0, 0, "EMPTY", true);
                small(s, 0, 16, "No presets yet.");
                small(s, 0, 24, "Hold the knob");
                break;
            }
            const preset_t *p = &d->own->presets[d->preset];
            big(s, 0, 0, p->name, true);
            static const char letter[] = "LRK";   // left, right, knob: two at a time, by turns
            int first = p->on[PRESS_KNOB].count && t / 2000 % 2;
            for (int i = 0; i < 2; i++) {
                const action_t *a = &p->on[first + i];
                snprintf(line, sizeof line, "%c %.14s", letter[first + i], a->count ? a->label : "-");
                small(s, 0, 16 + 8 * i, line);
            }
            break;
        }
        case DECK_EDIT:
            if (d->edit == EDIT_WRONG) {
                snprintf(line, sizeof line, "Line %d", d->edit_line);
                big(s, 0, 0, line, true);
                small(s, 0, 16, d->edit_why);
                small(s, 0, 24, "Nothing changed");
            } else if (d->edit == EDIT_SAVED) {
                big(s, 0, 0, "SAVED", true);
                snprintf(line, sizeof line, "%d presets, %d PC", d->own ? d->own->preset_count : 0, d->own ? d->own->pc_count : 0);
                small(s, 0, 16, line);
                small(s, 0, 24, "Press when done");
            } else {
                big(s, 0, 0, "EDIT", true);
                small(s, 0, 16, "Open the app");
                small(s, 0, 24, "Press when done");
            }
            break;
        case DECK_DONE:
            if (d->end == END_TIME) {
                big(s, 32, 0, "DONE", true);
                centered(s, 16, d->boot_menu ? "No boot menu?" : "Not in the BIOS?");
            } else {
                big(s, 16, 0, "MISSED", true);
                centered(s, 16, "The PC started.");
            }
            centered(s, 24, "Press: try again");
            break;
    }
}
