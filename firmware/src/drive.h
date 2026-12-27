// While editing, the Deck is a small USB drive with PRESETS.TXT on it, instead of a keyboard. Any PC can
// change that, without a driver. A file called UPDATE makes the Deck wait for new firmware.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum { DRIVE_NOTHING, DRIVE_TEXT, DRIVE_UPDATE } drive_event_t;

void drive_fill(const char *text, size_t length, const char *info);
// Call it all the time. DRIVE_TEXT: PRESETS.TXT has changed, and `text` is what's in it now.
drive_event_t drive_look(uint32_t now, const char **text, size_t *length);
bool drive_ejected(void);
