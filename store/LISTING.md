# Rebble appstore listing

Everything needed for a submission at <https://dev-portal.rebble.io/> (the old
`rebble.io/submit` is deprecated). Log in with a Rebble account, fill the form,
upload the `.pbw`.

## Fields

| Field | Value |
| --- | --- |
| App name | Line Dash |
| Type | Watchface |
| Category | whatever the form offers — the docs list it as required |
| Website | https://github.com/pagnotta/pebble-line-dash |
| Source code | https://github.com/pagnotta/pebble-line-dash |
| Support email | leave empty |
| Binary | `watchface/build/watchface.pbw` (version 1.0.0) |

**Support email:** optional. Left empty, Rebble falls back to the developer
account's address, which is not shown on the listing — a public page like Fuzzy
Analog's displays only the developer name and a source link. Bug reports come in
through GitHub issues via the source link, and the repository is public, so
there is a working way to reach the project without an address on the page.

The appstore itself requires **no licence and no source link** — both fields are
optional. That requirement belongs to the community resources collection at
<https://developer.rebble.io/community/>, a curated directory of example apps,
tools and libraries, which is a separate thing from the store.

## Description

Max 1600 characters; this is 1110. Kept in step with the feature list in the
main README — if one changes, change the other.

```
A stylish, minimalist analog watchface for the Pebble Time 2 and Round 2.

Line Dash focuses on minimalistic, intuitive timekeeping. It is highly customizable and features a clean, beautiful analog watchface with curated typography for a functional and clutter-free time display.

TAILORED DESIGN
Carefully tuned scales and custom-rendered, antialiased bitmaps work together
to create a balanced, ultra-sharp analog dial.

HIGHLY CUSTOMIZABLE
Choose between 3 scale divisions (Quarters, Tenths, Classic), 3 hand styles,
4 numeral sizes, toggle the digital minute circle, and select a custom accent
color.

DATE & BATTERY ON DEMAND
A wrist shake slides in an overlay showing the localized date; a second shake
switches to an animated battery gauge. On the charger the gauge comes up by
itself and stays until you unplug.

SMART MOTION FILTER
Sustained motion like running or cycling is detected automatically, and the
pill stays hidden so nothing pops up while you move.

STRICTLY PRIVATE
Runs entirely on-device. No network requests, no companion service.

Free and open source.
```

## Release notes (1.0.0)

```
First release.
```

## Assets

- `screenshots/emery/` and `screenshots/gabbro/` — 4 each, at native
  resolution (200x228 and 260x260). At least one per supported platform is
  required, 5 per platform is the maximum. The gabbro shots are masked to the
  round display, alpha edge supersampled, so the corners do not sit as black
  squares on the listing.
  1. `1-dial` — the watchface itself
  2. `2-date` — date pill after a wrist shake
  3. `3-battery` — battery gauge after the second shake
  4. `4-accent` — accent color changed, to show the settings
- `art/banner-720x320.png` — marketing banner, required for apps, optional for
  watchfaces.
- `art/icon-144.png`, `art/icon-48.png` — the docs list icons as required, so
  have them ready even though a watchface never shows one on the watch.

`art/make_banner.py` regenerates the banner and icons; the banner embeds the
gabbro screenshot at 1:1, so refresh the screenshots first if the design
changes.

## Regenerating the screenshots

All shots are taken at **09:56** with the battery at **80 %**, on the default
settings: quarters scale, standard numerals, the long needle, no colon, red.
09:56 is the one time of day where three whole hour numbers stand clear of both
edges on both watches.

The emulator cannot be driven to a given time from outside — `pebble
emu-set-time` does not reach the watchface — so the clock is pinned in the
source for the duration of the run, along with the settings, because `pebble
send-app-message` silently drops zero values and half the settings are zeroes.
Back up the source outside the repository first and patch that copy each time,
or an interrupted run leaves the patches stacked on top of each other.

Two further quirks decide whether the shots come out at all:

- The emulator **dims its framebuffer** to a maximum value of 100 while the
  backlight is off. A button click raises it; a tap does not.
- The pill stays up for **five seconds**, and every `pebble` call takes over a
  second to start. Drive the watches one at a time, with the tap and the
  screendump next to each other, or the pill is gone before the shot is taken.

`pebble screenshot` is broken on emery; take the images through the QEMU
monitor instead:

```bash
port=$(ps auxww | grep "[q]emu-pebble" | grep emery | grep -o "monitor tcp::[0-9]*" | grep -o "[0-9]*$")
printf "screendump /absolute/path/shot.ppm\n" | nc -q1 localhost "$port"
```

The path has to be absolute — qemu resolves it against its own working
directory. Never send `quit` on that socket; it kills the emulator.
