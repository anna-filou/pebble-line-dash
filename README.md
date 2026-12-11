# Line Dash

*A stylish, minimalist analog watchface for the Pebble Time 2 and Round 2.*

Line Dash focuses on minimalistic, intuitive timekeeping. It is highly customizable and features a clean, beautiful analog watchface with curated typography for a functional and clutter-free time display.

<table align="center"><tr>
<td align="center" width="290">
  <img src="store/screenshots/emery/1-dial.png" width="185" alt="Line Dash on the Time 2"><br>
  <sub>Pebble Time 2</sub>
</td>
<td align="center" width="290">
  <img src="store/screenshots/gabbro/1-dial.png" width="240" alt="Line Dash on the Round 2"><br>
  <sub>Pebble Round 2</sub>
</td>
</tr></table>

## Key Features

* **Tailored Design:** Carefully tuned scales and custom-rendered, antialiased bitmaps work together to create a perfectly balanced, ultra-sharp analog dial.
* **Highly Customizable:** Choose between 3 scale divisions (Quarters, Tenths, Classic), 3 hand styles, 4 numeral sizes, show the minute in a circle on the hand or outside the scale, and select a custom accent color.
* **Date & Battery:** An optional band along the bottom edge shows the date
  (`THU 10`, `10 DEC`, `10.12`, `10/12` or `12/10`) and the battery, as an icon
  or a percentage.
* **12/24-Hour Support:** The dial automatically adapts to your system
  preferences for 12- or 24-hour time display.
* **Highly Efficient:** To minimize battery drain, the native C engine actively culls off-screen geometry, calculating and drawing only the marks currently visible on the display.

---

## Installation

Open the Pebble app on your phone and search the appstore for **Line Dash**.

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
