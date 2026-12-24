# BIOS Deck firmware

For the Waveshare RP2040-Zero on the BIOS Deck Lite. What it does is in the [main README](../README.md).

## Build

With the [Pico SDK](https://github.com/raspberrypi/pico-sdk) (2.x) and an Arm compiler:

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
cmake -S . -B build && cmake --build build
```

In VS Code, the Raspberry Pi Pico extension can import this folder. The result is `build/bios-deck.uf2`.

## Change

- **Brands and keys:** `src/brands.c`, one line each.
- **Knob the wrong way round, display upside down, pins:** `src/config.h`.
- **How long and how fast it taps:** the top of `src/deck.h`.
- **Selling or giving away Decks?** `src/usb_descriptors.c` uses pid.codes' test ID, which is only for your own. Get a real one there, free for open hardware.

| File | What it does |
|---|---|
| `src/deck.c` | the logic: menu, ready, tapping, and who's at the other end of the cable. No hardware, so it's easy to test |
| `src/screen.c` | draws the display |
| `src/display.c` | sends that to the OLED, with SDA and SCL either way round |
| `src/inputs.c` | knob and keys, without the bouncing |
| `src/store.c` | remembers the brand in flash |
| `src/usb_descriptors.c` | a plain boot keyboard, so every BIOS gets it |
| `src/main.c` | connects it all |

## The demo

[`demo/`](../demo) puts `deck.c`, `brands.c` and `screen.c` on a web page. `pip install ziglang && python3 demo/build.py` makes `demo/index.html`; the copy on the website is in the [notthepotato.github.io](https://github.com/notthepotato/notthepotato.github.io) repo, under `bios-deck/`.

## Test

All of this also runs on GitHub for every push:

```sh
cc -Isrc test/deck_test.c src/deck.c src/brands.c -o deck_test && ./deck_test      # the logic
cd test/emulator && npm install && node run.mjs ../../build/bios-deck.elf          # all of it
python3 test/render.py pictures                                                    # look at the screens
```

The second one runs the finished firmware in an emulated RP2040 ([rp2040js](https://github.com/wokwi/rp2040js)), with a display that reads the two wires, a knob that bounces, and a PC that finds the Deck like Windows does, or like a BIOS, and cuts its power.
