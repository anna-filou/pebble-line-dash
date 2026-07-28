# Line Dash (watchface)

The analog Line Dash clock for Pebble Time 2 (`emery`) and Round 2 (`gabbro`): rotating hour scale, hand with the digital minute in the center circle, date pill on wrist shake, battery gauge on a second shake.

See the [repository README](../README.md) for the project overview.

```bash
pebble build
pebble install --emulator emery   # or: gabbro
```

## Type

The dial — hour numbers and the digital minute — is set in **Jost Medium**, a
geometric sans in the line of the system Bitham the watchface started out with,
but one weight lighter so the numbers do not outweigh a scale drawn in
hairlines.

The **dial numbers do not go through the font system at all**. Pebble's font
pipeline rasters every glyph to 1 bpp — `fontgen.py` loads them with
`FT_LOAD_MONOCHROME | FT_LOAD_TARGET_MONO` and there is no switch — so text on
the watch has hard edges, and at 24 px a geometric face is mostly curves.
`tools/make_digit_bitmaps.py` therefore rasters the same Jost outlines in
greyscale, quantises the coverage to the four levels the display can show (it
carries 2 bits per channel) and writes one image per glyph and cut, plus the
metric tables the drawing code reads. The glyphs are white with an alpha ramp
rather than white pre-mixed against black, and go down through `GCompOpSet`, so
nothing boxes them in where they meet more than the background.

It is not a different typeface and not a heavier one: measured on the
framebuffer, the ink mass of "10" comes out 318.6 against 321 for the 1-bit
version, a difference of 0.7 %. Only the edges change.

Six cuts are generated: four for the hours (34 / 48 / 60 / 80 ppem) and two for
the minute in the circle (25 with the colon at index 10, 30 without it). Only
the cut in use is resident — `prv_apply_hour_cut()` and
`prv_apply_minute_cut()` swap the images with the setting — which is about 6 KB
at the largest hour size. Both functions replaced a font load, so the resource
pack came out a shade *smaller* than it was with the six Jost cuts.

The glyphs go down from a pen rather than through the layout engine: what has
to sit on the anchor is the ink box, and centring the advance width instead
would put a lopsided digit a pixel and a half off. That also retired the
hand-measured nudge the minute needed for its colon.

Two details decide whether the numbers sit square in their space, and both cost
a pixel when they are wrong:

- **The cap height is fitted to the pixel grid.** Jost's cap is 0.7 em, so at a
  cut that is not a multiple of 10 ppem it lands between two rows — at 25 ppem
  the flat digits came out with a 50 % top row against a solid baseline, and
  the minute visibly sat low in its circle. The generator squeezes the outline
  vertically onto the grid before rastering, which is what a hinted font would
  do. It costs at most 3 % of the height (25 ppem; 0.8 % at 34, nothing at 30,
  60 and 80, which are already aligned) and gives both edges back sharp. The
  transform is vertical only, so widths and side bearings are untouched.
- **Two horizontal lines, not one.** `BMP_CAP_*` is the flat digits' cap
  height, the band the eye reads; `BMP_MID_*` is how far below the *highest*
  ink of the set — which the round digits reach, overshooting the cap — the
  middle of that band sits. Placing the glyphs against the first or halving the
  second puts the run a row off whenever the cap height is odd, which is how
  the bare minute ended up a pixel high before it was measured.

Once both were right the minute measured centred — the ring's hole and the ink
agreeing on the same middle row to within half a pixel — and it still read as
sitting low. That is what geometric centring inside a closed shape does to the
eye, and the colon adds to it by hanging its weight below the digits' middle.
`MIN_OPTICAL_LIFT` raises the run one pixel off the geometric centre on
purpose. It is a correction, not a rounding slip: take it out and the minute
looks low again. The hour numbers get none of it — they hang free from the
scale line with no shape around them for the eye to judge against.

The pill is still set from a font, and still 1-bit — it carries letters in
every language the watch speaks, which is a different order of work from ten
digits and a colon.

The date pill stays on **Montserrat SemiBold**. Jost hangs its J a third of the
cap height below the baseline, and the pill is the only place with letters in
it: French `JEUDI` and Spanish `JUEVES` would drop into the date line, the
month abbreviations `JAN` / `JUN` / `JUL` into the border. Montserrat sets the
J on the baseline, so the pill keeps its proportions.

Both faces are SIL OFL; the license texts sit next to them in
`resources/fonts/`.

Regenerating the hour digits after a change to the face or the cut sizes — it
rewrites `resources/images/` and prints the metric tables to paste into
`line_dash.c`:

```bash
~/.local/share/pebble-sdk/SDKs/4.17/.venv/bin/python tools/make_digit_bitmaps.py
```

It needs the SDK's own interpreter for `freetype-py`. If a cut size changes,
re-run the collision check behind the sizes as well — the ink boxes move.

## Settings

Configured via [Clay](https://github.com/pebble-dev/clay) (`@rebble/clay`) from
the phone app. The page itself carries no explanatory text: a settings screen is
read standing up with a phone in one hand, and everything that needs saying fits
in the labels — where it does not, the option says it (**Larger (no minute
circle)**). The reasoning below is for whoever changes the code, not for whoever
uses the watchface, and the order here follows the order on the page.

- **Scale** — three of them, each a finished dial rather than a switch to be
  combined with another. They are one setting on purpose: what the marks are
  made of and how far down the hour is divided belong together, and crossing
  the two would offer a round-ended quarter ruler that nobody designed. All
  three reach equally far and share the hour and half-hour lengths, so
  switching leaves the hour numbers where they are.
  - **Quarters** (default) — 60 / 30 / 15 / 5, all strokes, shorter with every
    subdivision. A quarter holds exactly three five-minute marks, so the
    hierarchy never interleaves two ways of counting; the eye reads it as an
    instrument rather than as a drawing. The 10-minute step disappears — it has
    no place in a quarter ruler. This is the default because the watchface is a
    one-hand dial: what is read is a position between marks, which makes the
    scale the instrument rather than the decoration.
  - **Tenths** — 60 / 30 / 10 with a dot at five, dividing the hour
    the way a clock face does. The scale used to be ruled down to the single
    minute, but one minute is only 2.3 px of arc at the scale radius, so those
    marks had to be hairlines — finer than the e-paper resolves cleanly, which
    left a grey band rather than a ruler. The dots land 11 px apart and keep
    the full stroke weight. That the five-minute step had to change *shape*
    rather than just get shorter is the tell: ten does not go into fifteen, so
    a decimal subdivision of a duodecimal hour cannot staircase four levels by
    length alone. The quarters scale never meets that problem.
  - **Classic** — the quieter dial the watchface started out with: round-ended
    marks, a round dot at the 10-minute step, nothing below it. The finer
    resolution is what you trade for the quiet.

  The hour and the half hour lead both ruled scales by weight as well as
  length, at the needle's width and with square ends. That takes filling a
  quad: `graphics_draw_line` finishes a wide stroke with a semicircular cap,
  which at this weight rounds the bar into a pill, and a ruled scale wants the
  flat end. Both ruled scales draw twelve marks an hour, so neither costs the
  other anything. (The message and persist keys read `SCALE_STYLE`; a watch
  that still holds the older `FINE_TICKS` boolean is upgraded on the next
  start, off to Classic and on to Tenths.)
- **Hour numbers** — standard (24 px), large (34), larger (42) or largest (56),
  default standard, one per generated cut. The numbers hang from the same line
  under the ticks and grow inwards, so what limits them is not the scale but
  the minute circle: a number grows sideways as well, and near the top of the
  hour it shares its angle with the circle. **Large** is the biggest that still
  clears it, and it clears it on any dial — 42 px would pass on a 12-hour dial
  and fail on a 24-hour one, where the widest hour reads "20" rather than "10",
  and one setting meaning two different sizes depending on a system preference
  is worse than stopping a step earlier. **Larger** and **largest** turn the
  minute circle off to make the room; past that the limit is the neighbouring
  hour, which both clear on either dial. The minute circle setting itself is
  left alone and takes effect again as soon as the hours come back down.

  Both limits are simulated over every hour and every minute, in screen
  coordinates — the ink boxes are axis-aligned on the display, so the gap
  between two of them is not invariant under rotation, and measuring it
  relative to the scale is the same as assuming the hand points at twelve.
  Tightest passes: large, 14.2 px from the circle on a 24-hour dial; largest,
  7.5 px from its neighbour, "22" beside "23". Both are floors — the model
  gives each number a solid box, and a digit does not fill its corners, so the
  rendered gap runs about a pixel wider than the prediction. (The stored
  setting moved to its own key when the scale grew a fourth step; a watch
  holding the old three-step value has its 2 read as the new 3, the only value
  it can honestly mean.)
- **Length** (of the hand) — how far it reaches: a fine needle tip past the hour
  marks (default), the same needle stopping just short of the scale, or a bar
  across the whole dial. The short needle ends 4.5 units (5 px) inside the scale
  circle rather than on it, so the outer end of the mark it points at stays
  uncovered and the hand indicates that mark instead of swallowing it. The
  clearance has to be that generous: the round cap frays over about a pixel and
  the needle is twice the width of a fine mark, so a shorter pullback leaves
  the mark a stub rather than a stroke.
- **Minute circle** — show the digital minute in the circle riding on the hand (default on).
- **Colon before the minute** — default off, which is the bare minute in a
  larger cut: 21 px tall against 18 with the colon, still under the 24 px of the
  hour numbers. The circle sets that ceiling, not the hour. The colon is there
  for anyone who reads the circle as the tail of a digital time, but it costs
  the minute three pixels of height and hangs its own weight below the digits'
  middle, and the circle is the one place on the dial with room for neither.
  Walked over all sixty minutes against the outermost covered pixel, both cuts
  clear the ring by 1.2 px with the optical lift applied — the ink box alone
  would put the bare cut at 0.1, but a digit does not fill its corners and it is
  the corner the box measures.
- **Color** — accent color of the hand and the minute circle (default red).
- **Show on shake** — let a flick of the wrist bring the date pill up (default
  on). Sustained motion is filtered out regardless of this setting: four taps
  less than 20 s apart count as cycling or running rather than a glance, and
  the pill leaves. It comes back only after a full minute without a tap, so
  waiting at a junction does not hand it back for the next stretch of road —
  the two spans differ on purpose, a minute as the burst window would mistake
  four glances spread over minutes for a ride. (The tap service has no
  sensitivity to turn down, and sampling the accelerometer instead would keep
  it awake and cost battery.) Turning the setting off keeps the pill down for
  good; the gauge still comes up by itself on the charger, but then no shake
  dismisses it either.
- **Battery on second shake** — shake again while the date pill is up and it
  turns into a battery gauge: same shell, the level sweeps in from the left,
  green above 50 %, yellow above 20 %, red below, with a bolt while charging
  (default on). The gauge also comes up on its own on the charger and stays up
  for as long as the cable is in, tracking the level as it climbs. Watchfaces
  get no button events, so the shake doubles as the back button there: it
  walks gauge → date → dial, and the dial stays free until the cable is
  touched again. Unplugging shows the level one last time and then slides out.

### Testing the config page in the emulator

```bash
pebble emu-app-config --emulator emery
```

Clay's emulator flow proxies the page through the Pebble-era S3 site
`clay.pebble.com.s3-website-us-west-2.amazonaws.com`, which is HTTP-only —
HTTPS-first browsers hang on it for minutes. `src/pkjs/index.js` therefore
rewrites the proxy URL (emulator branch only, dead code on real hardware) to a
local copy of the same page in `dev/clay-proxy.html`. The rewrite hardcodes
this repository's absolute path; adjust it if the repo moves.
