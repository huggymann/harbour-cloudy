#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Draw the launcher icons (icons/<size>/harbour-cloudy.png): a white cloud with a sail in front
of it on a blue rounded square. Own drawing, not Nextcloud's logo. Needs Pillow."""
import os
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def draw(size):
    s = size * 4
    grad = Image.new("RGBA", (s, s))
    g = ImageDraw.Draw(grad)
    for y in range(s):
        t = y / (s - 1)
        g.line([(0, y), (s, y)], fill=tuple(int(a + (b - a) * t) for a, b in
                                            zip((32, 164, 232), (0, 92, 158))) + (255,))
    mask = Image.new("L", (s, s), 0)
    ImageDraw.Draw(mask).rounded_rectangle((s * .04, s * .04, s * .96, s * .96), s * .24, fill=255)
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    img.paste(grad, (0, 0), mask)
    d = ImageDraw.Draw(img)
    white = (255, 255, 255, 255)
    for cx, cy, r in ((.33, .56, .14), (.50, .44, .19), (.68, .55, .15)):
        d.ellipse([(cx - r) * s, (cy - r) * s, (cx + r) * s, (cy + r) * s], fill=white)
    d.rounded_rectangle((s * .20, s * .54, s * .82, s * .71), s * .085, fill=white)
    d.polygon([(s * .49, s * .36), (s * .49, s * .64), (s * .34, s * .64)], fill=(0, 112, 184, 255))
    d.polygon([(s * .53, s * .42), (s * .53, s * .64), (s * .65, s * .64)], fill=(64, 178, 238, 255))
    return img.resize((size, size), Image.LANCZOS)


for size in (86, 108, 128, 172, 256):
    out = os.path.join(ROOT, "icons", f"{size}x{size}")
    os.makedirs(out, exist_ok=True)
    draw(size).save(os.path.join(out, "harbour-cloudy.png"))
print("icons written")
