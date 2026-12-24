// What the Deck does, without any hardware: brand menu, waiting for the restart, tapping the key.
//
// The keys must not go to a running Windows or Linux: Delete would delete whatever is selected. So a
// press on the knob only gets the Deck ready. It taps once the PC has restarted, which shows on USB:
// the PC finds its devices all over again. A BIOS asks a keyboard for the simple "boot protocol". An
// operating system reads the full report descriptor instead.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define TAP_DOWN_MS      60      // a key press, long enough for slow BIOSes
#define TAP_UP_MS        70
#define TAP_BIOS_MS      30000   // from when the BIOS found us
#define TAP_UNSURE_MS    6000    // the PC restarted, but whatever found us looks like an OS
#define HOST_KNOWN_MS    1500    // by now an OS would have asked for the report descriptor
#define RESULT_MS        8000    // how long the last screen stays

typedef enum { DECK_MENU, DECK_READY, DECK_TAPPING, DECK_DONE } deck_state_t;
typedef enum { HOST_NONE, HOST_UNKNOWN, HOST_BIOS, HOST_OS } host_t;
typedef enum { END_TIME, END_OS_STARTED } deck_end_t;

typedef struct {
    deck_state_t state;
    int brand;
    bool boot_menu;         // the boot menu's key instead of the BIOS's
    deck_end_t end;         // why DECK_DONE
    host_t host;
    bool just_powered;      // no PC has found us since power-on
    bool saw_bios;          // since we got ready
    uint32_t state_ms;      // when it got into this state
    uint32_t host_ms;       // when the PC last found us
    uint32_t until_ms;      // DECK_TAPPING: when to give up
} deck_t;

// `ready`: it was waiting for a restart when the power went (many PCs cut USB power as they restart).
void deck_init(deck_t *d, int brand, bool boot_menu, bool ready, uint32_t now);

void deck_turn(deck_t *d, int steps, uint32_t now);              // the knob
void deck_press(deck_t *d, bool boot_menu, uint32_t now);        // get ready; or stop
void deck_hold(deck_t *d, bool boot_menu, uint32_t now);         // start tapping right now

void deck_usb_found(deck_t *d, uint32_t now);                    // the PC configured us (again)
void deck_usb_lost(deck_t *d, uint32_t now);
void deck_host_is(deck_t *d, host_t host, uint32_t now);         // HOST_BIOS or HOST_OS

// Call it all the time. Returns the key to hold down right now, or 0.
uint8_t deck_tick(deck_t *d, uint32_t now);

const uint8_t *deck_keys(const deck_t *d);                       // MAX_KEYS of them
