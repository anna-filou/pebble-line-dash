/**
 * Line Dash — analog watchface for Pebble Time 2 (emery) and Round 2 (gabbro).
 *
 * Port of the Bangle.js app "Line Dash" by pagnotta:
 * https://github.com/pagnotta/BangleApps/tree/master/apps/line_dash
 *
 * Phase 1: rotating hour scale + hand, digital minute in the center circle,
 * date pill on double tap.
 *
 * Platform scaling approach adapted from the MIT-licensed Chronology
 * watchface by Nicholas Jitkoff: https://github.com/arfct/chronology-watchface
 */

#include <pebble.h>

static Window *s_window;
static Layer *s_dial_layer;

static void prv_dial_draw(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);

  // Placeholder: center dot until the dial engine lands
  graphics_context_set_fill_color(ctx, GColorRed);
  graphics_fill_circle(ctx, GPoint(bounds.size.w / 2, bounds.size.h / 2), 4);
}

static void prv_tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  layer_mark_dirty(s_dial_layer);
}

static void prv_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  window_set_background_color(window, GColorBlack);

  s_dial_layer = layer_create(bounds);
  layer_set_update_proc(s_dial_layer, prv_dial_draw);
  layer_add_child(window_layer, s_dial_layer);
}

static void prv_window_unload(Window *window) {
  layer_destroy(s_dial_layer);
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
