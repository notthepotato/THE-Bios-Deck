#include "display.h"

#include <string.h>

#include "config.h"
#include "pico/stdlib.h"

// I2C in software: the RP2040's own I2C can't swap its two pins, and some boards need that.
static uint sda, scl;
static uint8_t address;
static bool found, sent_any;
static screen_t sent;
static int level = 2;

static void half(void) { busy_wait_us_32(1); }
static void low(uint pin) { gpio_set_dir(pin, GPIO_OUT); }
static void release(uint pin) { gpio_set_dir(pin, GPIO_IN); }   // the resistor pulls it up

static void clock_up(void) {
    release(scl);
    for (int i = 0; i < 200 && !gpio_get(scl); i++) half();   // rises slowly, or the display holds it
    half();
}

static void start(void) {
    release(sda);
    clock_up();
    low(sda);
    half();
    low(scl);
    half();
}

static void stop(void) {
    low(sda);
    half();
    clock_up();
    release(sda);
    half();
}

static bool put(uint8_t v) {
    for (int i = 0; i < 8; i++, v <<= 1) {
        if (v & 0x80) release(sda);
        else low(sda);
        half();
        clock_up();
        low(scl);
    }
    release(sda);
    half();
    clock_up();
    bool ack = !gpio_get(sda);
    low(scl);
    half();
    return ack;
}

static bool send(uint8_t kind, const uint8_t *data, int n) {
    start();
    bool ok = put((uint8_t)(address << 1)) && put(kind);
    for (int i = 0; ok && i < n; i++) ok = put(data[i]);
    stop();
    return ok;
}
#define COMMANDS(...) send(0x00, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))

static bool answers(uint sda_pin, uint scl_pin, uint8_t addr) {
    sda = sda_pin;
    scl = scl_pin;
    address = addr;
    release(sda);
    for (int i = 0; i < 9 && !gpio_get(sda); i++) {   // stuck in the middle of something: clock it out
        low(scl);
        half();
        clock_up();
    }
    stop();
    start();
    bool ok = put((uint8_t)(address << 1));
    stop();
    return ok;
}

bool display_find(void) {
    static const uint pins[2] = {PIN_DISPLAY_A, PIN_DISPLAY_B};
    for (int i = 0; i < 2; i++) {
        gpio_init(pins[i]);   // an input, and 0 whenever it's an output
        gpio_pull_up(pins[i]);
    }
    found = false;
    for (int swapped = 0; swapped < 2 && !found; swapped++)
        for (uint8_t a = 0x3C; a <= 0x3D && !found; a++) found = answers(pins[swapped], pins[!swapped], a);
    if (!found) return false;
    uint8_t flip = DISPLAY_FLIPPED ? 0 : 1;
    found = COMMANDS(0xAE, 0xD5, 0x80, 0xA8, SCREEN_H - 1, 0xD3, 0, 0x40, 0x8D, 0x14, 0x20, 0x00, (uint8_t)(0xA0 | flip),
                     (uint8_t)(0xC0 | flip << 3), 0xDA, 0x02, 0x81, 0x8F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0x2E);
    sent_any = false;
    level = -1;
    return found;
}

bool display_found(void) { return found; }

void display_brightness(int to) {
    if (!found || !sent_any || to == level) return;
    level = to;
    if (to == 0) found = COMMANDS(0xAE);
    else found = COMMANDS(0x81, to == 1 ? 0x01 : 0x8F, 0xAF);
}

bool display_update(const screen_t s) {
    if (!found) return false;
    for (int row = 0; row < SCREEN_H / 8; row++) {
        const uint8_t *now = s + row * SCREEN_W;
        if (sent_any && !memcmp(now, sent + row * SCREEN_W, SCREEN_W)) continue;
        found = COMMANDS(0x21, 0, SCREEN_W - 1, 0x22, (uint8_t)row, (uint8_t)row) && send(0x40, now, SCREEN_W);
        memcpy(sent + row * SCREEN_W, now, SCREEN_W);
        if (!sent_any) {   // the first picture goes out whole, before the display is switched on
            if (row == SCREEN_H / 8 - 1) sent_any = true;
            else continue;
        }
        return true;
    }
    return false;
}
