// esPet - LVGL 8.3.11 display + capacitive touch bring-up
// Wokwi ESP32-S3 + ILI9341 capacitive-touch board
#define LV_CONF_INCLUDE_SIMPLE
#include "lv_conf.h"

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Adafruit_FT6206.h>
#include <lvgl.h>

// Existing diagram.json wiring. The Wokwi cap-touch board exposes FT6206 over I2C.
static constexpr int PIN_TFT_CS   = 5;
static constexpr int PIN_TFT_DC   = 16;
static constexpr int PIN_TFT_MOSI = 11;
static constexpr int PIN_TFT_SCLK = 12;
static constexpr int PIN_TFT_MISO = 13;
static constexpr int PIN_TOUCH_SDA = 7;
static constexpr int PIN_TOUCH_SCL = 6;

static constexpr uint16_t SCREEN_W = 240;
static constexpr uint16_t SCREEN_H = 320;
static constexpr uint16_t DRAW_LINES = 20;

Adafruit_ILI9341 tft(PIN_TFT_CS, PIN_TFT_DC, -1);
Adafruit_FT6206 touch;
static lv_disp_draw_buf_t draw_buf;
static lv_color_t draw_pixels[SCREEN_W * DRAW_LINES];
static lv_disp_drv_t display_driver;
static lv_indev_drv_t touch_driver;
static uint32_t last_tick_ms = 0;
static lv_obj_t *status_label = nullptr;

static void display_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *pixels) {
  const uint32_t width = (uint32_t)(area->x2 - area->x1 + 1);
  const uint32_t height = (uint32_t)(area->y2 - area->y1 + 1);

  // LV_COLOR_DEPTH=16 and LV_COLOR_16_SWAP=0: LVGL's RGB565 pixels
  // can be passed directly to Adafruit_GFX's RGB565 bitmap routine.
  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, width, height);
  tft.writePixels(reinterpret_cast<uint16_t *>(pixels), width * height, true, true);
  tft.endWrite();

  lv_disp_flush_ready(disp);
}

static void touch_read(lv_indev_drv_t *indev, lv_indev_data_t *data) {
  (void)indev;
  if (!touch.touched()) {
    data->state = LV_INDEV_STATE_REL;
    return;
  }

  TS_Point p = touch.getPoint();
  // FT6206 coordinates are in the display's native 240x320 portrait space.
  int16_t x = constrain(p.x, 0, SCREEN_W - 1);
  int16_t y = constrain(p.y, 0, SCREEN_H - 1);
  data->point.x = x;
  data->point.y = y;
  data->state = LV_INDEV_STATE_PR;
}

static void build_home_screen() {
  lv_obj_t *screen = lv_scr_act();
  lv_obj_set_style_bg_color(screen, lv_color_hex(0x030817), LV_PART_MAIN);
  lv_obj_set_style_bg_grad_color(screen, lv_color_hex(0x102B55), LV_PART_MAIN);
  lv_obj_set_style_bg_grad_dir(screen, LV_GRAD_DIR_VER, LV_PART_MAIN);

  lv_obj_t *title = lv_label_create(screen);
  lv_label_set_text(title, "esPet");
  lv_obj_set_style_text_color(title, lv_color_hex(0xF2F7FF), LV_PART_MAIN);
  lv_obj_set_style_text_font(title, &lv_font_montserrat_14, LV_PART_MAIN);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 24);

  lv_obj_t *line = lv_obj_create(screen);
  lv_obj_set_size(line, 190, 1);
  lv_obj_set_style_border_width(line, 0, LV_PART_MAIN);
  lv_obj_set_style_radius(line, 0, LV_PART_MAIN);
  lv_obj_set_style_bg_color(line, lv_color_hex(0x3D8DCE), LV_PART_MAIN);
  lv_obj_align(line, LV_ALIGN_TOP_MID, 0, 54);

  status_label = lv_label_create(screen);
  lv_label_set_text(status_label, "LVGL is running");
  lv_obj_set_style_text_color(status_label, lv_color_hex(0xC8D9F0), LV_PART_MAIN);
  lv_obj_align(status_label, LV_ALIGN_CENTER, 0, 0);

  lv_obj_t *hint = lv_label_create(screen);
  lv_label_set_text(hint, "Touch anywhere");
  lv_obj_set_style_text_color(hint, lv_color_hex(0x6E91B8), LV_PART_MAIN);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -18);
}

static void screen_event(lv_event_t *event) {
  if (lv_event_get_code(event) == LV_EVENT_CLICKED && status_label) {
    lv_label_set_text(status_label, "Touch detected!");
  }
}

void setup() {
  Serial.begin(115200);
  delay(100);

  SPI.begin(PIN_TFT_SCLK, PIN_TFT_MISO, PIN_TFT_MOSI, PIN_TFT_CS);
  Wire.begin(PIN_TOUCH_SDA, PIN_TOUCH_SCL);

  tft.begin();
  tft.setRotation(0);
  tft.fillScreen(ILI9341_BLACK);

  lv_init();
  lv_disp_draw_buf_init(&draw_buf, draw_pixels, nullptr, SCREEN_W * DRAW_LINES);

  lv_disp_drv_init(&display_driver);
  display_driver.hor_res = SCREEN_W;
  display_driver.ver_res = SCREEN_H;
  display_driver.flush_cb = display_flush;
  display_driver.draw_buf = &draw_buf;
  lv_disp_drv_register(&display_driver);

  lv_indev_drv_init(&touch_driver);
  touch_driver.type = LV_INDEV_TYPE_POINTER;
  touch_driver.read_cb = touch_read;
  lv_indev_drv_register(&touch_driver);

  if (!touch.begin(40)) {
    Serial.println("FT6206 touch controller was not detected.");
  } else {
    Serial.println("FT6206 touch controller ready.");
  }

  build_home_screen();
  lv_obj_add_event_cb(lv_scr_act(), screen_event, LV_EVENT_CLICKED, nullptr);

  last_tick_ms = millis();
  Serial.println("esPet LVGL initialized.");
}

void loop() {
  uint32_t now = millis();
  lv_tick_inc(now - last_tick_ms);
  last_tick_ms = now;
  lv_timer_handler();
  delay(5);
}
