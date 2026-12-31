#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Wire.h>
#include <Adafruit_FT6206.h>

// Wokwi ESP32-S3 + ILI9341 capacitive touchscreen wiring
#define TFT_CS   5
#define TFT_DC   16
#define TFT_RST  -1
#define TFT_MOSI 11
#define TFT_SCLK 12
#define TFT_MISO 13

#define TOUCH_SDA 7
#define TOUCH_SCL 6

Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);
Adafruit_FT6206 touch;

void drawScreen() {
  tft.fillScreen(ILI9341_BLACK);

  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(2);
  tft.setCursor(18, 24);
  tft.println("esPet");

  tft.drawFastHLine(18, 54, 204, ILI9341_DARKCYAN);

  tft.setTextSize(1);
  tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(18, 76);
  tft.println("ESP32-S3 TOUCH TEST");

  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(18, 112);
  tft.println("Touch the screen");

  tft.setTextColor(ILI9341_DARKGREY);
  tft.setCursor(18, 292);
  tft.println("Touchscreen ready");
}

void setup() {
  Serial.begin(115200);

  SPI.begin(TFT_SCLK, TFT_MISO, TFT_MOSI, TFT_CS);
  Wire.begin(TOUCH_SDA, TOUCH_SCL);

  tft.begin();
  tft.setRotation(0);
  drawScreen();

  if (!touch.begin(40)) {
    Serial.println("Touch controller not found.");
    tft.setTextColor(ILI9341_RED);
    tft.setCursor(18, 150);
    tft.println("Touch init failed");
  } else {
    Serial.println("esPet touchscreen ready.");
  }
}

void loop() {
  if (!touch.touched()) {
    delay(10);
    return;
  }

  TS_Point point = touch.getPoint();

  // Convert the touch coordinates to the display's portrait orientation.
  int x = map(point.x, 0, 240, 0, tft.width() - 1);
  int y = map(point.y, 0, 320, 0, tft.height() - 1);
  x = constrain(x, 0, tft.width() - 1);
  y = constrain(y, 0, tft.height() - 1);

  tft.fillCircle(x, y, 5, ILI9341_CYAN);

  Serial.print("Touch: ");
  Serial.print(x);
  Serial.print(", ");
  Serial.println(y);

  delay(25);
}