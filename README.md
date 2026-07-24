# Line Dash for Pebble

A port of the [Line Dash](https://github.com/pagnotta/BangleApps/tree/master/apps/line_dash) Bangle.js app to Pebble OS, targeting the **Pebble Time 2** (`emery`) and **Pebble Round 2** (`gabbro`).

Because Pebble OS separates watchfaces (no touch input) from watchapps, Line Dash comes in two parts sharing one design language:

- [`watchface/`](watchface/) — the analog Line Dash clock: rotating hour scale, hand with the digital minute in the center circle, date pill on wrist shake, battery gauge on a second shake.
- `app/` *(planned)* — the gauge dashboards (steps/distance/trip, battery, heart rate on Time 2, timer), navigated with buttons and touch. Reachable from the watchface via Quick Launch.
- [`store/`](store/) — appstore listing material: screenshots per platform, banner, and the texts for a Rebble submission.

## Building

Requires the [Pebble SDK](https://developer.repebble.com/sdk/) (pebble-tool + SDK 4.17 or later).

```bash
cd watchface
pebble build
pebble install --emulator emery   # or: gabbro
```

## Gauges per platform

| Gauge | Time 2 (emery) | Round 2 (gabbro) |
| --- | :---: | :---: |
| Clock + timer | ✅ | ✅ |
| Steps / distance / trip | ✅ | ✅ |
| Battery | ✅ | ✅ |
| Heart rate | ✅ | — (no sensor) |
| Barometer / altimeter | — | — (no sensor on either) |

## Credits

- Original [Line Dash](https://github.com/pagnotta/BangleApps/tree/master/apps/line_dash) Bangle.js app by [pagnotta](https://github.com/pagnotta), based on the Line Clock face by Paul Spenke (deepDiverPaul).
- Platform scaling approach informed by the MIT-licensed [Chronology](https://github.com/arfct/chronology-watchface) watchface by Nicholas Jitkoff.

## License

[MIT](LICENSE)
