#!/usr/bin/env python3
"""Draws the Deck's screens as pictures with the firmware's own code: test/render.py folder"""
import os
import subprocess
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "src")
SCALE, GAP, EDGE = 5, 1, 30


def picture(rows):
    w, h = len(rows[0]), len(rows)
    img = Image.new("RGB", (w * SCALE + 2 * EDGE, h * SCALE + 2 * EDGE), (24, 26, 30))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((8, 8, img.width - 9, img.height - 9), 10, fill=(6, 7, 9))
    for y, row in enumerate(rows):
        for x, c in enumerate(row):
            if c == "#":
                px, py = EDGE + x * SCALE, EDGE + y * SCALE
                d.rectangle((px, py, px + SCALE - 1 - GAP, py + SCALE - 1 - GAP), fill=(190, 232, 255))
    return img


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    exe = "/tmp/bios-deck-render"
    subprocess.check_call(["cc", "-std=c11", "-I" + SRC, os.path.join(HERE, "render.c")] +
                          [os.path.join(SRC, f) for f in ("deck.c", "brands.c", "presets.c", "screen.c")] + ["-o", exe])
    lines = subprocess.check_output([exe], text=True).splitlines()
    for i in range(0, len(lines), 33):
        picture(lines[i + 1:i + 33]).save(os.path.join(out, lines[i] + ".png"))


if __name__ == "__main__":
    main()
