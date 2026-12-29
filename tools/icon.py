#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Draws the app's icons: an own picture, nothing from the game.
#   tools/icon.py
import os
from PIL import Image, ImageDraw

S = 1024  # drawn large, then made small


def picture():
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((16, 16, S - 16, S - 16), 170, fill=(26, 20, 58, 255), outline=(92, 66, 30, 255), width=26)
    # A red sun behind a pyramid with a lit and a dark side.
    d.ellipse((560, 130, 860, 430), fill=(214, 52, 30, 255))
    top, base = (450, 240), 800
    d.polygon([top, (110, base), (560, base)], fill=(238, 186, 84, 255))
    d.polygon([top, (560, base), (910, base)], fill=(140, 88, 34, 255))
    d.rectangle((60, base, S - 60, base + 90), fill=(196, 140, 62, 255))
    # The way in.
    d.polygon([(300, base), (330, 650), (400, 650), (410, base)], fill=(26, 20, 58, 255))
    return im


def main():
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "metadata")
    big = picture()
    for size in (16, 32, 64):
        big.resize((size, size), Image.LANCZOS).save(os.path.join(out, f"icon{size}.png"), optimize=True)
    return big


if __name__ == "__main__":
    main()
