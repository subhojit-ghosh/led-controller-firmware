#include "ui.h"
#include "config.h"
#include "leds.h"

#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

namespace {

Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool displayOk = false;

// Screen power state
unsigned long lastActivityAt = 0;
bool dimmed  = false;
bool ambient = false;
unsigned long lastFrameAt = 0;

// -----------------------------------------------------------------------------
//  Low-level helpers
// -----------------------------------------------------------------------------
void setContrast(uint8_t value) {
  display.ssd1306_command(SSD1306_SETCONTRAST);
  display.ssd1306_command(value);
}

void drawWifiIcon(int x, int y) {
  if (WiFi.status() != WL_CONNECTED) {               // small "x"
    display.drawLine(x + 1, y + 1, x + 8, y + 8, SSD1306_WHITE);
    display.drawLine(x + 1, y + 8, x + 8, y + 1, SSD1306_WHITE);
    return;
  }
  long rssi = WiFi.RSSI();
  int  bars = rssi > -60 ? 3 : (rssi > -75 ? 2 : 1);
  for (int i = 0; i < 3; i++) {
    int h  = 3 + i * 2;
    int bx = x + i * 4;
    int by = y + 8 - h;
    if (i < bars) display.fillRect(bx, by, 3, h, SSD1306_WHITE);
    else          display.drawRect(bx, by, 3, h, SSD1306_WHITE);
  }
}

void drawBrightnessIcon(int x, int y, int brightnessIndex) {   // 3 blocks, filled = brighter
  int filled = BRIGHTNESS_COUNT - brightnessIndex;
  for (int i = 0; i < BRIGHTNESS_COUNT; i++) {
    int bx = x + i * 6;
    if (i < filled) display.fillRect(bx, y + 2, 4, 6, SSD1306_WHITE);
    else            display.drawRect(bx, y + 2, 4, 6, SSD1306_WHITE);
  }
}

void drawUpdateArrow(int x, int y) {                // small up arrow = update waiting
  display.fillTriangle(x + 4, y + 1, x, y + 5, x + 8, y + 5, SSD1306_WHITE);
  display.fillRect(x + 3, y + 5, 3, 4, SSD1306_WHITE);
}

void drawBar(int y, int h, int percent) {
  percent = constrain(percent, 0, 100);
  display.drawRect(0, y, 128, h, SSD1306_WHITE);
  display.fillRect(2, y + 2, 124 * percent / 100, h - 4, SSD1306_WHITE);
}

// Clears the screen and draws the common header
void beginScreen(const char* title) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 1);
  display.print(title);
  int versionX = 128 - 6 * strlen(FW_NAME);   // right-aligned, 6 px per character
  drawWifiIcon(versionX - 14, 0);
  display.setCursor(versionX, 1);
  display.print(FW_NAME);
  display.drawFastHLine(0, 10, 128, SSD1306_WHITE);
}

void endScreen() {
  display.display();
}

// -----------------------------------------------------------------------------
//  Main screen and its ambient (screensaver) version
// -----------------------------------------------------------------------------
void drawLedPreview(int y) {     // boxes fill from the bottom by LED brightness
  const int boxW = 20, boxH = 12, gap = 5;
  int startX = (128 - (LED_COUNT * boxW + (LED_COUNT - 1) * gap)) / 2;
  for (int i = 0; i < LED_COUNT; i++) {
    int x = startX + i * (boxW + gap);
    display.drawRect(x, y, boxW, boxH, SSD1306_WHITE);
    int h = (boxH - 2) * Leds::level(i) / 255;
    if (h > 0) display.fillRect(x + 1, y + boxH - 1 - h, boxW - 2, h, SSD1306_WHITE);
  }
}

void drawMainScreen(const MainView& view) {
  char title[16];
  if (view.autoMode) snprintf(title, sizeof(title), "AUTO");
  else snprintf(title, sizeof(title), "MODE %d/%d", view.patternIndex + 1, view.patternCount);
  beginScreen(title);
  drawBrightnessIcon(64, 0, view.brightnessIndex);
  if (view.updateAvailable) drawUpdateArrow(85, 0);

  display.setTextSize(2);
  display.setCursor(0, 15);
  display.print(view.patternName);

  if (view.number >= 0) {
    display.setTextSize(1);
    display.setCursor(98, 20);
    display.printf("=%2d", view.number);
  }

  drawLedPreview(35);

  // Footer: three hints in rotation, 3 s each
  display.setTextSize(1);
  display.setCursor(0, 56);
  int  hint      = (millis() / 3000) % 3;
  bool connected = WiFi.status() == WL_CONNECTED;
  if (hint == 1) {
    display.print(view.updateAvailable ? "NEW ver: hold 5s" : "hold 5s: update");
  } else if (hint == 2 && connected) {
    display.print("web:");
    display.print(WiFi.localIP());     // the page is also at http://led.local
  } else {
    display.print("tap:mode 2tap:bright");
  }
  endScreen();
}

// Minimal and dim. The content moves a few pixels every AMBIENT_SHIFT_MS so no
// pixel stays lit in one place for long (OLEDs can burn in).
void drawAmbientScreen(const MainView& view) {
  int phase = (millis() / AMBIENT_SHIFT_MS) % 4;
  int ox    = (phase % 2) * 8;
  int oy    = (phase / 2) * 8;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(24 + ox, 14 + oy);
  display.print(view.patternName);

  for (int i = 0; i < LED_COUNT; i++) {
    int cx = 28 + ox + i * 16;
    int cy = 36 + oy;
    display.drawCircle(cx, cy, 4, SSD1306_WHITE);
    int r = Leds::level(i) * 3 / 255;
    if (r > 0) display.fillCircle(cx, cy, r, SSD1306_WHITE);
  }

  if (view.updateAvailable) {
    display.setCursor(24 + ox, 48 + oy);
    display.print("update ready");
  }
  display.display();
}

}  // namespace

namespace Ui {

bool begin() {
  // display.begin() succeeds even with no screen attached, so ask the bus first
  Wire.begin();
  Wire.beginTransmission(OLED_ADDRESS);
  bool present = (Wire.endTransmission() == 0);

  displayOk = present && display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS);
  Serial.printf("[UI] Display %s\n", displayOk ? "found" : "NOT found (running without screen)");
  lastActivityAt = millis();
  return displayOk;
}

// ---- Screen power -----------------------------------------------------------

void noteActivity() {
  lastActivityAt = millis();
  if (displayOk && (dimmed || ambient)) setContrast(CONTRAST_NORMAL);
  dimmed  = false;
  ambient = false;
}

bool available() {
  return displayOk;
}

bool isAmbient() {
  return ambient;
}

bool updatePower(bool keepAwake) {
  if (!displayOk) return false;
  if (keepAwake) {
    noteActivity();
    return false;
  }
  if (ambient) return false;

  unsigned long idle = millis() - lastActivityAt;
  if (idle >= SCREEN_AMBIENT_AFTER_MS) {
    setContrast(CONTRAST_AMBIENT);
    dimmed  = true;
    ambient = true;
    return true;
  }
  if (idle >= SCREEN_DIM_AFTER_MS && !dimmed) {
    setContrast(CONTRAST_DIM);
    dimmed = true;
  }
  return false;
}

// ---- Screens ----------------------------------------------------------------

void showMain(const MainView& view, bool force) {
  if (!displayOk) return;
  unsigned long now   = millis();
  unsigned long limit = ambient ? AMBIENT_FRAME_MS : MAIN_FRAME_MS;
  if (!force && now - lastFrameAt < limit) return;
  lastFrameAt = now;

  if (ambient) drawAmbientScreen(view);
  else         drawMainScreen(view);
}

void showMessage(const char* title, const char* big, const char* line1, const char* line2) {
  Serial.printf("[%s] %s | %s | %s\n", title, big, line1, line2);
  if (!displayOk) return;
  noteActivity();
  beginScreen(title);
  display.setTextSize(2);
  display.setCursor(0, 16);
  display.print(big);
  display.setTextSize(1);
  display.setCursor(0, 40);
  display.print(line1);
  display.setCursor(0, 52);
  display.print(line2);
  endScreen();
}

void showHold(const char* line1, const char* line2, int percent) {
  if (!displayOk) return;
  noteActivity();
  beginScreen("HOLD");
  display.setTextSize(1);
  display.setCursor(0, 18);
  display.print(line1);
  display.setCursor(0, 28);
  display.print(line2);
  drawBar(44, 14, percent);
  endScreen();
}

void showUpdatePrompt(const char* version, int installPercent) {
  if (!displayOk) return;
  noteActivity();
  beginScreen("UPDATE");
  display.setTextSize(2);
  display.setCursor(0, 15);
  display.print(version);
  display.print(" ready");

  display.setTextSize(1);
  if (installPercent < 0) {
    display.setCursor(0, 40);
    display.print("hold 2s: install");
    display.setCursor(0, 52);
    display.print("tap:     later");
  } else {
    display.setCursor(0, 37);
    display.print("Keep holding...");
    drawBar(48, 14, installPercent);
  }
  endScreen();
}

void showProgress(int percent, int doneKB, int totalKB) {
  if (!displayOk) return;
  noteActivity();
  beginScreen("UPDATING");
  display.setTextSize(2);
  display.setCursor(0, 15);
  display.printf("%d%%", percent);
  drawBar(34, 12, percent);
  display.setTextSize(1);
  display.setCursor(0, 52);
  display.printf("%dKB/%dKB  no unplug", doneKB, totalKB);
  endScreen();
}

}  // namespace Ui
