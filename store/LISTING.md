# Rebble appstore listing

Everything needed for a submission at <https://dev-portal.rebble.io/> (the old
`rebble.io/submit` is deprecated). Log in with a Rebble account, fill the form,
upload the `.pbw`.

## Fields

| Field | Value |
| --- | --- |
| App name | Line Dash |
| Type | Watchface |
| Category | — (watchfaces have none) |
| Website | https://github.com/pagnotta/pebble-line-dash |
| Source code | https://github.com/pagnotta/pebble-line-dash |
| Support email | leave empty |
| Binary | `watchface/build/watchface.pbw` (version 1.0.0) |

**Support email:** optional. Left empty, Rebble falls back to the developer
account's address, and that address is not shown on the listing either — a
public page like Fuzzy Analog's displays only the developer name and a source
link, no contact address. Bug reports come in through GitHub issues via the
source link. If the account address should stay out of it entirely, register
the Rebble account with a mailbox.org alias rather than the private address.

The repository is currently **private** — make it public before giving out
those two URLs, or leave both fields empty. With the repository private there
is no public bug tracker, which is the one argument for filling in a contact
address after all; an alias solves that too.

## Description

Max 1600 characters; this is 1237.

```
Line Dash puts the hour on a scale that rolls past a fixed hand, instead of
hands sweeping a static face. The current hour sits under the tip, the hours
ahead curve away — you read the time at a glance and see where the day is
heading.

- Rolling hour scale, ruled down to five minutes: thin bars told apart by
  length at the hour, half hour and ten minutes, dots in between
- The digital minute rides in a circle on the hand
- A wrist shake brings up a pill with the weekday and date, in the language
  the watch is set to
- Shake again and the pill turns into a battery gauge: the level sweeps in
  from the left, green above 50%, yellow above 20%, red below
- On the charger the gauge comes up by itself and stays, tracking the level as
  it climbs, with a bolt while charging
- Cycling and running are filtered out, so the pill stays down while you move
- Settings: fine or classic marks, hour numbers in three sizes, shake and
  battery page on/off, minute circle with or without its colon, three hand
  lengths, accent color

Drawn natively for the Pebble Time 2 and Round 2 displays — identical stroke
weights on both, with the round display showing more of the dial rather than a
magnified crop of it.

Free and open source.
```

## Release notes (1.0.0)

```
First release.
```

## Assets

- `screenshots/emery/` and `screenshots/gabbro/` — 4 each, at native
  resolution (200x228 and 260x260). At least one per supported platform is
  required, 5 per platform is the maximum.
  1. `1-dial` — the watchface itself
  2. `2-date` — date pill after a wrist shake
  3. `3-battery` — battery gauge after the second shake
  4. `4-accent` — accent color changed, to show the settings
- `art/banner-720x320.png` — marketing banner, optional for watchfaces.
- `art/icon-144.png`, `art/icon-48.png` — not required for watchfaces, kept
  for the repository and any later companion app.

`art/make_banner.py` regenerates the banner and icons; the banner embeds the
gabbro screenshot at 1:1, so refresh the screenshots first if the design
changes.

## Regenerating the screenshots

`store/../scratchpad` holds no state — the procedure is:

1. `pebble wipe` and `pebble kill`, so both emulators start on the default
   settings (the app remembers them otherwise).
2. Install, set the battery to 80%, and for each shot set the time to 10:09:30
   right before the screenshot.

Two emulator quirks make the order matter: `pebble emu-tap` resyncs the
emulator clock to the host, so the time has to be set *after* any taps, and
`pebble send-app-message` silently drops zero values, so settings can only be
switched on that way, never off.
