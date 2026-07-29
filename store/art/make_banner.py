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
FONTS = os.path.join(HERE, "..", "..", "watchface", "resources", "fonts")
FONT = os.path.join(FONTS, "Montserrat-SemiBold.ttf")
DIAL_FONT = os.path.join(FONTS, "Jost-Medium.ttf")

ACCENT = (255, 0, 0)
SS = 4  # supersampling factor for smooth edges

# Design constants from src/c/line_dash.c, in the watchface's reference units.
C_RADIUS = 180.0
C_MARK_MID = C_RADIUS + 62.0
C_HOUR_LEN, C_HOUR_SLEN = 24.0, 17.0
C_FINE_W, C_FINE_HOUR_W = 3.0, 6.0
C_QUARTER_LEN, C_FIVE_LEN = 13.0, 6.0
C_NUM_GAP = 10.0
R_TICK_INNER = C_MARK_MID - C_HOUR_LEN
R_MINC = C_RADIUS - 54.0
C_HAND_W, C_NUM_SIZE = 6.0, 22.0
# Half a degree per minute, so every offset is minutes / 2.
QUARTER_OFFSETS = (7.5, 22.5)
FIVE_OFFSETS = (2.5, 5, 10, 12.5, 17.5, 20, 25, 27.5)


def thick_line(d, p1, p2, width, color):
    """Line with round caps — graphics_draw_line()'s look."""
    d.line([p1, p2], fill=color, width=int(round(width)))
    for p in (p1, p2):
        r = width / 2.0
        d.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], fill=color)


def quad(d, rotc, deg, length, width, scale, color):
    """Square-ended bar, the filled quad the ruled scales use for the hour."""
    hw = width / 2.0
    pts = [rot(rotc, -hw, -(C_MARK_MID - length), deg, scale),
           rot(rotc, hw, -(C_MARK_MID - length), deg, scale),
           rot(rotc, hw, -C_MARK_MID, deg, scale),
           rot(rotc, -hw, -C_MARK_MID, deg, scale)]
    d.polygon(pts, fill=color)


def rot(rotc, px, py, deg, scale):
    """Port of prv_rot(): rotate a scale-space point around the shifted centre."""
    a = math.radians(deg)
    x, y = px * scale, py * scale
    return (rotc[0] + x * math.cos(a) - y * math.sin(a),
            rotc[1] + x * math.sin(a) + y * math.cos(a))


def mark(d, rotc, deg, length, width, scale, color="white"):
    """One round-capped mark of the scale, hung inside C_MARK_MID."""
    thick_line(d,
               rot(rotc, 0, -(C_MARK_MID - length + width / 2), deg, scale),
               rot(rotc, 0, -(C_MARK_MID - width / 2), deg, scale),
               width * scale, color)


def draw_arc_dial(img, rotc, scale, hours, number_hours=(), hand_deg=None):
    """Draws the quarters scale along its arc.

    `hours` are the hours whose marks are drawn — enough to run the band off
    both edges — while `number_hours` are the ones that get a numeral. The two
    differ because a numeral that the frame cuts in half looks like a mistake,
    whereas marks running out of frame read as a ruler continuing.
    """
    d = ImageDraw.Draw(img)
    font = ImageFont.truetype(DIAL_FONT, int(34 * scale))
    for h in hours:
        a = 30.0 * h
        quad(d, rotc, a, C_HOUR_LEN, C_FINE_HOUR_W, scale, "white")
        quad(d, rotc, a + 15, C_HOUR_SLEN, C_FINE_HOUR_W, scale, "white")
        for off in QUARTER_OFFSETS:
            mark(d, rotc, a + off, C_QUARTER_LEN, C_FINE_W, scale)
        for off in FIVE_OFFSETS:
            mark(d, rotc, a + off, C_FIVE_LEN, C_FINE_W, scale)
        if h in number_hours:
            x, y = rot(rotc, 0, -(R_TICK_INNER - C_NUM_GAP - 12), a, scale)
            d.text((x, y), str(((h - 1) % 12) + 1), font=font, fill="white",
                   anchor="mm")

    if hand_deg is None:
        return
    # Only the part of the hand that is on screen on the watch: it stops short
    # of the scale, and runs out of the frame below rather than reaching back
    # to the rotation centre, which lies far outside the banner.
    a = hand_deg
    thick_line(d, rot(rotc, 0, -(R_MINC - 90), a, scale),
               rot(rotc, 0, -(C_MARK_MID - 4.5), a, scale),
               C_HAND_W * scale, ACCENT)


def paste_sheared(img, text, font, angle_deg, anchor):
    """Draws `text` slanted by `angle_deg`, left edge and middle on `anchor`.

    The dial face ships in one weight only, with no italic, so the slant is
    made here: the word is rendered upright into its own layer and sheared,
    which is what a synthetic oblique is.
    """
    d0 = ImageDraw.Draw(img)
    box = d0.textbbox((0, 0), text, font=font)
    tw, th = box[2] - box[0], box[3] - box[1]
    pad = int(th * 1.5)
    layer = Image.new("L", (tw + 2 * pad, th + 2 * pad), 0)
    ImageDraw.Draw(layer).text((pad - box[0], pad - box[1]), text, font=font,
                               fill=255)
    k = math.tan(math.radians(angle_deg))
    # x_src = x_dst + k*y_dst - k*height: the top leans right, the bottom edge
    # of the layer stays put.
    lw, lh = layer.size
    layer = layer.transform((lw + int(abs(k) * lh), lh), Image.AFFINE,
                            (1, k, -k * lh, 0, 1, 0), resample=Image.BICUBIC)
    # That bottom edge sits `pad` below the text, so the shear pushes the whole
    # word right by k times the distance from there to its middle. Take it back
    # off, or the gap to the hand grows with the slant.
    shift = k * (pad + th / 2)
    x = int(anchor[0] - pad - shift)
    y = int(anchor[1] - pad - th / 2)
    img.paste("white", (x, y), layer)


def banner(path, w=720, h=320):
    """The crown of the scale arc across the full width, twelve at the centre.

    The watch shows two or three hours at a time; at 720 px the same arc holds
    more, and the ruler becomes legible as a ruler — which is the one picture no
    other watchface can make. Radius and centre are chosen so the arc reaches
    both edges: any flatter and it would show fewer hours, not more.

    The wordmark straddles the hand, which is the line the name refers to.
    """
    s = SS
    img = Image.new("RGB", (w * s, h * s), "black")
    radius = 470.0
    scale = radius / C_MARK_MID * s
    rotc = (w / 2 * s, (26 + radius) * s)   # crown 26 px below the top edge
    # 12:50 — a hand square on the hour reads as a stopped clock, and 12:45
    # would stand exactly on the quarter mark and hide it.
    hand_deg = 30.0 * 12 + 50 / 2.0
    draw_arc_dial(img, rotc, scale, range(9, 16), number_hours=(11, 12, 13),
                  hand_deg=hand_deg)

    # Split the wordmark where the hand crosses the line of type, so the two
    # words straddle it however far it leans. DASH is sheared to the same angle
    # as the hand: the name leans with the thing it is named after.
    d = ImageDraw.Draw(img)
    word = ImageFont.truetype(DIAL_FONT, 46 * s)
    y_word = 250 * s
    x_hand = w / 2 * s + (rotc[1] - y_word) * math.tan(math.radians(hand_deg))
    gap = 18 * s
    d.text((x_hand - gap, y_word), "LINE", font=word, fill="white", anchor="rm")
    paste_sheared(img, "DASH", word, hand_deg, (x_hand + gap, y_word))

    img.resize((w, h), Image.LANCZOS).save(path)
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
