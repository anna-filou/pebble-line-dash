/**
 * Line Dash — analog watchface for Pebble Time 2 (emery) and Round 2 (gabbro).
 *
 * Port of the Bangle.js app "Line Dash" by pagnotta:
 * https://github.com/pagnotta/BangleApps/tree/master/apps/line_dash
 *
 * Dial engine: the hour scale lives on a virtual circle whose center sits
 * `C_RADIUS` behind the screen center, opposite the hand direction. Per frame
 * the neighborhood of the current hour (+-2) is drawn from rotated points — a
 * direct port of the original rotatePoints() approach. That is a coarse cut:
 * it spans 120 degrees of scale while the display shows less than half of it,
 * so prv_draw_mark() drops the marks that land off screen. All design
 * constants are in Bangle.js reference units (176 px screen) and scaled by
 * `s_scale` at runtime. Every mark hangs inside the scale circle `C_MARK_MID`
 * with its outer end on that line, so the marks share one edge and the scale
 * reads as a ruler. Most are round-capped strokes (pill shape); the hour and
 * half hour of the fine scale are filled quads, for square ends.
 *
 * Overlay: a pill on its own layer slides in from the top on a wrist shake and
 * leaves again on a timeout, showing the localized date. A second shake morphs
 * it into a battery gauge — same shell, the level sweeping in from the left.
 * On the charger that gauge becomes the resting state and stays up; since
 * watchfaces receive no button events, the shake doubles as the back button
 * there and walks gauge -> date -> bare dial. The pill state machine
 * (`s_pill_state`, `s_pill_page_batt`, `s_charge_dismissed`) drives all of it.
 */

#include <pebble.h>
#include <ctype.h>
#include <stdlib.h>
#include <locale.h>
#include "message_keys.auto.h"

// --- Design constants (Bangle.js 176 px reference) ---
// The reference height the constants are expressed in; s_scale maps it onto
// the short display edge. gabbro uses a larger reference so its 260 px render
// at the same scale as emery (260/229 = 200/176) instead of 30 % larger —
// same stroke weights on both, and the bigger display shows more of the dial
// rather than a magnified crop of it.
#if PBL_DISPLAY_WIDTH == 260
#define REF_H 229.0f
#else
#define REF_H 176.0f
#endif
#define C_RADIUS 180.0f     // offset of the scale rotation center
#define C_HOUR_LEN 24.0f    // full-hour mark, all three scales
#define C_HOUR_SLEN 17.0f   // half-hour mark, all three scales
#define C_HOUR_W 6.5f       // tick width
#define C_HAND_W 6.0f       // needle hand width
#define C_HAND_FULL_W 8.0f  // full-length hand width (reads thinner on e-paper, so heavier)
#define C_NUM_SIZE 22.0f    // minute circle radius

// Fine tick style: the marks become bars coding the 60 / 30 / 10 minute steps,
// for a more technical scale. Both styles share the hour and half-hour lengths
// above, so they differ in what sits at the 10-minute step, not in how far the
// scale reaches. Length alone does not carry the hour and half hour here — the
// 10-minute bar is the finest mark on this scale, so those two also take the
// weight of the needle, and they take it with square ends, drawn as filled
// quads rather than as the round-capped strokes the rest of the dial uses.
#define C_FINE_W 3.0f          // bar width, 10-minute marks
#define C_FINE_HOUR_W 6.0f     // hour and half hour, at the needle weight
#define C_FINE_TEN_LEN 10.0f   // 10-minute bar, tenths scale
#define C_QUARTER_LEN 13.0f    // quarter past and to, quarters scale
#define C_FIVE_LEN 6.0f        // 5-minute bar, quarters scale

// The fine scale subdivides the ten minutes with a dot at the 5-minute step.
// It used to be ruled down to the single minute, but one minute is only 2.3 px
// of arc at the scale radius, so those marks had to be hairlines — and a
// hairline is below what the e-paper resolves cleanly, leaving a grey band
// rather than a ruler. A dot every five minutes lands 11 px apart and keeps
// the full stroke weight. The classic scale stops at ten minutes: it is the
// quieter dial, and that is the whole of the difference between the two.
#define C_DOT5_W 3.0f          // 5-minute dot, fine scale only

// Date pill overlay (wrist shake), port of drawOverlayPill()/drawDateOverlay().
// Slides in from the top like a system notification and back out on timeout.
#define PILL_TIMEOUT_MS 5000
#define PILL_SLIDE_MS 300
#define PILL_FILL_MS 450      // battery level sweeping in / out
#define C_PILL_HALF_H 29.0f   // pill half height
#define C_PILL_PAD 14.0f      // horizontal padding beyond the widest text line
#define C_PILL_BORDER 4.0f    // border thickness
#define C_PILL_R 10.0f        // corner radius
#define C_PILL_SMALL_Y 11.0f  // weekday line offset above the center
#define C_PILL_BIG_Y 13.0f    // date line offset below the center
#define C_PILL_GAP 4.0f       // dark gap between the border and the battery level
#define C_PILL_CLEAR 10.0f    // extra travel so the parked pill is fully off-screen
#define C_BOLT_W 9.0f         // charging bolt, drawn inside the pill on the left
#define C_BOLT_H 22.0f
#define C_BOLT_GAP 6.0f       // space between the bolt and the percentage

// Cycling and running keep the tap sensor firing, and every hit would bring
// the pill back. A wrist turned to check the time comes in ones and twos with
// quiet around it, so SHAKE_BURST_N taps spaced under SHAKE_BURST_S count as
// sustained motion and the pill leaves. The limit sits above the two or three
// taps that walking the pill through its pages takes.
// Coming back out of that takes a longer calm, SHAKE_RELEASE_S: waiting at a
// junction should not hand the pill back for the next stretch of road, while
// four glances spread over minutes must not be mistaken for riding either —
// which is why the two spans are separate.
#define SHAKE_BURST_S 20
#define SHAKE_BURST_N 4
#define SHAKE_RELEASE_S 60

// Element radii relative to C_RADIUS: the offsets fix each element's position
// on screen, so C_RADIUS alone controls the curvature (field of view) of the
// scale — smaller radius = stronger curvature = more hours visible.
// The marks hang inside this circle, so it is their outer edge. It has come
// back in from the rim by 4 units, and C_NUM_GAP gives up the same 4, so the
// numbers stay exactly where they were while the scale draws closer to them.
// The marks keep their lengths; it is the gap between their inner ends and the
// numbers that closes. Both needle lengths follow the circle, so they shorten
// with it and the tip gains that much clearance from the display edge.
#define C_MARK_MID (C_RADIUS + 62.0f)  // scale circle the marks hang from
#define C_NUM_GAP 10.0f                // radial gap from the number to the tick
#define R_MINC (C_RADIUS - 54.0f)      // minute circle radius
#define R_TICK_INNER (C_MARK_MID - C_HOUR_LEN)  // inner end of the hour mark
#define C_HAND_CLEAR 15.0f             // hand tip reach past the scale line
#define C_HAND_TIP_BACK 4.5f           // short hand stops this far inside it

// Typography: the dial is set in bundled Jost Medium (SIL OFL) — a geometric
// sans like the system Bitham it started out with, but a weight lighter, which
// sits better next to a scale drawn in hairlines. The system cuts could not
// serve the minute anyway, having nothing small enough to keep it under the
// hour.
// The pill keeps Montserrat SemiBold, and that is deliberate: Jost draws its J
// with a descender a third of the cap height deep, and the pill is the one
// place where letters appear — French JEUDI and Spanish JUEVES would hang into
// the date line below, and the month names (JAN, JUN, JUL) into the border.
// Montserrat sets the J on the baseline, so the pill keeps its size.
// DY places the visual glyph center on the anchor (measured in the emulator).
// Both platforms now render at the same scale, so they share one set of cuts.
// The minute in the circle comes from bitmaps like the hours; only the pill is
// still set from a font, having letters in every language the watch speaks.
// Two cuts: 25 with the colon, and without it the digits have the circle to
// themselves and take 30 — 21 px tall against the hour's 24, so the minute
// still reads as the smaller of the two. The circle sets that ceiling. Walking
// all sixty minutes against the outermost covered pixel, both cuts clear the
// ring by 1.6 px; the ink box alone would say 0.1, but a digit does not fill
// its corners and the ring is what the corner would have to reach.
#define PILL_SMALL_FONT_RES RESOURCE_ID_FONT_MONTSERRAT_P24
#define PILL_SMALL_DY 15
#define PILL_BIG_FONT_RES RESOURCE_ID_FONT_MONTSERRAT_P30
#define PILL_BIG_DY 19

// --- Settings ---
#define PERSIST_KEY_HAND_FULL 1
#define PERSIST_KEY_ACCENT 2
#define PERSIST_KEY_SHOW_MINUTE 3
#define PERSIST_KEY_PILL_BATTERY 4
#define PERSIST_KEY_FINE_TICKS 5   // retired; read once to upgrade to SCALE_STYLE
#define PERSIST_KEY_SHAKE_PILL 6
#define PERSIST_KEY_MINUTE_COLON 7
#define PERSIST_KEY_HAND_MODE 8
#define PERSIST_KEY_HOUR_SIZE 10  // retired; read once to upgrade to the four-step scale
#define PERSIST_KEY_HOUR_SIZE_4 12
#define PERSIST_KEY_SCALE_STYLE 11

static Window *s_window;
static Layer *s_dial_layer, *s_pill_layer;
static GFont s_pill_small_font, s_pill_big_font;

static enum { PILL_HIDDEN, PILL_IN, PILL_SHOWN, PILL_OUT } s_pill_state;
static AppTimer *s_pill_timer;

// Second shake turns the pill into a battery gauge: the shell keeps its size
// and the level sweeps in from the left, so the pill morphs instead of being
// replaced. s_fill is the animated 0..1 fraction of the level actually drawn.
static bool s_pill_page_batt;
static float s_fill, s_fill_from, s_fill_to;
static Animation *s_fill_anim;
static bool s_was_plugged;      // last known plug state, to spot the transition
static bool s_charge_dismissed; // gauge shaken away for this charging session

// Hand shapes. 0 and 1 match the boolean this setting used to be, so a watch
// that stored the old toggle keeps the hand it had.
typedef enum {
  HAND_NEEDLE = 0,  // fine tip reaching past the marks
  HAND_FULL = 1,    // bar across the whole dial
  HAND_SCALE = 2,   // tip stopping on the scale circle
} HandMode;
static uint8_t s_hand_mode;
// Hour number sizes, one per generated cut. The two upper ones stand where the
// minute circle would be, so they drop it rather than letting the two collide.
// Numbered so the stored setting can be carried over: the old scale ran
// 0/1/2 with 2 meaning the biggest, which is now 3.
typedef enum {
  HOUR_STD = 0,     // 24 px digits, as the dial has always had them
  HOUR_LARGE = 1,   // 34 px, the largest that clears the circle on any dial
  HOUR_LARGER = 2,  // 42 px, the circle giving way
  HOUR_HUGE = 3,    // 56 px
} HourSize;
static bool s_show_minute;   // draw the minute circle at all
static bool s_minute_colon; // prefix the minute with a colon, smaller type
static uint8_t s_hour_size; // HourSize: which hour cut is in use
static bool s_pill_battery;  // enable the battery page
static bool s_shake_pill;    // let a wrist shake bring the pill up at all
static time_t s_last_tap;    // for spotting sustained motion
static uint8_t s_tap_run;    // taps so far inside the burst window
static bool s_shake_muted;   // sustained motion seen, waiting for calm
// Three scales, each a finished thing rather than a switch to combine with
// another: what the marks are made of and how far down they divide move
// together, because a round-ended quarter ruler is nobody's design.
// Stored under its own key; SCALE_CLASSIC is 0 so the boolean this replaced
// maps straight onto it (off = classic, on = the tenths it used to draw).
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

// Charging bolt polygon, likewise in scaled screen units
static GPoint s_bolt_points[6];
static GPath *s_bolt_path;

// The one time reading a frame is built from. Everything drawn — the hand
// angle, the hour neighborhood, the minute in the circle, the date on the pill
// — comes out of this, so a frame cannot straddle a minute boundary with the
// hand at one value and the digits at the next. Refreshed on every tick and
// once at startup, which is as often as anything on the dial changes.
static struct tm s_now;

static void prv_update_time(void) {
  time_t t = time(NULL);
  s_now = *localtime(&t);
  s_angle = 30.0f * (s_now.tm_hour % 12) + s_now.tm_min / 2.0f;
}

// Mirrors line_dash's rotatePoints(): rotate scale-space point (px, py) in
// reference units by deg around the shifted scale center.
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

// Draws text with its visual center on `center`; dy = measured distance
// from the drawing box top to the visual glyph center for that font. The box
// spans a full screen width either side of the anchor: a fixed width would
// clip the longest localized weekdays (DONNERSTAG is 222 px in the gabbro
// pill font), and off-screen parts of the box cost nothing.
static void prv_draw_text_centered(GContext *ctx, const char *str, GFont font,
                                   GPoint center, int16_t dy) {
  GRect box = GRect(center.x - s_w, center.y - dy, s_w * 2, dy * 2 + 10);
  graphics_draw_text(ctx, str, font, box, GTextOverflowModeFill,
                     GTextAlignmentCenter, NULL);
}

// The hour numbers are not set from the font at all but blitted from bitmaps,
// so they can be antialiased: Pebble's font pipeline rasters every glyph to
// 1 bpp (fontgen.py loads them with FT_LOAD_MONOCHROME and offers no way
// around it), while a bitmap carries the four levels the display can show.
// The glyphs are white with an alpha ramp rather than white pre-mixed against
// black, so nothing boxes them in where they meet more than the background.
//
// Metrics and images both come out of tools/make_digit_bitmaps.py, one set per
// hour cut: advance width, the two side bearings, each glyph's drop below the
// shared cap line, and its box. The ink box of any hour string follows from
// them, the cut having no kerning. The bearings are signed — a "7" at the
// larger cuts hangs its flag past the advance width. Both platforms render at
// the same scale, so one set of pixel metrics serves emery and gabbro alike.
// Generated by tools/make_digit_bitmaps.py — do not edit by hand.
// 34 ppem, digits 26 px tall
static const uint8_t s_b_adv34[10] = {21, 16, 21, 20, 21, 20, 21, 19, 20, 21};
static const int8_t s_b_lsb34[10] = {1, 2, 0, 1, 0, 1, 1, 1, 1, 1};
static const int8_t s_b_rsb34[10] = {1, 3, 2, 1, 0, 1, 1, 0, 2, 1};
static const uint8_t s_b_top34[10] = {0, 0, 0, 0, 1, 1, 1, 1, 0, 0};
static const uint8_t s_b_w34[10] = {19, 11, 19, 18, 21, 18, 19, 18, 17, 19};
static const uint8_t s_b_h34[10] = {26, 25, 25, 26, 24, 25, 25, 24, 26, 25};
#define BMP_CAP_34 24  // flat cap height, the optical band
#define BMP_MID_34 13   // top line down to the middle of it
// 48 ppem, digits 36 px tall
static const uint8_t s_b_adv48[10] = {30, 23, 29, 28, 30, 29, 29, 27, 28, 29};
static const int8_t s_b_lsb48[10] = {1, 3, 0, 2, 0, 1, 2, 1, 2, 2};
static const int8_t s_b_rsb48[10] = {1, 6, 2, 2, 1, 2, 1, 0, 2, 1};
static const uint8_t s_b_top48[10] = {0, 0, 0, 0, 1, 1, 1, 1, 0, 0};
static const uint8_t s_b_w48[10] = {28, 14, 27, 24, 29, 26, 26, 26, 24, 26};
static const uint8_t s_b_h48[10] = {36, 35, 35, 36, 34, 35, 35, 34, 36, 35};
#define BMP_CAP_48 34  // flat cap height, the optical band
#define BMP_MID_48 18   // top line down to the middle of it
// 60 ppem, digits 44 px tall
static const uint8_t s_b_adv60[10] = {38, 28, 36, 35, 38, 36, 37, 33, 35, 37};
static const int8_t s_b_lsb60[10] = {2, 4, 1, 3, 1, 2, 3, 1, 3, 3};
static const int8_t s_b_rsb60[10] = {2, 6, 2, 2, 2, 2, 3, -1, 3, 3};
static const uint8_t s_b_top60[10] = {0, 0, 0, 0, 1, 1, 1, 1, 0, 0};
static const uint8_t s_b_w60[10] = {34, 18, 33, 30, 35, 32, 31, 33, 29, 31};
static const uint8_t s_b_h60[10] = {44, 43, 43, 44, 42, 43, 43, 42, 44, 43};
#define BMP_CAP_60 42  // flat cap height, the optical band
#define BMP_MID_60 22   // top line down to the middle of it
// 80 ppem, digits 59 px tall
static const uint8_t s_b_adv80[10] = {50, 38, 48, 46, 50, 48, 49, 44, 46, 49};
static const int8_t s_b_lsb80[10] = {3, 6, 1, 4, 1, 2, 4, 2, 4, 4};
static const int8_t s_b_rsb80[10] = {3, 9, 3, 3, 2, 3, 3, -1, 4, 3};
static const uint8_t s_b_top80[10] = {1, 1, 1, 1, 2, 2, 2, 2, 0, 0};
static const uint8_t s_b_w80[10] = {44, 23, 44, 39, 47, 43, 42, 43, 38, 42};
static const uint8_t s_b_h80[10] = {58, 57, 57, 58, 56, 57, 57, 56, 59, 58};
#define BMP_CAP_80 56  // flat cap height, the optical band
#define BMP_MID_80 30   // top line down to the middle of it

// The minute in the circle, same treatment: index 10 of the 25 set is the
// colon, which hangs well below the cap line the digits share.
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
// One pixel of deliberate error, and it is not a rounding slip — leave it in.
// The minute measures centered in its circle: the ring's hole and the ink
// agree on the same middle row to within half a pixel, verified on the
// framebuffer. It still reads as sitting low, which is what geometric
// centering inside a closed shape does to the eye, and the colon makes it
// worse by hanging its weight below the digits' middle. So the run is lifted a
// pixel off the geometric center on purpose.
// The hour numbers are not: they hang free from the scale line with no shape
// around them, and there is no frame for the eye to judge them against.
#define MIN_OPTICAL_LIFT 1

static GBitmap *s_digit_bmp[10];
static GBitmap *s_min_bmp[11];

// One cut, gathered: the six metric tables above plus the two horizontal lines
// that go with them. The drawing code takes a Cut and never learns which one it
// has, so the hours and the minute share every routine below and a new size is
// a row in a table rather than a branch to remember.
typedef struct {
  const uint8_t *adv, *top, *w, *h;
  const int8_t *lsb, *rsb;
  uint8_t cap;  // flat cap height, the optical band
  uint8_t mid;  // top line down to the middle of that band
} Cut;

// Indexed by HourSize — the enum is numbered to match, so the setting is the
// index and there is nothing to keep in step.
static const Cut s_hour_cuts[4] = {
  {s_b_adv34, s_b_top34, s_b_w34, s_b_h34, s_b_lsb34, s_b_rsb34, BMP_CAP_34, BMP_MID_34},
  {s_b_adv48, s_b_top48, s_b_w48, s_b_h48, s_b_lsb48, s_b_rsb48, BMP_CAP_48, BMP_MID_48},
  {s_b_adv60, s_b_top60, s_b_w60, s_b_h60, s_b_lsb60, s_b_rsb60, BMP_CAP_60, BMP_MID_60},
  {s_b_adv80, s_b_top80, s_b_w80, s_b_h80, s_b_lsb80, s_b_rsb80, BMP_CAP_80, BMP_MID_80},
};
// With the colon first, without it second — the order the colon setting picks
// them in.
static const Cut s_min_cuts[2] = {
  {s_m_adv25, s_m_top25, s_m_w25, s_m_h25, s_m_lsb25, s_m_rsb25, BMP_CAP_25, BMP_MID_25},
  {s_m_adv30, s_m_top30, s_m_w30, s_m_h30, s_m_lsb30, s_m_rsb30, BMP_CAP_30, BMP_MID_30},
};
// The cuts in use, so the drawing code stays free of the settings
static const Cut *s_hcut = &s_hour_cuts[0];
static const Cut *s_mcut = &s_min_cuts[0];

// The forty digit images, by cut and then by digit: resource ids are macros,
// so they have to be spelled out.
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
 * Puts the chosen hour cut in place: its ten images and the ink metrics that
 * go with them. Called at startup and whenever something that governs the size
 * changes, so only one cut is ever resident — the largest costs about 6 KB of
 * heap and there is no reason to hold three of them.
 *
 * One setting, one cut, no branch on the clock style — which is what letting
 * the circle go buys. An hour number grows sideways as well as inwards, and
 * near the top of the hour it shares its angle with the minute circle, so a
 * cut that keeps the circle is capped by it. Simulated over every hour and
 * every minute, 48 clears the circle on both clock styles but 60 does not: it
 * passes on a 12-hour dial and fails on a 24-hour one, where the widest hour
 * reads "20" rather than "10". Rather than have one setting mean two sizes
 * depending on a system preference, HOUR_LARGE stops at 48 and everything
 * above it drops the circle. Past that the limit is the neighbouring hour,
 * which both remaining cuts clear on either dial.
 *
 * The simulation runs in screen coordinates, and that part matters: the ink
 * boxes are axis-aligned on the display, so the gap between two of them is not
 * invariant under rotation — measuring it in scale-relative coordinates is the
 * same as assuming the hand points at twelve, and gets the answer wrong in
 * both directions. Tightest passes: HOUR_LARGE, 14.2 px from the circle on a
 * 24-hour dial; HOUR_HUGE, 7.5 px from its neighbour, "22" beside "23". Both
 * are floors — the model gives the number a solid box, and a digit does not
 * fill its corners, so the rendered gap runs about a pixel wider.
 */
static void prv_apply_hour_cut(void) {
  // A stored setting from a future version, or a corrupt one, falls back to the
  // smallest rather than indexing past the table.
  unsigned cut = s_hour_size <= HOUR_HUGE ? s_hour_size : HOUR_STD;
  s_hcut = &s_hour_cuts[cut];
  for (unsigned d = 0; d < 10; d++) {
    gbitmap_destroy(s_digit_bmp[d]);  // null on the first call, which is fine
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

// The colon setting picks the cut, so it also picks which images are resident:
// eleven with the colon, ten without.
static void prv_apply_minute_cut(void) {
  unsigned cut = s_minute_colon ? 0 : 1;
  unsigned n = s_minute_colon ? 11 : 10;
  s_mcut = &s_min_cuts[cut];
  for (unsigned d = 0; d < 11; d++) {
    gbitmap_destroy(s_min_bmp[d]);
    s_min_bmp[d] = d < n ? gbitmap_create_with_resource(s_min_res[cut][d]) : NULL;
  }
}

// The two upper hour sizes stand where the circle would be, so the setting
// yields to them instead of the two overlapping. It is left alone by this and
// takes effect again as soon as the hours come back down.
static bool prv_minute_visible(void) {
  return s_show_minute && s_hour_size < HOUR_LARGER;
}

// Square root by Newton iteration, seeded by halving the exponent in place.
// The toolchain's sqrtf() cannot be used: it reaches for an FPU that watch
// apps do not get, so it runs in the emulator but faults on the watch. Four
// iterations from that seed land within float precision (verified against
// libm over the range the dial feeds it).
static float prv_sqrt(float v) {
  if (v <= 0.0f) {
    return 0.0f;
  }
  union { float f; uint32_t i; } u = { .f = v };
  u.i = (u.i >> 1) + (127u << 22);
  float x = u.f;
  for (int i = 0; i < 4; i++) {
    x = 0.5f * (x + v / x);
  }
  return x;
}

static float prv_abs(float v) {
  return v < 0.0f ? -v : v;
}

// Where the needle ends: just short of the scale circle, or clear of the
// marks. The short tip stops C_HAND_TIP_BACK inside the circle rather than on
// it, so the outer end of the mark it stands on stays visible and the hand
// points at that mark instead of swallowing it.
static float prv_hand_tip(void) {
  return s_hand_mode == HAND_SCALE
      ? C_MARK_MID - C_HAND_TIP_BACK
      : C_MARK_MID + C_HAND_CLEAR;
}

/**
 * Radius that leaves a constant radial gap C_NUM_GAP between the ink of an
 * hour number and the inner end of its tick.
 *
 * Putting the glyph center on a fixed radius instead makes the gap depend on
 * the digits and on the angle: a lone "9" ends up further from its tick than a
 * "10", and off the vertical the number pulls away again as the tick reaches
 * for a narrower part of the glyph run. So the distance is measured from the
 * outline instead of the center: `half_w_px` and half the cut's cap height span
 * the ink box, and `r` is its extent along the tick direction. The box counts as a
 * superellipse (n = 4) rather than a rectangle — a rectangle would hand the
 * diagonal positions the distance to an empty box corner and push them in.
 */
static float prv_num_radius(float deg, float half_w_px) {
  int32_t ta = DEG_TO_TRIGANGLE(deg);
  float tx = prv_abs((float)sin_lookup(ta) / TRIG_MAX_RATIO) / half_w_px;
  float ty = prv_abs((float)cos_lookup(ta) / TRIG_MAX_RATIO) / (s_hcut->cap / 2.0f);
  float tx2 = tx * tx, ty2 = ty * ty;
  float r = 1.0f / prv_sqrt(prv_sqrt(tx2 * tx2 + ty2 * ty2));
  return R_TICK_INNER - C_NUM_GAP - r / s_scale;
}

/**
 * Ink edges of a run of glyphs, measured from the pen: where the first glyph's
 * outline starts and where the last one's ends. The cuts have no kerning, so
 * this is the advances summed and the outer two bearings taken off. The
 * bearings are signed — a "7" at the larger cuts hangs its flag past the
 * advance width.
 */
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
 * Blits a run of glyphs with its ink box centered on `center`, `lift` pixels
 * above it. The glyphs go down from a pen rather than through the layout
 * engine: what has to sit on the anchor is the ink, and centering the advance
 * width instead would put a lopsided digit like "5" (2 px of bearing on the
 * left, 1 on the right) a pixel and a half off.
 *
 * The cap line goes `cut->mid` above the anchor and every glyph hangs from it
 * by its own offset, so the round digits keep the overshoot the flat ones do
 * not have. Compositing is GCompOpSet: the glyphs are white with an alpha ramp
 * rather than white pre-mixed against black, so nothing boxes them in where
 * they meet more than the background.
 */
static void prv_blit_run(GContext *ctx, const Cut *cut, GBitmap *const *bmp,
                         const uint8_t *ix, unsigned n, GPoint center,
                         int16_t lift) {
  int16_t ink_l, ink_r;
  prv_run_ink(cut, ix, n, &ink_l, &ink_r);
  int16_t pen = center.x - (int16_t)((ink_l + ink_r) / 2.0f + 0.5f);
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

// One mark of the scale: a stroke of `len` centered on C_MARK_MID at `deg`.
// The endpoints are inset by the cap radius, so the visual length of the
// round-capped stroke comes out as `len` whatever the width. Marks off the
// display are dropped here — the drawn hour neighborhood spans 120 degrees of
// scale and the display shows less than half of it.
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

// A mark with square ends, for the hour and the half hour of the fine scale.
// graphics_draw_line finishes a wide stroke with a semicircular cap, which at
// that weight turns the bar into a pill; a ruled scale wants the flat end. So
// the bar goes down as a filled quad instead, its corners rotated in scale
// space exactly like the stroke endpoints would be. The path is filled, not
// stroked, so it is drawn without antialiasing — which is the point here.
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

// One dot of the scale, hung from C_MARK_MID like the marks: its outer edge
// sits on that line, so dots and bars share the rim. A filled circle spans
// 2r+1 px, so the radius is derived from the width the dot stands in for
// rather than carried as a second constant — an independently rounded one left
// the dots two pixels fatter than the pills. Off-screen dots are dropped for
// the same reason the marks are: the drawn hour neighborhood is far wider than
// the display.
static void prv_draw_dot(GContext *ctx, float deg, float width) {
  GPoint p = prv_rot(0, -(C_MARK_MID - width / 2), deg);
  int16_t m = (int16_t)(width * s_scale) + 1;
  if (p.x < -m || p.x > s_w + m || p.y < -m || p.y > s_h + m) {
    return;
  }
  graphics_fill_circle(ctx, p, (uint16_t)((width * s_scale - 1.0f) / 2.0f + 0.5f));
}

/**
 * Draws one hour: long tick, its number, the half-hour tick and the
 * 10-minute marks — the port of drawHour()/hourDot()/hourNumber().
 */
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
    // The hour and the half hour lead both ruled scales, and they lead by
    // weight as well as length: at the needle's width, with square ends, which
    // takes filling a quad — a wide stroke gets a semicircular cap and rounds
    // into a pill, and a ruled scale wants the flat end.
    prv_draw_bar(ctx, a, C_HOUR_LEN, C_FINE_HOUR_W);
    prv_draw_bar(ctx, a + 15, C_HOUR_SLEN, C_FINE_HOUR_W);
    if (s_scale_style == SCALE_QUARTERS) {
      // 60 / 30 / 15 / 5, shorter with every subdivision and all of it
      // strokes: a quarter contains exactly three five-minute marks, so the
      // hierarchy never has to interleave two counting systems. Reading past
      // the quarter is what a scale of this kind is for — the marks are a
      // ruler, not a decoration.
      for (unsigned i = 0; i < 2; i++) {
        prv_draw_mark(ctx, a + quarter_offsets[i], C_QUARTER_LEN, C_FINE_W);
      }
      for (unsigned i = 0; i < 8; i++) {
        prv_draw_mark(ctx, a + five_offsets[i], C_FIVE_LEN, C_FINE_W);
      }
    } else {
      // 60 / 30 / 10 with a dot at five. The tenths divide the hour the way a
      // clock face does, and the dot keeps the finest step from competing with
      // the bar above it.
      for (unsigned i = 0; i < 4; i++) {
        prv_draw_mark(ctx, a + ten_offsets[i], C_FINE_TEN_LEN, C_FINE_W);
      }
      for (unsigned i = 0; i < 6; i++) {
        prv_draw_dot(ctx, a + dot5_offsets[i], C_DOT5_W);
      }
    }
  } else {
    // Long pill at the full hour, short one at the half hour, dots between
    prv_draw_mark(ctx, a, C_HOUR_LEN, C_HOUR_W);
    prv_draw_mark(ctx, a + 15, C_HOUR_SLEN, C_HOUR_W);
    for (unsigned i = 0; i < 4; i++) {
      prv_draw_dot(ctx, a + ten_offsets[i], C_HOUR_W);
    }
  }

  // Hour number inside the ticks, its ink a fixed gap away from the tick. The
  // radius needs the ink width, so the run is measured before it is placed.
  char buf[4];
  snprintf(buf, sizeof(buf), "%d", disp);
  uint8_t ix[3];
  unsigned n = 0;
  for (const char *c = buf; *c; c++) {
    ix[n++] = *c - '0';
  }
  int16_t ink_l, ink_r;
  prv_run_ink(s_hcut, ix, n, &ink_l, &ink_r);
  GPoint np = prv_rot(0, -prv_num_radius(a, (ink_r - ink_l) / 2.0f), a);
  // No optical lift here: the numbers hang free from the scale line with no
  // shape around them for the eye to judge against.
  prv_blit_run(ctx, s_hcut, s_digit_bmp, ix, n, np, 0);
}

/**
 * Draws the digital minute in the hollow red circle riding on the hand —
 * the port of drawNumber(). Reusable for the gauge center values later.
 */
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

  // The colon is index 10 of its cut, so the run carries glyph indices rather
  // than characters and goes down through the same routine as the hour's.
  uint8_t ix[3];
  unsigned n = 0;
  if (s_minute_colon) {
    ix[n++] = 10;
  }
  ix[n++] = s_now.tm_min / 10;
  ix[n++] = s_now.tm_min % 10;
  prv_blit_run(ctx, s_mcut, s_min_bmp, ix, n, mc, MIN_OPTICAL_LIFT);
}

// Uppercases in place, including UTF-8 Latin-1-supplement letters (ä→Ä …),
// which localized strftime output contains and ASCII toupper() misses.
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

// is_charging drops to false once a plugged-in watch is full, so both flags
// together are what "on the charger" means.
static bool prv_is_plugged(BatteryChargeState c) {
  return c.is_charging || c.is_plugged;
}

// Traffic-light coding for the battery level. The darker green and red keep
// the white percentage readable on top of the fill.
static GColor prv_batt_color(int pct) {
  if (pct <= 20) {
    return GColorDarkCandyAppleRed;
  }
  if (pct <= 50) {
    return GColorChromeYellow;  // GColorOrange reads as another red next to the accent
  }
  return GColorIslamicGreen;
}

/**
 * Draws the temporary date overlay: a centered pill with an accent border,
 * the full weekday on top and day + month below, following the watch
 * language. Lives on its own layer so it can slide in and out.
 *
 * On the battery page the same shell is reused — width included, so it stays
 * put across the flip — and the inside becomes a gauge: the level fills from
 * the left, the percentage sits centered on top of it.
 */
static void prv_pill_draw(Layer *layer, GContext *ctx) {
  graphics_context_set_antialiased(ctx, true);
  char wday[24], date[16];
  strftime(wday, sizeof(wday), "%A", &s_now);
  strftime(date, sizeof(date), "%d %b", &s_now);
  prv_upcase(wday);
  prv_upcase(date);

  GRect probe = GRect(0, 0, s_w, 60);
  GSize small_sz = graphics_text_layout_get_content_size(
      wday, s_pill_small_font, probe, GTextOverflowModeFill, GTextAlignmentCenter);
  GSize big_sz = graphics_text_layout_get_content_size(
      date, s_pill_big_font, probe, GTextOverflowModeFill, GTextAlignmentCenter);

  GPoint c = GPoint(s_w / 2, s_h / 2);
  int16_t half_w = (small_sz.w > big_sz.w ? small_sz.w : big_sz.w) / 2
                   + (int16_t)(C_PILL_PAD * s_scale);
  if (half_w > s_w / 2 - 2) {
    half_w = s_w / 2 - 2;  // very long localized weekdays: cap at the screen
  }
  int16_t half_h = (int16_t)(C_PILL_HALF_H * s_scale);
  uint16_t radius = (uint16_t)(C_PILL_R * s_scale);
  uint16_t border = (uint16_t)(C_PILL_BORDER * s_scale + 0.5f);

  graphics_context_set_fill_color(ctx, s_accent);
  graphics_fill_rect(ctx, GRect(c.x - half_w, c.y - half_h, half_w * 2, half_h * 2),
                     radius, GCornersAll);
  GRect inner = GRect(c.x - half_w + border, c.y - half_h + border,
                      (half_w - border) * 2, (half_h - border) * 2);
  uint16_t inner_r = radius > border ? radius - border : 2;
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, inner, inner_r, GCornersAll);

  // Battery level, swept in from the left. It sits inside a dark gap so a low
  // level never merges with the border. Drawn whenever the morph has any
  // progress, so it also runs under the date on the way back out.
  BatteryChargeState batt = battery_state_service_peek();
  if (s_fill > 0.0f) {
    int16_t gap = (int16_t)(C_PILL_GAP * s_scale + 0.5f);
    GRect track = GRect(inner.origin.x + gap, inner.origin.y + gap,
                        inner.size.w - 2 * gap, inner.size.h - 2 * gap);
    uint16_t track_r = inner_r > (uint16_t)gap ? inner_r - gap : 2;
    int16_t fill_w = (int16_t)(track.size.w * (batt.charge_percent / 100.0f) * s_fill + 0.5f);
    if (fill_w > 0) {
      uint16_t r = track_r;
      if (fill_w < (int16_t)(2 * r)) {
        r = fill_w / 2;  // narrow slivers: shrink the radius instead of clipping
      }
      graphics_context_set_fill_color(ctx, prv_batt_color(batt.charge_percent));
      graphics_fill_rect(ctx, GRect(track.origin.x, track.origin.y, fill_w, track.size.h),
                         r, fill_w >= track.size.w ? GCornersAll : GCornersLeft);
    }
  }

  graphics_context_set_text_color(ctx, GColorWhite);
  if (s_pill_page_batt) {
    char pct[8];
    snprintf(pct, sizeof(pct), "%d%%", batt.charge_percent);
    // While charging the bolt and the value are centered as one group, so
    // they never collide however wide the number gets.
    int16_t shift = 0, bolt_x = 0;
    bool charging = prv_is_plugged(batt);
    if (charging) {
      GSize sz = graphics_text_layout_get_content_size(
          pct, s_pill_big_font, probe, GTextOverflowModeFill, GTextAlignmentCenter);
      int16_t group = (int16_t)((C_BOLT_W + C_BOLT_GAP) * s_scale);
      shift = group / 2;
      bolt_x = c.x - sz.w / 2 - shift;
    }
    prv_draw_text_centered(ctx, pct, s_pill_big_font, GPoint(c.x + shift, c.y),
                           PILL_BIG_DY);
    if (charging) {
      graphics_context_set_fill_color(ctx, GColorWhite);
      gpath_move_to(s_bolt_path, GPoint(bolt_x, c.y));
      gpath_draw_filled(ctx, s_bolt_path);
    }
  } else {
    prv_draw_text_centered(ctx, wday, s_pill_small_font,
                           GPoint(c.x, c.y - (int16_t)(C_PILL_SMALL_Y * s_scale)),
                           PILL_SMALL_DY);
    prv_draw_text_centered(ctx, date, s_pill_big_font,
                           GPoint(c.x, c.y + (int16_t)(C_PILL_BIG_Y * s_scale)),
                           PILL_BIG_DY);
  }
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
    // Round-capped needle from the (offscreen) scale center to just beyond
    // the ticks; endpoint inset by the cap radius so the visual tip lands on
    // the tip radius. No rounding up on the width: the round cap already makes
    // the stroke look heavier than the sharp polygon of the same width.
    graphics_context_set_stroke_color(ctx, s_accent);
    graphics_context_set_stroke_width(ctx, (uint8_t)(C_HAND_W * s_scale));
    graphics_draw_line(ctx, s_rotc,
                       prv_rot(0, -(prv_hand_tip() - C_HAND_W / 2), s_angle));
  }

  // The minute circle pauses while the pill is up — a half-covered ring
  // peeking out behind the pill looks accidental
  if (prv_minute_visible() && s_pill_state == PILL_HIDDEN) {
    prv_draw_minute_circle(ctx);
  }
}

static void prv_pill_anim_stopped(Animation *anim, bool finished, void *context) {
  if (!finished) {
    return;  // interrupted by a new slide, its handler takes over
  }
  if (s_pill_state == PILL_IN) {
    s_pill_state = PILL_SHOWN;
  } else if (s_pill_state == PILL_OUT) {
    s_pill_state = PILL_HIDDEN;
    layer_set_hidden(s_pill_layer, true);
    layer_mark_dirty(s_dial_layer);
  }
}

// Layer frame that parks the pill just above the top edge, out of sight.
static GRect prv_pill_off_frame(void) {
  int16_t clear = (int16_t)((C_PILL_HALF_H + C_PILL_CLEAR) * s_scale);
  return GRect(0, -(s_h / 2 + clear), s_w, s_h);
}

// Slides the pill layer from its current position to on-screen (in) or to
// just above the top edge (out), notification style.
static void prv_pill_slide(bool in) {
  GRect on = GRect(0, 0, s_w, s_h);
  GRect off = prv_pill_off_frame();
  PropertyAnimation *pa =
      property_animation_create_layer_frame(s_pill_layer, NULL, in ? &on : &off);
  Animation *anim = property_animation_get_animation(pa);
  animation_set_duration(anim, PILL_SLIDE_MS);
  animation_set_curve(anim, in ? AnimationCurveEaseOut : AnimationCurveEaseIn);
  animation_set_handlers(anim, (AnimationHandlers) {
    .stopped = prv_pill_anim_stopped,
  }, NULL);
  animation_schedule(anim);
}

static void prv_fill_update(Animation *anim, const AnimationProgress progress) {
  float p = (float)progress / ANIMATION_NORMALIZED_MAX;
  p = p < 0.0f ? 0.0f : (p > 1.0f ? 1.0f : p);
  s_fill = s_fill_from + (s_fill_to - s_fill_from) * p;
  layer_mark_dirty(s_pill_layer);
}

static void prv_fill_stopped(Animation *anim, bool finished, void *context) {
  s_fill_anim = NULL;  // Pebble auto-destroys the animation here
}

// Flips the pill between the date and the battery gauge. The level animates
// from wherever it currently stands, so a quick double shake doesn't jump.
static void prv_pill_flip(void) {
  if (s_fill_anim) {
    animation_unschedule(s_fill_anim);
    s_fill_anim = NULL;
  }
  s_pill_page_batt = !s_pill_page_batt;
  s_fill_from = s_fill;
  s_fill_to = s_pill_page_batt ? 1.0f : 0.0f;

  static const AnimationImplementation impl = { .update = prv_fill_update };
  s_fill_anim = animation_create();
  animation_set_implementation(s_fill_anim, &impl);
  animation_set_duration(s_fill_anim, PILL_FILL_MS);
  animation_set_curve(s_fill_anim, AnimationCurveEaseInOut);
  animation_set_handlers(s_fill_anim, (AnimationHandlers) {
    .stopped = prv_fill_stopped,
  }, NULL);
  animation_schedule(s_fill_anim);
  layer_mark_dirty(s_pill_layer);  // the text swaps right away
}

static bool prv_charging(void) {
  return prv_is_plugged(battery_state_service_peek());
}

// True while the gauge is the resting state, i.e. on the charger and not
// shaken away for this session.
static bool prv_gauge_resting(void) {
  return s_pill_battery && !s_charge_dismissed && prv_charging();
}

static void prv_pill_cancel_timer(void) {
  if (s_pill_timer) {
    app_timer_cancel(s_pill_timer);
    s_pill_timer = NULL;
  }
}

static void prv_pill_close(void) {
  prv_pill_cancel_timer();
  if (s_pill_state == PILL_IN || s_pill_state == PILL_SHOWN) {
    s_pill_state = PILL_OUT;
    prv_pill_slide(false);
  }
}

static void prv_pill_timeout(void *data) {
  s_pill_timer = NULL;
  // While the gauge rests the pill stays up: a shake that flipped to the date
  // falls back to the gauge instead of sliding out.
  if (prv_gauge_resting() && (s_pill_state == PILL_IN || s_pill_state == PILL_SHOWN)) {
    if (!s_pill_page_batt) {
      prv_pill_flip();
    }
    return;
  }
  prv_pill_close();
}

// Slides the pill in on the date page. No-op if it is already up.
static bool prv_pill_open(void) {
  if (s_pill_state != PILL_HIDDEN && s_pill_state != PILL_OUT) {
    return false;
  }
  animation_unschedule_all();
  if (s_pill_state == PILL_HIDDEN) {
    // Park the layer above the screen so the slide starts off-screen
    layer_set_frame(s_pill_layer, prv_pill_off_frame());
    layer_set_hidden(s_pill_layer, false);
    layer_mark_dirty(s_dial_layer);  // pause the minute circle right away
  }
  s_pill_page_batt = false;  // a fresh pill always opens on the date
  s_fill = 0.0f;             // s_fill_anim was cleared by the unschedule above
  s_pill_state = PILL_IN;
  prv_pill_slide(true);
  return true;
}

static void prv_pill_arm_timer(void) {
  if (s_pill_timer) {
    app_timer_reschedule(s_pill_timer, PILL_TIMEOUT_MS);
  } else {
    s_pill_timer = app_timer_register(PILL_TIMEOUT_MS, prv_pill_timeout, NULL);
  }
}

static void prv_tap_handler(AccelAxisType axis, int32_t direction) {
  if (!s_shake_pill) {
    return;
  }
  // Sustained motion (cycling, running) rather than a glance at the wrist:
  // drop the pill and keep it down until the wrist truly settles. Every tap
  // pushes that calm out, so the mute holds for as long as the ride does. The
  // resting gauge on the charger is left alone — nothing is shaking there, and
  // it is meant to stay up.
  time_t now = time(NULL);
  time_t gap = now - s_last_tap;
  s_last_tap = now;
  if (s_shake_muted) {
    if (gap < SHAKE_RELEASE_S) {
      return;
    }
    s_shake_muted = false;
    s_tap_run = 1;
  } else {
    s_tap_run = (gap <= SHAKE_BURST_S) ? s_tap_run + 1 : 1;
    if (s_tap_run >= SHAKE_BURST_N && !prv_gauge_resting()) {
      s_shake_muted = true;
      prv_pill_close();
      return;
    }
  }

  if (prv_pill_open()) {
    prv_pill_arm_timer();
    return;
  }
  // Pill is already up. Watchfaces get no button events, so the shake also
  // has to serve as the back button: on the charger it walks gauge -> date ->
  // dial, and the dial then stays free until the cable is touched again.
  if (prv_gauge_resting() && !s_pill_page_batt) {
    s_charge_dismissed = true;
    prv_pill_close();
    return;
  }
  if (s_pill_battery) {
    prv_pill_flip();
  }
  prv_pill_arm_timer();
}

// Brings the gauge up on the battery page. While plugged in it stays up with
// no timer, so the level is on screen for as long as the watch is charging;
// unplugged it is a normal timed peek at the level just reached.
static void prv_pill_show_battery(bool keep) {
  prv_pill_open();
  if (!s_pill_page_batt) {
    prv_pill_flip();
  }
  if (keep) {
    prv_pill_cancel_timer();
  } else {
    prv_pill_arm_timer();
  }
  layer_mark_dirty(s_pill_layer);  // bolt appears / disappears with the cable
}

// Plugging in or unplugging the charger shows the gauge by itself — the one
// moment the level matters without being asked for. The service also fires on
// every level change, so only the plug state is acted on.
static void prv_battery_handler(BatteryChargeState charge) {
  bool plugged = prv_is_plugged(charge);
  if (plugged == s_was_plugged) {
    // Level-only update: keep a resting gauge current instead of letting it
    // show the value it happened to come up with.
    if (s_pill_page_batt && s_pill_state != PILL_HIDDEN) {
      layer_mark_dirty(s_pill_layer);
    }
    return;
  }
  s_was_plugged = plugged;
  s_charge_dismissed = false;  // a cable change starts a fresh session
  if (s_pill_battery) {
    prv_pill_show_battery(plugged);
  }
}

static void prv_tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  prv_update_time();
  prv_set_rotc();
  layer_mark_dirty(s_dial_layer);
}

static void prv_build_hand_path(void) {
  // Full-height bar through the screen center
  float hhw = C_HAND_FULL_W / 2 * s_scale;
  float hl = REF_H * s_scale;
  s_hand_points[0] = GPoint((int16_t)-hhw, (int16_t)-hl);
  s_hand_points[1] = GPoint((int16_t)hhw, (int16_t)-hl);
  s_hand_points[2] = GPoint((int16_t)hhw, (int16_t)hl);
  s_hand_points[3] = GPoint((int16_t)-hhw, (int16_t)hl);

  static GPathInfo hand_info = {4, NULL};
  hand_info.points = s_hand_points;
  s_hand_path = gpath_create(&hand_info);

  // The scale bar carries no points of its own: prv_draw_bar() writes screen
  // coordinates straight into s_bar_points before each fill, so the path stays
  // unrotated and unmoved and one allocation serves every mark.
  static GPathInfo bar_info = {4, NULL};
  bar_info.points = s_bar_points;
  s_bar_path = gpath_create(&bar_info);
}

// Charging bolt around its own center, so gpath_move_to() places it directly.
static void prv_build_bolt_path(void) {
  float w = C_BOLT_W / 2 * s_scale, h = C_BOLT_H / 2 * s_scale;
  s_bolt_points[0] = GPoint((int16_t)w, (int16_t)-h);
  s_bolt_points[1] = GPoint((int16_t)-w, (int16_t)(h * 0.15f));
  s_bolt_points[2] = GPoint((int16_t)(w * 0.1f), (int16_t)(h * 0.15f));
  s_bolt_points[3] = GPoint((int16_t)-w, (int16_t)h);
  s_bolt_points[4] = GPoint((int16_t)w, (int16_t)(-h * 0.15f));
  s_bolt_points[5] = GPoint((int16_t)(-w * 0.1f), (int16_t)(-h * 0.15f));

  static GPathInfo bolt_info = {6, NULL};
  bolt_info.points = s_bolt_points;
  s_bolt_path = gpath_create(&bolt_info);
}

// A tuple carries however many bytes the sender packed into it, so read it by
// its length; value->int32 on a narrower tuple would read past its end.
static int32_t prv_tuple_int(const Tuple *t) {
  if (t->type == TUPLE_CSTRING) {
    return atoi(t->value->cstring);  // a select can come over as text
  }
  switch (t->length) {
    case 0:  return 0;
    case 1:  return t->value->int8;
    case 2:  return t->value->int16;
    default: return t->value->int32;
  }
}

static void prv_inbox_received(DictionaryIterator *iter, void *context) {
  Tuple *t = dict_find(iter, MESSAGE_KEY_HAND_STYLE);
  if (t) {
    int32_t v = prv_tuple_int(t);
    s_hand_mode = (v == HAND_FULL || v == HAND_SCALE) ? v : HAND_NEEDLE;
    persist_write_int(PERSIST_KEY_HAND_MODE, s_hand_mode);
  }

  t = dict_find(iter, MESSAGE_KEY_SHOW_MINUTE);
  if (t) {
    s_show_minute = prv_tuple_int(t) != 0;
    persist_write_bool(PERSIST_KEY_SHOW_MINUTE, s_show_minute);
  }

  t = dict_find(iter, MESSAGE_KEY_PILL_BATTERY);
  if (t) {
    s_pill_battery = prv_tuple_int(t) != 0;
    persist_write_bool(PERSIST_KEY_PILL_BATTERY, s_pill_battery);
  }

  t = dict_find(iter, MESSAGE_KEY_MINUTE_COLON);
  if (t) {
    bool colon = prv_tuple_int(t) != 0;
    if (colon != s_minute_colon) {
      s_minute_colon = colon;
      prv_apply_minute_cut();  // the setting picks the cut, so it picks the images
    }
    persist_write_bool(PERSIST_KEY_MINUTE_COLON, s_minute_colon);
  }

  t = dict_find(iter, MESSAGE_KEY_SHAKE_PILL);
  if (t) {
    s_shake_pill = prv_tuple_int(t) != 0;
    persist_write_bool(PERSIST_KEY_SHAKE_PILL, s_shake_pill);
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
  s_pill_small_font = fonts_load_custom_font(resource_get_handle(PILL_SMALL_FONT_RES));
  s_pill_big_font = fonts_load_custom_font(resource_get_handle(PILL_BIG_FONT_RES));
  prv_build_hand_path();
  prv_build_bolt_path();
  prv_update_time();
  prv_set_rotc();

  s_dial_layer = layer_create(bounds);
  layer_set_update_proc(s_dial_layer, prv_dial_draw);
  layer_add_child(root, s_dial_layer);

  s_pill_layer = layer_create(bounds);
  layer_set_update_proc(s_pill_layer, prv_pill_draw);
  layer_set_hidden(s_pill_layer, true);
  layer_add_child(root, s_pill_layer);

  // Coming back from the firmware charging screen rebuilds the watchface, so
  // pick the gauge back up if the cable is still in.
  if (s_pill_battery && prv_charging()) {
    prv_pill_show_battery(true);
  }
}

static void prv_window_unload(Window *window) {
  animation_unschedule_all();
  layer_destroy(s_pill_layer);
  layer_destroy(s_dial_layer);
  fonts_unload_custom_font(s_pill_small_font);
  fonts_unload_custom_font(s_pill_big_font);
  gpath_destroy(s_hand_path);
  gpath_destroy(s_bar_path);
  gpath_destroy(s_bolt_path);
  for (unsigned d = 0; d < 10; d++) {
    gbitmap_destroy(s_digit_bmp[d]);
  }
  for (unsigned d = 0; d < 11; d++) {
    gbitmap_destroy(s_min_bmp[d]);
  }
}

// Settings arriving over app message are checked against their enum before
// they are stored; ones read back out of the persist store are not, and a
// downgrade or a corrupt slot would otherwise select a dial nobody drew.
static uint8_t prv_clamp(int32_t v, uint8_t max, uint8_t fallback) {
  return (v >= 0 && v <= max) ? (uint8_t)v : fallback;
}

static void prv_init(void) {
  setlocale(LC_ALL, "");  // localized strftime for the date pill
  if (persist_exists(PERSIST_KEY_HAND_MODE)) {
    s_hand_mode = prv_clamp(persist_read_int(PERSIST_KEY_HAND_MODE),
                            HAND_SCALE, HAND_NEEDLE);
  } else {
    // Upgrade from when this was a plain "full length" toggle
    s_hand_mode = persist_read_bool(PERSIST_KEY_HAND_FULL) ? HAND_FULL : HAND_NEEDLE;
  }
  s_show_minute = persist_exists(PERSIST_KEY_SHOW_MINUTE)
      ? persist_read_bool(PERSIST_KEY_SHOW_MINUTE) : true;
  s_pill_battery = persist_exists(PERSIST_KEY_PILL_BATTERY)
      ? persist_read_bool(PERSIST_KEY_PILL_BATTERY) : true;
  if (persist_exists(PERSIST_KEY_SCALE_STYLE)) {
    s_scale_style = prv_clamp(persist_read_int(PERSIST_KEY_SCALE_STYLE),
                              SCALE_QUARTERS, SCALE_QUARTERS);
  } else if (persist_exists(PERSIST_KEY_FINE_TICKS)) {
    // Upgrade from when this was a plain "fine ticks" toggle: off was the
    // classic dial, on was the tenths, and the enum is numbered to match. It
    // does not land on the new default — a watch that has the toggle on chose
    // the tenths dial, and an upgrade is no place to overrule that.
    s_scale_style = persist_read_bool(PERSIST_KEY_FINE_TICKS)
        ? SCALE_TENTHS : SCALE_CLASSIC;
  } else {
    s_scale_style = SCALE_QUARTERS;
  }
  s_shake_pill = persist_exists(PERSIST_KEY_SHAKE_PILL)
      ? persist_read_bool(PERSIST_KEY_SHAKE_PILL) : true;
  s_minute_colon = persist_exists(PERSIST_KEY_MINUTE_COLON)
      ? persist_read_bool(PERSIST_KEY_MINUTE_COLON) : false;
  if (persist_exists(PERSIST_KEY_HOUR_SIZE_4)) {
    s_hour_size = prv_clamp(persist_read_int(PERSIST_KEY_HOUR_SIZE_4),
                            HOUR_HUGE, HOUR_STD);
  } else if (persist_exists(PERSIST_KEY_HOUR_SIZE)) {
    // Upgrade from the three-step scale, where 2 was the biggest cut and is
    // now 3. Carried over rather than reset: the step below it did not exist,
    // so there is no value the old 2 could honestly mean but the new 3.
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
  accel_tap_service_subscribe(prv_tap_handler);
  s_was_plugged = prv_charging();
  battery_state_service_subscribe(prv_battery_handler);
}

static void prv_deinit(void) {
  battery_state_service_unsubscribe();
  accel_tap_service_unsubscribe();
  tick_timer_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
