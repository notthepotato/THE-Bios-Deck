#pragma once
// A plain USB keyboard and nothing else: that's what every BIOS understands. Only while editing the
// presets it's a drive instead (usb_descriptors.c).
#define CFG_TUSB_RHPORT0_MODE   OPT_MODE_DEVICE
#define CFG_TUD_ENDPOINT0_SIZE  64
#define CFG_TUD_HID             1
#define CFG_TUD_HID_EP_BUFSIZE  8
#define CFG_TUD_CDC             0
#define CFG_TUD_MSC             1
#define CFG_TUD_MSC_EP_BUFSIZE  512
#define CFG_TUD_MIDI            0
#define CFG_TUD_VENDOR          0
