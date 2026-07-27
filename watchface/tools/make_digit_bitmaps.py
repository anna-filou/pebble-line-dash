#!/usr/bin/env python3
"""Render the hour digits as antialiased bitmaps.

Pebble's font pipeline rasters TTFs to 1 bpp — `fontgen.py` loads every glyph
with FT_LOAD_MONOCHROME | FT_LOAD_TARGET_MONO and there is no switch. Text on
the watch therefore has hard edges. The one way around it is to stop using the
font system for the dial numbers and blit bitmaps instead.

The display carries 2 bits per channel, so coverage is quantised to the four
levels it can show. The glyphs go out as white with an alpha ramp rather than
white pre-mixed against black: the hand and the minute circle pass under the
numbers, and pre-mixed grey would fringe them wherever they overlap.

Run from the watchface directory:

    ../../.local/share/pebble-sdk/SDKs/4.17/.venv/bin/python \
        tools/make_digit_bitmaps.py

It writes resources/images/digit_<n>.png and prints the metric table to paste
into line_dash.c.
"""
import os
import struct
import zlib

FONT = "resources/fonts/Jost-Medium.ttf"
OUT = "resources/images"
# The four hour cuts: standard, large on a 24-hour dial, large on a 12-hour
# one, and largest. Digits come out 24 / 34 / 42 / 56 px tall.
PPEMS = (34, 48, 60, 80)
# The minute in the circle: the colon costs room, so the bare form gets the
# larger cut. Index 10 of the 25 set is the colon.
MINUTE_CUTS = {25: "0123456789:", 30: "0123456789"}

import freetype  # noqa: E402  (SDK venv only)


def render(ppem, chars="0123456789"):
    """Rasterise the run in 8-bit greyscale, return per-glyph coverage and metrics."""
    face = freetype.Face(FONT)
    face.set_pixel_sizes(0, ppem)
    # Jost's cap height is 0.7 em, so it lands on a pixel boundary only at
    # multiples of 10 ppem. Anywhere else the flat digits come out with a
    # half-covered top row against a solid baseline, and the digit reads as
    # sitting low in its box — at 25 ppem the top row is 50 % against 100 % at
    # the bottom. Squeezing the outline vertically onto the grid, which is what
    # a hinted font would do, gives both edges back for at most 3 % of the
    # height. The transform is vertical only, so the advance widths and the
    # side bearings are untouched.
    face.load_char("4", freetype.FT_LOAD_NO_SCALE | freetype.FT_LOAD_NO_HINTING)
    cap = face.glyph.outline.get_bbox().yMax * ppem / face.units_per_EM
    face.set_transform(
        freetype.Matrix(0x10000, 0, 0, int(round(cap) / cap * 0x10000)),
        freetype.Vector(0, 0),
    )
    out = {}
    for d, ch in enumerate(chars):
        face.load_char(ch, freetype.FT_LOAD_RENDER)  # greyscale, unhinted
        g = face.glyph
        b = g.bitmap
        cov = [[b.buffer[y * b.pitch + x] for x in range(b.width)]
               for y in range(b.rows)]
        out[d] = {
            "cov": cov,
            "w": b.width,
            "h": b.rows,
            "left": g.bitmap_left,
            "top": g.bitmap_top,          # rows above the baseline
            "adv": g.advance.x // 64,
        }
    return out


def quantise(v):
    """0-255 coverage to one of the four levels the display can show."""
    return round(v * 3 / 255)


def write_png(path, w, h, rgba):
    raw = b"".join(b"\x00" + bytes(rgba[y]) for y in range(h))

    def chunk(tag, payload):
        return (struct.pack(">I", len(payload)) + tag + payload +
                struct.pack(">I", zlib.crc32(tag + payload) & 0xffffffff))

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        f.write(chunk(b"IEND", b""))


def emit(ppem, chars="0123456789", prefix="s_b"):
    g = render(ppem, chars)
    n = len(chars)
    # Two different lines, and mixing them up costs a pixel.
    #
    # `hi` is the highest ink of the set, which the round digits reach because
    # they overshoot the cap. Every glyph is placed against it, so it is what
    # the top offsets are measured from. It comes off the digits alone: a colon
    # reaches nowhere near it, and letting it into the maximum would drop the
    # whole run by its own height.
    #
    # `capf` is the flat digits' cap height, which is what the eye reads as the
    # top of the number. The optical band runs from there to the baseline, so
    # its middle sits `hi - capf/2` below the top line — that, not `hi/2`, is
    # what the anchor has to land on.
    hi = max(g[d]["top"] for d in range(10))
    capf = g[4]["top"]        # "4" is flat-topped, and now grid-fitted
    # The band occupies rows [hi - capf, hi) below the top line, so its middle
    # row sits hi - (capf + 1) // 2 below it. Halving hi is a row out whenever
    # the cap height is odd.
    mid = hi - (capf + 1) // 2
    cap = hi
    for d, m in sorted(g.items()):
        rows = []
        for y in range(m["h"]):
            row = []
            for x in range(m["w"]):
                a = quantise(m["cov"][y][x]) * 85
                row += [255, 255, 255, a]
            rows.append(row)
        write_png(f"{OUT}/digit_{ppem}_{d}.png", m["w"], m["h"], rows)

    # The side bearings go signed: a "7" at the larger cuts hangs its flag past
    # the advance width, so the right bearing comes out negative.
    def table(kind, name, fn):
        return (f"static const {kind} {name}{ppem}[{n}] = {{"
                + ", ".join(str(fn(g[d])) for d in range(n)) + "};")

    print(f"// {ppem} ppem, digits {max(g[d]['h'] for d in range(10))} px tall"
          + (", index 10 is the colon" if n > 10 else ""))
    print(table("uint8_t", f"{prefix}_adv", lambda m: m["adv"]))
    print(table("int8_t", f"{prefix}_lsb", lambda m: m["left"]))
    print(table("int8_t", f"{prefix}_rsb", lambda m: m["adv"] - m["left"] - m["w"]))
    print(table("uint8_t", f"{prefix}_top", lambda m: cap - m["top"]))
    print(table("uint8_t", f"{prefix}_w", lambda m: m["w"]))
    print(table("uint8_t", f"{prefix}_h", lambda m: m["h"]))
    print(f"#define BMP_CAP_{ppem} {capf}  // flat cap height, the optical band")
    print(f"#define BMP_MID_{ppem} {mid}   // top line down to the middle of it")


def main():
    os.makedirs(OUT, exist_ok=True)
    print("// Generated by tools/make_digit_bitmaps.py — do not edit by hand.")
    for ppem in PPEMS:
        emit(ppem)
    for ppem, chars in MINUTE_CUTS.items():
        emit(ppem, chars, "s_m")


if __name__ == "__main__":
    main()
