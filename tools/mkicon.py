#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""Draw the app's icons: a pistol before a gold planet. Own work, no art of the games.

    mkicon.py metadata      (needs Pillow)
"""
import math
import sys

from PIL import Image, ImageDraw

S = 512
img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
for y in range(S):  # space
    t = y / S
    d.line((0, y, S, y), fill=(int(10 + 20 * t), int(16 + 30 * t), int(44 + 60 * t), 255))
for i in range(40):  # stars
    x, y = (i * 197 + 31) % S, (i * 331 + 77) % S
    d.ellipse((x - 3, y - 3, x + 3, y + 3), fill=(220, 230, 255, 255))
d.ellipse((150, 60, 560, 470), fill=(150, 96, 40, 255))  # a planet, lit from the left
d.ellipse((136, 66, 520, 450), fill=(226, 160, 60, 255))
for k, c in ((150, (246, 196, 96)), (230, (200, 130, 48)), (300, (240, 182, 84)), (372, (190, 120, 44))):
    half = math.sqrt(max(0, 192 ** 2 - (k - 258) ** 2))
    d.rounded_rectangle((328 - half + 14, k - 13, 328 + half - 14, k + 13), radius=13, fill=(*c, 255))
steel, dark, light = (74, 118, 176, 255), (26, 40, 66, 255), (150, 190, 236, 255)  # a pistol
d.rounded_rectangle((28, 250, 390, 344), radius=26, fill=dark)
d.rounded_rectangle((40, 262, 378, 332), radius=18, fill=steel)
d.rectangle((60, 272, 360, 286), fill=light)
d.polygon([(64, 330), (170, 330), (140, 476), (30, 476)], fill=dark)
d.polygon([(76, 330), (156, 330), (130, 464), (46, 464)], fill=steel)
d.rounded_rectangle((372, 274, 430, 320), radius=10, fill=dark)
for r, c in ((74, (60, 240, 140, 110)), (50, (120, 255, 180, 220)), (26, (240, 255, 246, 255))):  # its light
    glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(glow).ellipse((440 - r, 297 - r, 440 + r, 297 + r), fill=c)
    img.alpha_composite(glow)
mask = Image.new("L", (S, S), 0)
ImageDraw.Draw(mask).rounded_rectangle((4, 4, S - 4, S - 4), radius=84, fill=255)
out = Image.new("RGBA", (S, S), (0, 0, 0, 0))
out.paste(img, (0, 0), mask)
for n in (16, 32, 64):
    out.resize((n, n), Image.LANCZOS).save(f"{sys.argv[1]}/icon{n}.png", optimize=True)
