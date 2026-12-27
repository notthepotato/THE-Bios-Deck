#include "store.h"

#include <string.h>

#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"

// Two 4 KB sectors, filled page by page, one after the other: the newest record is always complete
// before an old one goes, and each spot is worn 1/32 as fast. The highest number is the newest.
#define SECTORS 2
#define PAGES   ((int)(SECTORS * FLASH_SECTOR_SIZE / FLASH_PAGE_SIZE))
#define OFFSET  (PICO_FLASH_SIZE_BYTES - SECTORS * FLASH_SECTOR_SIZE)
#define MAGIC   0xB105DEC2u

typedef struct {
    uint32_t magic, number;
    saved_t s;
    uint32_t check;
} record_t;

static int newest = -1;
static uint32_t number;
static saved_t current;

static const record_t *record(int page) { return (const record_t *)(XIP_BASE + OFFSET + page * FLASH_PAGE_SIZE); }

static uint32_t check_of(const record_t *r) {
    return (r->magic ^ r->number * 2654435761u) + (uint32_t)(r->s.brand | r->s.boot_menu << 8 | r->s.ready << 9 | r->s.presets << 10 | r->s.preset << 16) * 40503u;
}

saved_t store_load(void) {
    for (int i = 0; i < PAGES; i++) {
        const record_t *r = record(i);
        if (r->magic != MAGIC || r->check != check_of(r)) continue;
        if (newest < 0 || (int32_t)(r->number - number) > 0) {
            newest = i;
            number = r->number;
            current = r->s;
        }
    }
    return current;
}

void store_save(saved_t s) {
    if (newest >= 0 && s.brand == current.brand && s.boot_menu == current.boot_menu && s.ready == current.ready
        && s.presets == current.presets && s.preset == current.preset) return;
    static uint8_t page[FLASH_PAGE_SIZE];
    memset(page, 0xFF, sizeof page);
    int to = (newest + 1) % PAGES;
    record_t r = {.magic = MAGIC, .number = number + 1, .s = s};
    r.check = check_of(&r);
    memcpy(page, &r, sizeof r);
    bool blank = true;
    const uint8_t *there = (const uint8_t *)record(to);
    for (int i = 0; i < (int)FLASH_PAGE_SIZE; i++) blank &= there[i] == 0xFF;
    if (!blank && to % (PAGES / SECTORS)) {   // junk in the middle of a sector: start the next one
        to = (to / (PAGES / SECTORS) + 1) * (PAGES / SECTORS) % PAGES;
        blank = false;
    }
    uint32_t irq = save_and_disable_interrupts();
    if (!blank) flash_range_erase(OFFSET + to * FLASH_PAGE_SIZE, FLASH_SECTOR_SIZE);
    flash_range_program(OFFSET + to * FLASH_PAGE_SIZE, page, FLASH_PAGE_SIZE);
    restore_interrupts(irq);
    newest = to;
    number++;
    current = s;
}
