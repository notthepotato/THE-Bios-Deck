// Tests of the Deck's logic. cc -Isrc test/deck_test.c src/deck.c src/brands.c src/presets.c -o /tmp/deck_test && /tmp/deck_test
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "brands.h"
#include "deck.h"

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

enum { F1 = 0x3A, F2 = 0x3B, F12 = 0x45, DEL = 0x4C };
static uint32_t now = 1000;
static int taps[256];

// Runs for `ms`, counting key presses
static int run(deck_t *d, uint32_t ms) {
    static uint8_t down;
    memset(taps, 0, sizeof taps);
    int n = 0;
    for (uint32_t end = now + ms; now != end; now++) {
        uint8_t k = deck_tick(d, now);
        if (k && k != down) { taps[k]++; n++; }
        down = k;
    }
    return n;
}

static deck_t start(int brand, bool ready) {
    deck_t d;
    deck_init(&d, brand, false, ready, now);
    return d;
}
// Plugged into a PC that's running Windows
static deck_t in_windows(int brand) {
    deck_t d = start(brand, false);
    run(&d, 300);
    deck_usb_found(&d, now);
    run(&d, 20);
    deck_host_is(&d, HOST_OS, now);
    run(&d, 5000);
    return d;
}
static void restart_pc(deck_t *d) {
    deck_usb_lost(d, now);
    run(d, 4000);
    deck_usb_found(d, now);
}

int main(void) {
    for (int wrap = 0; wrap < 2; wrap++) {   // once more with a clock that wraps around in the middle
        if (wrap) now = 0u - 6000;
        deck_t d = in_windows(1);
        CHECK(d.state == DECK_MENU, "menu");
        deck_turn(&d, 5, now);
        CHECK(d.brand == 6 && !strcmp(brands[6].name, "DELL"), "the knob picks");
        deck_turn(&d, -7, now);
        CHECK(d.brand == brand_count - 1, "and goes around");
        deck_turn(&d, 7, now);

        // --- the normal way
        deck_press(&d, false, now);
        CHECK(d.state == DECK_READY && run(&d, 60000) == 0, "ready: no keys go to the running Windows, however long it takes");
        deck_turn(&d, 1, now);
        CHECK(d.brand == 6, "a bumped knob changes nothing");
        restart_pc(&d);
        run(&d, 100);
        deck_host_is(&d, HOST_BIOS, now);
        CHECK(d.state == DECK_TAPPING, "taps when the PC restarts");
        int n = run(&d, 10000);
        CHECK(n >= 70 && n <= 80 && taps[F2] == n, "F2, 7 or 8 times a second: %d", n);
        n = run(&d, 40000);
        CHECK(d.state == DECK_MENU && n > 140 && n < 160, "stops by itself after 30 s: %d", n);

        // --- the BIOS wasn't opened: Windows starts
        deck_press(&d, false, now);
        restart_pc(&d);
        run(&d, 50);
        deck_host_is(&d, HOST_BIOS, now);
        run(&d, 5000);
        deck_usb_found(&d, now);
        run(&d, 5);
        deck_host_is(&d, HOST_OS, now);
        CHECK(d.state == DECK_DONE && d.end == END_OS_STARTED && run(&d, 3000) == 0, "stops at once when Windows starts");
        deck_press(&d, false, now);
        CHECK(d.state == DECK_READY, "and a press tries again");

        // --- a BIOS that reads the descriptor like an operating system
        restart_pc(&d);
        run(&d, 30);
        deck_host_is(&d, HOST_OS, now);
        n = run(&d, 20000);
        CHECK(n >= 40 && n <= 48, "taps for 6 seconds, to be sure: %d", n);
        CHECK(d.state == DECK_MENU || d.state == DECK_DONE, "then stops");

        // --- a BIOS that looks at the descriptor first, then switches to the boot protocol
        deck_press(&d, false, now);
        restart_pc(&d);
        deck_host_is(&d, HOST_OS, now);
        run(&d, 200);
        deck_host_is(&d, HOST_BIOS, now);
        CHECK(run(&d, 20000) > 130, "is a BIOS after all");
        deck_press(&d, false, now);
        CHECK(d.state == DECK_MENU && run(&d, 1000) == 0, "a press stops it");

        // --- a BIOS that finds us several times
        deck_press(&d, false, now);
        for (int i = 0; i < 4; i++) {
            restart_pc(&d);
            run(&d, 50);
            deck_host_is(&d, HOST_BIOS, now);
            CHECK(run(&d, 2000) >= 14, "taps every time (%d)", i);
        }
        deck_press(&d, false, now);

        // --- USB power is cut while the PC restarts
        d = start(6, true);
        CHECK(d.state == DECK_READY && run(&d, 9000) == 0, "powered up while ready: still ready");
        deck_usb_found(&d, now);
        CHECK(run(&d, 60) == 0, "waits to see who it is");
        deck_host_is(&d, HOST_BIOS, now);
        CHECK(run(&d, 5000) > 35, "the BIOS: taps");

        d = start(6, true);   // the same, with a BIOS that says nothing for a while
        run(&d, 700);
        deck_usb_found(&d, now);
        CHECK(run(&d, 5000) > 20, "no operating system is that quiet: taps");

        d = start(6, true);   // left ready, and plugged into a running PC days later
        run(&d, 300);
        deck_usb_found(&d, now);
        run(&d, 40);
        deck_host_is(&d, HOST_OS, now);
        CHECK(d.state == DECK_READY && run(&d, 20000) == 0, "never types into a running PC");
        restart_pc(&d);
        deck_host_is(&d, HOST_BIOS, now);
        CHECK(run(&d, 3000) > 20, "but does when it restarts");

        d = start(6, false);  // everything quickly, one after the other
        deck_usb_found(&d, now);
        run(&d, 5);
        deck_host_is(&d, HOST_OS, now);
        deck_press(&d, false, now);
        run(&d, 100);
        deck_usb_found(&d, now);
        deck_host_is(&d, HOST_OS, now);
        CHECK(run(&d, 7000) > 40, "a restart counts from the moment we know who was there before");

        // --- right now
        d = in_windows(8);
        deck_hold(&d, false, now);
        n = run(&d, 3000);
        CHECK(n > 20 && taps[F1] == n, "holding the knob taps right away");
        deck_press(&d, false, now);
        CHECK(run(&d, 1000) == 0, "until a press");

        // --- the boot menu, and several keys in turn
        d = in_windows(0);
        deck_press(&d, true, now);
        restart_pc(&d);
        deck_host_is(&d, HOST_BIOS, now);
        n = run(&d, 7800);
        CHECK(taps[F12] >= 29 && taps[F12] <= 31 && taps[F12 - 1] >= 19 && !taps[DEL], "both boot menu keys");
        deck_press(&d, false, now);
        deck_press(&d, false, now);
        restart_pc(&d);
        deck_host_is(&d, HOST_BIOS, now);
        run(&d, 5000);
        CHECK(abs(taps[DEL] - taps[F2]) <= 1 && taps[DEL] > 15, "DEL and F2 in turn");
    }

    // --- the table
    for (int i = 0; i < brand_count; i++) {
        const brand_t *b = &brands[i];
        CHECK(strlen(b->name) && strlen(b->name) <= 8 && strlen(b->models) <= 16, "%s fits the screen", b->name);
        CHECK(b->setup[0] && b->menu[0], "%s has both keys", b->name);
        size_t setup = 5, menu = 5;   // "BIOS:" and "Boot:", then a space or a slash before each key
        for (int k = 0; k < MAX_KEYS; k++) {
            if (b->setup[k]) setup += 1 + strlen(key_name(b->setup[k]));
            if (b->menu[k]) menu += 1 + strlen(key_name(b->menu[k]));
        }
        CHECK(setup <= 16 && menu <= 16, "%s: its keys fit the screen", b->name);
        for (int k = 0; k < MAX_KEYS; k++) {
            CHECK(!b->setup[k] || strcmp(key_name(b->setup[k]), "?"), "%s: key %d has a name", b->name, k);
            CHECK(!b->menu[k] || strcmp(key_name(b->menu[k]), "?"), "%s: menu key %d has a name", b->name, k);
        }
    }
    // --- the menu behind the knob, and presets
    {
        static presets_t own, other;
        const char *why;
        CHECK(presets_parse(&own, presets_default, strlen(presets_default), &why) == 0, "the default presets: %s", why);
        CHECK(own.preset_count == 3 && !strcmp(own.presets[1].name, "WINDOWS"), "three of them");
        action_t *a = &own.presets[1].on[PRESS_LEFT];
        CHECK(a->count == 1 && a->steps[0].mods == 3 && a->steps[0].key == 0x29 && !strcmp(a->label, "Ctrl+Shift+Esc"), "Ctrl+Shift+Esc");

        deck_t d = in_windows(6);
        deck_use(&d, &own);
        deck_hold(&d, PRESS_KNOB, now);
        CHECK(d.state == DECK_TOP && d.top == TOP_BIOS, "holding the knob opens the menu");
        CHECK(run(&d, 3000) == 0, "and types nothing");
        deck_turn(&d, 1, now);
        deck_press(&d, PRESS_KNOB, now);
        CHECK(d.state == DECK_PRESETS && d.play < 0, "presets");
        deck_turn(&d, -1, now);
        CHECK(d.preset == 2, "the knob picks one, and goes around");
        deck_press(&d, PRESS_RIGHT, now);
        CHECK(d.play == PRESS_RIGHT, "the right key's action");
        d.play = -1;
        deck_press(&d, PRESS_KNOB, now);
        CHECK(d.play < 0, "LINUX has nothing on the knob");
        restart_pc(&d);
        deck_host_is(&d, HOST_BIOS, now);
        CHECK(run(&d, 5000) == 0 && d.state == DECK_PRESETS, "a restart is nothing to presets");
        deck_hold(&d, PRESS_KNOB, now);
        deck_turn(&d, 1, now);
        deck_press(&d, PRESS_LEFT, now);
        CHECK(d.state == DECK_EDIT && d.edit == EDIT_OPEN, "edit");
        deck_usb_found(&d, now);   // as a drive, which no PC asks for a keyboard's descriptor
        run(&d, 5000);
        deck_edited(&d, 7, "unknown key", now);
        CHECK(d.edit == EDIT_WRONG && d.edit_line == 7, "says what's wrong");
        deck_hold(&d, PRESS_KNOB, now);
        deck_turn(&d, 1, now);
        deck_press(&d, PRESS_LEFT, now);
        deck_press(&d, PRESS_LEFT, now);   // on to ready before the PC has found the keyboard again
        CHECK(d.state == DECK_READY, "from edit to ready");
        run(&d, 600);
        deck_usb_found(&d, now);
        run(&d, 20);
        deck_host_is(&d, HOST_OS, now);
        CHECK(run(&d, 8000) == 0 && d.state == DECK_READY, "leaving edit isn't a restart: nothing typed");
        restart_pc(&d);
        deck_host_is(&d, HOST_BIOS, now);
        CHECK(run(&d, 3000) > 10, "a real restart is");

        // --- a PC of your own
        const char mine[] = "\xEF\xBB\xBF" "pc My PC\n BIOS f2 Enter\r\n boot\tF12\nPRESET a\n left \"Hi \\\"!\\\\\" wait alt+f4\nend\nrubbish";
        CHECK(presets_parse(&other, mine, sizeof mine - 1, &why) == 0, "your own: %s", why);
        a = &other.presets[0].on[PRESS_LEFT];
        CHECK(a->count == 8 && a->steps[0].mods == 2 && a->steps[0].key == 11 && a->steps[2].key == 0x2C && a->steps[5].key == 0x31
              && !a->steps[6].key && a->steps[7].mods == 4 && a->steps[7].key == 0x3D, "a text, a wait and Alt+F4 (%d)", a->count);
        deck_use(&d, &other);
        CHECK(d.preset == 0 && brand_total() == brand_count + 1, "one more PC");
        deck_init(&d, brand_count, false, false, now);
        CHECK(!strcmp(brand_at(d.brand)->name, "My PC") && deck_keys(&d)[1] == 0x28, "it's on the knob");
        deck_use(&d, &own);
        CHECK(d.brand == 0, "and gone again");

        static const struct { const char *text; int line; } bad[] = {
            {"", 1}, {"preset A\nleft A\n", 3}, {"preset A\nleft Ctrl+\nend", 2}, {"preset A\nleft Foo\nend", 2},
            {"preset A\nleft \"a\nend", 2}, {"left A\nend", 1}, {"pc A\nbios F2\nend", 3}, {"pc A\nbios A\nboot F2\nend", 2},
            {"preset 123456789\nend", 1}, {"pc A\nbios F2 F3 F4 F5\nboot F2\nend", 2}, {"preset A\nleft A\nleft B\nend", 3},
            {"preset A\nleft C+A\nend", 2}, {"preset A\nleft F25\nend", 2}, {"preset A\nleft !\nend", 2}, {"preset\nend", 1}, {"pc A\nbios Home\n", 2}};
        for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
            int line = presets_parse(&other, bad[i].text, strlen(bad[i].text), &why);
            CHECK(line == bad[i].line && why && strlen(why) <= 16, "bad text %d: line %d, %s", (int)i, line, why ? why : "-");
        }
        // Rubbish must never do harm: run this test with -fsanitize=address,undefined
        srand(1);
        for (int i = 0; i < 20000; i++) {
            char text[400];
            size_t n = strlen(presets_default) < sizeof text ? strlen(presets_default) : sizeof text;
            memcpy(text, presets_default, n);
            for (int k = rand() % 12; k >= 0; k--) text[rand() % (int)n] = (char)(rand() % 4 ? " \"+\nABf1\\#"[rand() % 11] : rand());
            presets_parse(&other, text, (size_t)rand() % (n + 1), &why);
        }
        checks++;
    }

    deck_t d = start(99, false);
    CHECK(d.brand == 0, "a saved brand that's gone");

    if (failed) { printf("%d of %d checks failed\n", failed, checks); return 1; }
    printf("All %d checks passed\n", checks);
    return 0;
}
