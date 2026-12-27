// The BIOS Deck: connects the Deck's logic (deck.c) to the USB port, the knob, the keys, the display
// and the LED.
#include <string.h>

#include "brands.h"
#include "config.h"
#include "deck.h"
#include "display.h"
#include "drive.h"
#include "hardware/clocks.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "inputs.h"
#include "led.pio.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "presets_store.h"
#include "screen.h"
#include "store.h"
#include "tusb.h"

static deck_t deck;

static uint32_t now_ms(void) { return to_ms_since_boot(get_absolute_time()); }

// ------------------------------------------------------------------ USB

void tud_mount_cb(void) { deck_usb_found(&deck, now_ms()); }
void tud_umount_cb(void) { deck_usb_lost(&deck, now_ms()); }
void usb_descriptor_read(void) { deck_host_is(&deck, HOST_OS, now_ms()); }
void tud_hid_set_protocol_cb(uint8_t instance, uint8_t protocol) {
    (void)instance;
    if (protocol == HID_PROTOCOL_BOOT) deck_host_is(&deck, HOST_BIOS, now_ms());
}
uint16_t tud_hid_get_report_cb(uint8_t i, uint8_t id, hid_report_type_t type, uint8_t *buf, uint16_t len) {
    (void)i, (void)id, (void)type;
    len = len < 8 ? len : 8;
    memset(buf, 0, len);   // no keys down
    return len;
}
void tud_hid_set_report_cb(uint8_t i, uint8_t id, hid_report_type_t type, uint8_t const *buf, uint16_t len) {
    (void)i, (void)id, (void)type, (void)buf, (void)len;   // Caps Lock lights and so on
}

// Types an action of a preset: each key down and up, as fast as the PC takes them
static const action_t *playing;

static void play(uint32_t now) {
    static const action_t *was;
    static int step;
    static bool down;
    static uint32_t since_ms;
    if (deck.play >= 0) {
        if (!playing) playing = &deck.own->presets[deck.preset].on[deck.play];
        deck.play = -1;   // pressed again while it types: once is enough
    }
    if (playing != was) {
        was = playing;
        step = 0;
        down = false;
        since_ms = now - WAIT_MS;
    }
    if (!playing) return;
    if (!tud_mounted() || tud_suspended()) { playing = was = NULL; return; }
    if (!tud_hid_ready() || now - since_ms < PLAY_MS) return;
    const step_t *s = &playing->steps[step];
    if (!down && !s->mods && !s->key) {
        if (now - since_ms < WAIT_MS) return;
        step++;
    } else {
        uint8_t keys[6] = {down ? 0 : s->key};
        if (!tud_hid_keyboard_report(0, down ? 0 : s->mods, keys)) return;
        if (down) step++;
        down = !down;
    }
    since_ms = now;
    if (step == playing->count && !down) playing = was = NULL;
}

static void send_key(uint8_t key) {
    static uint8_t sent;
    static bool was_ready;
    bool ready = tud_mounted() && !tud_suspended();
    if (!ready || !was_ready) sent = 0;   // a PC that just found us knows of no key
    was_ready = ready;
    if (!ready || key == sent || !tud_hid_ready()) return;
    uint8_t keys[6] = {key};
    if (tud_hid_keyboard_report(0, 0, keys)) sent = key;
}

// ------------------------------------------------------------------ knob and keys

static inputs_t inputs;
static repeating_timer_t inputs_timer;

static bool on_timer(repeating_timer_t *t) {
    (void)t;
    const bool keys[IN_COUNT] = {gpio_get(PIN_KNOB_PRESS), gpio_get(PIN_KEY_LEFT), gpio_get(PIN_KEY_RIGHT)};
    inputs_look(&inputs, gpio_get(PIN_KNOB_A), gpio_get(PIN_KNOB_B), keys, HOLD_MS);
    return true;
}

static void inputs_start(void) {
    static const uint pins[] = {PIN_KNOB_PRESS, PIN_KNOB_A, PIN_KNOB_B, PIN_KEY_LEFT, PIN_KEY_RIGHT};
    for (int i = 0; i < 5; i++) {
        gpio_init(pins[i]);
        gpio_pull_up(pins[i]);
    }
    busy_wait_us_32(200);
    // Both keys held while plugging in: ready for new firmware, without opening anything
    if (!gpio_get(PIN_KEY_LEFT) && !gpio_get(PIN_KEY_RIGHT)) reset_usb_boot(0, 0);
    inputs_init(&inputs);
    add_repeating_timer_ms(-1, on_timer, NULL, &inputs_timer);
}

// True if something was touched
static bool inputs_handle(uint32_t now) {
    uint32_t irq = save_and_disable_interrupts();
    inputs_t in = inputs;
    inputs.steps = 0;
    for (int i = 0; i < IN_COUNT; i++) inputs.key[i].pressed = inputs.key[i].hold = false;
    restore_interrupts(irq);

    bool touched = in.steps != 0;
    if (in.steps) deck_turn(&deck, KNOB_REVERSED ? -in.steps : in.steps, now);
    for (int i = 0; i < IN_COUNT; i++) {
        press_t what = i == IN_RIGHT ? PRESS_RIGHT : i == IN_LEFT ? PRESS_LEFT : PRESS_KNOB;
        if (in.key[i].pressed) deck_press(&deck, what, now);
        if (in.key[i].hold) deck_hold(&deck, what, now);
        touched |= in.key[i].pressed || in.key[i].hold || in.key[i].down;
    }
    return touched;
}

// ------------------------------------------------------------------ LED (only blue: red and green are
// swapped on some of these boards)

static uint led_machine;

static void led_start(void) {
    uint at = pio_add_program(pio0, &led_program);
    led_machine = pio_claim_unused_sm(pio0, true);
    pio_sm_config c = led_program_get_default_config(at);
    sm_config_set_sideset_pins(&c, PIN_LED);
    sm_config_set_out_shift(&c, false, true, 24);
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
    sm_config_set_clkdiv(&c, clock_get_hz(clk_sys) / 8e6f);
    pio_gpio_init(pio0, PIN_LED);
    pio_sm_set_consecutive_pindirs(pio0, led_machine, PIN_LED, 1, true);
    pio_sm_init(pio0, led_machine, at, &c);
    pio_sm_set_enabled(pio0, led_machine, true);
}

static void led_show(uint8_t key, uint32_t now) {
    static uint32_t last_ms;
    static int was = -1;
    int level = 0;
    if (deck.state == DECK_TAPPING) {
        level = key ? 60 : 4;                                     // blinks with every press
    } else if (deck.state == DECK_READY) {
        int t = (int)(now % 2400);                                // breathes: waiting for the restart
        level = 2 + (t < 1200 ? t : 2400 - t) / 40;
    } else if (playing) {
        level = 40;
    } else if (!display_found()) {
        level = now % 2000 < 80 || (now % 2000 > 200 && now % 2000 < 280) ? 40 : 0;   // no display
    }
    if (level == was || now - last_ms < 10) return;
    was = level;
    last_ms = now;
    pio_sm_put(pio0, led_machine, (uint32_t)level << 8);
}

// ------------------------------------------------------------------ all together

static void remember(uint32_t now) {
    static saved_t last = {.brand = 0xFF};
    static uint32_t changed_ms;
    // Tapping counts as ready: some PCs cut the USB power again on the way to the BIOS.
    saved_t s = {(uint8_t)deck.brand, deck.boot_menu, deck.state == DECK_READY || deck.state == DECK_TAPPING,
        last.presets, (uint8_t)deck.preset};
    if (deck.state == DECK_PRESETS) s.presets = true;
    if (deck.state <= DECK_DONE) s.presets = false;     // the other two leave it as it was
    if (last.brand == 0xFF) last = s;
    if (s.ready != last.ready || s.boot_menu != last.boot_menu) {
        store_save(s);                        // at once: the PC may restart any moment
        last = s;
        changed_ms = now;
    } else if (s.brand != last.brand || s.presets != last.presets || s.preset != last.preset) {   // once the knob has come to rest
        last = s;
        changed_ms = now;
    } else if (now - changed_ms > 3000) {
        store_save(s);
    }
}

// ------------------------------------------------------------------ presets

static presets_t own, fresh;

static bool take(const char *text, size_t length, const char **why, int *line) {
    if ((*line = presets_parse(&fresh, text, length, why))) return false;
    playing = NULL;
    own = fresh;
    for (int i = 0; i < own.pc_count; i++) own.pcs[i].name = own.pc_names[i];   // they pointed into `fresh`
    deck_use(&deck, &own);
    return true;
}

static const char *presets_text(size_t *length) {
    const char *text = presets_store_load(length);
    if (text) return text;
    *length = strlen(presets_default);
    return presets_default;
}

static void presets_start(void) {
    const char *why;
    size_t length;
    int line;
    const char *text = presets_text(&length);
    if (!take(text, length, &why, &line)) take(presets_default, strlen(presets_default), &why, &line);
}

// The Deck is a keyboard, or a drive while editing. A PC sees one unplugged and the other plugged in.
bool usb_is_drive;

static void editing(uint32_t now) {
    static uint32_t since_ms;
    static bool gone;
    bool want = deck.state == DECK_EDIT;
    if (want != usb_is_drive && !gone) {
        tud_disconnect();
        gone = true;
        since_ms = now;
    }
    if (gone && now - since_ms >= 500) {   // long enough for any PC to notice
        gone = false;
        usb_is_drive = want;
        if (want) {
            size_t length;
            const char *text = presets_text(&length);
            drive_fill(text, length, "BIOS Deck " VERSION_TEXT "\r\n");
        }
        tud_connect();
    }
    if (!want || gone) return;
    const char *text, *why;
    size_t length;
    int line;
    switch (drive_look(now, &text, &length)) {
        case DRIVE_NOTHING: break;
        case DRIVE_UPDATE: reset_usb_boot(0, 0); break;
        case DRIVE_TEXT:
            if (take(text, length, &why, &line)) presets_store_save(text, length);
            deck_edited(&deck, line, why, now);
            return;
    }
    if (drive_ejected() && deck.edit != EDIT_WRONG) deck_press(&deck, PRESS_KNOB, now);
}

// Lets the app see which version a .uf2 is
__attribute__((used)) static const char version_mark[] = "BIOSDECK-FIRMWARE " VERSION_TEXT;

int main(void) {
    __asm volatile("" : : "r"(version_mark));   // or the linker drops it
    saved_t saved = store_load();
    presets_start();       // before deck_init: the brand may be one of your own
    deck_init(&deck, saved.brand, saved.boot_menu, saved.ready, now_ms());
    deck_use(&deck, &own);
    deck.preset = saved.preset < own.preset_count ? saved.preset : 0;
    if (saved.presets && !saved.ready) deck_show_preset(&deck, saved.preset, now_ms());
    tusb_init();   // first of all: a BIOS doesn't wait
    inputs_start();
    led_start();

    static screen_t screen;
    uint32_t touched_ms = now_ms(), looked_ms = 0, drawn_ms = 0;
    bool sending = false;
    display_find();
    for (;;) {
        tud_task();
        uint32_t now = now_ms();
        if (inputs_handle(now)) touched_ms = now;
        uint8_t key = deck_tick(&deck, now);
        if (!usb_is_drive) {
            play(now);
            if (!playing) send_key(key);
        }
        led_show(key, now);
        remember(now);
        editing(now);

        now = now_ms();
        if (display_found()) {
            if (deck.state != DECK_MENU && deck.state != DECK_PRESETS) touched_ms = now;
            uint32_t idle = now - touched_ms;
            display_brightness(idle > OFF_AFTER_MS ? 0 : idle > DIM_AFTER_MS ? 1 : 2);
            if (now - drawn_ms >= 30) {
                drawn_ms = now;
                screen_draw(screen, &deck, key, now);
                sending = true;
            }
            if (sending) sending = display_update(screen);
        } else if (now - looked_ms > 1000) {   // it may still be starting up
            looked_ms = now;
            display_find();
        }
        best_effort_wfe_or_timeout(make_timeout_time_ms(1));
    }
}
