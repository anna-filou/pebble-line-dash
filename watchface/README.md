# Line Dash (watchface)

The analog Line Dash clock for Pebble Time 2 (`emery`) and Round 2 (`gabbro`): rotating hour scale, hand with the digital minute in the center circle, date pill on wrist shake.

See the [repository README](../README.md) for the project overview.

```bash
pebble build
pebble install --emulator emery   # or: gabbro
```

## Settings

Configured via [Clay](https://github.com/pebble-dev/clay) (`@rebble/clay`) from the phone app:

- **Minute circle** — show the digital minute in the circle riding on the hand (default on).
- **Full-length hand** — on: the hand runs across the whole dial; off (default): it ends in a fine needle tip past the hour marks.
- **Accent color** — color of the hand and the minute circle (default red).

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
