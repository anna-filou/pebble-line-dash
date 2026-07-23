/**
 * Line Dash — analog watchface for Pebble Time 2 (emery) and Round 2 (gabbro).
 *
 * Port of the Bangle.js app "Line Dash" by pagnotta:
 * https://github.com/pagnotta/BangleApps/tree/master/apps/line_dash
 *
 * Dial engine: the hour scale lives on a large virtual circle whose center
 * sits `C_RADIUS` behind the screen center, opposite the hand direction.
 * Per frame only the visible neighborhood (current hour +-1) is drawn from
 * rotated points — a direct port of the original rotatePoints() approach.
 * All design constants are in Bangle.js reference units (176 px screen)
 * and scaled by `s_scale` at runtime.
 */

#include <pebble.h>

// --- Design variants under discussion ---
#define HAND_FULL 1   // 1 = hand runs across the whole screen, 0 = real hand ending in the ticks
#define DOT_TICKS 1   // 1 = round dots as 5-minute marks, 0 = thin dashes
#define MEASURE 0     // 1 = draw only the minute circle, for centering measurements

// --- line_dash design constants (Bangle.js 176 px reference) ---
#define REF_H 176.0f
#define C_RADIUS 220.0f     // offset of the scale rotation center
#define C_LINE_OFF 115.0f   // gh = REF_H + C_LINE_OFF = outer tick radius
#define C_HOUR_LEN 40.0f    // long tick length
#define C_HOUR_SLEN 20.0f   // short tick length
#define C_HOUR_W 8.0f       // tick width
#define C_HAND_W 6.0f       // hand width
#define C_HOUR_RAD 4.0f     // dot radius
#define C_HOUR_OFF 32.0f    // number distance inside the ticks
#define C_NUM_OFF 85.0f     // minute circle distance inside the ticks
#define C_NUM_SIZE 22.0f    // minute circle radius

#define GH (REF_H + C_LINE_OFF)

// Typography: hour numbers in system Bitham (Gotham); the minute digits in
// bundled Montserrat SemiBold (SIL OFL, the closest free relative) because
// Bitham has no cut small enough for the minute-to-hour ratio (~0.7).
// DY constants place the visual center of the digits on the anchor point
// (measured in the emulator).
#if PBL_DISPLAY_WIDTH == 260
#define HOUR_FONT_KEY FONT_KEY_BITHAM_42_MEDIUM_NUMBERS
#define HOUR_FONT_DY 26
#define MIN_FONT_RES RESOURCE_ID_FONT_MONTSERRAT_32
#define MIN_FONT_DY 20
#else
#define HOUR_FONT_KEY FONT_KEY_BITHAM_34_MEDIUM_NUMBERS
#define HOUR_FONT_DY 22
#define MIN_FONT_RES RESOURCE_ID_FONT_MONTSERRAT_25
#define MIN_FONT_DY 16
#endif

static Window *s_window;
static Layer *s_dial_layer;
static GFont s_hour_font, s_min_font;

static int16_t s_w, s_h;
static float s_scale;
static float s_angle;       // hour hand angle in degrees
static GPoint s_rotc;       // scale rotation center for the current angle

// Tick and hand polygons in scaled screen units, rotated via GPath
static GPoint s_tick_points[4], s_stick_points[4], s_dash_points[4], s_hand_points[4];
static GPath *s_tick_path, *s_stick_path, *s_dash_path, *s_hand_path;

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
 * 5-minute marks — the port of drawHour()/hourDot()/hourNumber().
 */
static void prv_draw_hour(GContext *ctx, int raw) {
  bool h24 = clock_is_24h_style();
  int disp = h24 ? ((raw % 24) + 24) % 24 : ((raw - 1) % 12 + 12) % 12 + 1;
  float a = 30.0f * raw;

  graphics_context_set_fill_color(ctx, GColorWhite);

  // Long tick at the full hour, short tick at the half hour
  gpath_rotate_to(s_tick_path, DEG_TO_TRIGANGLE(a));
  gpath_move_to(s_tick_path, s_rotc);
  gpath_draw_filled(ctx, s_tick_path);
  gpath_rotate_to(s_stick_path, DEG_TO_TRIGANGLE(a + 15));
  gpath_move_to(s_stick_path, s_rotc);
  gpath_draw_filled(ctx, s_stick_path);

  // 10-minute marks at the inner tick edge: dots or thin dashes.
  // Dashes are stroked lines — gpath-filling 2 px polygons drops them.
  static const float mark_offsets[] = {5, 10, 20, 25};
  for (unsigned i = 0; i < 4; i++) {
#if DOT_TICKS
    GPoint p = prv_rot(0, -(GH - C_HOUR_LEN + C_HOUR_RAD / 2), a + mark_offsets[i]);
    graphics_fill_circle(ctx, p, (uint16_t)(C_HOUR_RAD * s_scale + 0.5f));
#else
    GPoint d1 = prv_rot(0, -(GH - C_HOUR_LEN), a + mark_offsets[i]);
    GPoint d2 = prv_rot(0, -(GH - C_HOUR_LEN + 10), a + mark_offsets[i]);
    graphics_context_set_stroke_color(ctx, GColorWhite);
    graphics_context_set_stroke_width(ctx, (uint8_t)(2 * s_scale + 0.5f));
    graphics_draw_line(ctx, d1, d2);
#endif
  }

  // Hour number inside the ticks
  char buf[4];
  snprintf(buf, sizeof(buf), "%d", disp);
  GPoint np = prv_rot(0, -(GH - C_HOUR_LEN - C_HOUR_OFF), a);
  graphics_context_set_text_color(ctx, GColorWhite);
  prv_draw_text_centered(ctx, buf, s_hour_font, np, HOUR_FONT_DY);
}

/**
 * Draws the digital minute in the hollow red circle riding on the hand —
 * the port of drawNumber(). Reusable for the gauge center values later.
 */
static void prv_draw_minute_circle(GContext *ctx) {
  GPoint mc = prv_rot(0, -(GH - C_HOUR_LEN - C_NUM_OFF), s_angle);
  float half_hand = C_HAND_W / 2;
  uint16_t r_out = (uint16_t)((C_NUM_SIZE + half_hand) * s_scale + 0.5f);
  uint16_t r_in = (uint16_t)((C_NUM_SIZE - half_hand) * s_scale + 0.5f);

  graphics_context_set_fill_color(ctx, GColorRed);
  graphics_fill_circle(ctx, mc, r_out);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_circle(ctx, mc, r_in);

  time_t t = time(NULL);
  struct tm *lt = localtime(&t);
  char buf[6];
  snprintf(buf, sizeof(buf), ":%02d", lt->tm_min);
  graphics_context_set_text_color(ctx, GColorWhite);
  prv_draw_text_centered(ctx, buf, s_min_font, mc, MIN_FONT_DY);
}

static void prv_dial_draw(Layer *layer, GContext *ctx) {
  graphics_context_set_antialiased(ctx, true);

#if !MEASURE
  time_t t = time(NULL);
  int h = localtime(&t)->tm_hour;
  prv_draw_hour(ctx, h - 1);
  prv_draw_hour(ctx, h);
  prv_draw_hour(ctx, h + 1);

  // Hand on top of the scale
  graphics_context_set_fill_color(ctx, GColorRed);
  gpath_rotate_to(s_hand_path, DEG_TO_TRIGANGLE(s_angle));
#if HAND_FULL
  gpath_move_to(s_hand_path, GPoint(s_w / 2, s_h / 2));
#else
  gpath_move_to(s_hand_path, s_rotc);
#endif
  gpath_draw_filled(ctx, s_hand_path);
#endif

  prv_draw_minute_circle(ctx);
}

static void prv_tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  prv_update_time();
  prv_set_rotc();
  layer_mark_dirty(s_dial_layer);
}

static void prv_build_paths(void) {
  float hw = C_HOUR_W / 2 * s_scale;
  float gh = GH * s_scale;
  float len = C_HOUR_LEN * s_scale;
  float slen = C_HOUR_SLEN * s_scale;

  // Long tick: outer edge at gh, reaching inward
  s_tick_points[0] = GPoint((int16_t)-hw, (int16_t)-gh);
  s_tick_points[1] = GPoint((int16_t)hw, (int16_t)-gh);
  s_tick_points[2] = GPoint((int16_t)hw, (int16_t)(-gh + len));
  s_tick_points[3] = GPoint((int16_t)-hw, (int16_t)(-gh + len));

  // Short tick: same inner edge, half length
  s_stick_points[0] = GPoint((int16_t)-hw, (int16_t)(-gh + len - slen));
  s_stick_points[1] = GPoint((int16_t)hw, (int16_t)(-gh + len - slen));
  s_stick_points[2] = GPoint((int16_t)hw, (int16_t)(-gh + len));
  s_stick_points[3] = GPoint((int16_t)-hw, (int16_t)(-gh + len));

  // Thin dash (5-minute mark variant): 2 ref-units wide, 10 long, inner edge
  float dw = 1.0f * s_scale < 1 ? 1 : 1.0f * s_scale;
  s_dash_points[0] = GPoint((int16_t)-dw, (int16_t)(-gh + len - 10 * s_scale));
  s_dash_points[1] = GPoint((int16_t)dw, (int16_t)(-gh + len - 10 * s_scale));
  s_dash_points[2] = GPoint((int16_t)dw, (int16_t)(-gh + len));
  s_dash_points[3] = GPoint((int16_t)-dw, (int16_t)(-gh + len));

  float hhw = C_HAND_W / 2 * s_scale;
#if HAND_FULL
  // Full-height bar through the rotation origin (screen center)
  float hl = REF_H * s_scale;
  s_hand_points[0] = GPoint((int16_t)-hhw, (int16_t)-hl);
  s_hand_points[1] = GPoint((int16_t)hhw, (int16_t)-hl);
  s_hand_points[2] = GPoint((int16_t)hhw, (int16_t)hl);
  s_hand_points[3] = GPoint((int16_t)-hhw, (int16_t)hl);
#else
  // Real hand: from the (offscreen) scale center to the middle of the ticks
  float tip = (GH - C_HOUR_LEN / 2) * s_scale;
  s_hand_points[0] = GPoint((int16_t)-hhw, (int16_t)-tip);
  s_hand_points[1] = GPoint((int16_t)hhw, (int16_t)-tip);
  s_hand_points[2] = GPoint((int16_t)hhw, 0);
  s_hand_points[3] = GPoint((int16_t)-hhw, 0);
#endif

  static GPathInfo tick_info = {4, NULL}, stick_info = {4, NULL},
                   dash_info = {4, NULL}, hand_info = {4, NULL};
  tick_info.points = s_tick_points;
  stick_info.points = s_stick_points;
  dash_info.points = s_dash_points;
  hand_info.points = s_hand_points;
  s_tick_path = gpath_create(&tick_info);
  s_stick_path = gpath_create(&stick_info);
  s_dash_path = gpath_create(&dash_info);
  s_hand_path = gpath_create(&hand_info);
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
  prv_build_paths();
  prv_update_time();
  prv_set_rotc();

  s_dial_layer = layer_create(bounds);
  layer_set_update_proc(s_dial_layer, prv_dial_draw);
  layer_add_child(root, s_dial_layer);
}

static void prv_window_unload(Window *window) {
  layer_destroy(s_dial_layer);
  fonts_unload_custom_font(s_min_font);
  gpath_destroy(s_tick_path);
  gpath_destroy(s_stick_path);
  gpath_destroy(s_dash_path);
  gpath_destroy(s_hand_path);
}

static void prv_init(void) {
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
