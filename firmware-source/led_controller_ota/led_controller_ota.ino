// LED pattern controller + OLED UI + WiFi setup + Over-The-Air (OTA) updates
//
// v3: smooth PWM lighting (Wave, Breathe, Candle), brightness levels,
//     brightness preview on screen, remembers mode + brightness.
// v4: ambient screensaver (dim, minimal, slowly shifting) instead of switching off.
// v5: gentle dimming (visible), manifest read via GitHub API (no 5-minute cache delay).
//
// Hardware:
//   LEDs:   GPIO 4, 16, 17, 18, 19 (each with 220 ohm resistor to GND)
//   Button: GPIO 23 to GND
//   OLED:   SSD1306 128x64 I2C, SDA = 21, SCK/SCL = 22, VDD = 3V3
//
// Button:
//   Tap          -> next pattern
//   Double tap   -> brightness 100% -> 50% -> 20%
//   Hold 5 s     -> check for firmware update (bar fills while holding)
//   Any press while the ambient screensaver is showing just wakes the full screen
//
// Libraries (Library Manager):
//   Adafruit SSD1306 + Adafruit GFX, WiFiManager (tzapu), ArduinoJson (Benoit Blanchon)
//
// IMPORTANT (once): Tools -> Partition Scheme -> "Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)"

#include <WiFi.h>
#include <WiFiManager.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ================== FIRMWARE VERSION ==================
// Bump FW_BUILD by 1 (and FW_NAME) for every release you publish.
const int   FW_BUILD = 5;
const char* FW_NAME  = "v5";

// Read through the GitHub API (cached ~60 s) instead of raw.githubusercontent.com (cached ~5 min).
// Unauthenticated API limit is 60 requests/hour per IP, plenty for update checks.
const char* MANIFEST_URL =
  "https://api.github.com/repos/subhojit-ghosh/led-controller-firmware/contents/led-controller/manifest.json?ref=main";

const unsigned long UPDATE_CHECK_EVERY = 6UL * 60 * 60 * 1000;   // every 6 hours
const char* SETUP_HOTSPOT = "LED-Setup";
// ======================================================

// ---------- Hardware ----------
const int LEDS[] = {4, 16, 17, 18, 19};
const int COUNT = 5;
const int BUTTON = 23;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool oledOk = false;

// ---------- Patterns ----------
const char* MODE_NAMES[] = {"Knight", "Wave", "Breathe", "Candle", "Bounce",
                            "Binary", "Blink", "Fill", "Sparkle", "Off"};
const int NUM_MODES = 10;
const unsigned long MODE_SPEED[] = {100, 40, 20, 60, 150,
                                    300, 400, 200, 120, 1000};   // ms per frame

int mode = 0;
unsigned long step = 0;
unsigned long lastStep = 0;
int levels[COUNT] = {0};      // pattern brightness per LED, 0..255 (before global brightness)
int binaryValue = 0;          // number shown in Binary mode

// ---------- Brightness ----------
const int BRIGHT_LEVELS[] = {100, 50, 20};   // percent
const int NUM_BRIGHT = 3;
int brightIndex = 0;

// ---------- Screen ----------
const unsigned long SCREEN_DIM_MS = 8000;    // dim after 8 s without presses
const unsigned long AMBIENT_MS    = 15000;   // ambient screensaver after 15 s
const unsigned long SCREEN_FRAME_MS = 100;   // redraw main screen at most 10x per second
const unsigned long AMBIENT_FRAME_MS = 200;  // ambient screen redraws 5x per second
const unsigned long AMBIENT_SHIFT_MS = 20000; // move ambient content every 20 s (burn-in protection)
bool ambient = false;

// OLED contrast levels (0-255). The library's dim() goes to 0, which looks almost off.
const uint8_t CONTRAST_NORMAL  = 0xCF;
const uint8_t CONTRAST_DIM     = 0x30;   // after 8 s: softer but clearly visible
const uint8_t CONTRAST_AMBIENT = 0x18;   // ambient screensaver: low but readable
bool screenDimmed = false;
unsigned long lastActivity = 0;
unsigned long lastScreenDraw = 0;

// ---------- Button ----------
const unsigned long DEBOUNCE_MS   = 50;
const unsigned long TAP_MAX_MS    = 500;    // released before this = tap
const unsigned long DOUBLE_TAP_MS = 300;    // second tap within this = double tap
const unsigned long HOLD_SHOW_MS  = 600;    // start showing the hold bar after this
const unsigned long LONG_PRESS_MS = 5000;   // hold this long = update check
int lastButton = HIGH;
unsigned long lastButtonChange = 0;
unsigned long pressStart = 0;
bool longFired = false;
bool holdScreenActive = false;
bool swallowRelease = false;                // press that only woke the screen
bool tapPending = false;
unsigned long tapTime = 0;
int lastHoldPercent = -1;

unsigned long lastUpdateCheck = 0;
int lastProgressPercent = -1;

// Forward declaration (drawMain is defined further down but used earlier)
void drawMain(bool force = false);

// =====================================================
// Saved settings (survive reboots and updates)
// =====================================================
void saveSettings() {
  Preferences prefs;
  prefs.begin("ledctl", false);
  prefs.putInt("mode", mode);
  prefs.putInt("bright", brightIndex);
  prefs.end();
}

// =====================================================
// LED output (PWM)
// =====================================================
void applyLeds() {
  int pct = BRIGHT_LEVELS[brightIndex];
  for (int i = 0; i < COUNT; i++) {
    int v = levels[i] * pct / 100;
    int corrected = (v * v + 254) / 255;     // gamma: makes fades look even to the eye
    analogWrite(LEDS[i], corrected);
  }
}

void setLevelsFromBits(int bits) {
  for (int i = 0; i < COUNT; i++) levels[i] = ((bits >> i) & 1) ? 255 : 0;
}

void clearLevels() {
  for (int i = 0; i < COUNT; i++) levels[i] = 0;
}

// =====================================================
// Screen power: dim, off, wake
// =====================================================
void setContrast(uint8_t value) {
  if (!oledOk) return;
  display.ssd1306_command(SSD1306_SETCONTRAST);
  display.ssd1306_command(value);
}

void screenOn() {
  if (!oledOk) return;
  if (screenDimmed || ambient) setContrast(CONTRAST_NORMAL);
  ambient = false;
  screenDimmed = false;
}

void noteActivity() {
  lastActivity = millis();
  screenOn();
}

void updateScreenPower() {
  if (!oledOk || ambient) return;
  unsigned long idle = millis() - lastActivity;
  if (idle >= AMBIENT_MS) {
    setContrast(CONTRAST_AMBIENT);
    screenDimmed = true;
    ambient = true;                    // switch to the minimal ambient screen
    drawMain(true);
  } else if (idle >= SCREEN_DIM_MS && !screenDimmed) {
    setContrast(CONTRAST_DIM);
    screenDimmed = true;
  }
}

// =====================================================
// UI building blocks
// Every screen: [ TITLE ...... bright  wifi ver ]  header (y 0-9)
//               --------------------------------   line   (y 10)
//               body (y 14-63)
// =====================================================
void drawWifiIcon(int x, int y) {
  if (WiFi.status() == WL_CONNECTED) {
    long rssi = WiFi.RSSI();
    int bars = rssi > -60 ? 3 : (rssi > -75 ? 2 : 1);
    for (int i = 0; i < 3; i++) {
      int h = 3 + i * 2;
      int bx = x + i * 4;
      int by = y + 8 - h;
      if (i < bars) display.fillRect(bx, by, 3, h, SSD1306_WHITE);
      else          display.drawRect(bx, by, 3, h, SSD1306_WHITE);
    }
  } else {
    display.drawLine(x + 1, y + 1, x + 8, y + 8, SSD1306_WHITE);
    display.drawLine(x + 1, y + 8, x + 8, y + 1, SSD1306_WHITE);
  }
}

void uiBegin(const char* title) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 1);
  display.print(title);
  drawWifiIcon(100, 0);
  display.setCursor(114, 1);
  display.print(FW_NAME);
  display.drawFastHLine(0, 10, 128, SSD1306_WHITE);
}

void uiEnd() {
  display.display();
}

void screenMessage(const char* title, const char* big, const char* line1, const char* line2 = "") {
  Serial.printf("[%s] %s | %s | %s\n", title, big, line1, line2);
  if (!oledOk) return;
  noteActivity();
  uiBegin(title);
  display.setTextSize(2);
  display.setCursor(0, 16);
  display.print(big);
  display.setTextSize(1);
  display.setCursor(0, 40);
  display.print(line1);
  display.setCursor(0, 52);
  display.print(line2);
  uiEnd();
}

void drawBar(int y, int h, int percent) {
  percent = constrain(percent, 0, 100);
  display.drawRect(0, y, 128, h, SSD1306_WHITE);
  display.fillRect(2, y + 2, 124 * percent / 100, h - 4, SSD1306_WHITE);
}

// =====================================================
// Main screen
// =====================================================
// Ambient screensaver: dim, minimal, and the content moves a few pixels
// every 20 s so no pixel stays lit in the same place for long (OLED burn-in).
void drawAmbient(bool force) {
  unsigned long now = millis();
  if (!force && now - lastScreenDraw < AMBIENT_FRAME_MS) return;
  lastScreenDraw = now;

  int phase = (now / AMBIENT_SHIFT_MS) % 4;
  int ox = (phase % 2) * 8;
  int oy = (phase / 2) * 8;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(24 + ox, 14 + oy);
  display.print(MODE_NAMES[mode]);

  for (int i = 0; i < COUNT; i++) {
    int cx = 28 + ox + i * 16;
    int cy = 36 + oy;
    display.drawCircle(cx, cy, 4, SSD1306_WHITE);
    int r = levels[i] * 3 / 255;
    if (r > 0) display.fillCircle(cx, cy, r, SSD1306_WHITE);
  }
  display.display();
}

void drawMain(bool force) {
  if (!oledOk || holdScreenActive) return;
  if (ambient) { drawAmbient(force); return; }
  unsigned long now = millis();
  if (!force && now - lastScreenDraw < SCREEN_FRAME_MS) return;
  lastScreenDraw = now;

  char title[16];
  snprintf(title, sizeof(title), "MODE %d/%d", mode + 1, NUM_MODES);
  uiBegin(title);

  // brightness indicator: 3 small blocks in the header
  for (int i = 0; i < NUM_BRIGHT; i++) {
    int x = 70 + i * 6;
    if (i < NUM_BRIGHT - brightIndex) display.fillRect(x, 2, 4, 6, SSD1306_WHITE);
    else                              display.drawRect(x, 2, 4, 6, SSD1306_WHITE);
  }

  display.setTextSize(2);
  display.setCursor(0, 15);
  display.print(MODE_NAMES[mode]);

  if (mode == 5) {                             // Binary: show the number
    display.setTextSize(1);
    display.setCursor(98, 20);
    display.printf("=%2d", binaryValue);
  }

  // LED preview: each box fills from the bottom by that LED's brightness
  const int boxW = 20, boxH = 12, gap = 5, y = 35;
  int startX = (128 - (COUNT * boxW + (COUNT - 1) * gap)) / 2;
  for (int i = 0; i < COUNT; i++) {
    int x = startX + i * (boxW + gap);
    display.drawRect(x, y, boxW, boxH, SSD1306_WHITE);
    int h = (boxH - 2) * levels[i] / 255;
    if (h > 0) display.fillRect(x + 1, y + boxH - 1 - h, boxW - 2, h, SSD1306_WHITE);
  }

  // footer hint alternates every 3 s
  display.setTextSize(1);
  display.setCursor(0, 56);
  if ((now / 3000) % 2 == 0) display.print("tap:mode 2tap:bright");
  else                       display.print("hold 5s: update");
  uiEnd();
}

void drawHold(int percent) {
  if (!oledOk) return;
  uiBegin("HOLD");
  display.setTextSize(1);
  display.setCursor(0, 18);
  display.print("Keep holding to");
  display.setCursor(0, 28);
  display.print("check for updates");
  drawBar(44, 14, percent);
  uiEnd();
}

// =====================================================
// Patterns
// =====================================================
void render() {
  switch (mode) {
    case 0: {                                   // Knight Rider
      int cycle = 2 * (COUNT - 1);
      int pos = step % cycle;
      setLevelsFromBits(1 << ((pos < COUNT) ? pos : cycle - pos));
      break;
    }
    case 1: {                                   // Wave: comet with a fading tail (PWM)
      for (int i = 0; i < COUNT; i++) levels[i] = levels[i] * 70 / 100;
      int cycle = 2 * (COUNT - 1);
      int pos = (step / 3) % cycle;             // head moves every 3 frames
      levels[(pos < COUNT) ? pos : cycle - pos] = 255;
      break;
    }
    case 2: {                                   // Breathe: all LEDs fade in and out (PWM)
      int t = step % 160;                       // 160 x 20 ms = 3.2 s per breath
      int v = (t < 80) ? t * 255 / 80 : (159 - t) * 255 / 80;
      for (int i = 0; i < COUNT; i++) levels[i] = v;
      break;
    }
    case 3: {                                   // Candle: soft random flicker (PWM)
      for (int i = 0; i < COUNT; i++) {
        int target = 90 + random(166);
        levels[i] = (levels[i] * 2 + target) / 3;
      }
      break;
    }
    case 4: {                                   // Bounce: ends meet in the middle
      const int frames[] = {0b10001, 0b01010, 0b00100, 0b01010};
      setLevelsFromBits(frames[step % 4]);
      break;
    }
    case 5:                                     // Binary counter 0..31
      binaryValue = step % 32;
      setLevelsFromBits(binaryValue);
      break;
    case 6: setLevelsFromBits(step % 2 ? 0b11111 : 0); break;            // Blink all
    case 7: setLevelsFromBits((1 << (step % (COUNT + 1))) - 1); break;   // Fill bar
    case 8: setLevelsFromBits(random(32)); break;                        // Sparkle
    case 9: clearLevels(); break;                                        // Off
  }
  applyLeds();
  drawMain();
}

void nextMode() {
  mode = (mode + 1) % NUM_MODES;
  step = 0;
  lastStep = millis();
  clearLevels();
  saveSettings();
  render();
  drawMain(true);
  Serial.printf("Mode %d: %s\n", mode + 1, MODE_NAMES[mode]);
}

void cycleBrightness() {
  brightIndex = (brightIndex + 1) % NUM_BRIGHT;
  saveSettings();
  applyLeds();
  drawMain(true);
  Serial.printf("Brightness %d%%\n", BRIGHT_LEVELS[brightIndex]);
}

// =====================================================
// OTA update
// =====================================================
void onUpdateProgress(int done, int total) {
  if (total <= 0) return;
  int percent = (int)((long long)done * 100 / total);
  if (percent == lastProgressPercent) return;
  lastProgressPercent = percent;

  setLevelsFromBits((1 << (percent * COUNT / 100 + 1)) - 1);   // LEDs = progress bar
  applyLeds();
  if (!oledOk) return;
  noteActivity();
  uiBegin("UPDATING");
  display.setTextSize(2);
  display.setCursor(0, 15);
  display.printf("%d%%", percent);
  drawBar(34, 12, percent);
  display.setTextSize(1);
  display.setCursor(0, 52);
  display.printf("%dKB/%dKB  no unplug", done / 1024, total / 1024);
  uiEnd();
}

void checkForUpdate(bool manual) {
  lastUpdateCheck = millis();
  char line[32];

  if (WiFi.status() != WL_CONNECTED) {
    if (manual) {
      screenMessage("UPDATE", "No WiFi", "Connect to WiFi to", "check for updates");
      delay(2000);
    }
    return;
  }

  if (manual) screenMessage("UPDATE", "Checking", "Looking for new", "firmware...");
  else Serial.println("[UPDATE] Background check");

  WiFiClientSecure client;
  client.setInsecure();            // learning shortcut; real products verify the certificate
  HTTPClient http;
  http.begin(client, MANIFEST_URL);
  http.addHeader("Accept", "application/vnd.github.raw+json");   // file content only
  http.setUserAgent("led-controller-firmware");                  // GitHub API requires one
  int code = http.GET();
  if (code != 200) {
    http.end();
    Serial.printf("[UPDATE] Manifest HTTP %d\n", code);
    if (manual) {
      snprintf(line, sizeof(line), "Server said: %d", code);
      screenMessage("UPDATE", "Error", line, "Try again later");
      delay(2500);
    }
    return;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getString());
  http.end();
  if (err) {
    Serial.printf("[UPDATE] Bad manifest: %s\n", err.c_str());
    if (manual) {
      screenMessage("UPDATE", "Error", "Bad manifest file", err.c_str());
      delay(2500);
    }
    return;
  }

  int newBuild = doc["build"] | 0;
  const char* newName = doc["version"] | "?";
  const char* binUrl = doc["url"] | "";

  if (newBuild <= FW_BUILD) {
    Serial.printf("[UPDATE] Up to date (server build %d)\n", newBuild);
    if (manual) {
      snprintf(line, sizeof(line), "Running %s (b%d)", FW_NAME, FW_BUILD);
      screenMessage("UPDATE", "Up to date", line, "");
      delay(2000);
    }
    return;
  }

  snprintf(line, sizeof(line), "%s -> %s", FW_NAME, newName);
  screenMessage("UPDATE", "New ver!", line, "Starting download");
  delay(1500);

  WiFiClientSecure fwClient;
  fwClient.setInsecure();
  lastProgressPercent = -1;
  httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  httpUpdate.rebootOnUpdate(true);
  t_httpUpdate_return result = httpUpdate.update(fwClient, binUrl);

  if (result == HTTP_UPDATE_FAILED) {
    String reason = httpUpdate.getLastErrorString();
    if (reason.length() > 21) reason = reason.substring(0, 21);
    snprintf(line, sizeof(line), "Still on %s", FW_NAME);
    screenMessage("UPDATE", "Failed", reason.c_str(), line);
    delay(3000);
  }
}

// =====================================================
// Button
// =====================================================
void checkButton() {
  unsigned long now = millis();
  int button = digitalRead(BUTTON);

  if (button != lastButton && now - lastButtonChange > DEBOUNCE_MS) {
    lastButtonChange = now;
    lastButton = button;

    if (button == LOW) {                        // pressed
      pressStart = now;
      longFired = false;
      lastHoldPercent = -1;
      if (ambient) {                            // screensaver was showing: this press only wakes it
        swallowRelease = true;
        tapPending = false;
      }
      noteActivity();
      drawMain(true);
    } else {                                    // released
      unsigned long held = now - pressStart;
      bool wasHolding = holdScreenActive;
      holdScreenActive = false;

      if (swallowRelease) {
        swallowRelease = false;
        drawMain(true);
      } else if (!longFired && held < TAP_MAX_MS) {
        if (tapPending && now - tapTime <= DOUBLE_TAP_MS) {
          tapPending = false;
          cycleBrightness();                    // double tap
        } else {
          tapPending = true;                    // wait to see if a second tap comes
          tapTime = now;
        }
      } else if (wasHolding || longFired) {
        drawMain(true);
      }
    }
  }

  // single tap confirmed (no second tap in time)
  if (tapPending && lastButton == HIGH && now - tapTime > DOUBLE_TAP_MS) {
    tapPending = false;
    nextMode();
  }

  // while held: show hold bar, fire update at 5 s
  if (lastButton == LOW && !longFired) {
    unsigned long held = now - pressStart;
    if (held >= LONG_PRESS_MS) {
      longFired = true;
      holdScreenActive = false;
      tapPending = false;
      checkForUpdate(true);
      drawMain(true);
    } else if (held >= HOLD_SHOW_MS) {
      holdScreenActive = true;
      noteActivity();
      int percent = (held - HOLD_SHOW_MS) * 100 / (LONG_PRESS_MS - HOLD_SHOW_MS);
      if (percent / 5 != lastHoldPercent / 5) {
        lastHoldPercent = percent;
        drawHold(percent);
      }
    }
  }
}

// =====================================================
// Setup
// =====================================================
void connectWiFi() {
  WiFiManager wm;
  wm.setConnectTimeout(20);
  wm.setConfigPortalTimeout(180);
  wm.setAPCallback([](WiFiManager*) {
    screenMessage("WIFI SETUP", "Setup", "1. Join: LED-Setup", "2. Open 192.168.4.1");
  });

  String saved = wm.getWiFiSSID(true);
  if (saved.length() > 0) screenMessage("WIFI", "Connecting", saved.c_str(), "please wait...");
  else                    screenMessage("WIFI", "No WiFi", "Starting setup", "hotspot...");

  if (wm.autoConnect(SETUP_HOTSPOT)) {
    WiFi.mode(WIFI_STA);
    screenMessage("WIFI", "Connected", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
    delay(2000);
  } else {
    screenMessage("WIFI", "Offline", "Lights still work.", "Restart to set up");
    delay(2500);
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  for (int i = 0; i < COUNT; i++) pinMode(LEDS[i], OUTPUT);
  pinMode(BUTTON, INPUT_PULLUP);
  randomSeed(esp_random());
  clearLevels();
  applyLeds();

  oledOk = display.begin(SSD1306_SWITCHCAPVCC, 0x3C);

  // Load saved settings + detect "just updated"
  char line[32];
  snprintf(line, sizeof(line), "Firmware %s (b%d)", FW_NAME, FW_BUILD);
  Preferences prefs;
  prefs.begin("ledctl", false);
  int previousBuild = prefs.getInt("build", 0);
  prefs.putInt("build", FW_BUILD);
  mode = prefs.getInt("mode", 0);
  brightIndex = prefs.getInt("bright", 0);
  prefs.end();
  if (mode < 0 || mode >= NUM_MODES) mode = 0;
  if (brightIndex < 0 || brightIndex >= NUM_BRIGHT) brightIndex = 0;

  if (previousBuild > 0 && previousBuild < FW_BUILD) {
    screenMessage("LED CONTROLLER", "Updated!", line, "Faster update checks");
    delay(2500);
  } else {
    screenMessage("LED CONTROLLER", "Hello!", line, "Starting...");
    delay(1500);
  }

  connectWiFi();

  httpUpdate.onProgress(onUpdateProgress);
  checkForUpdate(false);             // quiet check at boot

  noteActivity();
  render();
  drawMain(true);
}

void loop() {
  checkButton();

  unsigned long now = millis();
  if (now - lastStep >= MODE_SPEED[mode]) {
    lastStep = now;
    step++;
    render();
  }

  updateScreenPower();

  if (now - lastUpdateCheck >= UPDATE_CHECK_EVERY) {
    checkForUpdate(false);
    drawMain(true);
  }
}
