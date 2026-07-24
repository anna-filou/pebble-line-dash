/**
 * Line Dash — analog watchface for Pebble Time 2 (emery) and Round 2 (gabbro).
 *
 * Port of the Bangle.js app "Line Dash" by pagnotta:
 * https://github.com/pagnotta/BangleApps/tree/master/apps/line_dash
 *
 * Dial engine: the hour scale lives on a virtual circle whose center sits
 * `C_RADIUS` behind the screen center, opposite the hand direction. Per frame
 * only the visible neighborhood (current hour +-2) is drawn from rotated
 * points — a direct port of the original rotatePoints() approach. All design
 * constants are in Bangle.js reference units (176 px screen) and scaled by
 * `s_scale` at runtime. Ticks and dots are centered on the scale circle
 * `C_MARK_MID` and drawn as round-capped strokes (pill shape).
 */

#include <pebble.h>
#include "message_keys.auto.h"

#define MEASURE 0     // 1 = draw only the minute circle, for centering measurements

// --- Design constants (Bangle.js 176 px reference) ---
#define REF_H 176.0f
#define C_RADIUS 180.0f     // offset of the scale rotation center
#define C_HOUR_LEN 30.0f    // long tick length
#define C_HOUR_SLEN 20.0f   // short tick length
#define C_HOUR_W 8.0f       // tick width
#define C_HAND_W 6.0f       // needle hand width
#define C_HAND_FULL_W 8.0f  // full-length hand width (reads thinner on e-paper, so heavier)
#define C_HOUR_RAD 4.0f     // dot radius
#define C_NUM_SIZE 22.0f    // minute circle radius

// Element radii relative to C_RADIUS: the offsets fix each element's position
// on screen, so C_RADIUS alone controls the curvature (field of view) of the
// scale — smaller radius = stronger curvature = more hours visible.
#define C_MARK_MID (C_RADIUS + 51.0f)  // scale circle the centered marks sit on
#define R_NUM (C_RADIUS + 10.0f)       // hour number radius
#define R_MINC (C_RADIUS - 54.0f)      // minute circle radius
#define R_HAND_TIP (C_MARK_MID + C_HOUR_LEN / 2 + 15.0f)  // visual hand tip clearly past the ticks

// Typography: hour numbers in system Bitham (Gotham); the minute digits in
// bundled Montserrat SemiBold (SIL OFL, the closest free relative) because
// Bitham has no cut small enough for the minute-to-hour ratio (~0.7).
// DY places the visual glyph center on the anchor (measured in the emulator);
// DX compensates the colon: advance-width centering puts the ink ~2 px left.
#if PBL_DISPLAY_WIDTH == 260
#define HOUR_FONT_KEY FONT_KEY_BITHAM_42_MEDIUM_NUMBERS
#define HOUR_FONT_DY 26
#define MIN_FONT_RES RESOURCE_ID_FONT_MONTSERRAT_32
#define MIN_FONT_DY 21
#define MIN_FONT_DX 1
#else
#define HOUR_FONT_KEY FONT_KEY_BITHAM_34_MEDIUM_NUMBERS
#define HOUR_FONT_DY 22
#define MIN_FONT_RES RESOURCE_ID_FONT_MONTSERRAT_25
#define MIN_FONT_DY 16
#define MIN_FONT_DX 1
#endif

// --- Settings ---
#define PERSIST_KEY_HAND_FULL 1
#define PERSIST_KEY_ACCENT 2

static Window *s_window;
static Layer *s_dial_layer;
static GFont s_hour_font, s_min_font;

static bool s_hand_full;    // true = hand across the whole dial, false = needle tip
static GColor s_accent;     // hand and minute circle color

static int16_t s_w, s_h;
static float s_scale;
static float s_angle;       // hour hand angle in degrees
static GPoint s_rotc;       // scale rotation center for the current angle

// Full-length hand polygon in scaled screen units, rotated via GPath
static GPoint s_hand_points[4];
static GPath *s_hand_path;

static void prv_update_time(void) {
  time_t t = time(NULL);
  struct tm *lt = localtime(&t);
  s_angle = 30.0f * (lt->tm_hour % 12) + lt->tm_min / 2.0f;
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
// from the drawing box top to the visual glyph center for that font.
static void prv_draw_text_centered(GContext *ctx, const char *str, GFont font,
                                   GPoint center, int16_t dy) {
  GRect box = GRect(center.x - 60, center.y - dy, 120, dy * 2 + 10);
  graphics_draw_text(ctx, str, font, box, GTextOverflowModeFill,
                     GTextAlignmentCenter, NULL);
}

/**
 * Draws one hour: long tick, its number, the half-hour tick and the
 * 10-minute dots — the port of drawHour()/hourDot()/hourNumber().
 */
static void prv_draw_hour(GContext *ctx, int raw) {
  bool h24 = clock_is_24h_style();
  int disp = h24 ? ((raw % 24) + 24) % 24 : ((raw - 1) % 12 + 12) % 12 + 1;
  float a = 30.0f * raw;

  // Long tick at the full hour, short tick at the half hour: thick
  // round-capped lines; endpoints inset by the cap radius so the visual
  // pill length stays C_HOUR_LEN / C_HOUR_SLEN.
  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_context_set_stroke_width(ctx, (uint8_t)(C_HOUR_W * s_scale + 0.5f));
  float t_half = C_HOUR_LEN / 2 - C_HOUR_W / 2;
  graphics_draw_line(ctx, prv_rot(0, -(C_MARK_MID - t_half), a),
                          prv_rot(0, -(C_MARK_MID + t_half), a));
  float s_half = C_HOUR_SLEN / 2 - C_HOUR_W / 2;
  graphics_draw_line(ctx, prv_rot(0, -(C_MARK_MID - s_half), a + 15),
                          prv_rot(0, -(C_MARK_MID + s_half), a + 15));

  // 10-minute dots on the scale circle
  graphics_context_set_fill_color(ctx, GColorWhite);
  static const float mark_offsets[] = {5, 10, 20, 25};
  for (unsigned i = 0; i < 4; i++) {
    GPoint p = prv_rot(0, -C_MARK_MID, a + mark_offsets[i]);
    graphics_fill_circle(ctx, p, (uint16_t)(C_HOUR_RAD * s_scale + 0.5f));
  }

  // Hour number inside the ticks
  char buf[4];
  snprintf(buf, sizeof(buf), "%d", disp);
  GPoint np = prv_rot(0, -R_NUM, a);
  graphics_context_set_text_color(ctx, GColorWhite);
  prv_draw_text_centered(ctx, buf, s_hour_font, np, HOUR_FONT_DY);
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

  time_t t = time(NULL);
  struct tm *lt = localtime(&t);
  char buf[6];
  snprintf(buf, sizeof(buf), ":%02d", lt->tm_min);
  graphics_context_set_text_color(ctx, GColorWhite);
  GPoint tc = GPoint(mc.x + MIN_FONT_DX, mc.y);
  prv_draw_text_centered(ctx, buf, s_min_font, tc, MIN_FONT_DY);
}

static void prv_dial_draw(Layer *layer, GContext *ctx) {
  graphics_context_set_antialiased(ctx, true);

#if !MEASURE
  time_t t = time(NULL);
  int h = localtime(&t)->tm_hour;
  for (int i = -2; i <= 2; i++) {
    prv_draw_hour(ctx, h + i);
  }

  // Hand on top of the scale
  if (s_hand_full) {
    graphics_context_set_fill_color(ctx, s_accent);
    gpath_rotate_to(s_hand_path, DEG_TO_TRIGANGLE(s_angle));
    gpath_move_to(s_hand_path, GPoint(s_w / 2, s_h / 2));
    gpath_draw_filled(ctx, s_hand_path);
  } else {
    // Round-capped needle from the (offscreen) scale center to just beyond
    // the ticks; endpoint inset by the cap radius so the visual tip lands on
    // R_HAND_TIP. No rounding up on the width: the round cap already makes
    // the stroke look heavier than the sharp polygon of the same width.
    graphics_context_set_stroke_color(ctx, s_accent);
    graphics_context_set_stroke_width(ctx, (uint8_t)(C_HAND_W * s_scale));
    graphics_draw_line(ctx, s_rotc,
                       prv_rot(0, -(R_HAND_TIP - C_HAND_W / 2), s_angle));
  }
#endif

  prv_draw_minute_circle(ctx);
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
}

static void prv_inbox_received(DictionaryIterator *iter, void *context) {
  Tuple *t = dict_find(iter, MESSAGE_KEY_HAND_STYLE);
  if (t) {
    s_hand_full = t->value->int32 != 0;
    persist_write_bool(PERSIST_KEY_HAND_FULL, s_hand_full);
  }

  t = dict_find(iter, MESSAGE_KEY_ACCENT_COLOR);
  if (t) {
    persist_write_int(PERSIST_KEY_ACCENT, t->value->int32);
    s_accent = GColorFromHEX(t->value->int32);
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
  s_hour_font = fonts_get_system_font(HOUR_FONT_KEY);
  s_min_font = fonts_load_custom_font(resource_get_handle(MIN_FONT_RES));
  prv_build_hand_path();
  prv_update_time();
  prv_set_rotc();

  s_dial_layer = layer_create(bounds);
  layer_set_update_proc(s_dial_layer, prv_dial_draw);
  layer_add_child(root, s_dial_layer);
}

static void prv_window_unload(Window *window) {
  layer_destroy(s_dial_layer);
  fonts_unload_custom_font(s_min_font);
  gpath_destroy(s_hand_path);
}

static void prv_init(void) {
  s_hand_full = persist_read_bool(PERSIST_KEY_HAND_FULL);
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
}

static void prv_deinit(void) {
  tick_timer_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
