#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
"""Draws the app's icons: a hexagon in dark red inside a ring of stone
grey, with the numeral II in gold. Drawn from nothing: no game artwork.

    tools/mkicon.py            # writes metadata/icon16.png, icon32.png, icon64.png
"""
import math
import os

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "metadata")
BIG = 512  # drawn large, then scaled down
BACK = (26, 22, 24)
STONE = (92, 86, 84)
BLOOD = (170, 24, 20)
GOLD = (236, 190, 70)


def hexagon(cx, cy, r):
    return [(cx + r * math.cos(math.pi / 6 + math.pi * i / 3), cy + r * math.sin(math.pi / 6 + math.pi * i / 3)) for i in range(6)]


def draw(size):
    im = Image.new("RGB", (BIG, BIG), BACK)
    d = ImageDraw.Draw(im)
    cx, cy = BIG / 2, BIG / 2
    # A stone ring, then the hexagon.
    d.ellipse([18, 18, BIG - 18, BIG - 18], fill=STONE)
    d.ellipse([52, 52, BIG - 52, BIG - 52], fill=BACK)
    width = {16: 44, 32: 30, 64: 22}[size]
    points = hexagon(cx, cy, 196)
    d.line(points + points[:2], fill=BLOOD, width=width, joint="curve")
    # The numeral II.
    h = {16: 190, 32: 170, 64: 160}[size]
    w = {16: 56, 32: 40, 64: 30}[size]
    gap = {16: 34, 32: 26, 64: 22}[size]
    bar = {16: 0, 32: 26, 64: 20}[size]
    for x in (cx - gap - w, cx + gap):
        d.rectangle([x, cy - h / 2, x + w, cy + h / 2], fill=GOLD)
    if bar:
        for y in (cy - h / 2, cy + h / 2 - bar):
            d.rectangle([cx - gap - w - 18, y, cx + gap + w + 18, y + bar], fill=GOLD)
    return im.resize((size, size), Image.LANCZOS)


for size in (16, 32, 64):
    draw(size).save(os.path.join(OUT, "icon%d.png" % size), optimize=True)
