# Line Dash (Technical Notes)

The analog Line Dash clock for Pebble Time 2 (`emery`) and Round 2 (`gabbro`).

See the [main README](../README.md) for the project overview.

```bash
pebble build
pebble install --emulator emery   # or: gabbro
```

---

## 1. Type and Rendering

The dial numbers (hours and minute) are set in **Jost Medium**. However, they do
not go through Pebble's font system at all.

### Bypassing the 1-bpp Pipeline

Pebble's font pipeline rasters every glyph to 1 bpp (hard edges). To retain
geometric curves at 24px, `tools/make_digit_bitmaps.py` rasters the Jost
outlines in greyscale, quantizes the coverage to the four levels the display can
show (2 bits per channel), and writes one image per glyph.

* **Ink Mass:** Measured on the framebuffer, the ink mass of "10" comes out to
  318.6 against 321 for the 1-bit version (a 0.7% difference). This confirms it
  is not a heavier weight, just the same face with antialiased edges.
* **Memory & Storage:** These are two distinct benefits. Memory (Heap) is saved
  because only the selected cut is resident at runtime (~6 KB for the largest
  hour size). The resource pack (`.pbw`) itself became smaller because the two
  bitmap arrays replaced two heavy font-loads.

### Glyph Alignment

Glyphs go down from a pen through `GCompOpSet` rather than through the layout
engine:

* **Ink-Box Anchoring:** What sits on the anchor is the actual ink box, not the
  advance width. Centering the advance width would put lopsided digits 1.5
  pixels off.
* **Pixel Grid Cap Height:** Jost's cap is 0.7 em. At 25 ppem, flat digits would
  end up with a 50% top row against a solid baseline. The generator squeezes the
  outline vertically onto the grid before rastering. This costs max 3% of the
  height but keeps the top and bottom edges sharp.
* **Optical Lift:** The minute sits inside a circle. A geometrically centered
  object inside a closed shape reads as sitting low to the eye.
  `MIN_OPTICAL_LIFT` deliberately raises the minute run 1 pixel off the
  geometric center to correct this. Hour numbers don't need this, as they hang
  free.

### Date Type

**Montserrat SemiBold** (1-bit font, 18 px) sets the complication band, because it
carries letters in every language the watch speaks. Jost hangs its 'J' below the
baseline, which would drop French (`JEUDI`) and `JAN` / `JUN` / `JUL` below the
line. Montserrat sets the J on the baseline.

> *Note:* the font's `characterRegex` in `package.json` is a whitelist, so a
> letter missing from it has no glyph at all. Five of the seven Italian weekdays
> end in `Ì`, which had to be added on its own.

> **Regenerating Font Bitmaps**
> ```bash
> ~/.local/share/pebble-sdk/SDKs/4.17/.venv/bin/python tools/make_digit_bitmaps.py
> ```
> If cut sizes change, you must manually re-run the collision checks (see
> Section 2).

---

## 2. Geometry & Engine Limits

The dial engine itself is documented in the header comment of
`src/c/line_dash.c`: the scale circle whose centre sits behind the display, the
reference units every constant is expressed in, and the nine sections the file
is divided into. Read that first — it is kept next to the code so the two cannot
drift apart.

### Static Collision Constraints (Warning)

**There is no dynamic collision detection at runtime.** The four hour sizes were
determined via a one-time simulation during design, measuring screen-coordinate
distances over every hour and minute. `prv_apply_hour_cut()` merely looks up the
resulting table.

* **Large (34px)** is the absolute maximum that clears the minute circle on a
  24-hour dial (clearance: 14.2px).
* **Larger (42px)** and **Largest (56px)** suppress the minute circle. 42px is
  not a hard collision everywhere — it clears the circle on a 12-hour dial and
  fails on a 24-hour one, where the widest hour reads "20" rather than "10".
  Rather than let one setting mean two different sizes depending on a system
  preference, both upper sizes drop the circle unconditionally. Their size is
  then limited only by the neighboring hour digits (clearance at 56px: 7.5px
  between "22" and "23").
* *Note:* If you modify cut sizes, you must re-verify these distances manually.

### Number Placement

Hour numbers keep a constant gap `C_NUM_GAP` to the inner end of their mark. The
gap is measured against the **ink**, not the bounding box: a "7" fills the top
right of its box and leaves the bottom left empty, and at five o'clock that is
the corner facing the mark.

`make_digit_bitmaps.py` therefore measures, per glyph and per hour, how far the
ink reaches towards that hour's mark, and emits `s_b_sup<ppem>[12][10]`. A glyph
shifted along the pen line reaches further by the shift projected onto the
direction, so the reach of a multi-digit number is the largest of its glyphs' —
identical to measuring the assembled number. Cost: 480 bytes of const data for
the four cuts, and no trigonometry or square root at draw time.

Estimating the reach from the box instead left the gap between 3.2 px too small
and 1.3 px too large at the standard cut, and between 8.5 px too small and 2.3 px
too large at the largest one.

Sideways, the same distinction applies but the answer depends on what the number
stands next to, and `prv_run_pen()` holds both rules:

* **Free beside a mark** — hour numbers centre on their **ink mass**
  (`s_b_mass<ppem>`, `s_b_cen<ppem>`). A "1" carries nearly all its ink in the
  stem, right of the middle of its box; box centring left the stem 2.2 px beside
  the mark. "17" and "18" stood 2.7 px apart in optical centre for the same
  reason, which is what made the pair look crooked on a 24-hour dial.
* **Inside a closed shape** — the minute centres on its **ink box**, and its cut
  carries NULL for the two tables. There the eye reads the air either side of
  the digits, not their weight: on the two worst minutes (`:48`, `:07`) mass
  centring left the ring 3 px fuller on one side than the other, where the box
  keeps it even to within 1 px. `MIN_OPTICAL_LIFT` exists for the same reason,
  one axis over.

Either way, a run of odd ink width cannot sit centred on the pixel grid. The
half pixel is rounded so it falls on the same side as the thing being centred
against: a mark or a circle is drawn from a point that names a pixel, which puts
its own middle half a pixel right of it. Rounding the other way put the two half
pixels on opposite sides and cost a whole pixel — the "0" at 23:30 covered
columns 142-160 against a mark on 150-154.

---

## 3. Settings & Logic

Configured via Clay (`@rebble/clay`). The logic below explains constraints and
legacy migrations for anyone modifying the code.

* **Scale:** Three full dials, not combinations.
  * *Quarters (Default):* 60/30/15/5. All strokes. The 10-minute step is omitted
    as it has no place in a quarter ruler.
  * *Tenths:* 60/30/10. Because 10 does not divide 15, the 5-minute step has to
    change *shape* (to a dot) rather than just length. A fine 5-minute line would
    be a hairline that the e-paper cannot resolve cleanly.
  * *Classic:* Round-ended marks, 10-minute dots, no finer subdivisions.
  * *Notes:* Hour/half-hour marks on ruled scales lead by weight and square ends
    (drawn as filled quads, not `graphics_draw_line` which forces round caps).
  * *Migration:* `PERSIST_KEY_SCALE_STYLE` replaces `PERSIST_KEY_FINE_TICKS`.
* **Hour Numbers:** Standard (24), Large (34), Larger (42), Largest (56).
  Migrates from old 3-step `HOUR_SIZE` (where old value '2' maps to new value
  '3' / `HOUR_HUGE`).
* **Hand Length:** The short hand (Scale) pulls back exactly **4.5 units (5px)**
  inside the scale circle. Since the needle is twice the width of a fine mark and
  `graphics_draw_line` frays over 1px, a shorter pullback would swallow the mark
  instead of pointing at it. Migrates from `PERSIST_KEY_HAND_FULL`.
* **Minutes:** In a circle (default), outside the scale, or off. The circle is
  suppressed automatically at larger hour sizes. Outside the scale the digits
  stand upright on the hand's line, `C_OUT_GAP` beyond the outer end of the
  marks; the distance is measured along the hand, so it holds at every angle.
  Where the screen edge or the band leaves no room they are pulled back inside
  and knock out the marks beneath them. Migrates from the `SHOW_MINUTE`
  boolean (`PERSIST_KEY_SHOW_MINUTE`).
* **Complication band:** Date (`THU 10` default, `10 DEC`, `10.12`, `10/12`,
  `12/10`, off) and battery (icon default, percentage, off). The band is drawn
  on its own layer over the dial and hidden when both are off. The numeric
  dates keep leading zeros so they hold one width all month; next to a name the
  day goes without. Names come from `strftime`, so they follow the watch
  language. *Known gap:* between about 4 and 8 o'clock the scale runs under
  the band.
* **Colon before Minute:** Generates two different cuts for the minute. The colon
  is index 10. The bare cut is 30 ppem (21px tall), the colon cut is 25 ppem
  (18px tall). The circle sets this ceiling, not the hour.
* **Accent Color:** Hand and minute circle (default red). Arrives as a hex value
  and goes through `GColorFromHEX()`, which snaps it to the nearest of the 64
  colors the display can show.

---

## 4. Development: Clay Emulator Fix

```bash
pebble emu-app-config --emulator emery
```

Clay's emulator flow proxies via a Pebble-era S3 site (`clay.pebble.com...`) that
is HTTP-only, which hangs modern HTTPS-first browsers. `src/pkjs/index.js`
(emulator branch only) rewrites the proxy URL to a local copy
(`dev/clay-proxy.html`). Adjust the hardcoded absolute path in `index.js` if the
repo moves.
