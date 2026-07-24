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
#include <ctype.h>
#include <locale.h>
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

// Date pill overlay (wrist shake), port of drawOverlayPill()/drawDateOverlay().
// Slides in from the top like a system notification and back out on timeout.
#define PILL_TIMEOUT_MS 5000
#define PILL_SLIDE_MS 300
#define C_PILL_HALF_H 29.0f   // pill half height
#define C_PILL_PAD 14.0f      // horizontal padding beyond the widest text line
#define C_PILL_BORDER 4.0f    // border thickness
#define C_PILL_R 10.0f        // corner radius
#define C_PILL_SMALL_Y 11.0f  // weekday line offset above the center
#define C_PILL_BIG_Y 13.0f    // date line offset below the center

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
#define PILL_SMALL_FONT_RES RESOURCE_ID_FONT_MONTSERRAT_P30
#define PILL_SMALL_DY 19
#define PILL_BIG_FONT_RES RESOURCE_ID_FONT_MONTSERRAT_P40
#define PILL_BIG_DY 26
#else
#define HOUR_FONT_KEY FONT_KEY_BITHAM_34_MEDIUM_NUMBERS
#define HOUR_FONT_DY 22
#define MIN_FONT_RES RESOURCE_ID_FONT_MONTSERRAT_25
#define MIN_FONT_DY 16
#define MIN_FONT_DX 1
#define PILL_SMALL_FONT_RES RESOURCE_ID_FONT_MONTSERRAT_P24
#define PILL_SMALL_DY 15
#define PILL_BIG_FONT_RES RESOURCE_ID_FONT_MONTSERRAT_P30
#define PILL_BIG_DY 19
#endif

// --- Settings ---
#define PERSIST_KEY_HAND_FULL 1
#define PERSIST_KEY_ACCENT 2
#define PERSIST_KEY_SHOW_MINUTE 3

static Window *s_window;
static Layer *s_dial_layer, *s_pill_layer;
static GFont s_hour_font, s_min_font, s_pill_small_font, s_pill_big_font;

static enum { PILL_HIDDEN, PILL_IN, PILL_SHOWN, PILL_OUT } s_pill_state;
static AppTimer *s_pill_timer;

static bool s_hand_full;    // true = hand across the whole dial, false = needle tip
static bool s_show_minute;  // draw the minute circle at all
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
  GRect box = GRect(center.x - 100, center.y - dy, 200, dy * 2 + 10);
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

/**
 * Draws the temporary date overlay: a centered pill with an accent border,
 * the full weekday on top and day + month below, following the watch
 * language. Lives on its own layer so it can slide in and out.
 */
static void prv_pill_draw(Layer *layer, GContext *ctx) {
  graphics_context_set_antialiased(ctx, true);
  time_t t = time(NULL);
  struct tm *lt = localtime(&t);
  char wday[24], date[16];
  strftime(wday, sizeof(wday), "%A", lt);
  strftime(date, sizeof(date), "%d %b", lt);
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
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(c.x - half_w + border, c.y - half_h + border,
                                (half_w - border) * 2, (half_h - border) * 2),
                     radius > border ? radius - border : 2, GCornersAll);

  graphics_context_set_text_color(ctx, GColorWhite);
  prv_draw_text_centered(ctx, wday, s_pill_small_font,
                         GPoint(c.x, c.y - (int16_t)(C_PILL_SMALL_Y * s_scale)),
                         PILL_SMALL_DY);
  prv_draw_text_centered(ctx, date, s_pill_big_font,
                         GPoint(c.x, c.y + (int16_t)(C_PILL_BIG_Y * s_scale)),
                         PILL_BIG_DY);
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

  // The minute circle pauses while the pill is up — a half-covered ring
  // peeking out behind the pill looks accidental
  if (s_show_minute && s_pill_state == PILL_HIDDEN) {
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

// Slides the pill layer from its current position to on-screen (in) or to
// just above the top edge (out), notification style.
static void prv_pill_slide(bool in) {
  GRect on = GRect(0, 0, s_w, s_h);
  GRect off = GRect(0, -(s_h / 2 + (int16_t)((C_PILL_HALF_H + 10) * s_scale)),
                    s_w, s_h);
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

static void prv_pill_timeout(void *data) {
  s_pill_timer = NULL;
  if (s_pill_state == PILL_IN || s_pill_state == PILL_SHOWN) {
    s_pill_state = PILL_OUT;
    prv_pill_slide(false);
  }
}

static void prv_tap_handler(AccelAxisType axis, int32_t direction) {
  if (s_pill_state == PILL_HIDDEN || s_pill_state == PILL_OUT) {
    animation_unschedule_all();
    if (s_pill_state == PILL_HIDDEN) {
      // Park the layer above the screen so the slide starts off-screen
      layer_set_frame(s_pill_layer,
                      GRect(0, -(s_h / 2 + (int16_t)((C_PILL_HALF_H + 10) * s_scale)),
                            s_w, s_h));
      layer_set_hidden(s_pill_layer, false);
      layer_mark_dirty(s_dial_layer);  // pause the minute circle right away
    }
    s_pill_state = PILL_IN;
    prv_pill_slide(true);
  }
  if (s_pill_timer) {
    app_timer_reschedule(s_pill_timer, PILL_TIMEOUT_MS);
  } else {
    s_pill_timer = app_timer_register(PILL_TIMEOUT_MS, prv_pill_timeout, NULL);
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
}

static void prv_inbox_received(DictionaryIterator *iter, void *context) {
  Tuple *t = dict_find(iter, MESSAGE_KEY_HAND_STYLE);
  if (t) {
    s_hand_full = t->value->int32 != 0;
    persist_write_bool(PERSIST_KEY_HAND_FULL, s_hand_full);
  }

  t = dict_find(iter, MESSAGE_KEY_SHOW_MINUTE);
  if (t) {
    s_show_minute = t->value->int32 != 0;
    persist_write_bool(PERSIST_KEY_SHOW_MINUTE, s_show_minute);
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
  s_pill_small_font = fonts_load_custom_font(resource_get_handle(PILL_SMALL_FONT_RES));
  s_pill_big_font = fonts_load_custom_font(resource_get_handle(PILL_BIG_FONT_RES));
  prv_build_hand_path();
  prv_update_time();
  prv_set_rotc();

  s_dial_layer = layer_create(bounds);
  layer_set_update_proc(s_dial_layer, prv_dial_draw);
  layer_add_child(root, s_dial_layer);

  s_pill_layer = layer_create(bounds);
  layer_set_update_proc(s_pill_layer, prv_pill_draw);
  layer_set_hidden(s_pill_layer, true);
  layer_add_child(root, s_pill_layer);
}

static void prv_window_unload(Window *window) {
  animation_unschedule_all();
  layer_destroy(s_pill_layer);
  layer_destroy(s_dial_layer);
  fonts_unload_custom_font(s_min_font);
  fonts_unload_custom_font(s_pill_small_font);
  fonts_unload_custom_font(s_pill_big_font);
  gpath_destroy(s_hand_path);
}

static void prv_init(void) {
  setlocale(LC_ALL, "");  // localized strftime for the date pill
  s_hand_full = persist_read_bool(PERSIST_KEY_HAND_FULL);
  s_show_minute = persist_exists(PERSIST_KEY_SHOW_MINUTE)
      ? persist_read_bool(PERSIST_KEY_SHOW_MINUTE) : true;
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
}

static void prv_deinit(void) {
  accel_tap_service_unsubscribe();
  tick_timer_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
