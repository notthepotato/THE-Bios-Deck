// Tests of the Deck's logic. cc -Isrc test/deck_test.c src/deck.c src/brands.c -o /tmp/deck_test && /tmp/deck_test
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
    deck_t d = start(99, false);
    CHECK(d.brand == 0, "a saved brand that's gone");

    if (failed) { printf("%d of %d checks failed\n", failed, checks); return 1; }
    printf("All %d checks passed\n", checks);
    return 0;
}
