// esPet - LVGL 8.3.11 + ILI9341 + FT6206 touch + real wallpaper image
#define LV_CONF_INCLUDE_SIMPLE
#include "lv_conf.h"

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Adafruit_FT6206.h>
#include <JPEGDEC.h>
#include <mbedtls/base64.h>
#include <lvgl.h>
#include "assets/wallpaper_jpeg.h"

static constexpr int PIN_TFT_CS = 5, PIN_TFT_DC = 16;
static constexpr int PIN_TFT_MOSI = 11, PIN_TFT_SCLK = 12, PIN_TFT_MISO = 13;
static constexpr int PIN_TOUCH_SDA = 7, PIN_TOUCH_SCL = 6;
static constexpr uint16_t SCREEN_W = 240, SCREEN_H = 320, DRAW_LINES = 20;

Adafruit_ILI9341 tft(PIN_TFT_CS, PIN_TFT_DC, -1);
Adafruit_FT6206 touch;
JPEGDEC jpeg;

static lv_disp_draw_buf_t draw_buf;
static lv_color_t draw_pixels[SCREEN_W * DRAW_LINES];
static lv_disp_drv_t display_driver;
static lv_indev_drv_t touch_driver;
static uint16_t *wallpaper_pixels = nullptr;
static lv_img_dsc_t wallpaper_descriptor;
static lv_obj_t *status_label = nullptr;
static uint32_t last_tick_ms = 0;

static int jpeg_draw(JPEGDRAW *draw) {
  if (!wallpaper_pixels) return 0;
  for (int row = 0; row < draw->iHeight; ++row) {
    uint32_t dst = (uint32_t)(draw->y + row) * SCREEN_W + draw->x;
    memcpy(wallpaper_pixels + dst,
           draw->pPixels + (uint32_t)row * draw->iWidth,
           (size_t)draw->iWidth * sizeof(uint16_t));
  }
  return 1;
}

static bool load_wallpaper() {
  uint8_t jpeg_bytes[8192];
  size_t jpeg_length = 0;
  int rc = mbedtls_base64_decode(jpeg_bytes, sizeof(jpeg_bytes), &jpeg_length,
      reinterpret_cast<const unsigned char *>(ESPET_WALLPAPER_JPEG_BASE64),
      strlen(ESPET_WALLPAPER_JPEG_BASE64));
  if (rc != 0 || jpeg_length == 0) {
    Serial.println("Wallpaper base64 decode failed.");
    return false;
  }

  wallpaper_pixels = static_cast<uint16_t *>(malloc(SCREEN_W * SCREEN_H * sizeof(uint16_t)));
  if (!wallpaper_pixels) {
    Serial.println("Not enough RAM for wallpaper framebuffer.");
    return false;
  }

  jpeg.setPixelType(RGB565_LITTLE_ENDIAN);
  if (jpeg.openRAM(jpeg_bytes, jpeg_length, jpeg_draw) != JPEG_SUCCESS) {
    Serial.println("JPEG open failed.");
    free(wallpaper_pixels);
    wallpaper_pixels = nullptr;
    return false;
  }
  int result = jpeg.decode(0, 0, 0);
  jpeg.close();
  if (!result) {
    Serial.println("JPEG decode failed.");
    free(wallpaper_pixels);
    wallpaper_pixels = nullptr;
    return false;
  }

  wallpaper_descriptor.header.always_zero = 0;
  wallpaper_descriptor.header.w = SCREEN_W;
  wallpaper_descriptor.header.h = SCREEN_H;
  wallpaper_descriptor.header.cf = LV_IMG_CF_TRUE_COLOR;
  wallpaper_descriptor.data_size = SCREEN_W * SCREEN_H * sizeof(uint16_t);
  wallpaper_descriptor.data = reinterpret_cast<const uint8_t *>(wallpaper_pixels);
  Serial.println("RGB565 wallpaper decoded.");
  return true;
}

static void display_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *pixels) {
  uint32_t width = area->x2 - area->x1 + 1;
  uint32_t height = area->y2 - area->y1 + 1;
  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, width, height);
  tft.writePixels(reinterpret_cast<uint16_t *>(pixels), width * height);
  tft.endWrite();
  lv_disp_flush_ready(disp);
}

static void touch_read(lv_indev_drv_t *, lv_indev_data_t *data) {
  if (!touch.touched()) {
    data->state = LV_INDEV_STATE_REL;
    return;
  }
  TS_Point p = touch.getPoint();
  data->point.x = constrain(p.x, 0, SCREEN_W - 1);
  data->point.y = constrain(p.y, 0, SCREEN_H - 1);
  data->state = LV_INDEV_STATE_PR;
}

static void on_screen_tap(lv_event_t *event) {
  if (lv_event_get_code(event) == LV_EVENT_CLICKED && status_label) {
    lv_label_set_text(status_label, "Touch detected");
  }
}

static void build_ui() {
  lv_obj_t *screen = lv_scr_act();
  lv_obj_t *wallpaper = lv_img_create(screen);
  lv_img_set_src(wallpaper, &wallpaper_descriptor);
  lv_obj_align(wallpaper, LV_ALIGN_CENTER, 0, 0);
  lv_obj_add_flag(wallpaper, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(wallpaper, on_screen_tap, LV_EVENT_CLICKED, nullptr);

  lv_obj_t *title = lv_label_create(screen);
  lv_label_set_text(title, "esPet");
  lv_obj_set_style_text_color(title, lv_color_white(), LV_PART_MAIN);
  lv_obj_set_style_text_opa(title, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 14);

  status_label = lv_label_create(screen);
  lv_label_set_text(status_label, "LVGL wallpaper");
  lv_obj_set_style_text_color(status_label, lv_color_white(), LV_PART_MAIN);
  lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -14);

  lv_obj_add_flag(screen, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(screen, on_screen_tap, LV_EVENT_CLICKED, nullptr);
}

void setup() {
  Serial.begin(115200);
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

  if (!touch.begin(40)) Serial.println("FT6206 not detected; display still runs.");
  else Serial.println("FT6206 touch ready.");

  if (load_wallpaper()) build_ui();
  else {
    lv_obj_t *label = lv_label_create(lv_scr_act());
    lv_label_set_text(label, "Wallpaper load failed");
    lv_obj_center(label);
  }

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
