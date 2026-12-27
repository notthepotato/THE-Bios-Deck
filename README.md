# THE BIOS Deck

A tiny USB macro pad that gets you into the BIOS for you. Pick the motherboard brand, plug it in, reboot. The Deck taps the right setup key through the whole boot screen so you never miss the window again.

<p align="center">
  <img src="docs/Top-View.png" alt="Top of the BIOS Deck Lite PCB" width="300">
  &nbsp;&nbsp;
  <img src="docs/Bottom-View.png" alt="Bottom of the BIOS Deck Lite PCB" width="300">
</p>

<p align="center"><b>Current hardware: BIOS Deck Lite v1.0 (2026)</b></p>

---

## Why

Every manufacturer uses a different key to enter setup (Del, F2, F1, F10, Esc…), and with fast boot you get maybe a second to hit it. If you work on a lot of different machines, guessing the key and mashing it at the right moment gets old fast. The BIOS Deck remembers the keys so you don't have to.

**[Try it in your browser](https://notthepotato.github.io/bios-deck/)**: the firmware's own menu and tapping code, with a pretend PC to restart.

## How it works

1. Plug the Deck into a USB port on the target PC.
2. Turn the knob to the PC's brand.
3. Press the knob. The display says **READY**.
4. Restart (or switch on) the PC. The Deck notices, and starts tapping the right key.
5. Once the BIOS is open, press the knob to stop. The Deck can't see the screen, and in some BIOSes the same key does something else (F10 is often *Save and exit*).

<p align="center">
  <img src="docs/screens/menu.png" alt="ASUS motherboards, BIOS: DEL/F2" width="380">
  <img src="docs/screens/ready.png" alt="READY, BIOS DEL/F2, Restart the PC" width="380"><br>
  <img src="docs/screens/tapping.png" alt="Tapping F2, with a bar for the time left" width="380">
  <img src="docs/screens/done.png" alt="DONE. Not in the BIOS? Press: try again" width="380">
</p>

| | Press | Hold |
|---|---|---|
| **Left key** | get ready for the **BIOS** | start tapping right now |
| **Right key** | get ready for the **boot menu** (to boot from a USB stick) | start tapping right now |
| **Knob** | get ready for the **BIOS** | open the menu: BIOS, PRESETS or EDIT |
| Any of them, while it's ready or tapping | stop | |

**It waits for the restart before it types anything.** Delete, sent to a running Windows, would delete whatever is selected! The Deck can tell from USB when the PC has restarted, and usually who's there: a BIOS asks a keyboard for the simple "boot protocol", an operating system doesn't. It stops after 30 seconds, or at once when the operating system starts. (If it can't tell the two apart, it stops after 6 seconds. Holding a key skips the waiting, so only do that while the PC is starting.)

**Don't let the PC sleep while the Deck is ready.** Waking up can look just like a restart, and then it types into the running system. Press the knob to cancel first.

**Restart, don't shut down.** Windows' Fast Startup skips the BIOS keys after a shutdown. If the key still does nothing, the PC's own "Fast Boot" may be leaving USB keyboards out: in Windows, hold **Shift** and click **Restart**, then choose *Troubleshoot > Advanced options > UEFI Firmware Settings*.

Many PCs cut the USB power for a moment when they restart. The Deck remembers what it was doing, and your brand.

The little LED breathes while the Deck is ready, and blinks with every key it taps. A double blink means it can't find its display.

### The brands and their keys

| Brand | | BIOS | Boot menu |
|---|---|---|---|
| **Not sure** | most PCs | `Del` and `F2` | `F12` and `F11` |
| ASUS | motherboards | `Del` and `F2` | `F8` |
| ASUS | laptops | `F2` | `Esc` |
| MSI |  | `Del` | `F11` |
| Gigabyte | and AORUS | `Del` | `F12` |
| ASRock |  | `F2` and `Del` | `F11` |
| Dell | and Alienware | `F2` | `F12` |
| HP |  | `F10` | `F9` |
| Lenovo | ThinkPad/Centre | `F1` | `F12` |
| Lenovo | IdeaPad, Legion | `F2` | `F12` |
| Acer |  | `F2` and `Del` | `F12` |
| Biostar |  | `Del` | `F9` |
| EVGA |  | `Del` | `F7` |
| Framework |  | `F2` | `F12` |
| Fujitsu |  | `F2` | `F12` |
| Intel | NUC | `F2` | `F10` |
| Mini PC | Beelink, Minisforum and others | `Del` | `F7` and `F11` |
| Samsung | laptops | `F2` | `F10` and `F12` |
| Supermicro |  | `Del` | `F11` |
| Toshiba | and Dynabook | `F2` | `F12` |

On some Acers, the boot menu has to be turned on in the BIOS first.

Not there, or your PC wants another key? Add it with the app, below.

### Presets: your own keys

When you're not getting into a BIOS, the Deck is a small macro pad. **Hold the knob**, turn to **PRESETS** and press. Now the knob picks a preset, and the left key, the right key and a press on the knob each do what that preset says.

<p align="center">
  <img src="docs/screens/top.png" alt="The menu, at PRESETS: Keys of your own" width="380">
  <img src="docs/screens/preset.png" alt="The preset COPY. L: Ctrl+C, R: Ctrl+V" width="380">
</p>

It comes with COPY, WINDOWS and LINUX. The **BIOS Deck app** changes them, for Windows and Linux, from the [releases](https://github.com/notthepotato/THE-Bios-Deck/releases):

1. Start the app. Windows may warn that it doesn't know it, because it isn't signed: **More info > Run anyway**. On Linux: `chmod +x bios-deck-app-linux && ./bios-deck-app-linux`
2. On the Deck, hold the knob, turn to **EDIT** and press.
3. Change what you like and click **Save to the Deck**. Its display says **SAVED**.
4. Press the knob. It's a keyboard again.

An action can be keys (`Ctrl+Shift+Esc`), a text (`"hello"`), or several steps (`Win+R Wait "notepad" Enter`). Texts are typed as on a US keyboard. You can have 16 presets, and 8 PCs of your own with their BIOS and boot menu keys.

Without the app: in EDIT, the Deck is a small USB drive. The presets are in `PRESETS.TXT` on it, which any text editor can change.

## Hardware

- **MCU:** Waveshare RP2040-Zero. Its USB-C port connects to the target PC and powers the whole board.
- **Display:** 0.91″ I²C OLED module
- **Input:** Bourns PEC12R rotary encoder with push switch, plus two Cherry MX key switches
- **Expansion:** GP0–GP11 and the I²C bus broken out on 2-pin headers
- **Test points:** 5V, 3V3, GND and GP29
- Designed in Altium Designer

### Pinout

| RP2040-Zero pin | Net | Connected to |
|---|---|---|
| GP0, GP1 | — | JP7 |
| GP2, GP3 | — | JP6 |
| GP4, GP5 | — | JP5 |
| GP6, GP7 | — | JP1 |
| GP8, GP9 | — | JP2 |
| GP10, GP11 | IO10, IO11 | JP4 |
| GP12 | SDA (I2C0) | OLED, JP3 · 1 kΩ pull-up to 3V3 |
| GP13 | SCL (I2C0) | OLED, JP3 · 1 kΩ pull-up to 3V3 |
| GP14 | ENC_SWT | Encoder push switch (active low) |
| GP15 | ENC_CLK | Encoder channel A · 10 kΩ pull-up to 3V3 |
| GP26 | ENC_DT | Encoder channel B · 10 kΩ pull-up to 3V3 |
| GP27 | BTN_0 | Key switch S4 (active low) |
| GP28 | BTN_1 | Key switch S5 (active low) |
| GP29 | — | Test point TP4 |
| 5V | 5V | OLED VIN, TP2 |
| 3V3 | 3V3 | Pull-ups, TP1 |

**Good to know**

- **The display's SDA and SCL are swapped on v1.0**: the schematic connects the SCL net to Q1's SDA pin and the other way round. The firmware tries both ways, so v1.0 boards work as they are. (The RP2040's own I²C can't swap its pins, so other firmware needs I²C in software too.)
- The encoder switch and both key switches pull to GND and have no external pull-ups; the firmware turns on the RP2040's own.

### Bill of materials

| Ref | Part | Qty | Notes |
|---|---|---|---|
| U1 | Waveshare RP2040-Zero | 1 | |
| S3 | Bourns PEC12R-4230F-S0024 | 1 | Rotary encoder with push switch, takes a 6 mm D-shaft knob |
| S4, S5 | Cherry MX1A-11NN | 2 | Any MX-style switch fits |
| Q1 | 0.91″ I²C OLED module, 4-pin | 1 | |
| R1, R2 | 1 kΩ resistor | 2 | I²C pull-ups |
| R3, R4 | 10 kΩ resistor | 2 | Encoder pull-ups |
| JP1–JP7 | 1×2 pin header | 7 | Optional, for expansion |
| TP1–TP4 | Keystone 5003 test point | 4 | Optional |
| — | Knob + 2 MX keycaps | — | |

## Installing the firmware

**With the app:** hold **both keys** while you plug the Deck in (on a new board: the RP2040-Zero's **BOOT** button), and click **Install**. It gets the newest version from GitHub. Later, EDIT on the Deck is enough. Your presets stay.

**Without it:**

1. Hold the **BOOT** button on the RP2040-Zero while plugging it into your computer. (Later, just hold **both keys** while plugging in.)
2. It shows up as a USB drive called `RPI-RP2`.
3. Drag [`bios-deck.uf2`](firmware/prebuilt/bios-deck.uf2) onto it. The Deck restarts with the new firmware.

Building it yourself, and how it's tested: [`firmware/README.md`](firmware/README.md). Tested in an emulated RP2040 with a pretend PC and display. **Not yet on a real board.**

## Repo layout

```
├── firmware/              The firmware, its tests, and a ready-made .uf2
├── app/                   The app for Windows and Linux
├── demo/                  The Deck in a web page
├── BIOS-DECK-LITE/        Lite board files
├── Schematic/
│   └── BIOS Deck Lite.pdf   Full schematic
├── Layer views/           Top/bottom copper and designator PDFs
└── docs/                  Top and bottom renders, pictures of the display
```

## Credits

Designed by **notthepotato**.

## License

MIT, see [LICENSE](LICENSE). This covers the board files, schematics, layer views, renders, the firmware and the app. The ready-made `.uf2` also contains the [Pico SDK](https://github.com/raspberrypi/pico-sdk) (BSD 3-clause) and [TinyUSB](https://github.com/hathach/tinyusb) (MIT). The font is public domain.
