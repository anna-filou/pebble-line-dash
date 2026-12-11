/**
 * Line Dash — analog watchface for Pebble Time 2 (emery) and Round 2 (gabbro).
 *
 * A one-hand dial: the hand stands still and the hour scale rolls past it. The
 * scale sits on a circle whose center is C_RADIUS behind the screen center,
 * opposite the hand, so the visible arc is nearly straight. Design constants
 * are in reference units against a REF_H-tall screen and scaled at runtime, so
 * one set of numbers serves both displays.
 *
 * Optional fixed complications, the date and the battery, sit in a band along
 * the bottom edge, drawn over the dial.
 *
 * Sections: design constants, settings and state, geometry, type, dial,
 * complication band, services, and setup at the end.
 *
 * @author Patrick Heeren (pagnotta)
 * @license MIT
 */

#include <pebble.h>
#include <ctype.h>
#include <stdlib.h>
#include <locale.h>
#include "message_keys.auto.h"

// ==========================================================================
// Design constants, in reference units
// ==========================================================================

// s_scale maps this height onto the short display edge. gabbro uses a larger
// reference so that its 260 px render at emery's scale rather than 30 % larger:
// stroke weights match on both, and the bigger display shows more of the dial
// instead of a magnified crop of it.
#if PBL_DISPLAY_WIDTH == 260
#define REF_H 229.0f
#else
#define REF_H 176.0f
#endif
// --- Dial ---
#define C_RADIUS 180.0f     // offset of the scale rotation center
#define C_HOUR_LEN 24.0f    // full-hour mark, all three scales
#define C_HOUR_SLEN 17.0f   // half-hour mark, all three scales
#define C_HOUR_W 6.5f       // tick width
#define C_HAND_W 6.0f       // needle hand width
#define C_HAND_FULL_W 8.0f  // full-length hand width (reads thinner on e-paper, so heavier)
#define C_NUM_SIZE 22.0f    // minute circle radius

// The ruled scales draw their subdivisions as thin bars. All three scales
// share the hour and half-hour lengths above and differ only in what sits
// between them. Length alone cannot rank the hour and half hour here, so on
// these scales both also take the needle's weight and square ends.
#define C_FINE_W 3.0f          // subdivision bar width
#define C_FINE_HOUR_W 6.0f     // hour and half hour, at the needle weight
#define C_FINE_TEN_LEN 10.0f   // 10-minute bar, tenths scale
#define C_QUARTER_LEN 13.0f    // quarter past and to, quarters scale
#define C_FIVE_LEN 6.0f        // 5-minute bar, quarters scale

// The tenths scale marks five minutes with a dot rather than a bar: a fifth
// bar length would have to be a hairline, finer than the display resolves
// cleanly. A dot stays small while keeping the full stroke weight.
#define C_DOT5_W 3.0f          // 5-minute dot, tenths scale only

// --- Minute outside the scale ---
#define C_OUT_GAP 4.0f   // outer end of the marks to the nearest ink of the minute
#define OUT_KNOCK 3      // black margin knocked out around the digits, px
#define OUT_EDGE 3       // closest the ink may come to the screen edge or band, px

// --- Complication band ---
// In pixels: the band holds one line of the 18 px face on either display.
// The round display narrows quickly towards the bottom, so its band is taller
// and the line sits in its upper part, where the chord is still wide enough.
#define BAND_H PBL_IF_ROUND_ELSE(42, 30)
#define BAND_LINE_Y PBL_IF_ROUND_ELSE(15, 15)  // band top to the middle of the line
#define BAND_TEXT_DY 12   // drawing box top to the cap middle of the 18 px face
#define BAND_SIDE 8       // side margin on the rectangular display
#define BAND_GAP 14       // date to battery on the round display, centred together
#define BATT_W 24         // battery glyph body
#define BATT_H 12

// Element radii relative to C_RADIUS. Each offset fixes that element's place
// on screen, which leaves C_RADIUS alone in control of the curvature: a smaller
// radius curves the scale more sharply and brings more hours into view.
#define C_MARK_MID (C_RADIUS + 62.0f)  // scale circle the marks hang from
#define C_NUM_GAP 10.0f                // radial gap from the number to the tick
#define R_MINC (C_RADIUS - 54.0f)      // minute circle radius
#define R_TICK_INNER (C_MARK_MID - C_HOUR_LEN)  // inner end of the hour mark
#define C_HAND_CLEAR 15.0f             // hand tip reach past the scale line
#define C_HAND_TIP_BACK 4.5f           // short hand stops this far inside it

// ==========================================================================
// Settings and state
// ==========================================================================

#define PERSIST_KEY_HAND_FULL 1
#define PERSIST_KEY_ACCENT 2
#define PERSIST_KEY_SHOW_MINUTE 3  // no longer written; read to migrate to MINUTE_STYLE
#define PERSIST_KEY_PILL_BATTERY 4  // retired with the date pill; do not reuse
#define PERSIST_KEY_FINE_TICKS 5   // no longer written; read to migrate to SCALE_STYLE
#define PERSIST_KEY_SHAKE_PILL 6    // retired with the date pill; do not reuse
#define PERSIST_KEY_MINUTE_COLON 7
#define PERSIST_KEY_HAND_MODE 8
#define PERSIST_KEY_HOUR_SIZE 10  // no longer written; read to migrate to HOUR_SIZE_4
#define PERSIST_KEY_HOUR_SIZE_4 12
#define PERSIST_KEY_SCALE_STYLE 11
#define PERSIST_KEY_DATE_FORMAT 13
#define PERSIST_KEY_BATTERY 14
#define PERSIST_KEY_MINUTE_STYLE 15  // replaces SHOW_MINUTE, which it migrates from

static Window *s_window;
static Layer *s_dial_layer, *s_band_layer;
static GFont s_band_font;

// Hand shapes. 0 and 1 are what PERSIST_KEY_HAND_FULL held as a boolean, so
// that key migrates by being read as this enum.
typedef enum {
  HAND_NEEDLE = 0,  // fine tip reaching past the marks
  HAND_FULL = 1,    // bar across the whole dial
  HAND_SCALE = 2,   // tip stopping short of the scale circle
} HandMode;
static uint8_t s_hand_mode;
// Hour number sizes, one per bitmap cut and numbered to match the index into
// s_hour_cuts. The two upper sizes stand where the minute circle is, so
// prv_minute_visible() drops it for them.
typedef enum {
  HOUR_STD = 0,     // 24 px digits
  HOUR_LARGE = 1,   // 34 px, the largest that clears the minute circle
  HOUR_LARGER = 2,  // 42 px, no minute circle
  HOUR_HUGE = 3,    // 56 px, no minute circle
} HourSize;
// Where the minute goes. 1 and 0 are what PERSIST_KEY_SHOW_MINUTE held as a
// boolean, so that key migrates by being read as this enum.
typedef enum {
  MINUTE_OFF = 0,
  MINUTE_CIRCLE = 1,   // in the ring riding on the hand
  MINUTE_OUTSIDE = 2,  // upright, on the hand's line beyond the marks
} MinuteStyle;
static uint8_t s_minute_style;
// Date in the band. Numbered as the settings page sends them.
typedef enum {
  DATE_OFF = 0,
  DATE_DOT = 1,       // 10.12
  DATE_SLASH = 2,     // 10/12
  DATE_US = 3,        // 12/10
  DATE_WDAY = 4,      // THU 10
  DATE_MONTH = 5,     // 10 DEC
} DateFormat;
static uint8_t s_date_format;
typedef enum {
  BATT_OFF = 0,
  BATT_ICON = 1,      // outline with a level in traffic-light colours
  BATT_PERCENT = 2,   // 70%
} BatteryStyle;
static uint8_t s_battery;
static bool s_minute_colon; // prefix the minute with a colon, smaller type
static uint8_t s_hour_size; // HourSize: which hour cut is in use
// Three complete scales rather than two switches to combine. 0 and 1 match the
// boolean in PERSIST_KEY_FINE_TICKS, which migrates by being read as this enum.
typedef enum {
  SCALE_CLASSIC = 0,   // round-ended marks, a dot at ten minutes, nothing below
  SCALE_TENTHS = 1,    // square bars, 60 / 30 / 10, a dot at five
  SCALE_QUARTERS = 2,  // square bars, 60 / 30 / 15 / 5, all strokes
} ScaleStyle;
static uint8_t s_scale_style;
static GColor s_accent;      // hand and minute circle color

static int16_t s_w, s_h;
static float s_scale;
static float s_angle;       // hour hand angle in degrees
static GPoint s_rotc;       // scale rotation center for the current angle

// Full-length hand polygon in scaled screen units, rotated via GPath
static GPoint s_hand_points[4];
static GPath *s_hand_path;

// Square-ended scale bar, rewritten per mark and drawn through this one path
static GPoint s_bar_points[4];
static GPath *s_bar_path;

// The single time reading a frame is built from — hand angle, hours, minute
// and date all come out of this, so a frame cannot straddle a minute boundary.
// Refreshed on every tick and once at startup.
static struct tm s_now;

// ==========================================================================
// Geometry
// ==========================================================================

static void prv_update_time(void) {
  time_t t = time(NULL);
  s_now = *localtime(&t);
  s_angle = 30.0f * (s_now.tm_hour % 12) + s_now.tm_min / 2.0f;
}

// Rotates a point in reference units around the scale center, in screen pixels.
static GPoint prv_rot(float px, float py, float deg) {
  int32_t ta = DEG_TO_TRIGANGLE(deg);
  float sv = (float)sin_lookup(ta) / TRIG_MAX_RATIO;
  float cv = (float)cos_lookup(ta) / TRIG_MAX_RATIO;
  float x = px * s_scale, y = py * s_scale;
  return GPoint(s_rotc.x + (int16_t)(x * cv - y * sv),
                s_rotc.y + (int16_t)(x * sv + y * cv));
}

static void prv_set_rotc(void) {
  int32_t ta = DEG_TO_TRIGANGLE(s_angle);
  float r = C_RADIUS * s_scale;
  s_rotc = GPoint(s_w / 2 - (int16_t)(r * sin_lookup(ta) / TRIG_MAX_RATIO),
                  s_h / 2 + (int16_t)(r * cos_lookup(ta) / TRIG_MAX_RATIO));
}

// ==========================================================================
// Type
// ==========================================================================

// The dial numbers are blitted from bitmaps rather than set from a font, which
// is what makes them antialiased: the font pipeline rasters glyphs to one bit
// per pixel, while a bitmap carries the four levels the display can show.
//
// Six tables describe each cut: advance width, the two side bearings, the drop
// below the shared cap line, and the box width and height. There is no
// kerning, so the ink extent of a string follows from these alone. The
// bearings are signed.
//
// Generated by tools/make_digit_bitmaps.py — re-run it rather than editing.
// 34 ppem, digits 26 px tall
static const uint8_t s_b_adv34[10] = {21, 16, 21, 20, 21, 20, 21, 19, 20, 21};
static const int8_t s_b_lsb34[10] = {1, 2, 0, 1, 0, 1, 1, 1, 1, 1};
static const int8_t s_b_rsb34[10] = {1, 3, 2, 1, 0, 1, 1, 0, 2, 1};
static const uint8_t s_b_top34[10] = {0, 0, 0, 0, 1, 1, 1, 1, 0, 0};
static const uint8_t s_b_w34[10] = {19, 11, 19, 18, 21, 18, 19, 18, 17, 19};
static const uint8_t s_b_h34[10] = {26, 25, 25, 26, 24, 25, 25, 24, 26, 25};
#define BMP_CAP_34 24  // flat cap height, the optical band
#define BMP_MID_34 13   // top line down to the middle of it
// Ink mass of each digit, and the middle of that mass measured from the pen
// position in eighths of a pixel.
static const uint16_t s_b_mass34[10] = {656, 346, 597, 557, 531, 607, 595, 444, 668, 595};
static const int16_t s_b_cen34[10] = {85, 74, 87, 90, 96, 89, 83, 79, 79, 83};
// Reach towards the mark, by hour and then by digit, in pixels.
static const int8_t s_b_sup34[12][10] = {
  {  12,   12,   12,   12,   12,   12,   12,   12,   12,   12},  // 12 o'clock
  {  18,   16,   18,   18,   18,   20,   18,   20,   17,   18},  // 1 o'clock
  {  20,   16,   20,   19,   20,   22,   20,   22,   19,   20},  // 2 o'clock
  {  20,   12,   19,   18,   20,   19,   19,   19,   18,   19},  // 3 o'clock
  {  20,   16,   22,   20,   21,   20,   20,   13,   20,   16},  // 4 o'clock
  {  18,   16,   20,   18,   18,   18,   18,   14,   17,   15},  // 5 o'clock
  {  12,   12,   12,   12,   12,   12,   12,   12,   12,   12},  // 6 o'clock
  {   7,    6,   10,    8,    6,    8,    7,    9,    8,    8},  // 7 o'clock
  {   2,   -1,    5,    2,    3,    3,    2,    3,    2,    2},  // 8 o'clock
  {  -1,   -3,   -1,   -2,   -1,   -2,   -2,   -1,   -2,   -2},  // 9 o'clock
  {   2,    2,    2,    2,   -4,    1,   -2,    5,    2,    2},  // 10 o'clock
  {   7,    8,    7,    7,    3,    7,    5,   10,    7,    7},  // 11 o'clock
};
// 48 ppem, digits 36 px tall
static const uint8_t s_b_adv48[10] = {30, 23, 29, 28, 30, 29, 29, 27, 28, 29};
static const int8_t s_b_lsb48[10] = {1, 3, 0, 2, 0, 1, 2, 1, 2, 2};
static const int8_t s_b_rsb48[10] = {1, 6, 2, 2, 1, 2, 1, 0, 2, 1};
static const uint8_t s_b_top48[10] = {0, 0, 0, 0, 1, 1, 1, 1, 0, 0};
static const uint8_t s_b_w48[10] = {28, 14, 27, 24, 29, 26, 26, 26, 24, 26};
static const uint8_t s_b_h48[10] = {36, 35, 35, 36, 34, 35, 35, 34, 36, 35};
#define BMP_CAP_48 34  // flat cap height, the optical band
#define BMP_MID_48 18   // top line down to the middle of it
// Ink mass of each digit, and the middle of that mass measured from the pen
// position in eighths of a pixel.
static const uint16_t s_b_mass48[10] = {1314, 697, 1199, 1108, 1099, 1212, 1185, 898, 1338, 1184};
static const int16_t s_b_cen48[10] = {120, 104, 123, 128, 137, 126, 118, 110, 111, 118};
// Reach towards the mark, by hour and then by digit, in pixels.
static const int8_t s_b_sup48[12][10] = {
  {  18,   17,   18,   18,   17,   17,   17,   17,   18,   18},  // 12 o'clock
  {  25,   23,   25,   25,   26,   28,   26,   28,   24,   25},  // 1 o'clock
  {  28,   23,   28,   27,   28,   31,   28,   31,   27,   29},  // 2 o'clock
  {  28,   17,   27,   26,   29,   27,   27,   26,   25,   27},  // 3 o'clock
  {  28,   23,   32,   28,   30,   28,   29,   18,   27,   23},  // 4 o'clock
  {  25,   23,   28,   25,   26,   25,   25,   20,   24,   22},  // 5 o'clock
  {  18,   17,   17,   18,   17,   18,   18,   17,   18,   17},  // 6 o'clock
  {  10,    9,   14,   10,    8,   11,   10,   12,   10,   11},  // 7 o'clock
  {   2,   -1,    8,    3,    3,    4,    3,    4,    3,    2},  // 8 o'clock
  {  -2,   -4,   -1,   -3,   -2,   -2,   -2,   -1,   -3,   -2},  // 9 o'clock
  {   2,    4,    3,    2,   -6,    1,   -3,    8,    3,    3},  // 10 o'clock
  {  10,   11,   10,   10,    5,   10,    7,   14,   10,   10},  // 11 o'clock
};
// 60 ppem, digits 44 px tall
static const uint8_t s_b_adv60[10] = {38, 28, 36, 35, 38, 36, 37, 33, 35, 37};
static const int8_t s_b_lsb60[10] = {2, 4, 1, 3, 1, 2, 3, 1, 3, 3};
static const int8_t s_b_rsb60[10] = {2, 6, 2, 2, 2, 2, 3, -1, 3, 3};
static const uint8_t s_b_top60[10] = {0, 0, 0, 0, 1, 1, 1, 1, 0, 0};
static const uint8_t s_b_w60[10] = {34, 18, 33, 30, 35, 32, 31, 33, 29, 31};
static const uint8_t s_b_h60[10] = {44, 43, 43, 44, 42, 43, 43, 42, 44, 43};
#define BMP_CAP_60 42  // flat cap height, the optical band
#define BMP_MID_60 22   // top line down to the middle of it
// Ink mass of each digit, and the middle of that mass measured from the pen
// position in eighths of a pixel.
static const uint16_t s_b_mass60[10] = {2034, 1071, 1849, 1717, 1682, 1877, 1823, 1388, 2076, 1821};
static const int16_t s_b_cen60[10] = {150, 130, 154, 160, 169, 158, 147, 138, 139, 147};
// Reach towards the mark, by hour and then by digit, in pixels.
static const int8_t s_b_sup60[12][10] = {
  {  22,   21,   22,   22,   21,   21,   21,   21,   22,   22},  // 12 o'clock
  {  31,   29,   31,   30,   33,   35,   32,   35,   30,   31},  // 1 o'clock
  {  35,   29,   35,   34,   36,   39,   35,   39,   33,   35},  // 2 o'clock
  {  35,   21,   33,   32,   36,   33,   34,   33,   31,   34},  // 3 o'clock
  {  35,   29,   39,   35,   38,   35,   35,   22,   34,   28},  // 4 o'clock
  {  31,   29,   35,   31,   33,   31,   31,   25,   30,   27},  // 5 o'clock
  {  22,   21,   21,   22,   21,   22,   22,   21,   22,   21},  // 6 o'clock
  {  12,   11,   17,   13,   11,   13,   12,   15,   13,   14},  // 7 o'clock
  {   2,   -2,    9,    4,    6,    6,    4,    5,    4,    4},  // 8 o'clock
  {  -2,   -4,   -2,   -3,   -1,   -2,   -3,   -2,   -3,   -3},  // 9 o'clock
  {   2,    5,    3,    3,   -7,    1,   -3,    9,    3,    4},  // 10 o'clock
  {  12,   13,   12,   12,    6,   13,    8,   17,   13,   12},  // 11 o'clock
};
// 80 ppem, digits 59 px tall
static const uint8_t s_b_adv80[10] = {50, 38, 48, 46, 50, 48, 49, 44, 46, 49};
static const int8_t s_b_lsb80[10] = {3, 6, 1, 4, 1, 2, 4, 2, 4, 4};
static const int8_t s_b_rsb80[10] = {3, 9, 3, 3, 2, 3, 3, -1, 4, 3};
static const uint8_t s_b_top80[10] = {1, 1, 1, 1, 2, 2, 2, 2, 0, 0};
static const uint8_t s_b_w80[10] = {44, 23, 44, 39, 47, 43, 42, 43, 38, 42};
static const uint8_t s_b_h80[10] = {58, 57, 57, 58, 56, 57, 57, 56, 59, 58};
#define BMP_CAP_80 56  // flat cap height, the optical band
#define BMP_MID_80 30   // top line down to the middle of it
// Ink mass of each digit, and the middle of that mass measured from the pen
// position in eighths of a pixel.
static const uint16_t s_b_mass80[10] = {3614, 1900, 3266, 3054, 3002, 3333, 3244, 2476, 3679, 3246};
static const int16_t s_b_cen80[10] = {200, 174, 205, 212, 226, 210, 197, 184, 185, 196};
// Reach towards the mark, by hour and then by digit, in pixels.
static const int8_t s_b_sup80[12][10] = {
  {  29,   29,   29,   29,   28,   28,   28,   28,   29,   29},  // 12 o'clock
  {  41,   39,   41,   40,   44,   46,   43,   46,   40,   41},  // 1 o'clock
  {  46,   39,   46,   45,   48,   52,   47,   52,   44,   47},  // 2 o'clock
  {  47,   28,   44,   43,   48,   45,   45,   44,   42,   45},  // 3 o'clock
  {  46,   38,   52,   46,   50,   47,   47,   30,   45,   38},  // 4 o'clock
  {  41,   38,   46,   41,   44,   41,   41,   33,   40,   36},  // 5 o'clock
  {  29,   28,   28,   29,   28,   29,   29,   28,   29,   28},  // 6 o'clock
  {  16,   15,   23,   17,   14,   18,   17,   21,   17,   19},  // 7 o'clock
  {   3,   -2,   12,    5,    7,    7,    4,    8,    5,    4},  // 8 o'clock
  {  -3,   -6,   -2,   -4,   -2,   -3,   -4,   -2,   -4,   -4},  // 9 o'clock
  {   3,    7,    4,    3,  -10,    1,   -5,   12,    4,    4},  // 10 o'clock
  {  16,   18,   16,   16,    8,   17,   11,   23,   17,   17},  // 11 o'clock
};

// Cuts for the minute in the circle. Index 10 of the 25 ppem set is the colon,
// which hangs well below the cap line the digits share.
// 25 ppem, digits 20 px tall, index 10 is the colon
static const uint8_t s_m_adv25[11] = {16, 12, 15, 14, 16, 15, 15, 14, 14, 15, 8};
static const int8_t s_m_lsb25[11] = {1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 2};
static const int8_t s_m_rsb25[11] = {1, 3, 1, 0, 1, 1, 0, 0, 0, 0, 2};
static const uint8_t s_m_top25[11] = {0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 6};
static const uint8_t s_m_w25[11] = {14, 8, 14, 13, 15, 14, 14, 14, 13, 14, 4};
static const uint8_t s_m_h25[11] = {20, 19, 19, 20, 18, 19, 19, 18, 20, 19, 14};
#define BMP_CAP_25 18  // flat cap height, the optical band
#define BMP_MID_25 10   // top line down to the middle of it
// 30 ppem, digits 23 px tall
static const uint8_t s_m_adv30[10] = {19, 14, 18, 17, 19, 18, 18, 17, 17, 18};
static const int8_t s_m_lsb30[10] = {1, 2, 0, 1, 0, 1, 1, 0, 1, 1};
static const int8_t s_m_rsb30[10] = {1, 3, 1, 0, 1, 1, 1, 0, 1, 1};
static const uint8_t s_m_top30[10] = {0, 0, 0, 0, 1, 1, 1, 1, 0, 0};
static const uint8_t s_m_w30[10] = {17, 9, 17, 16, 18, 16, 16, 17, 15, 16};
static const uint8_t s_m_h30[10] = {23, 22, 22, 23, 21, 22, 22, 21, 23, 22};
#define BMP_CAP_30 21  // flat cap height, the optical band
#define BMP_MID_30 11   // top line down to the middle of it
// Deliberate one-pixel offset, not a rounding error: leave it in. Geometrically
// the minute is centered in its circle and still reads as sitting low, which is
// what centering inside a closed shape does to the eye. The hour numbers get no
// such lift, having no shape around them to be judged against.
#define MIN_OPTICAL_LIFT 1

static GBitmap *s_digit_bmp[10];
static GBitmap *s_min_bmp[11];

// One cut gathered into a single value. The drawing routines take a Cut and
// never learn which one it is, so the hours and the minute share the same code
// and a further size is one more row in a table.
typedef struct {
  const uint8_t *adv, *top, *w, *h;
  const int8_t *lsb, *rsb;
  uint8_t cap;  // flat cap height, the optical band
  uint8_t mid;  // top line down to the middle of that band
  // Reach of each glyph towards each of the twelve hour marks. NULL on the
  // minute, which sits in its circle rather than against a mark.
  const int8_t (*sup)[10];
  // Ink mass of each glyph and the middle of that mass, in eighths of a pixel
  // from the pen. Set only where a number stands free against a mark; see
  // prv_run_pen() for why the minute goes without.
  const uint16_t *mass;
  const int16_t *cen;
} Cut;

// Indexed by HourSize, which is numbered to match.
static const Cut s_hour_cuts[4] = {
  {s_b_adv34, s_b_top34, s_b_w34, s_b_h34, s_b_lsb34, s_b_rsb34, BMP_CAP_34, BMP_MID_34, s_b_sup34,
   s_b_mass34, s_b_cen34},
  {s_b_adv48, s_b_top48, s_b_w48, s_b_h48, s_b_lsb48, s_b_rsb48, BMP_CAP_48, BMP_MID_48, s_b_sup48,
   s_b_mass48, s_b_cen48},
  {s_b_adv60, s_b_top60, s_b_w60, s_b_h60, s_b_lsb60, s_b_rsb60, BMP_CAP_60, BMP_MID_60, s_b_sup60,
   s_b_mass60, s_b_cen60},
  {s_b_adv80, s_b_top80, s_b_w80, s_b_h80, s_b_lsb80, s_b_rsb80, BMP_CAP_80, BMP_MID_80, s_b_sup80,
   s_b_mass80, s_b_cen80},
};
// Index 0 is the cut with the colon, index 1 the one without.
static const Cut s_min_cuts[2] = {
  {s_m_adv25, s_m_top25, s_m_w25, s_m_h25, s_m_lsb25, s_m_rsb25, BMP_CAP_25, BMP_MID_25, NULL, NULL, NULL},
  {s_m_adv30, s_m_top30, s_m_w30, s_m_h30, s_m_lsb30, s_m_rsb30, BMP_CAP_30, BMP_MID_30, NULL, NULL, NULL},
};
// The cuts in use, so the drawing code stays free of the settings
static const Cut *s_hcut = &s_hour_cuts[0];
static const Cut *s_mcut = &s_min_cuts[0];

// Digit images by cut and then by digit. Resource ids are macros, so they have
// to be spelled out.
static const uint32_t s_digit_res[4][10] = {
  {RESOURCE_ID_IMAGE_DIGIT_34_0, RESOURCE_ID_IMAGE_DIGIT_34_1,
   RESOURCE_ID_IMAGE_DIGIT_34_2, RESOURCE_ID_IMAGE_DIGIT_34_3,
   RESOURCE_ID_IMAGE_DIGIT_34_4, RESOURCE_ID_IMAGE_DIGIT_34_5,
   RESOURCE_ID_IMAGE_DIGIT_34_6, RESOURCE_ID_IMAGE_DIGIT_34_7,
   RESOURCE_ID_IMAGE_DIGIT_34_8, RESOURCE_ID_IMAGE_DIGIT_34_9},
  {RESOURCE_ID_IMAGE_DIGIT_48_0, RESOURCE_ID_IMAGE_DIGIT_48_1,
   RESOURCE_ID_IMAGE_DIGIT_48_2, RESOURCE_ID_IMAGE_DIGIT_48_3,
   RESOURCE_ID_IMAGE_DIGIT_48_4, RESOURCE_ID_IMAGE_DIGIT_48_5,
   RESOURCE_ID_IMAGE_DIGIT_48_6, RESOURCE_ID_IMAGE_DIGIT_48_7,
   RESOURCE_ID_IMAGE_DIGIT_48_8, RESOURCE_ID_IMAGE_DIGIT_48_9},
  {RESOURCE_ID_IMAGE_DIGIT_60_0, RESOURCE_ID_IMAGE_DIGIT_60_1,
   RESOURCE_ID_IMAGE_DIGIT_60_2, RESOURCE_ID_IMAGE_DIGIT_60_3,
   RESOURCE_ID_IMAGE_DIGIT_60_4, RESOURCE_ID_IMAGE_DIGIT_60_5,
   RESOURCE_ID_IMAGE_DIGIT_60_6, RESOURCE_ID_IMAGE_DIGIT_60_7,
   RESOURCE_ID_IMAGE_DIGIT_60_8, RESOURCE_ID_IMAGE_DIGIT_60_9},
  {RESOURCE_ID_IMAGE_DIGIT_80_0, RESOURCE_ID_IMAGE_DIGIT_80_1,
   RESOURCE_ID_IMAGE_DIGIT_80_2, RESOURCE_ID_IMAGE_DIGIT_80_3,
   RESOURCE_ID_IMAGE_DIGIT_80_4, RESOURCE_ID_IMAGE_DIGIT_80_5,
   RESOURCE_ID_IMAGE_DIGIT_80_6, RESOURCE_ID_IMAGE_DIGIT_80_7,
   RESOURCE_ID_IMAGE_DIGIT_80_8, RESOURCE_ID_IMAGE_DIGIT_80_9},
};

/**
 * Puts the chosen hour cut in place: its ten images and their metrics. Only one
 * cut is ever resident, the largest costing about 6 KB of heap.
 *
 * The sizes stop where they do because an hour number grows sideways as well as
 * inwards and shares its angle with the minute circle near the top of the hour.
 * HOUR_LARGE is the largest that clears the circle on both 12- and 24-hour
 * dials; the sizes above it drop the circle and are limited by the neighbouring
 * hour instead. Changing a cut size means re-checking both clearances over
 * every hour and minute, in screen coordinates — ink boxes are axis-aligned, so
 * the gap between two of them changes as the scale rotates.
 */
static void prv_apply_hour_cut(void) {
  // Out-of-range settings fall back to the smallest cut rather than indexing
  // past the table.
  unsigned cut = s_hour_size <= HOUR_HUGE ? s_hour_size : HOUR_STD;
  s_hcut = &s_hour_cuts[cut];
  for (unsigned d = 0; d < 10; d++) {
    gbitmap_destroy(s_digit_bmp[d]);  // NULL on the first call, which is allowed
    s_digit_bmp[d] = gbitmap_create_with_resource(s_digit_res[cut][d]);
  }
}

static const uint32_t s_min_res[2][11] = {
  {RESOURCE_ID_IMAGE_DIGIT_25_0, RESOURCE_ID_IMAGE_DIGIT_25_1,
   RESOURCE_ID_IMAGE_DIGIT_25_2, RESOURCE_ID_IMAGE_DIGIT_25_3,
   RESOURCE_ID_IMAGE_DIGIT_25_4, RESOURCE_ID_IMAGE_DIGIT_25_5,
   RESOURCE_ID_IMAGE_DIGIT_25_6, RESOURCE_ID_IMAGE_DIGIT_25_7,
   RESOURCE_ID_IMAGE_DIGIT_25_8, RESOURCE_ID_IMAGE_DIGIT_25_9,
   RESOURCE_ID_IMAGE_DIGIT_25_10},
  {RESOURCE_ID_IMAGE_DIGIT_30_0, RESOURCE_ID_IMAGE_DIGIT_30_1,
   RESOURCE_ID_IMAGE_DIGIT_30_2, RESOURCE_ID_IMAGE_DIGIT_30_3,
   RESOURCE_ID_IMAGE_DIGIT_30_4, RESOURCE_ID_IMAGE_DIGIT_30_5,
   RESOURCE_ID_IMAGE_DIGIT_30_6, RESOURCE_ID_IMAGE_DIGIT_30_7,
   RESOURCE_ID_IMAGE_DIGIT_30_8, RESOURCE_ID_IMAGE_DIGIT_30_9, 0},
};

// The colon setting picks the cut and with it the number of resident images:
// eleven with the colon, ten without. The unused slot stays NULL.
static void prv_apply_minute_cut(void) {
  unsigned cut = s_minute_colon ? 0 : 1;
  unsigned n = s_minute_colon ? 11 : 10;
  s_mcut = &s_min_cuts[cut];
  for (unsigned d = 0; d < 11; d++) {
    gbitmap_destroy(s_min_bmp[d]);
    s_min_bmp[d] = d < n ? gbitmap_create_with_resource(s_min_res[cut][d]) : NULL;
  }
}

// Ink edges of a run of glyphs, measured from the pen position.
static void prv_run_ink(const Cut *cut, const uint8_t *ix, unsigned n,
                        int16_t *ink_l, int16_t *ink_r) {
  int16_t adv = 0;
  for (unsigned i = 0; i < n; i++) {
    adv += cut->adv[ix[i]];
  }
  *ink_l = cut->lsb[ix[0]];
  *ink_r = adv - cut->rsb[ix[n - 1]];
}

/**
 * Pen offset from the anchor, so that the run comes out centred on it.
 *
 * Two rules, because two situations. A number standing free beside a mark is
 * centred on its **ink mass**: a "1" carries nearly all of its ink in the stem,
 * right of the middle of its box, and centring the box leaves the stem beside
 * the mark instead of on it. A number inside a closed shape is centred on its
 * **ink box** instead, because there the eye reads the air either side of the
 * digits rather than their weight — measured on the two worst minutes, mass
 * centring left the ring three pixels fuller on one side than the other, where
 * the box keeps it even to within one.
 *
 * A run of odd ink width cannot sit centred on the pixel grid either way, so
 * the half pixel has to fall on the same side as whatever the run is centred
 * against. A mark or a circle is drawn from a point that names a pixel, which
 * puts its own middle half a pixel to the right of it; truncating here does the
 * same for the run.
 */
static int16_t prv_run_pen(const Cut *cut, const uint8_t *ix, unsigned n) {
  if (cut->cen) {
    uint32_t m = 0;
    float sx = 0.0f;
    int16_t p = 0;
    for (unsigned i = 0; i < n; i++) {
      uint8_t d = ix[i];
      m += cut->mass[d];
      sx += cut->mass[d] * (p + cut->cen[d] / 8.0f);
      p += cut->adv[d];
    }
    return -(int16_t)(sx / m);
  }
  int16_t ink_l, ink_r;
  prv_run_ink(cut, ix, n, &ink_l, &ink_r);
  return -(int16_t)((ink_l + ink_r) / 2.0f);
}

/**
 * Blits a run of glyphs centred on `center` and raised by `lift` pixels. What
 * sits on the anchor is the ink, not the advance width: centering the latter
 * would put an asymmetric digit a pixel and a half off. The cap line sits
 * cut->mid above the anchor and each glyph hangs from it by its own offset, so
 * the round digits keep their overshoot.
 */
static void prv_blit_run(GContext *ctx, const Cut *cut, GBitmap *const *bmp,
                         const uint8_t *ix, unsigned n, GPoint center,
                         int16_t lift) {
  int16_t pen = center.x + prv_run_pen(cut, ix, n);
  int16_t cap = center.y - cut->mid - lift;
  graphics_context_set_compositing_mode(ctx, GCompOpSet);
  for (unsigned i = 0; i < n; i++) {
    uint8_t d = ix[i];
    graphics_draw_bitmap_in_rect(
        ctx, bmp[d], GRect(pen + cut->lsb[d], cap + cut->top[d],
                           cut->w[d], cut->h[d]));
    pen += cut->adv[d];
  }
}

// ==========================================================================
// Dial
// ==========================================================================

// The two upper hour sizes occupy the space the circle needs, so they suppress
// it. The setting is left alone, so the circle returns with a smaller size.
// The minute outside the scale is clear of the hour numbers at every size.
static bool prv_minute_visible(void) {
  return s_minute_style == MINUTE_OUTSIDE
      || (s_minute_style == MINUTE_CIRCLE && s_hour_size < HOUR_LARGER);
}

static bool prv_band_visible(void) {
  return s_date_format != DATE_OFF || s_battery != BATT_OFF;
}

// Glyph indices of the minute, with the colon in front if it is set. The colon
// is index 10 of its cut. Returns the number of glyphs.
static unsigned prv_minute_run(uint8_t ix[3]) {
  unsigned n = 0;
  if (s_minute_colon) {
    ix[n++] = 10;
  }
  ix[n++] = s_now.tm_min / 10;
  ix[n++] = s_now.tm_min % 10;
  return n;
}

// Where the needle ends. The short tip stops C_HAND_TIP_BACK inside the scale
// circle rather than on it, so the outer end of the mark it stands on stays
// visible and the hand indicates that mark instead of covering it.
static float prv_hand_tip(void) {
  return s_hand_mode == HAND_SCALE
      ? C_MARK_MID - C_HAND_TIP_BACK
      : C_MARK_MID + C_HAND_CLEAR;
}

/**
 * Horizontal part of the direction each hour number faces, indexed by hour. The
 * vertical part is already contained in the reach tables.
 */
static const float s_hour_dir_x[12] = {
  0.0f, 0.5f, 0.8660254f, 1.0f, 0.8660254f, 0.5f,
  0.0f, -0.5f, -0.8660254f, -1.0f, -0.8660254f, -0.5f,
};

/**
 * Radius that leaves a constant gap C_NUM_GAP between the ink of an hour number
 * and the inner end of its mark. A fixed radius would make the gap depend on
 * the digits and the angle, so the reach of the number towards its mark is
 * subtracted from it.
 *
 * That reach is measured on the ink, per glyph and per mark, by
 * make_digit_bitmaps.py. Estimating it from the bounding box instead costs
 * accuracy where the box is not full: a "7" leaves its bottom left empty, and
 * at five o'clock that is the corner facing the mark, which held the number
 * more than two units short of the gap it was supposed to keep.
 *
 * Shifting a glyph along the pen line adds the shift projected onto the
 * direction, so the reach of a run is the largest of its glyphs'.
 */
static float prv_num_radius(unsigned hour, const uint8_t *ix, unsigned n) {
  float ux = s_hour_dir_x[hour];
  // The same pen the blit will use, so the reach is measured where the ink
  // actually lands.
  float pen = prv_run_pen(s_hcut, ix, n);
  float reach = pen * ux + s_hcut->sup[hour][ix[0]];
  for (unsigned i = 1; i < n; i++) {
    pen += s_hcut->adv[ix[i - 1]];
    float v = pen * ux + s_hcut->sup[hour][ix[i]];
    if (v > reach) {
      reach = v;
    }
  }
  return R_TICK_INNER - C_NUM_GAP - reach / s_scale;
}

// One mark of the scale: a round-capped stroke hanging inside C_MARK_MID. The
// endpoints are inset by the cap radius so the visible length comes out as
// `len` whatever the width. Off-screen marks are discarded here.
static void prv_draw_mark(GContext *ctx, float deg, float len, float width) {
  GPoint a = prv_rot(0, -(C_MARK_MID - len + width / 2), deg);
  GPoint b = prv_rot(0, -(C_MARK_MID - width / 2), deg);
  int16_t m = (int16_t)(width * s_scale) + 1;
  if ((a.x < -m && b.x < -m) || (a.x > s_w + m && b.x > s_w + m) ||
      (a.y < -m && b.y < -m) || (a.y > s_h + m && b.y > s_h + m)) {
    return;
  }
  graphics_context_set_stroke_width(ctx, (uint8_t)(width * s_scale + 0.5f));
  graphics_draw_line(ctx, a, b);
}

// A mark with square ends, for the hour and half hour of the ruled scales.
// graphics_draw_line() caps a wide stroke with a semicircle, which at this
// weight turns the bar into a pill, so it is drawn as a filled quad instead.
// s_bar_path is reused for every mark: the points are rewritten in place and
// the path itself is never rotated or moved.
static void prv_draw_bar(GContext *ctx, float deg, float len, float width) {
  float hw = width / 2;
  s_bar_points[0] = prv_rot(-hw, -(C_MARK_MID - len), deg);
  s_bar_points[1] = prv_rot(hw, -(C_MARK_MID - len), deg);
  s_bar_points[2] = prv_rot(hw, -C_MARK_MID, deg);
  s_bar_points[3] = prv_rot(-hw, -C_MARK_MID, deg);
  int16_t lo_x = s_bar_points[0].x, hi_x = lo_x, lo_y = s_bar_points[0].y, hi_y = lo_y;
  for (unsigned i = 1; i < 4; i++) {
    GPoint p = s_bar_points[i];
    if (p.x < lo_x) lo_x = p.x;
    if (p.x > hi_x) hi_x = p.x;
    if (p.y < lo_y) lo_y = p.y;
    if (p.y > hi_y) hi_y = p.y;
  }
  if (hi_x < 0 || lo_x > s_w || hi_y < 0 || lo_y > s_h) {
    return;
  }
  gpath_draw_filled(ctx, s_bar_path);
}

// One dot of the scale, hung inside C_MARK_MID so dots and marks share an outer
// edge. A filled circle spans 2r+1 px, so the radius is derived from the stroke
// width the dot stands in for: rounding the two independently would make the
// dots visibly fatter than the marks.
static void prv_draw_dot(GContext *ctx, float deg, float width) {
  GPoint p = prv_rot(0, -(C_MARK_MID - width / 2), deg);
  int16_t m = (int16_t)(width * s_scale) + 1;
  if (p.x < -m || p.x > s_w + m || p.y < -m || p.y > s_h + m) {
    return;
  }
  graphics_fill_circle(ctx, p, (uint16_t)((width * s_scale - 1.0f) / 2.0f + 0.5f));
}

// Draws one hour of the scale with its subdivisions and number. `raw` is an
// unbounded hour index, so the caller can ask for hours either side of the
// current one without wrapping them itself.
static void prv_draw_hour(GContext *ctx, int raw) {
  bool h24 = clock_is_24h_style();
  int disp = h24 ? ((raw % 24) + 24) % 24 : ((raw - 1) % 12 + 12) % 12 + 1;
  float a = 30.0f * raw;
  // Half a degree per minute, so every offset below is minutes / 2.
  static const float ten_offsets[] = {5, 10, 20, 25};          // 10, 20, 40, 50
  static const float dot5_offsets[] = {2.5f, 7.5f, 12.5f, 17.5f, 22.5f, 27.5f};
  static const float quarter_offsets[] = {7.5f, 22.5f};        // 15 and 45
  static const float five_offsets[] = {2.5f, 5, 10, 12.5f, 17.5f, 20, 25, 27.5f};

  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_context_set_fill_color(ctx, GColorWhite);
  if (s_scale_style != SCALE_CLASSIC) {
    // On the ruled scales the hour and half hour lead by weight as well as
    // length: needle width, square ends.
    prv_draw_bar(ctx, a, C_HOUR_LEN, C_FINE_HOUR_W);
    prv_draw_bar(ctx, a + 15, C_HOUR_SLEN, C_FINE_HOUR_W);
    if (s_scale_style == SCALE_QUARTERS) {
      // 60 / 30 / 15 / 5, every step a stroke and shorter than the one above.
      for (unsigned i = 0; i < 2; i++) {
        prv_draw_mark(ctx, a + quarter_offsets[i], C_QUARTER_LEN, C_FINE_W);
      }
      for (unsigned i = 0; i < 8; i++) {
        prv_draw_mark(ctx, a + five_offsets[i], C_FIVE_LEN, C_FINE_W);
      }
    } else {
      // 60 / 30 / 10 with a dot at five: ten does not divide fifteen, so the
      // finest step here has to change shape rather than only length.
      for (unsigned i = 0; i < 4; i++) {
        prv_draw_mark(ctx, a + ten_offsets[i], C_FINE_TEN_LEN, C_FINE_W);
      }
      for (unsigned i = 0; i < 6; i++) {
        prv_draw_dot(ctx, a + dot5_offsets[i], C_DOT5_W);
      }
    }
  } else {
    // Classic: round-capped marks, dots at ten minutes, nothing finer.
    prv_draw_mark(ctx, a, C_HOUR_LEN, C_HOUR_W);
    prv_draw_mark(ctx, a + 15, C_HOUR_SLEN, C_HOUR_W);
    for (unsigned i = 0; i < 4; i++) {
      prv_draw_dot(ctx, a + ten_offsets[i], C_HOUR_W);
    }
  }

  char buf[4];
  snprintf(buf, sizeof(buf), "%d", disp);
  uint8_t ix[3];
  unsigned n = 0;
  for (const char *c = buf; *c; c++) {
    ix[n++] = *c - '0';
  }
  // Every hour faces one of twelve directions, so the mark itself is the index
  // into the reach tables.
  unsigned dir = (unsigned)(((raw % 12) + 12) % 12);
  GPoint np = prv_rot(0, -prv_num_radius(dir, ix, n), a);
  // Lift 0: see MIN_OPTICAL_LIFT, which applies to the minute only.
  prv_blit_run(ctx, s_hcut, s_digit_bmp, ix, n, np, 0);
}

// Draws the minute inside the ring riding on the hand. The ring is two filled
// circles, the inner one in the background color.
static void prv_draw_minute_circle(GContext *ctx) {
  GPoint mc = prv_rot(0, -R_MINC, s_angle);
  // Ring thickness stays at the needle weight regardless of hand style
  float half_hand = C_HAND_W / 2;
  uint16_t r_out = (uint16_t)((C_NUM_SIZE + half_hand) * s_scale + 0.5f);
  uint16_t r_in = (uint16_t)((C_NUM_SIZE - half_hand) * s_scale + 0.5f);

  graphics_context_set_fill_color(ctx, s_accent);
  graphics_fill_circle(ctx, mc, r_out);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_circle(ctx, mc, r_in);

  uint8_t ix[3];
  unsigned n = prv_minute_run(ix);
  prv_blit_run(ctx, s_mcut, s_min_bmp, ix, n, mc, MIN_OPTICAL_LIFT);
}

/**
 * Draws the minute upright on the hand's line, just beyond the outer end of the
 * marks. The distance is taken along the hand, so the reach of the digits in
 * that direction depends on the angle: half their width at three o'clock, half
 * their height at twelve.
 *
 * Where the screen edge or the band leaves no room the run is pulled back
 * inside, over the marks, and knocks them out underneath. That happens on the
 * narrow sides of the rectangular display; the round one has room all round.
 * No optical lift: there is no closed shape around the digits here.
 */
static void prv_draw_minute_outside(GContext *ctx) {
  uint8_t ix[3];
  unsigned n = prv_minute_run(ix);
  int16_t ink_l, ink_r;
  prv_run_ink(s_mcut, ix, n, &ink_l, &ink_r);
  int16_t w = ink_r - ink_l, h = s_mcut->cap;
  int32_t ta = DEG_TO_TRIGANGLE(s_angle);
  float ux = (float)sin_lookup(ta) / TRIG_MAX_RATIO;
  float uy = (float)cos_lookup(ta) / TRIG_MAX_RATIO;
  float reach = (ux < 0 ? -ux : ux) * w / 2 + (uy < 0 ? -uy : uy) * h / 2;
  GPoint p = prv_rot(0, -(C_MARK_MID + C_OUT_GAP + reach / s_scale), s_angle);

  int16_t bottom = prv_band_visible() ? s_h - BAND_H : s_h;
  int16_t lo_x = w / 2 + OUT_EDGE, hi_x = s_w - (w - w / 2) - OUT_EDGE;
  int16_t lo_y = h / 2 + OUT_EDGE, hi_y = bottom - (h - h / 2) - OUT_EDGE;
  p.x = p.x < lo_x ? lo_x : (p.x > hi_x ? hi_x : p.x);
  p.y = p.y < lo_y ? lo_y : (p.y > hi_y ? hi_y : p.y);

  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(p.x - w / 2 - OUT_KNOCK, p.y - h / 2 - OUT_KNOCK,
                                w + 2 * OUT_KNOCK, h + 2 * OUT_KNOCK),
                     OUT_KNOCK, GCornersAll);
  prv_blit_run(ctx, s_mcut, s_min_bmp, ix, n, p, 0);
}

static void prv_dial_draw(Layer *layer, GContext *ctx) {
  graphics_context_set_antialiased(ctx, true);

  for (int i = -2; i <= 2; i++) {
    prv_draw_hour(ctx, s_now.tm_hour + i);
  }

  // Hand on top of the scale
  if (s_hand_mode == HAND_FULL) {
    graphics_context_set_fill_color(ctx, s_accent);
    gpath_rotate_to(s_hand_path, DEG_TO_TRIGANGLE(s_angle));
    gpath_move_to(s_hand_path, GPoint(s_w / 2, s_h / 2));
    gpath_draw_filled(ctx, s_hand_path);
  } else {
    // Endpoint inset by the cap radius so the visible tip lands on the radius
    // prv_hand_tip() returns. The width is truncated rather than rounded: a
    // round cap already reads heavier than a polygon of the same width.
    graphics_context_set_stroke_color(ctx, s_accent);
    graphics_context_set_stroke_width(ctx, (uint8_t)(C_HAND_W * s_scale));
    graphics_draw_line(ctx, s_rotc,
                       prv_rot(0, -(prv_hand_tip() - C_HAND_W / 2), s_angle));
  }

  if (prv_minute_visible()) {
    if (s_minute_style == MINUTE_OUTSIDE) {
      prv_draw_minute_outside(ctx);
    } else {
      prv_draw_minute_circle(ctx);
    }
  }
}

// ==========================================================================
// Complication band
// ==========================================================================

// Uppercases in place, including the UTF-8 Latin-1 supplement (ä→Ä), which
// localized strftime output contains and toupper() alone would leave.
static void prv_upcase(char *s) {
  for (unsigned char *c = (unsigned char *)s; *c; c++) {
    if (*c == 0xC3 && c[1] >= 0xA0 && c[1] <= 0xBE && c[1] != 0xB7) {
      c[1] -= 0x20;
      c++;
    } else {
      *c = toupper(*c);
    }
  }
}

// The date as the setting asks for it, from the same time reading as the dial.
// The numeric forms keep their leading zeros so they hold one width all month;
// next to a name the day goes without, as it would be written by hand. Names
// come from strftime, so they follow the watch's language.
static void prv_format_date(char *buf, size_t n) {
  int d = s_now.tm_mday, m = s_now.tm_mon + 1;
  char name[16];
  switch (s_date_format) {
    case DATE_DOT:   snprintf(buf, n, "%02d.%02d", d, m); break;
    case DATE_SLASH: snprintf(buf, n, "%02d/%02d", d, m); break;
    case DATE_US:    snprintf(buf, n, "%02d/%02d", m, d); break;
    case DATE_MONTH:
      strftime(name, sizeof(name), "%b", &s_now);
      snprintf(buf, n, "%d %s", d, name);
      break;
    default:
      strftime(name, sizeof(name), "%a", &s_now);
      snprintf(buf, n, "%s %d", name, d);
      break;
  }
  prv_upcase(buf);
}

// Traffic-light coding. The steps sit low because the watch runs for weeks:
// half a charge is days of wear away from the charger, and a colour that warns
// half the time is one the eye stops reading.
static GColor prv_batt_color(int pct) {
  if (pct <= 10) {
    return GColorDarkCandyAppleRed;
  }
  if (pct <= 25) {
    return GColorChromeYellow;  // GColorOrange reads as another red next to the accent
  }
  return GColorIslamicGreen;
}

static GSize prv_band_text_size(const char *str) {
  return graphics_text_layout_get_content_size(str, s_band_font, GRect(0, 0, s_w, 40),
                                               GTextOverflowModeFill, GTextAlignmentLeft);
}

// Text with its cap middle on `cy`, starting at `x`.
static void prv_band_text(GContext *ctx, const char *str, int16_t x, int16_t cy, int16_t w) {
  graphics_draw_text(ctx, str, s_band_font, GRect(x, cy - BAND_TEXT_DY, w + 4, 40),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);
}

// Battery glyph: outline, nub, and the level inside in traffic-light colours.
static void prv_draw_batt_icon(GContext *ctx, int16_t x, int16_t cy, int pct) {
  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_round_rect(ctx, GRect(x, cy - BATT_H / 2, BATT_W, BATT_H), 2);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, GRect(x + BATT_W, cy - 3, 2, 6), 0, GCornerNone);
  int16_t lw = (BATT_W - 4) * pct / 100;
  if (lw > 0) {
    graphics_context_set_fill_color(ctx, prv_batt_color(pct));
    graphics_fill_rect(ctx, GRect(x + 2, cy - BATT_H / 2 + 2, lw, BATT_H - 4),
                       0, GCornerNone);
  }
}

/**
 * The band along the bottom edge: black, under a hairline, over whatever of the
 * dial reaches down there. Date on the left and battery on the right on the
 * rectangular display; on the round one they are centred together, since the
 * corners they would stand in are not there.
 */
static void prv_band_draw(Layer *layer, GContext *ctx) {
  graphics_context_set_antialiased(ctx, true);
  int16_t top = s_h - BAND_H;
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, top, s_w, BAND_H), 0, GCornerNone);
  graphics_context_set_stroke_color(ctx, GColorDarkGray);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_line(ctx, GPoint(0, top), GPoint(s_w, top));

  char date[24] = "";
  if (s_date_format != DATE_OFF) {
    prv_format_date(date, sizeof(date));
  }
  int pct = battery_state_service_peek().charge_percent;
  char pct_s[8] = "";
  if (s_battery == BATT_PERCENT) {
    snprintf(pct_s, sizeof(pct_s), "%d%%", pct);
  }
  int16_t date_w = date[0] ? prv_band_text_size(date).w : 0;
  int16_t batt_w = s_battery == BATT_ICON ? BATT_W + 2
                 : s_battery == BATT_PERCENT ? prv_band_text_size(pct_s).w : 0;

  int16_t cy = top + BAND_LINE_Y;
  int16_t date_x, batt_x;
#if defined(PBL_ROUND)
  int16_t gap = (date_w && batt_w) ? BAND_GAP : 0;
  date_x = (s_w - (date_w + gap + batt_w)) / 2;
  batt_x = date_x + date_w + gap;
#else
  date_x = BAND_SIDE;
  batt_x = s_w - BAND_SIDE - batt_w;
#endif

  graphics_context_set_text_color(ctx, GColorWhite);
  if (date[0]) {
    prv_band_text(ctx, date, date_x, cy, date_w);
  }
  if (s_battery == BATT_ICON) {
    prv_draw_batt_icon(ctx, batt_x, cy, pct);
  } else if (s_battery == BATT_PERCENT) {
    prv_band_text(ctx, pct_s, batt_x, cy, batt_w);
  }
}

static void prv_apply_band(void) {
  if (s_band_layer) {
    layer_set_hidden(s_band_layer, !prv_band_visible());
    layer_mark_dirty(s_band_layer);
  }
}

// ==========================================================================
// Services: battery, tick
// ==========================================================================

static void prv_battery_handler(BatteryChargeState charge) {
  if (s_battery != BATT_OFF) {
    layer_mark_dirty(s_band_layer);
  }
}

static void prv_tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  prv_update_time();
  prv_set_rotc();
  layer_mark_dirty(s_dial_layer);
}

// ==========================================================================
// Setup: paths, settings messages, lifecycle
// ==========================================================================

static void prv_build_hand_path(void) {
  // Bar through the screen center, long enough to cross the display at any
  // angle, rotated and moved as a whole by GPath.
  float hhw = C_HAND_FULL_W / 2 * s_scale;
  float hl = REF_H * s_scale;
  s_hand_points[0] = GPoint((int16_t)-hhw, (int16_t)-hl);
  s_hand_points[1] = GPoint((int16_t)hhw, (int16_t)-hl);
  s_hand_points[2] = GPoint((int16_t)hhw, (int16_t)hl);
  s_hand_points[3] = GPoint((int16_t)-hhw, (int16_t)hl);

  static GPathInfo hand_info = {4, NULL};
  hand_info.points = s_hand_points;
  s_hand_path = gpath_create(&hand_info);

  // Built empty: prv_draw_bar() writes screen coordinates into s_bar_points
  // before each fill, so this one allocation serves every mark.
  static GPathInfo bar_info = {4, NULL};
  bar_info.points = s_bar_points;
  s_bar_path = gpath_create(&bar_info);
}

// A tuple carries however many bytes the sender packed into it, so its length
// decides which member to read; value->int32 on a narrower one reads past it.
static int32_t prv_tuple_int(const Tuple *t) {
  if (t->type == TUPLE_CSTRING) {
    return atoi(t->value->cstring);  // select values can arrive as text
  }
  switch (t->length) {
    case 0:  return 0;
    case 1:  return t->value->int8;
    case 2:  return t->value->int16;
    default: return t->value->int32;
  }
}

// Applies settings from the configuration page. Every key is optional, so each
// block tests for its tuple first. Values are checked against their enum here.
static void prv_inbox_received(DictionaryIterator *iter, void *context) {
  Tuple *t = dict_find(iter, MESSAGE_KEY_HAND_STYLE);
  if (t) {
    int32_t v = prv_tuple_int(t);
    s_hand_mode = (v == HAND_FULL || v == HAND_SCALE) ? v : HAND_NEEDLE;
    persist_write_int(PERSIST_KEY_HAND_MODE, s_hand_mode);
  }

  t = dict_find(iter, MESSAGE_KEY_MINUTE_STYLE);
  if (t) {
    int32_t v = prv_tuple_int(t);
    s_minute_style = (v >= MINUTE_OFF && v <= MINUTE_OUTSIDE) ? v : MINUTE_CIRCLE;
    persist_write_int(PERSIST_KEY_MINUTE_STYLE, s_minute_style);
  }

  t = dict_find(iter, MESSAGE_KEY_DATE_FORMAT);
  if (t) {
    int32_t v = prv_tuple_int(t);
    s_date_format = (v >= DATE_OFF && v <= DATE_MONTH) ? v : DATE_WDAY;
    persist_write_int(PERSIST_KEY_DATE_FORMAT, s_date_format);
  }

  t = dict_find(iter, MESSAGE_KEY_BATTERY);
  if (t) {
    int32_t v = prv_tuple_int(t);
    s_battery = (v >= BATT_OFF && v <= BATT_PERCENT) ? v : BATT_ICON;
    persist_write_int(PERSIST_KEY_BATTERY, s_battery);
  }

  t = dict_find(iter, MESSAGE_KEY_MINUTE_COLON);
  if (t) {
    bool colon = prv_tuple_int(t) != 0;
    if (colon != s_minute_colon) {
      s_minute_colon = colon;
      prv_apply_minute_cut();  // a different cut means different images
    }
    persist_write_bool(PERSIST_KEY_MINUTE_COLON, s_minute_colon);
  }

  t = dict_find(iter, MESSAGE_KEY_HOUR_SIZE);
  if (t) {
    int32_t v = prv_tuple_int(t);
    uint8_t size = (v >= HOUR_STD && v <= HOUR_HUGE) ? v : HOUR_STD;
    if (size != s_hour_size) {
      s_hour_size = size;
      prv_apply_hour_cut();
    }
    persist_write_int(PERSIST_KEY_HOUR_SIZE_4, s_hour_size);
  }

  t = dict_find(iter, MESSAGE_KEY_SCALE_STYLE);
  if (t) {
    int32_t v = prv_tuple_int(t);
    s_scale_style = (v == SCALE_TENTHS || v == SCALE_QUARTERS) ? v : SCALE_CLASSIC;
    persist_write_int(PERSIST_KEY_SCALE_STYLE, s_scale_style);
  }

  t = dict_find(iter, MESSAGE_KEY_ACCENT_COLOR);
  if (t) {
    int32_t hex = prv_tuple_int(t);
    persist_write_int(PERSIST_KEY_ACCENT, hex);
    s_accent = GColorFromHEX(hex);
  }

  if (s_dial_layer) {
    layer_mark_dirty(s_dial_layer);
  }
  prv_apply_band();
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);
  s_w = bounds.size.w;
  s_h = bounds.size.h;
  s_scale = (float)(s_w < s_h ? s_w : s_h) / REF_H;

  window_set_background_color(window, GColorBlack);
  prv_apply_hour_cut();
  prv_apply_minute_cut();
  prv_build_hand_path();
  prv_update_time();
  prv_set_rotc();

  s_dial_layer = layer_create(bounds);
  layer_set_update_proc(s_dial_layer, prv_dial_draw);
  layer_add_child(root, s_dial_layer);

  s_band_font = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_MONTSERRAT_18));
  s_band_layer = layer_create(bounds);
  layer_set_update_proc(s_band_layer, prv_band_draw);
  layer_add_child(root, s_band_layer);
  prv_apply_band();
}

static void prv_window_unload(Window *window) {
  layer_destroy(s_band_layer);
  s_band_layer = NULL;
  fonts_unload_custom_font(s_band_font);
  layer_destroy(s_dial_layer);
  s_dial_layer = NULL;
  gpath_destroy(s_hand_path);
  gpath_destroy(s_bar_path);
  for (unsigned d = 0; d < 10; d++) {
    gbitmap_destroy(s_digit_bmp[d]);
  }
  for (unsigned d = 0; d < 11; d++) {
    gbitmap_destroy(s_min_bmp[d]);
  }
}

// Keeps a value read from the persist store inside its enum: a slot written by
// another version of the app would otherwise select something that does not
// exist.
static uint8_t prv_clamp(int32_t v, uint8_t max, uint8_t fallback) {
  return (v >= 0 && v <= max) ? (uint8_t)v : fallback;
}

static void prv_init(void) {
  setlocale(LC_ALL, "");  // so strftime follows the watch language
  if (persist_exists(PERSIST_KEY_HAND_MODE)) {
    s_hand_mode = prv_clamp(persist_read_int(PERSIST_KEY_HAND_MODE),
                            HAND_SCALE, HAND_NEEDLE);
  } else {
    // Migration from the "full length" boolean.
    s_hand_mode = persist_read_bool(PERSIST_KEY_HAND_FULL) ? HAND_FULL : HAND_NEEDLE;
  }
  if (persist_exists(PERSIST_KEY_MINUTE_STYLE)) {
    s_minute_style = prv_clamp(persist_read_int(PERSIST_KEY_MINUTE_STYLE),
                               MINUTE_OUTSIDE, MINUTE_CIRCLE);
  } else {
    // Migration from the "minute circle" boolean, on by default.
    s_minute_style = (!persist_exists(PERSIST_KEY_SHOW_MINUTE)
                      || persist_read_bool(PERSIST_KEY_SHOW_MINUTE))
        ? MINUTE_CIRCLE : MINUTE_OFF;
  }
  s_date_format = persist_exists(PERSIST_KEY_DATE_FORMAT)
      ? prv_clamp(persist_read_int(PERSIST_KEY_DATE_FORMAT), DATE_MONTH, DATE_WDAY)
      : DATE_WDAY;
  s_battery = persist_exists(PERSIST_KEY_BATTERY)
      ? prv_clamp(persist_read_int(PERSIST_KEY_BATTERY), BATT_PERCENT, BATT_ICON)
      : BATT_ICON;
  if (persist_exists(PERSIST_KEY_SCALE_STYLE)) {
    s_scale_style = prv_clamp(persist_read_int(PERSIST_KEY_SCALE_STYLE),
                              SCALE_QUARTERS, SCALE_QUARTERS);
  } else if (persist_exists(PERSIST_KEY_FINE_TICKS)) {
    // Migration from the "fine ticks" boolean. The result deliberately differs
    // from the default for a new install: a watch with the boolean set chose
    // the tenths dial, and a migration should not overrule that.
    s_scale_style = persist_read_bool(PERSIST_KEY_FINE_TICKS)
        ? SCALE_TENTHS : SCALE_CLASSIC;
  } else {
    s_scale_style = SCALE_QUARTERS;
  }
  s_minute_colon = persist_exists(PERSIST_KEY_MINUTE_COLON)
      ? persist_read_bool(PERSIST_KEY_MINUTE_COLON) : false;
  if (persist_exists(PERSIST_KEY_HOUR_SIZE_4)) {
    s_hour_size = prv_clamp(persist_read_int(PERSIST_KEY_HOUR_SIZE_4),
                            HOUR_HUGE, HOUR_STD);
  } else if (persist_exists(PERSIST_KEY_HOUR_SIZE)) {
    // Migration from three steps, where 2 meant the largest cut, now 3.
    uint8_t old = (uint8_t)persist_read_int(PERSIST_KEY_HOUR_SIZE);
    s_hour_size = old == 2 ? HOUR_HUGE : old;
  } else {
    s_hour_size = HOUR_STD;
  }
  s_accent = persist_exists(PERSIST_KEY_ACCENT)
      ? GColorFromHEX(persist_read_int(PERSIST_KEY_ACCENT)) : GColorRed;

  app_message_register_inbox_received(prv_inbox_received);
  app_message_open(128, 32);

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);
  tick_timer_service_subscribe(MINUTE_UNIT, prv_tick_handler);
  battery_state_service_subscribe(prv_battery_handler);
}

static void prv_deinit(void) {
  battery_state_service_unsubscribe();
  tick_timer_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
