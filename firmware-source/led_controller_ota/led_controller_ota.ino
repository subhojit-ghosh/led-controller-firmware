// LED pattern controller + OLED UI + WiFi setup + Over-The-Air (OTA) updates
//
// Hardware:
//   LEDs:   GPIO 4, 16, 17, 18, 19 (each with 220 ohm resistor to GND)
//   Button: GPIO 23 to GND
//   OLED:   SSD1306 128x64 I2C, SDA = 21, SCK/SCL = 22, VDD = 3V3
//
// Button:
//   Tap                 -> next pattern
//   Hold 5 s            -> check for firmware update (bar fills while holding)
//
// Libraries (Library Manager):
//   Adafruit SSD1306 + Adafruit GFX, WiFiManager (tzapu), ArduinoJson (Benoit Blanchon)
//
// IMPORTANT (once): Tools -> Partition Scheme -> "Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)"
// then upload this first version over USB.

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
const int   FW_BUILD = 2;
const char* FW_NAME  = "v2";

const char* MANIFEST_URL =
  "https://raw.githubusercontent.com/subhojit-ghosh/led-controller-firmware/main/led-controller/manifest.json";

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
const char* MODE_NAMES[] = {"Knight", "Binary", "Blink", "Fill", "Sparkle", "Bounce", "Off"};
const int NUM_MODES = 7;
const unsigned long MODE_SPEED[] = {100, 300, 400, 200, 120, 150, 1000};  // ms per step

int mode = 0;
unsigned long step = 0;
unsigned long lastStep = 0;
int currentBits = 0;

// ---------- Button ----------
const unsigned long DEBOUNCE_MS   = 50;
const unsigned long TAP_MAX_MS    = 500;    // released before this = tap
const unsigned long HOLD_SHOW_MS  = 400;    // start showing the hold bar after this
const unsigned long LONG_PRESS_MS = 5000;   // hold this long = update check
int lastButton = HIGH;
unsigned long lastButtonChange = 0;
unsigned long pressStart = 0;
bool longFired = false;
bool holdScreenActive = false;
int lastHoldPercent = -1;

unsigned long lastUpdateCheck = 0;
int lastProgressPercent = -1;

// =====================================================
// UI building blocks
// Every screen: [ TITLE ............ wifi ver ]  header (y 0-9)
//               ------------------------------  line  (y 10)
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
  } else {                                     // small "x" = no WiFi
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

// Generic screen: title, big text, two small lines
void screenMessage(const char* title, const char* big, const char* line1, const char* line2 = "") {
  Serial.printf("[%s] %s | %s | %s\n", title, big, line1, line2);
  if (!oledOk) return;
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

// Horizontal progress bar
void drawBar(int y, int h, int percent) {
  percent = constrain(percent, 0, 100);
  display.drawRect(0, y, 128, h, SSD1306_WHITE);
  display.fillRect(2, y + 2, 124 * percent / 100, h - 4, SSD1306_WHITE);
}

// =====================================================
// Main screen: mode, name, live LED preview, hint
// =====================================================
void drawMain() {
  if (!oledOk || holdScreenActive) return;
  char title[16];
  snprintf(title, sizeof(title), "MODE %d/%d", mode + 1, NUM_MODES);
  uiBegin(title);

  display.setTextSize(2);
  display.setCursor(0, 15);
  display.print(MODE_NAMES[mode]);

  if (mode == 1) {                             // binary mode: show the number
    display.setTextSize(1);
    display.setCursor(98, 20);
    display.printf("=%2d", currentBits);
  }

  const int boxW = 20, boxH = 11, gap = 5, y = 36;
  int startX = (128 - (COUNT * boxW + (COUNT - 1) * gap)) / 2;
  for (int i = 0; i < COUNT; i++) {
    int x = startX + i * (boxW + gap);
    if ((currentBits >> i) & 1) display.fillRect(x, y, boxW, boxH, SSD1306_WHITE);
    else                        display.drawRect(x, y, boxW, boxH, SSD1306_WHITE);
  }

  display.setTextSize(1);
  display.setCursor(0, 56);
  display.print("tap:next  hold:update");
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
// LEDs + patterns
// =====================================================
void showBits(int value) {
  currentBits = value;
  for (int i = 0; i < COUNT; i++) digitalWrite(LEDS[i], (value >> i) & 1);
}

void render() {
  switch (mode) {
    case 0: {                                   // Knight Rider
      int cycle = 2 * (COUNT - 1);
      int pos = step % cycle;
      showBits(1 << ((pos < COUNT) ? pos : cycle - pos));
      break;
    }
    case 1: showBits(step % 32); break;                         // Binary counter
    case 2: showBits(step % 2 ? 0b11111 : 0); break;            // Blink all
    case 3: showBits((1 << (step % (COUNT + 1))) - 1); break;   // Fill bar
    case 4: showBits(random(32)); break;                        // Sparkle
    case 5: {                                   // Bounce (new in v2): ends meet in the middle
      const int frames[] = {0b10001, 0b01010, 0b00100, 0b01010};
      showBits(frames[step % 4]);
      break;
    }
    case 6: showBits(0); break;                                 // Off
  }
  drawMain();
}

void nextMode() {
  mode = (mode + 1) % NUM_MODES;
  step = 0;
  lastStep = millis();
  render();
  Serial.printf("Mode %d: %s\n", mode + 1, MODE_NAMES[mode]);
}

// =====================================================
// OTA update
// =====================================================
void onUpdateProgress(int done, int total) {
  if (total <= 0) return;
  int percent = (int)((long long)done * 100 / total);
  if (percent == lastProgressPercent) return;          // redraw only when it changes
  lastProgressPercent = percent;

  showBits((1 << (percent * COUNT / 100 + 1)) - 1);    // LEDs = progress bar too
  if (!oledOk) return;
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

// manual = true when the user asked (long press): show every outcome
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

  screenMessage("UPDATE", "Checking", "Looking for new", "firmware...");

  // 1) Download the small manifest JSON
  WiFiClientSecure client;
  client.setInsecure();            // learning shortcut; real products verify the certificate
  HTTPClient http;
  http.begin(client, MANIFEST_URL);
  int code = http.GET();
  if (code != 200) {
    http.end();
    snprintf(line, sizeof(line), "Server said: %d", code);
    screenMessage("UPDATE", "Error", line, "Try again later");
    delay(manual ? 2500 : 1500);
    return;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getString());
  http.end();
  if (err) {
    screenMessage("UPDATE", "Error", "Bad manifest file", err.c_str());
    delay(manual ? 2500 : 1500);
    return;
  }

  int newBuild = doc["build"] | 0;
  const char* newName = doc["version"] | "?";
  const char* binUrl = doc["url"] | "";

  // 2) Compare versions
  if (newBuild <= FW_BUILD) {
    snprintf(line, sizeof(line), "Running %s (b%d)", FW_NAME, FW_BUILD);
    screenMessage("UPDATE", "Up to date", line, "");
    delay(manual ? 2000 : 1000);
    return;
  }

  // 3) Download + install (reboots automatically on success)
  snprintf(line, sizeof(line), "%s -> %s", FW_NAME, newName);
  screenMessage("UPDATE", "New ver!", line, "Starting download");
  delay(1500);

  WiFiClientSecure fwClient;
  fwClient.setInsecure();
  lastProgressPercent = -1;
  httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  httpUpdate.rebootOnUpdate(true);
  t_httpUpdate_return result = httpUpdate.update(fwClient, binUrl);

  // Only reached if the update did NOT happen
  if (result == HTTP_UPDATE_FAILED) {
    String reason = httpUpdate.getLastErrorString();
    if (reason.length() > 21) reason = reason.substring(0, 21);
    snprintf(line, sizeof(line), "Still on %s", FW_NAME);
    screenMessage("UPDATE", "Failed", reason.c_str(), line);
    delay(3000);
  }
}

// =====================================================
// Button: tap = next mode, hold 5 s = update check
// =====================================================
void checkButton() {
  unsigned long now = millis();
  int button = digitalRead(BUTTON);

  // debounced edge detection
  if (button != lastButton && now - lastButtonChange > DEBOUNCE_MS) {
    lastButtonChange = now;
    lastButton = button;

    if (button == LOW) {                        // pressed
      pressStart = now;
      longFired = false;
      lastHoldPercent = -1;
    } else {                                    // released
      unsigned long held = now - pressStart;
      bool wasHolding = holdScreenActive;
      holdScreenActive = false;
      if (!longFired && held < TAP_MAX_MS) nextMode();
      else if (wasHolding || longFired)    drawMain();   // back to main screen
    }
  }

  // while held: show hold bar, fire update at 5 s
  if (lastButton == LOW && !longFired) {
    unsigned long held = now - pressStart;
    if (held >= LONG_PRESS_MS) {
      longFired = true;
      holdScreenActive = false;
      checkForUpdate(true);
      drawMain();
    } else if (held >= HOLD_SHOW_MS) {
      holdScreenActive = true;
      int percent = (held - HOLD_SHOW_MS) * 100 / (LONG_PRESS_MS - HOLD_SHOW_MS);
      if (percent / 5 != lastHoldPercent / 5) {   // redraw every 5%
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
  wm.setConnectTimeout(20);          // try saved WiFi for 20 s
  wm.setConfigPortalTimeout(180);    // setup hotspot stays open 3 min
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

  oledOk = display.begin(SSD1306_SWITCHCAPVCC, 0x3C);

  // Boot screen + "just updated" detection (remember last build in flash)
  char line[32];
  snprintf(line, sizeof(line), "Firmware %s (b%d)", FW_NAME, FW_BUILD);
  Preferences prefs;
  prefs.begin("ledctl", false);
  int previousBuild = prefs.getInt("build", 0);
  prefs.putInt("build", FW_BUILD);
  prefs.end();

  if (previousBuild > 0 && previousBuild < FW_BUILD) {
    screenMessage("LED CONTROLLER", "Updated!", line, "New patterns ready");
    delay(2500);
  } else {
    screenMessage("LED CONTROLLER", "Hello!", line, "Starting...");
    delay(1500);
  }

  connectWiFi();

  httpUpdate.onProgress(onUpdateProgress);
  checkForUpdate(false);             // quiet check at boot

  render();
}

void loop() {
  checkButton();

  unsigned long now = millis();
  if (now - lastStep >= MODE_SPEED[mode]) {
    lastStep = now;
    step++;
    render();                          // LEDs keep running even on the hold screen
  }

  if (now - lastUpdateCheck >= UPDATE_CHECK_EVERY) {
    checkForUpdate(false);
    drawMain();
  }
}
