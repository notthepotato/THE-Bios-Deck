#include <string.h>

#include "config.h"
#include "pico/unique_id.h"
#include "tusb.h"

extern void usb_descriptor_read(void);   // main.c
extern bool usb_is_drive;

static const tusb_desc_device_t device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0110,             // USB 1.1, so no BIOS asks for more
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0x1209,           // pid.codes' test ID: fine for your own. To sell or give away
    .idProduct = 0x0001,          // Decks, get one of your own there (free for open hardware).
    .bcdDevice = VERSION_MAJOR << 8 | VERSION_MINOR,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1,
};
const uint8_t *tud_descriptor_device_cb(void) {
    static tusb_desc_device_t drive;
    drive = device;
    drive.idProduct = 0x0002;     // a PC remembers what each ID was
    return (const uint8_t *)(usb_is_drive ? &drive : &device);
}

static const uint8_t report[] = {TUD_HID_REPORT_DESC_KEYBOARD()};
const uint8_t *tud_hid_descriptor_report_cb(uint8_t instance) {
    (void)instance;
    usb_descriptor_read();
    return report;
}

#define TOTAL (TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN)
static const uint8_t configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TOTAL, 0, 100),
    TUD_HID_DESCRIPTOR(0, 0, HID_ITF_PROTOCOL_KEYBOARD, sizeof report, 0x81, CFG_TUD_HID_EP_BUFSIZE, 10),
};
static const uint8_t drive_configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUD_CONFIG_DESC_LEN + TUD_MSC_DESC_LEN, 0, 100),
    TUD_MSC_DESCRIPTOR(0, 0, 0x01, 0x81, 64),
};
const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return usb_is_drive ? drive_configuration : configuration;
}

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t language) {
    (void)language;
    static uint16_t out[33];
    char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
    const char *t;
    int n = 0;
    switch (index) {
        case 0: out[1] = 0x0409; n = 1; t = ""; break;   // English
        case 1: t = "notthepotato"; break;
        case 2: t = "BIOS Deck"; break;
        case 3: pico_get_unique_board_id_string(serial, sizeof serial); t = serial; break;
        default: return NULL;
    }
    for (; *t && n < 32; t++) out[++n] = (uint8_t)*t;
    out[0] = (uint16_t)(TUSB_DESC_STRING << 8 | (2 * n + 2));
    return out;
}
