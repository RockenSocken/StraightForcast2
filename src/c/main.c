#include <pebble.h>

#define FORECAST_MAX 5

enum {
  WEATHER_CLEAR = 0,
  WEATHER_PARTLY = 1,
  WEATHER_CLOUDY = 2,
  WEATHER_RAIN = 3,
  WEATHER_SNOW = 4,
  WEATHER_THUNDER = 5
};

enum {
  THEME_OCEAN = 0,
  THEME_FOREST = 1,
  THEME_PURPLE = 2,
  THEME_SUNSET = 3,
  THEME_MONO = 4
};

enum {
  KEY_TEMPERATURE_0 = 0,
  KEY_TEMPERATURE_1 = 1,
  KEY_TEMPERATURE_2 = 2,
  KEY_TEMPERATURE_3 = 3,
  KEY_TEMPERATURE_4 = 4,
  KEY_WEATHER_0 = 10,
  KEY_WEATHER_1 = 11,
  KEY_WEATHER_2 = 12,
  KEY_WEATHER_3 = 13,
  KEY_WEATHER_4 = 14,
  KEY_TIME_0 = 20,
  KEY_TIME_1 = 21,
  KEY_TIME_2 = 22,
  KEY_TIME_3 = 23,
  KEY_TIME_4 = 24,
  KEY_USE_CELSIUS = 30,
  KEY_DATE_DDMM = 31,
  KEY_SHOW_BATTERY = 32,
  KEY_THEME = 33,
  KEY_FORECAST_COUNT = 34,
  KEY_USE_24H = 35,
  KEY_REFRESH = 40
};

enum {
  PERSIST_USE_CELSIUS = 100,
  PERSIST_DATE_DDMM = 101,
  PERSIST_SHOW_BATTERY = 102,
  PERSIST_THEME = 103,
  PERSIST_FORECAST_COUNT = 104,
  PERSIST_USE_24H = 105,
  PERSIST_BATTERY_MIGRATION = 106,
  PERSIST_BATTERY_MIGRATION_V2 = 107
};

typedef struct {
  int temperature;
  int weather;
  char label[8];
} ForecastItem;

static Window *s_window;
static Layer *s_canvas;
static GBitmap *s_weather_bitmaps[6];
static GBitmap *s_clock_bitmaps[11];
static ForecastItem s_forecast[FORECAST_MAX];

static bool s_use_celsius = false;
static bool s_date_ddmm = true;
static bool s_show_battery = true;
static int s_watch_battery_percent = 100;
static bool s_use_24h = false;
static int s_theme = THEME_OCEAN;
static int s_forecast_count = 3;

static char s_time_text[8];
static char s_date_text[20];

static GColor theme_top(void) {
  switch (s_theme) {
    case THEME_FOREST: return GColorDarkGreen;
    case THEME_PURPLE: return GColorPurple;
    case THEME_SUNSET: return GColorRed;
    case THEME_MONO: return GColorBlack;
    default: return GColorDukeBlue;
  }
}

static GColor theme_bottom(void) {
  switch (s_theme) {
    case THEME_FOREST: return GColorMediumAquamarine;
    case THEME_PURPLE: return GColorLavenderIndigo;
    case THEME_SUNSET: return GColorOrange;
    case THEME_MONO: return GColorLightGray;
    default: return GColorVividCerulean;
  }
}


static void load_weather_bitmaps(void) {
  const uint32_t resource_ids[6] = {
    RESOURCE_ID_IMAGE_WEATHER_CLEAR,
    RESOURCE_ID_IMAGE_WEATHER_PARTLY,
    RESOURCE_ID_IMAGE_WEATHER_CLOUDY,
    RESOURCE_ID_IMAGE_WEATHER_RAIN,
    RESOURCE_ID_IMAGE_WEATHER_SNOW,
    RESOURCE_ID_IMAGE_WEATHER_THUNDER
  };

  for (int i = 0; i < 6; i++) {
    s_weather_bitmaps[i] = gbitmap_create_with_resource(resource_ids[i]);
  }
}

static void unload_weather_bitmaps(void) {
  for (int i = 0; i < 6; i++) {
    if (s_weather_bitmaps[i]) {
      gbitmap_destroy(s_weather_bitmaps[i]);
      s_weather_bitmaps[i] = NULL;
    }
  }
}

static void load_clock_bitmaps(void) {
  const uint32_t resource_ids[11] = {
    RESOURCE_ID_IMAGE_CLOCK_0,
    RESOURCE_ID_IMAGE_CLOCK_1,
    RESOURCE_ID_IMAGE_CLOCK_2,
    RESOURCE_ID_IMAGE_CLOCK_3,
    RESOURCE_ID_IMAGE_CLOCK_4,
    RESOURCE_ID_IMAGE_CLOCK_5,
    RESOURCE_ID_IMAGE_CLOCK_6,
    RESOURCE_ID_IMAGE_CLOCK_7,
    RESOURCE_ID_IMAGE_CLOCK_8,
    RESOURCE_ID_IMAGE_CLOCK_9,
    RESOURCE_ID_IMAGE_CLOCK_COLON
  };

  for (int i = 0; i < 11; i++) {
    s_clock_bitmaps[i] = gbitmap_create_with_resource(resource_ids[i]);
  }
}

static void unload_clock_bitmaps(void) {
  for (int i = 0; i < 11; i++) {
    if (s_clock_bitmaps[i]) {
      gbitmap_destroy(s_clock_bitmaps[i]);
      s_clock_bitmaps[i] = NULL;
    }
  }
}

static void draw_weather_icon(GContext *ctx, GPoint center, int weather) {
  if (weather < WEATHER_CLEAR || weather > WEATHER_THUNDER) {
    weather = WEATHER_CLOUDY;
  }

  GBitmap *bitmap = s_weather_bitmaps[weather];
  if (!bitmap) {
    return;
  }

  GRect bitmap_bounds = gbitmap_get_bounds(bitmap);
  GRect destination = GRect(
    center.x - bitmap_bounds.size.w / 2,
    center.y - bitmap_bounds.size.h / 2,
    bitmap_bounds.size.w,
    bitmap_bounds.size.h
  );

  graphics_context_set_compositing_mode(ctx, GCompOpSet);
  graphics_draw_bitmap_in_rect(ctx, bitmap, destination);
}

static void update_clock(void) {
  time_t now = time(NULL);
  struct tm *t = localtime(&now);

  if (s_use_24h) {
    strftime(s_time_text, sizeof(s_time_text), "%H:%M", t);
  } else {
    strftime(s_time_text, sizeof(s_time_text), "%I:%M", t);
    if (s_time_text[0] == '0') {
      memmove(s_time_text, s_time_text + 1, strlen(s_time_text));
    }
  }

  if (s_date_ddmm) {
    strftime(s_date_text, sizeof(s_date_text), "%a %d.%m", t);
  } else {
    strftime(s_date_text, sizeof(s_date_text), "%a %m.%d", t);
  }

  for (char *p = s_date_text; *p; p++) {
    if (*p >= 'a' && *p <= 'z') *p -= 32;
  }

  if (s_canvas) layer_mark_dirty(s_canvas);
}

static void draw_battery(GContext *ctx, GRect bounds) {
  const int percent = s_watch_battery_percent;
  int filled = 0;

  // Final watch-battery thresholds:
  // 0-9%    = 0 filled
  // 10-34%  = 1 filled
  // 35-59%  = 2 filled
  // 60-84%  = 3 filled
  // 85-100% = 4 filled
  if (percent >= 85) {
    filled = 4;
  } else if (percent >= 60) {
    filled = 3;
  } else if (percent >= 35) {
    filled = 2;
  } else if (percent >= 10) {
    filled = 1;
  } else {
    filled = 0;
  }

  const int block_w = 10;
  const int block_h = 10;
  const int gap = 5;
  const int total_w = block_w * 4 + gap * 3;
  int x = (bounds.size.w - total_w) / 2;
  int y = 6;

  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_context_set_fill_color(ctx, GColorWhite);

  for (int i = 0; i < 4; i++) {
    GRect r = GRect(x + i * (block_w + gap), y, block_w, block_h);

    // Draw a solid outer square, then cut out the center for an empty block.
    graphics_fill_rect(ctx, r, 0, GCornerNone);

    if (i >= filled) {
      graphics_context_set_fill_color(ctx, theme_top());
      graphics_fill_rect(ctx, grect_inset(r, GEdgeInsets(2)), 0, GCornerNone);
      graphics_context_set_fill_color(ctx, GColorWhite);
    }
  }
}




typedef struct {
  char character;
  uint8_t rows[7];
} SmallGlyph;

static const SmallGlyph SMALL_FONT[] = {
  {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
  {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
  {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}},
  {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
  {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
  {'5', {0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E}},
  {'6', {0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
  {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
  {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
  {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E}},
  {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
  {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
  {'C', {0x0F, 0x10, 0x10, 0x10, 0x10, 0x10, 0x0F}},
  {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
  {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
  {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
  {'G', {0x0F, 0x10, 0x10, 0x13, 0x11, 0x11, 0x0F}},
  {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
  {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
  {'J', {0x01, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0E}},
  {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
  {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
  {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
  {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
  {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
  {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
  {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
  {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
  {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
  {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
  {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
  {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
  {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}},
  {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
  {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
  {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}}
};

// Six-column, nine-row display digits shaped to match the approved concept.

static const uint8_t *find_small_glyph(char c) {
  for (unsigned int i = 0; i < sizeof(SMALL_FONT) / sizeof(SMALL_FONT[0]); i++) {
    if (SMALL_FONT[i].character == c) return SMALL_FONT[i].rows;
  }
  return NULL;
}



static int clock_bitmap_index(char c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }
  if (c == ':') {
    return 10;
  }
  return -1;
}

static int clock_character_width(char c) {
  return c == ':' ? 12 : 38;
}

static int measure_clock_text(const char *value, int spacing) {
  int width = 0;

  for (int i = 0; value[i] != '\0'; i++) {
    width += clock_character_width(value[i]);
    if (value[i + 1] != '\0') {
      width += spacing;
    }
  }

  return width;
}

static void draw_concept_time(GContext *ctx, GRect bounds) {
  const int spacing = 4;
  const int width = measure_clock_text(s_time_text, spacing);
  int x = (bounds.size.w - width) / 2;
  const int y = 29;

  graphics_context_set_compositing_mode(ctx, GCompOpSet);

  for (int i = 0; s_time_text[i] != '\0'; i++) {
    int bitmap_index = clock_bitmap_index(s_time_text[i]);

    if (bitmap_index >= 0 && s_clock_bitmaps[bitmap_index]) {
      GRect bitmap_bounds = gbitmap_get_bounds(s_clock_bitmaps[bitmap_index]);
      graphics_draw_bitmap_in_rect(
        ctx,
        s_clock_bitmaps[bitmap_index],
        GRect(x, y, bitmap_bounds.size.w, bitmap_bounds.size.h)
      );
    }

    x += clock_character_width(s_time_text[i]) + spacing;
  }
}

static int small_char_width(char c, int scale) {
  if (c == ' ') return scale * 3;
  if (c == '.') return scale * 2;
  return scale * 5;
}

static int measure_small_text(const char *text, int scale, int spacing) {
  int width = 0;
  for (int i = 0; text[i] != '\0'; i++) {
    width += small_char_width(text[i], scale);
    if (text[i + 1] != '\0') width += spacing;
  }
  return width;
}

static void draw_small_char(GContext *ctx, char c, GPoint origin,
                            int scale, GColor color) {
  graphics_context_set_fill_color(ctx, color);

  if (c == ' ') return;
  if (c == '.') {
    graphics_fill_rect(ctx, GRect(origin.x, origin.y + scale * 6,
                                  scale * 2, scale), 0, GCornerNone);
    return;
  }

  const uint8_t *rows = find_small_glyph(c);
  if (!rows) return;

  for (int row = 0; row < 7; row++) {
    for (int col = 0; col < 5; col++) {
      if (rows[row] & (1 << (4 - col))) {
        graphics_fill_rect(ctx,
          GRect(origin.x + col * scale, origin.y + row * scale, scale, scale),
          0, GCornerNone);
      }
    }
  }
}

static void draw_concept_date(GContext *ctx, GRect bounds) {
  const int scale = 2;
  const int spacing = 2;
  const int width = measure_small_text(s_date_text, scale, spacing);
  int x = (bounds.size.w - width) / 2;

  for (int i = 0; s_date_text[i] != '\0'; i++) {
    draw_small_char(ctx, s_date_text[i], GPoint(x, 98), scale, GColorLightGray);
    x += small_char_width(s_date_text[i], scale) + spacing;
  }
}

static void canvas_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  const int split_y = 126;

  graphics_context_set_fill_color(ctx, theme_top());
  graphics_fill_rect(ctx, GRect(0, 0, bounds.size.w, split_y), 0, GCornerNone);
  graphics_context_set_fill_color(ctx, theme_bottom());
  graphics_fill_rect(ctx, GRect(0, split_y, bounds.size.w, bounds.size.h - split_y), 0, GCornerNone);

  draw_battery(ctx, bounds);

  draw_concept_time(ctx, bounds);
  draw_concept_date(ctx, bounds);

  const int count = 3;
  const int col_w = bounds.size.w / count;

  for (int i = 0; i < count; i++) {
    int x = i * col_w;
    int center_x = x + col_w / 2;


    graphics_context_set_text_color(ctx, GColorBlack);
    graphics_draw_text(ctx, s_forecast[i].label,
                       fonts_get_system_font(count <= 3 ? FONT_KEY_GOTHIC_24_BOLD : FONT_KEY_GOTHIC_18_BOLD),
                       GRect(x, 130, col_w, 25),
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, NULL);

    draw_weather_icon(ctx, GPoint(center_x, 171), s_forecast[i].weather);

    char temp[10];
    snprintf(temp, sizeof(temp), "%d°", s_forecast[i].temperature);
    graphics_draw_text(ctx, temp,
                       fonts_get_system_font(count <= 3 ? FONT_KEY_GOTHIC_28_BOLD : FONT_KEY_GOTHIC_24_BOLD),
                       GRect(x, 194, col_w, 30),
                       GTextOverflowModeTrailingEllipsis,
                       GTextAlignmentCenter, NULL);
  }
}

static void save_settings(void) {
  persist_write_bool(PERSIST_USE_CELSIUS, s_use_celsius);
  persist_write_bool(PERSIST_DATE_DDMM, s_date_ddmm);
  persist_write_bool(PERSIST_SHOW_BATTERY, s_show_battery);
  persist_write_int(PERSIST_THEME, s_theme);
  persist_write_int(PERSIST_FORECAST_COUNT, s_forecast_count);
  persist_write_bool(PERSIST_USE_24H, s_use_24h);
}

static void load_settings(void) {
  s_use_celsius = persist_exists(PERSIST_USE_CELSIUS) ? persist_read_bool(PERSIST_USE_CELSIUS) : false;
  s_date_ddmm = persist_exists(PERSIST_DATE_DDMM) ? persist_read_bool(PERSIST_DATE_DDMM) : true;
  // Always visible: prevents old phone/watch settings from hiding it.
  s_show_battery = true;

  // Version 6.3 migration.
  if (!persist_exists(PERSIST_BATTERY_MIGRATION)) {
    persist_write_bool(PERSIST_BATTERY_MIGRATION, true);
  }

  // Version 6.3.2 migration: reset the battery indicator to visible once.
  // This uses a new key because older builds may already have completed the
  // first migration and then received a stale `false` value from JavaScript.
  if (!persist_exists(PERSIST_BATTERY_MIGRATION_V2)) {
    s_show_battery = true;
    persist_write_bool(PERSIST_SHOW_BATTERY, true);
    persist_write_bool(PERSIST_BATTERY_MIGRATION_V2, true);
  }

  s_theme = persist_exists(PERSIST_THEME) ? persist_read_int(PERSIST_THEME) : THEME_OCEAN;
  if (s_theme < THEME_OCEAN || s_theme > THEME_MONO) {
    s_theme = THEME_OCEAN;
  }
  s_forecast_count = persist_exists(PERSIST_FORECAST_COUNT) ? persist_read_int(PERSIST_FORECAST_COUNT) : 3;
  s_use_24h = persist_exists(PERSIST_USE_24H) ? persist_read_bool(PERSIST_USE_24H) : false;
}

static void inbox_received_handler(DictionaryIterator *iter, void *context) {
  Tuple *tuple;

  for (int i = 0; i < FORECAST_MAX; i++) {
    tuple = dict_find(iter, KEY_TEMPERATURE_0 + i);
    if (tuple) s_forecast[i].temperature = tuple->value->int32;

    tuple = dict_find(iter, KEY_WEATHER_0 + i);
    if (tuple) s_forecast[i].weather = tuple->value->int32;

    tuple = dict_find(iter, KEY_TIME_0 + i);
    if (tuple) snprintf(s_forecast[i].label, sizeof(s_forecast[i].label), "%s", tuple->value->cstring);
  }

  tuple = dict_find(iter, KEY_USE_CELSIUS);
  if (tuple) s_use_celsius = tuple->value->int32 == 1;

  tuple = dict_find(iter, KEY_DATE_DDMM);
  if (tuple) s_date_ddmm = tuple->value->int32 == 1;

  // Battery indicator is always visible in Version 6.3.3.
  // It displays the Pebble Time 2 watch battery, never the phone battery.
  tuple = dict_find(iter, KEY_SHOW_BATTERY);
  if (tuple) {
    s_show_battery = true;
  }

  tuple = dict_find(iter, KEY_THEME);
  if (tuple) {
    int requested_theme = tuple->value->int32;

    if (requested_theme >= THEME_OCEAN && requested_theme <= THEME_MONO) {
      s_theme = requested_theme;
      persist_write_int(PERSIST_THEME, s_theme);

      if (s_canvas) {
        layer_mark_dirty(s_canvas);
      }
    }
  }

  tuple = dict_find(iter, KEY_FORECAST_COUNT);
  if (tuple) s_forecast_count = tuple->value->int32;

  tuple = dict_find(iter, KEY_USE_24H);
  if (tuple) s_use_24h = tuple->value->int32 == 1;

  save_settings();
  update_clock();
}

static void request_weather(void) {
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    dict_write_uint8(iter, KEY_REFRESH, 1);
    app_message_outbox_send();
  }
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  update_clock();
  if (tick_time->tm_min % 30 == 0) request_weather();
}

static void battery_handler(BatteryChargeState state) {
  s_watch_battery_percent = state.charge_percent;

  if (s_canvas) {
    layer_mark_dirty(s_canvas);
  }
}

static void window_load(Window *window) {
  load_weather_bitmaps();
  load_clock_bitmaps();

  Layer *root = window_get_root_layer(window);
  s_canvas = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_canvas, canvas_update_proc);
  layer_add_child(root, s_canvas);
  update_clock();
}

static void window_unload(Window *window) {
  layer_destroy(s_canvas);
  unload_clock_bitmaps();
  unload_weather_bitmaps();
}

static void init_defaults(void) {
  const char *labels[FORECAST_MAX] = {"NOW", "3PM", "6PM", "9PM", "12AM"};
  for (int i = 0; i < FORECAST_MAX; i++) {
    s_forecast[i].temperature = 0;
    s_forecast[i].weather = WEATHER_CLOUDY;
    snprintf(s_forecast[i].label, sizeof(s_forecast[i].label), "%s", labels[i]);
  }
}

static void init(void) {
  init_defaults();
  load_settings();

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = window_load,
    .unload = window_unload
  });

  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);

  // Read the Pebble Time 2 WATCH battery immediately, then subscribe to
  // future watch-battery changes.
  battery_handler(battery_state_service_peek());
  battery_state_service_subscribe(battery_handler);

  app_message_register_inbox_received(inbox_received_handler);
  app_message_open(1024, 128);

  window_stack_push(s_window, true);
  request_weather();
}

static void deinit(void) {
  tick_timer_service_unsubscribe();
  battery_state_service_unsubscribe();
  app_message_deregister_callbacks();
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}

