#include "presets_store.h"

#include <string.h>

#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"
#include "presets.h"

// Two sectors, by turns: the old text stays until the new one is complete. store.c has the two after them.
#define OFFSET  (PICO_FLASH_SIZE_BYTES - 4 * FLASH_SECTOR_SIZE)
#define MAGIC   0xB105DEC5u

typedef struct {
    uint32_t magic, number, length, check;
    char text[PRESETS_TEXT_MAX];
} kept_t;
_Static_assert(sizeof(kept_t) <= FLASH_SECTOR_SIZE, "fits a sector");

static const kept_t *kept(int i) { return (const kept_t *)(XIP_BASE + OFFSET + (uint32_t)i * FLASH_SECTOR_SIZE); }

static uint32_t check_of(uint32_t number, const char *text, size_t length) {
    uint32_t h = 2166136261u ^ number;
    for (size_t i = 0; i < length; i++) h = (h ^ (uint8_t)text[i]) * 16777619u;
    return h ^ (uint32_t)length;
}

static int newest(void) {
    int best = -1;
    for (int i = 0; i < 2; i++) {
        const kept_t *k = kept(i);
        if (k->magic != MAGIC || k->length > PRESETS_TEXT_MAX || k->check != check_of(k->number, k->text, k->length)) continue;
        if (best < 0 || (int32_t)(k->number - kept(best)->number) > 0) best = i;
    }
    return best;
}

const char *presets_store_load(size_t *length) {
    int i = newest();
    if (i < 0) return NULL;
    *length = kept(i)->length;
    return kept(i)->text;
}

void presets_store_save(const char *text, size_t length) {
    static union { kept_t k; uint8_t bytes[FLASH_SECTOR_SIZE]; } page;
    if (length > PRESETS_TEXT_MAX) return;
    int was = newest(), to = was == 0 ? 1 : 0;
    memset(&page, 0xFF, sizeof page);
    page.k.magic = MAGIC;
    page.k.number = was < 0 ? 0 : kept(was)->number + 1;
    page.k.length = length;
    page.k.check = check_of(page.k.number, text, length);
    memcpy(page.k.text, text, length);
    uint32_t at = OFFSET + (uint32_t)to * FLASH_SECTOR_SIZE;
    uint32_t irq = save_and_disable_interrupts();
    flash_range_erase(at, FLASH_SECTOR_SIZE);
    flash_range_program(at, page.bytes, FLASH_SECTOR_SIZE);
    restore_interrupts(irq);
}
