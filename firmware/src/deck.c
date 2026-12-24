#include "deck.h"

#include "brands.h"

// Times are compared by signed difference, so they may wrap around, and "now" may be a little old.
static int32_t since(uint32_t now, uint32_t then) { return (int32_t)(now - then); }

static void go(deck_t *d, deck_state_t s, uint32_t now) {
    d->state = s;
    d->state_ms = now;
}

static void get_ready(deck_t *d, bool boot_menu, uint32_t now) {
    d->boot_menu = boot_menu;
    d->saw_bios = false;
    go(d, DECK_READY, now);
}

static void start_tapping(deck_t *d, uint32_t for_ms, uint32_t now) {
    if (d->state != DECK_TAPPING) go(d, DECK_TAPPING, now);
    d->until_ms = now + for_ms;
}

static void finish(deck_t *d, deck_end_t why, uint32_t now) {
    d->end = why;
    go(d, DECK_DONE, now);
}

void deck_init(deck_t *d, int brand, bool boot_menu, bool ready, uint32_t now) {
    *d = (deck_t){.just_powered = true};
    d->brand = brand >= 0 && brand < brand_count ? brand : 0;
    if (ready) get_ready(d, boot_menu, now);
    else go(d, DECK_MENU, now);
}

void deck_turn(deck_t *d, int steps, uint32_t now) {
    if (d->state == DECK_READY || d->state == DECK_TAPPING) return;   // a bump mustn't change the brand now
    d->brand = ((d->brand + steps) % brand_count + brand_count) % brand_count;
    go(d, DECK_MENU, now);
}

void deck_press(deck_t *d, bool boot_menu, uint32_t now) {
    if (d->state == DECK_READY || d->state == DECK_TAPPING) go(d, DECK_MENU, now);
    else get_ready(d, boot_menu, now);
}

void deck_hold(deck_t *d, bool boot_menu, uint32_t now) {
    get_ready(d, boot_menu, now);
    d->saw_bios = true;   // whatever comes next is the operating system
    start_tapping(d, TAP_BIOS_MS, now);
}

void deck_usb_found(deck_t *d, uint32_t now) {
    d->host = HOST_UNKNOWN;
    d->host_ms = now;
    // After a power cut in READY, wait to see who this is: someone may just have plugged the Deck into a
    // PC that's running. Otherwise it has been powered all along, so the PC has restarted.
    if (d->state == DECK_READY && !d->just_powered) start_tapping(d, TAP_BIOS_MS, now);
}

void deck_usb_lost(deck_t *d, uint32_t now) {
    (void)now;
    d->host = HOST_NONE;
}

void deck_host_is(deck_t *d, host_t host, uint32_t now) {
    if (d->host == HOST_BIOS && host == HOST_OS) return;   // some BIOSes read the descriptor too
    if (d->host == host) return;
    d->host = host;
    d->just_powered = false;   // now we know who it is, so the next one to find us has restarted
    if (d->state != DECK_READY && d->state != DECK_TAPPING) return;
    if (host == HOST_BIOS) {
        d->saw_bios = true;
        start_tapping(d, TAP_BIOS_MS, now);
    } else if (host == HOST_OS) {
        if (d->saw_bios) finish(d, END_OS_STARTED, now);        // it got past the BIOS
        else if (d->state == DECK_TAPPING) d->until_ms = d->host_ms + TAP_UNSURE_MS;
        // else: plugged into a running PC while READY. Stay ready for its restart.
    }
}

uint8_t deck_tick(deck_t *d, uint32_t now) {
    if (d->host != HOST_NONE && d->just_powered && since(now, d->host_ms) >= HOST_KNOWN_MS) {
        // Found, and it never asked for the descriptor: no operating system does that.
        if (d->host == HOST_UNKNOWN && d->state == DECK_READY) start_tapping(d, TAP_BIOS_MS, now);
        d->just_powered = false;
    }
    if (d->state == DECK_DONE && since(now, d->state_ms) >= RESULT_MS) go(d, DECK_MENU, now);
    if (d->state != DECK_TAPPING) return 0;
    if (since(now, d->until_ms) >= 0) {
        finish(d, d->saw_bios ? END_TIME : END_OS_STARTED, now);
        return 0;
    }
    int32_t t = since(now, d->state_ms);
    if (t < 0 || t % (TAP_DOWN_MS + TAP_UP_MS) >= TAP_DOWN_MS) return 0;
    const uint8_t *keys = deck_keys(d);
    int n = 1;
    while (n < MAX_KEYS && keys[n]) n++;
    return keys[t / (TAP_DOWN_MS + TAP_UP_MS) % n];
}

const uint8_t *deck_keys(const deck_t *d) {
    return d->boot_menu ? brands[d->brand].menu : brands[d->brand].setup;
}
