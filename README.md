# Line Dash

**A one-hand watchface for the Pebble Time 2 and Round 2.**
Black, white, and one colour you choose.

<table align="center"><tr>
<td align="center" width="290">
  <img src="store/screenshots/gabbro/1-dial.png" width="240" alt="Line Dash on the Round 2"><br>
  <sub>Pebble Round 2</sub>
</td>
<td align="center" width="290">
  <img src="store/screenshots/emery/1-dial.png" width="185" alt="Line Dash on the Time 2"><br>
  <sub>Pebble Time 2</sub>
</td>
</tr></table>

## Set with care

- **Soft-edged numbers.** Text on Pebble is one bit per pixel — these are
  bitmaps, so they can be antialiased
- **Marks ranked by length and weight**, square-ended: an instrument, not a
  drawing

## Made yours

- **Three scales** — quarters (60/30/15/5), tenths (60/30/10), or the quieter
  classic marks
- **Four sizes** for the hour numbers, from discreet to filling the dial
- **Three hands** — past the marks, stopping short of them, or across the dial
- Minute circle on or off, with or without its colon
- Any accent colour

## Date and battery

- One shake: the **date**, in the language the watch is set to
- Another: the **battery** — green, yellow, red
- On the charger it comes up by itself and counts along as the level climbs
- **Cycling and running are filtered out**, so nothing jumps into view while
  you move
- Watchfaces get no buttons, so the shake doubles as the way back

<table align="center"><tr>
<td align="center" width="290">
  <img src="store/screenshots/gabbro/2-date.png" width="240" alt="Date pill after a wrist shake"><br>
  <sub>One shake — the date</sub>
</td>
<td align="center" width="290">
  <img src="store/screenshots/gabbro/3-battery.png" width="240" alt="Battery gauge after a second shake"><br>
  <sub>Another — the battery</sub>
</td>
</tr></table>

## Install

Grab the `.pbw` from the [releases](../../releases) and open it with the Pebble
app, or build it yourself:

```bash
cd watchface
pebble build
pebble install --emulator emery   # or: gabbro
```

## Built with

- **C** on the Pebble SDK 4.17, targeting `emery` and `gabbro`
- **Clay** for the settings page, through PebbleKit JS
- Dial digits generated from the outlines by a FreeType script, shipped as
  4-level bitmaps
- No external services, no tracking, nothing phones home

## More

- [`watchface/`](watchface/) — the source and its [technical notes](watchface/README.md)
- [`store/`](store/) — screenshots, banner and the Rebble submission texts
- `app/` *(planned)* — gauge dashboards for steps, timer and heart rate, as a
  companion app: Pebble OS keeps watchfaces and watchapps apart

**Credits** — Line Dash began as a
[Bangle.js app](https://github.com/pagnotta/BangleApps/tree/master/apps/line_dash),
following the Line Clock face by Paul Spenke. Platform scaling informed by
[Chronology](https://github.com/arfct/chronology-watchface) by Nicholas
Jitkoff. Set in Jost and Montserrat, both SIL OFL.

**License** — [MIT](LICENSE)

<p align="center">
  <br>
  <a href="https://ko-fi.com/pagnotta34838"><img src="store/art/kofi-button.png" width="170" alt="Buy me a coffee at ko-fi.com"></a>
  <br>
  <sub>If it ended up on your wrist and you'd like to say thanks.</sub>
</p>
