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

- **Brands and keys:** `src/brands.c`, one line each. Only for yourself? The app is easier.
- **Knob the wrong way round, display upside down, pins:** `src/config.h`.
- **How long and how fast it taps:** the top of `src/deck.h`.
- **Selling or giving away Decks?** `src/usb_descriptors.c` uses pid.codes' test ID, which is only for your own. Get a real one there, free for open hardware.

| File | What it does |
|---|---|
| `src/deck.c` | the logic: menu, ready, tapping, and who's at the other end of the cable. No hardware, so it's easy to test |
| `src/presets.c` | reads the presets, and your own PCs |
| `src/presets_store.c` | keeps them in flash |
| `src/drive.c` | the small USB drive that the Deck is while editing |
| `src/screen.c` | draws the display |
| `src/display.c` | sends that to the OLED, with SDA and SCL either way round |
| `src/inputs.c` | knob and keys, without the bouncing |
| `src/store.c` | remembers the brand in flash |
| `src/usb_descriptors.c` | a plain boot keyboard, so every BIOS gets it; or the drive |
| `src/main.c` | connects it all |

## PRESETS.TXT

```
preset HELLO                        up to 8 characters
  left  Ctrl+Shift+Esc              the left key
  right Win+R Wait "notepad" Enter  the right key: several steps. Wait is half a second
  knob  "say \"hi\""                 a press on the knob

pc LAB                              one more brand on the knob, after the others
  bios  F1                          up to 3 of Esc F1-F12 Del Enter Tab Ins
  boot  F10
end                                 always the last line, so half a file is never used
```

(Without the explanations: only lines that start with `#` are comments.) Keys: `A`-`Z` `0`-`9` `F1`-`F24` `Enter` `Esc` `Tab` `Space` `Backspace` `Del` `Ins` `Home` `End` `PgUp` `PgDn` `Up` `Down` `Left` `Right` `PrtSc` `ScrLk` `Pause` `CapsLock` `Menu` and ``- = [ ] \ ; ' ` , . /``, with `Ctrl` `Shift` `Alt` `AltGr` `Win`.

A file called `UPDATE` on the drive makes the Deck restart as `RPI-RP2`, ready for a new `.uf2`. That's how the app installs firmware.

## A new version

1. Change the version in `src/config.h`, build, and copy `build/bios-deck.uf2` to `prebuilt/`. The app gets that one from `master`, so it doesn't need a release.
2. Raise `app/version.txt`: `1.3` for firmware 1.3, or `1.3.1` if only the app is new. On `master`, once the tests have passed, GitHub publishes that as a release with the firmware and the app for Windows and Linux.

## The demo

[`demo/`](../demo) puts `deck.c`, `brands.c` and `screen.c` on a web page. `pip install ziglang && python3 demo/build.py` makes `demo/index.html`; the copy on the website is in the [notthepotato.github.io](https://github.com/notthepotato/notthepotato.github.io) repo, under `bios-deck/`.

## Test

All of this also runs on GitHub for every push:

```sh
cc -Isrc test/deck_test.c src/deck.c src/brands.c src/presets.c -o deck_test && ./deck_test      # the logic
cd test/emulator && npm install && node run.mjs ../../build/bios-deck.elf          # all of it
python3 test/render.py pictures                                                    # look at the screens
```

The second one runs the finished firmware in an emulated RP2040 ([rp2040js](https://github.com/wokwi/rp2040js)), with a display that reads the two wires, a knob that bounces, and a PC that finds the Deck like Windows does, or like a BIOS, and cuts its power.
