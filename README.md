# Line Dash

*A stylish, minimalist analog watchface for the Pebble Time 2 and Round 2.*

Line Dash focuses on minimalistic, intuitive timekeeping. It is highly customizable and features a clean, beautiful analog watchface with curated typography for a functional and clutter-free time display.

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

## Key Features

* **Highly Customizable:** Fine-tune the design through the settings
  menu: choose between 3 scale divisions (Quarters, Tenths, Classic), 3 hand styles, 4 numeral sizes, and a custom accent color.
* **On-Demand Date & Battery Pill:**   A wrist shake slides in an overlay showing the localized date; a second shake
  switches to an animated battery gauge.
* **Smart Charging Gauge:** When plugged in, the animated battery pill
  automatically slides into view. It remains on screen to track your current charge level with a color-coded bar.
* **Smart Motion Filter:** Automatically detects sustained motion (like running or cycling) and keeps the info pill hidden to prevent unwanted pop-ups during workouts.
* **Typographic Precision:** Numerals are built from custom-rendered,
  antialiased bitmaps rather than standard fonts, ensuring maximum sharpness on the e-paper display.
* **12/24-Hour Support:** The dial automatically adapts to your system
  preferences for 12- or 24-hour time display.
* **Highly Efficient:** To minimize battery drain, the native C engine actively culls off-screen geometry, calculating and drawing only the marks currently visible on the display.
* **Strictly Private:** Runs entirely on-device with no network requests or
  companion services.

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

---

## Installation

The easiest way to install Line Dash is via the Rebble app: simply open the app
and search for **Line Dash**.

Alternatively, you can download the latest `.pbw` file from the
[Releases](https://github.com/pagnotta/pebble-line-dash/releases) page and
sideload it using your phone.

## Building from Source

Line Dash is entirely open-source, targeting Emery and Gabbro. To build it
yourself, you will need the [Pebble SDK](https://developer.rebble.io/) (4.17).

1. Clone the repository:
   ```bash
   git clone https://github.com/pagnotta/pebble-line-dash.git
   ```
2. Navigate to the watchface directory:
   ```bash
   cd pebble-line-dash/watchface
   ```
3. Build the project:
   ```bash
   pebble build
   ```
4. Install it on your watch or emulator (e.g., Emery):
   ```bash
   pebble install --emulator emery
   ```

See the [technical notes](watchface/README.md) for how the dial is drawn and how
the settings work.

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE)
file for details.

<p align="center">
  <br>
  <a href="https://ko-fi.com/pagnotta34838"><img src="store/art/kofi-button.png" width="170" alt="Buy me a coffee at ko-fi.com"></a>
  <br>
  <sub>If it ended up on your wrist and you'd like to say thanks.</sub>
</p>
