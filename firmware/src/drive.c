#include "drive.h"

#include <string.h>

#include "presets.h"
#include "tusb.h"

#define SECTOR    512
#define SECTORS   128
#define ROOT_AT   2                        // after the boot sector and the FAT
#define ROOT_SECTORS 2
#define DATA_AT   (ROOT_AT + ROOT_SECTORS)
#define CLUSTERS  (SECTORS - DATA_AT)      // of one sector each, numbered from 2
#define QUIET_MS  700                      // a PC writes a file in several goes

static uint8_t disk[SECTORS][SECTOR];
static char last[PRESETS_TEXT_MAX + 1];
static size_t last_length;
static volatile bool written, ejected;
static uint32_t written_ms;

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static unsigned fat_get(unsigned n) {
    const uint8_t *p = &disk[1][n * 3 / 2];
    unsigned v = p[0] | p[1] << 8;
    return n & 1 ? v >> 4 : v & 0xFFF;
}
static void fat_set(unsigned n, unsigned v) {
    uint8_t *p = &disk[1][n * 3 / 2];
    unsigned old = p[0] | p[1] << 8;
    put16(p, n & 1 ? (old & 0xF) | v << 4 : (old & 0xF000) | v);
}

static unsigned add_file(int entry, unsigned cluster, const char *name, const char *data, size_t length) {
    uint8_t *e = &disk[ROOT_AT][entry * 32];
    memcpy(e, name, 11);
    e[11] = 0x20;
    put16(e + 24, (2026 - 1980) << 9 | 12 << 5 | 27);   // a date it must have
    put16(e + 26, length ? cluster : 0);
    put16(e + 28, (unsigned)length);
    memcpy(disk[DATA_AT + cluster - 2], data, length);
    for (size_t at = 0; at < length; at += SECTOR, cluster++) fat_set(cluster, at + SECTOR < length ? cluster + 1 : 0xFFF);
    return cluster;
}

void drive_fill(const char *text, size_t length, const char *info) {
    memset(disk, 0, sizeof disk);
    static const uint8_t boot[] = {
        0xEB, 0x3C, 0x90, 'M', 'S', 'D', 'O', 'S', '5', '.', '0', 0, 2,   // sectors of 512
        1, 1, 0, 1, ROOT_SECTORS * 16, 0, SECTORS, 0, 0xF8, 1, 0,         // 1 a cluster, 1 before the FAT, 1 FAT
        1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x80, 0, 0x29, 0xCC, 0xDE, 0x05, 0xB1, 'B', 'I', 'O', 'S', 'D', 'E', 'C', 'K', ' ', ' ', ' ',
        'F', 'A', 'T', '1', '2', ' ', ' ', ' '};
    memcpy(disk[0], boot, sizeof boot);
    disk[0][510] = 0x55;
    disk[0][511] = 0xAA;
    fat_set(0, 0xFF8);
    fat_set(1, 0xFFF);
    memcpy(disk[ROOT_AT], "BIOSDECK   \x08", 12);
    unsigned next = add_file(1, 2, "PRESETS TXT", text, length);
    add_file(2, next, "INFO    TXT", info, strlen(info));
    memcpy(last, text, length);
    last_length = length;
    written = ejected = false;
}

static const uint8_t *find(const char *name) {
    for (int i = 0; i < ROOT_SECTORS * 16; i++) {
        const uint8_t *e = &disk[ROOT_AT + i / 16][i % 16 * 32];
        if (!e[0]) return NULL;
        if (!(e[11] & 0x18) && !memcmp(e, name, 11)) return e;   // not a folder, a label or a long name
    }
    return NULL;
}

// Copies PRESETS.TXT to `last`. False if it isn't there, or not all of it
static bool read_text(void) {
    const uint8_t *e = find("PRESETS TXT");
    if (!e) return false;
    size_t length = e[28] | e[29] << 8 | (size_t)e[30] << 16 | (size_t)e[31] << 24;
    if (!length || length > PRESETS_TEXT_MAX) return false;
    unsigned cluster = e[26] | e[27] << 8;
    for (size_t at = 0; at < length; at += SECTOR, cluster = fat_get(cluster)) {
        if (cluster < 2 || cluster >= CLUSTERS + 2) return false;
        memcpy(last + at, disk[DATA_AT + cluster - 2], length - at < SECTOR ? length - at : SECTOR);
    }
    last_length = length;
    return true;
}

drive_event_t drive_look(uint32_t now, const char **text, size_t *length) {
    static char before[PRESETS_TEXT_MAX + 1];
    if (written) {
        written = false;
        written_ms = now;
        return DRIVE_NOTHING;
    }
    if (!written_ms || (now - written_ms < QUIET_MS && !ejected)) return DRIVE_NOTHING;
    written_ms = 0;
    if (find("UPDATE     ")) return DRIVE_UPDATE;
    size_t n = last_length;
    memcpy(before, last, n);
    if (!read_text() || (n == last_length && !memcmp(before, last, n))) return DRIVE_NOTHING;
    *text = last;
    *length = last_length;
    return DRIVE_TEXT;
}

bool drive_ejected(void) { return ejected && !written && !written_ms; }   // and nothing left to read

// ------------------------------------------------------------------ what TinyUSB asks for

void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor[8], uint8_t product[16], uint8_t revision[4]) {
    (void)lun;
    memcpy(vendor, "potato  ", 8);
    memcpy(product, "BIOS Deck       ", 16);
    memcpy(revision, "1.0 ", 4);
}
bool tud_msc_test_unit_ready_cb(uint8_t lun) {
    if (ejected) tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3A, 0);   // no disk in it
    return !ejected;
}
void tud_msc_capacity_cb(uint8_t lun, uint32_t *count, uint16_t *size) {
    (void)lun;
    *count = SECTORS;
    *size = SECTOR;
}
bool tud_msc_start_stop_cb(uint8_t lun, uint8_t power, bool start, bool load_eject) {
    (void)lun, (void)power;
    if (load_eject && !start) ejected = true;
    return true;
}
static bool inside(uint32_t sector, uint32_t offset, uint32_t size) {
    return sector < SECTORS && offset <= SECTOR && size <= (SECTORS - sector) * SECTOR - offset;
}
int32_t tud_msc_read10_cb(uint8_t lun, uint32_t sector, uint32_t offset, void *to, uint32_t size) {
    (void)lun;
    if (!inside(sector, offset, size)) return -1;
    memcpy(to, disk[sector] + offset, size);
    return (int32_t)size;
}
int32_t tud_msc_write10_cb(uint8_t lun, uint32_t sector, uint32_t offset, uint8_t *from, uint32_t size) {
    (void)lun;
    if (!inside(sector, offset, size)) return -1;
    memcpy(disk[sector] + offset, from, size);
    written = true;
    return (int32_t)size;
}
int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const command[16], void *buffer, uint16_t size) {
    (void)buffer, (void)size;
    if (command[0] == 0x35) return 0;   // "write it all down now": it is
    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0);
    return -1;
}
