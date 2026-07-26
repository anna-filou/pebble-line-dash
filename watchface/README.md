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
hairlines. The digit metrics in `line_dash.c` (`s_dig_adv` / `s_dig_lsb` /
`s_dig_rsb`) are measured from emulator renders; the same procedure reproduces
the old Bitham table exactly, which is how it was checked.

The date pill stays on **Montserrat SemiBold**. Jost hangs its J a third of the
cap height below the baseline, and the pill is the only place with letters in
it: French `JEUDI` and Spanish `JUEVES` would drop into the date line, the
month abbreviations `JAN` / `JUN` / `JUL` into the border. Montserrat sets the
J on the baseline, so the pill keeps its proportions.

Both faces are SIL OFL; the license texts sit next to them in
`resources/fonts/`.

## Settings

Configured via [Clay](https://github.com/pebble-dev/clay) (`@rebble/clay`) from the phone app:

- **Fine ticks** — draw the scale as thin bars for a more technical look
  (default on): a bar every single minute, with the full hour, the half hour
  and the 10-minute steps told apart by length alone. Turn it off for the
  thicker marks with round dots every ten minutes that the dial started out
  with. Both styles reach equally far — they share the hour and
  half-hour lengths and differ in weight and in what sits at the 10-minute
  step — so switching between them leaves the hour numbers where they are.
  One minute is only 2.3 px of arc at the scale radius, so the single-minute
  bars are drawn as hairlines; they cost no measurable render time, as thin
  lines are cheaper than the antialiased pills and dots they replace and
  off-screen marks are dropped before drawing.
- **Hour numbers** — standard, large or largest (default standard). The
  numbers hang from the same line under the ticks and grow inwards, so what
  limits them is not the scale but the minute circle: a number grows sideways
  as well, and at the top of the hour it shares its angle with the circle.
  Simulated over every minute of the day, the largest cut that never touches
  it is 60 on a 12-hour dial (42 px digits against the standard 24) and 48 on
  a 24-hour one (34 px), where the widest hour reads "20" rather than "10" —
  which is why **large** is two cuts, picked from the clock style. **Largest**
  goes past that to 56 px and turns the minute circle off to make the room;
  there the limit is the neighbouring hour instead. The minute circle setting
  is left alone by this and takes effect again as soon as the hours come back
  down.
- **Minute circle** — show the digital minute in the circle riding on the hand (default on).
- **Colon before the minute** — default on. Off, the circle shows the bare
  minute in a larger cut: 21 px tall against 18 with the colon, still under the
  24 px of the hour numbers. The circle sets that ceiling, not the hour — at
  this size the widest minutes clear the ring by about a pixel.
- **Full-length hand** — on: the hand runs across the whole dial; off (default): it ends in a fine needle tip past the hour marks.
- **Accent color** — color of the hand and the minute circle (default red).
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
