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
    d->play = -1;
    d->brand = brand >= 0 && brand < brand_total() ? brand : 0;
    if (ready) get_ready(d, boot_menu, now);
    else go(d, DECK_MENU, now);
}

static int around(int i, int count) { return (i % count + count) % count; }

void deck_turn(deck_t *d, int steps, uint32_t now) {
    if (d->state == DECK_READY || d->state == DECK_TAPPING) return;   // a bump mustn't change the brand now
    if (d->state == DECK_EDIT) return;
    if (d->state == DECK_TOP) { d->top = (top_t)around(d->top + steps, TOP_COUNT); return; }
    if (d->state == DECK_PRESETS) {
        if (d->own && d->own->preset_count) d->preset = around(d->preset + steps, d->own->preset_count);
        d->state_ms = now;
        return;
    }
    d->brand = around(d->brand + steps, brand_total());
    go(d, DECK_MENU, now);
}

static void type(deck_t *d, press_t what) {
    if (d->own && d->preset < d->own->preset_count && d->own->presets[d->preset].on[what].count) d->play = what;
}

static void leave_edit(deck_t *d) {
    d->host = HOST_NONE;
    d->just_powered = true;   // the PC finds us again now, but it hasn't restarted
}

void deck_press(deck_t *d, press_t what, uint32_t now) {
    bool boot_menu = what == PRESS_RIGHT;
    if (d->state == DECK_TOP) {
        d->edit = EDIT_OPEN;
        go(d, d->top == TOP_BIOS ? DECK_MENU : d->top == TOP_PRESETS ? DECK_PRESETS : DECK_EDIT, now);
    } else if (d->state == DECK_PRESETS) {
        type(d, what);
    } else if (d->state == DECK_EDIT) {
        leave_edit(d);
        go(d, DECK_PRESETS, now);
    } else if (d->state == DECK_READY || d->state == DECK_TAPPING) go(d, DECK_MENU, now);
    else get_ready(d, boot_menu, now);
}

void deck_hold(deck_t *d, press_t what, uint32_t now) {
    if (what == PRESS_KNOB) {
        d->top = d->state == DECK_PRESETS ? TOP_PRESETS : d->state == DECK_EDIT ? TOP_EDIT : TOP_BIOS;
        if (d->state == DECK_EDIT) leave_edit(d);
        go(d, DECK_TOP, now);
        return;
    }
    if (d->state == DECK_PRESETS) { type(d, what); return; }
    if (d->state == DECK_TOP || d->state == DECK_EDIT) return;
    get_ready(d, what == PRESS_RIGHT, now);
    d->saw_bios = true;   // whatever comes next is the operating system
    start_tapping(d, TAP_BIOS_MS, now);
}

void deck_use(deck_t *d, const presets_t *own) {
    d->own = own;
    d->play = -1;
    brands_add(own->pcs, own->pc_count);
    if (d->brand >= brand_total()) d->brand = 0;
    if (d->preset >= own->preset_count) d->preset = 0;
}

void deck_show_preset(deck_t *d, int preset, uint32_t now) {
    d->preset = d->own && preset < d->own->preset_count ? preset : 0;
    go(d, DECK_PRESETS, now);
}

void deck_edited(deck_t *d, int wrong_line, const char *why, uint32_t now) {
    if (d->state != DECK_EDIT) return;
    d->edit = wrong_line ? EDIT_WRONG : EDIT_SAVED;
    d->edit_line = wrong_line;
    d->edit_why = why;
    d->state_ms = now;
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
    return d->boot_menu ? brand_at(d->brand)->menu : brand_at(d->brand)->setup;
}
