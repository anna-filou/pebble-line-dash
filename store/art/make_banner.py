#!/usr/bin/env python3
"""Renders the store banner and icons from the watchface's own dial geometry.

Mirrors prv_rot()/prv_draw_hour() from src/c/line_dash.c so the artwork stays
in step with the design constants instead of being a scaled-up screenshot.
Run with the Pillow that ships in the pebble-tool venv:

    ~/.local/share/uv/tools/pebble-tool/bin/python store/art/make_banner.py
"""
import math
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = os.path.join(HERE, "..", "..", "watchface", "resources", "fonts",
                    "Montserrat-SemiBold.ttf")

# Design constants, in the watchface's reference units
C_RADIUS = 180.0
C_MARK_MID = C_RADIUS + 51.0
C_HOUR_LEN, C_HOUR_SLEN, C_HOUR_W = 30.0, 20.0, 8.0
C_HOUR_RAD = 4.0
R_NUM = C_RADIUS + 10.0
R_HAND_TIP = C_MARK_MID + C_HOUR_LEN / 2 + 15.0
C_HAND_W = 6.0

ACCENT = (255, 0, 0)
SS = 4  # supersampling factor for smooth edges


def rot(rotc, px, py, deg, scale):
    """Port of prv_rot(): rotate a scale-space point around the shifted center."""
    a = math.radians(deg)
    x, y = px * scale, py * scale
    return (rotc[0] + x * math.cos(a) - y * math.sin(a),
            rotc[1] + x * math.sin(a) + y * math.cos(a))


def thick_line(d, p1, p2, width, color):
    """Line with round caps — graphics_draw_line()'s look."""
    d.line([p1, p2], fill=color, width=int(round(width)))
    for p in (p1, p2):
        r = width / 2.0
        d.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], fill=color)


def draw_dial(img, center, scale, hour=10, minute=9, numbers=True):
    """Draws the dial exactly as the watchface would, centered on `center`."""
    d = ImageDraw.Draw(img)
    angle = 30.0 * (hour % 12) + minute / 2.0
    r = C_RADIUS * scale
    rotc = (center[0] - r * math.sin(math.radians(angle)),
            center[1] + r * math.cos(math.radians(angle)))

    font = ImageFont.truetype(FONT, int(34 * scale)) if numbers else None
    for h in range(hour - 2, hour + 3):
        a = 30.0 * h
        # full-hour tick, then the half-hour one
        for length, off in ((C_HOUR_LEN, 0), (C_HOUR_SLEN, 15)):
            half = (length / 2 - C_HOUR_W / 2)
            thick_line(d,
                       rot(rotc, 0, -(C_MARK_MID - half), a + off, scale),
                       rot(rotc, 0, -(C_MARK_MID + half), a + off, scale),
                       C_HOUR_W * scale, "white")
        # 10-minute dots
        for off in (5, 10, 20, 25):
            x, y = rot(rotc, 0, -C_MARK_MID, a + off, scale)
            rr = C_HOUR_RAD * scale
            d.ellipse([x - rr, y - rr, x + rr, y + rr], fill="white")
        if numbers:
            x, y = rot(rotc, 0, -R_NUM, a, scale)
            label = str(((h - 1) % 12) + 1)
            d.text((x, y), label, font=font, fill="white", anchor="mm")

    # the hand, ending in a round tip past the ticks
    thick_line(d, rotc,
               rot(rotc, 0, -(R_HAND_TIP - C_HAND_W / 2), angle, scale),
               C_HAND_W * scale, ACCENT)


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


def icon(path, size):
    """Stylized mark, not a crop of the dial.

    The watchface scale curves so gently that any real crop reads as a
    straight line at icon size, so the icon keeps the vocabulary — round-capped
    ticks on an arc, accent hand through it — on a tighter radius.
    """
    s = size * SS
    img = Image.new("RGB", (s, s), "black")
    d = ImageDraw.Draw(img)
    c = (s / 2, s / 2)
    r = s * 0.36
    tick_w = s * 0.06

    for i, deg in enumerate(range(-75, 76, 15)):
        a = math.radians(deg)
        p = (c[0] + r * math.sin(a), c[1] - r * math.cos(a))
        if i % 2 == 0:                       # hour and half-hour ticks
            half = (s * 0.13 if i % 4 == 0 else s * 0.085) / 2
            # radial, like on the watch: the ends differ in radius, not angle
            thick_line(d, (c[0] + (r - half) * math.sin(a), c[1] - (r - half) * math.cos(a)),
                       (c[0] + (r + half) * math.sin(a), c[1] - (r + half) * math.cos(a)),
                       tick_w, "white")
        else:                                # dots in between
            rr = tick_w / 2
            d.ellipse([p[0] - rr, p[1] - rr, p[0] + rr, p[1] + rr], fill="white")

    thick_line(d, (c[0], c[1] + s * 0.30), (c[0], c[1] - r - s * 0.13),
               s * 0.055, ACCENT)
    img.resize((size, size), Image.LANCZOS).save(path)
    print("wrote", path)


if __name__ == "__main__":
    banner(os.path.join(HERE, "banner-720x320.png"))
    icon(os.path.join(HERE, "icon-144.png"), 144)
    icon(os.path.join(HERE, "icon-48.png"), 48)
