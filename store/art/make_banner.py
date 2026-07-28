#!/usr/bin/env python3
"""Renders the store banner and the icons.

The banner embeds the Round 2 screenshot at native size; the icons are drawn
here, in the watchface's own vocabulary. Run with the Pillow that ships in the
pebble-tool venv:

    ~/.local/share/uv/tools/pebble-tool/bin/python store/art/make_banner.py
"""
import math
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = os.path.join(HERE, "..", "..", "watchface", "resources", "fonts",
                    "Montserrat-SemiBold.ttf")

ACCENT = (255, 0, 0)
SS = 4  # supersampling factor for smooth edges


def thick_line(d, p1, p2, width, color):
    """Line with round caps — graphics_draw_line()'s look."""
    d.line([p1, p2], fill=color, width=int(round(width)))
    for p in (p1, p2):
        r = width / 2.0
        d.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], fill=color)


def banner(path, w=720, h=320):
    """Round 2 screenshot at native 260 px next to the wordmark.

    Drawing the dial across the whole banner ran it into the text, and any
    scaled screenshot goes soft — the round display at 1:1 stays crisp and
    shows exactly what the watchface renders.
    """
    img = Image.new("RGB", (w, h), "black")
    shot = os.path.join(HERE, "..", "screenshots", "gabbro", "1-dial.png")
    img.paste(Image.open(shot).convert("RGB"), (34, (h - 260) // 2))

    d = ImageDraw.Draw(img)
    title = ImageFont.truetype(FONT, 56)
    sub = ImageFont.truetype(FONT, 20)
    d.text((342, 148), "LINE DASH", font=title, fill="white", anchor="lm")
    d.text((346, 190), "ROLLING HOUR DIAL", font=sub, fill=(150, 150, 150),
           anchor="lm")
    img.save(path)
    print("wrote", path)


# Minutes either side of the hour, and how long that step's mark is as a
# fraction of the icon. This is the quarters scale: 60 > 30 > 15 > 5, every
# step a stroke, each shorter than the one above it. Only three steps fit at
# icon size — the quarter and the hour have to stay apart at 48 px.
ICON_MARKS = [(-15, 0.11), (-10, 0.07), (-5, 0.07),
              (0, 0.16),
              (5, 0.07), (10, 0.07), (15, 0.11)]
ICON_DEG_PER_MIN = 15.0 / 5.0  # 15 degrees per five-minute step


def icon(path, size):
    """Stylized mark, not a crop of the dial.

    The watchface scale curves so gently that any real crop reads as a straight
    line at icon size, so the icon keeps the vocabulary — ranked strokes on an
    arc, accent hand through the hour — on a tighter radius.
    """
    s = size * SS
    img = Image.new("RGB", (s, s), "black")
    d = ImageDraw.Draw(img)
    c = (s / 2, s / 2)
    r = s * 0.36
    tick_w = s * 0.06

    for minute, length in ICON_MARKS:
        a = math.radians(minute * ICON_DEG_PER_MIN)
        half = s * length / 2
        # radial, like on the watch: the ends differ in radius, not in angle
        thick_line(d,
                   (c[0] + (r - half) * math.sin(a), c[1] - (r - half) * math.cos(a)),
                   (c[0] + (r + half) * math.sin(a), c[1] - (r + half) * math.cos(a)),
                   tick_w, "white")

    # The hand stops short of the scale, so the hour mark it points at stays
    # visible above the tip rather than being swallowed by it.
    hour_half = s * ICON_MARKS[len(ICON_MARKS) // 2][1] / 2
    thick_line(d, (c[0], c[1] + s * 0.30), (c[0], c[1] - r + hour_half + s * 0.03),
               s * 0.055, ACCENT)
    img.resize((size, size), Image.LANCZOS).save(path)
    print("wrote", path)


if __name__ == "__main__":
    banner(os.path.join(HERE, "banner-720x320.png"))
    icon(os.path.join(HERE, "icon-144.png"), 144)
    icon(os.path.join(HERE, "icon-48.png"), 48)
