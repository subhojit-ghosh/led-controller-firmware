#include "app.h"
#include "config.h"
#include "button.h"
#include "leds.h"
#include "ota.h"
#include "patterns.h"
#include "settings.h"
#include "ui.h"
#include "web.h"
#include "wifi_setup.h"

#include <ArduinoJson.h>
#include <WiFi.h>

// =============================================================================
//  State
//
//  The app is in one of two states:
//    Normal        - patterns run; tap = next, double tap = brightness,
//                    hold 5 s = check for updates
//    UpdatePrompt  - "v6 ready": hold 2 s = install, tap = later
// =============================================================================
namespace {

enum class State { Normal, UpdatePrompt };
State state = State::Normal;

// Normal state
bool holdActionDone  = false;   // this hold already triggered its action
bool pressOnlyWoke   = false;   // this press only woke the screen from ambient
bool holdScreenShown = false;   // the "keep holding" bar is on screen

// Update prompt state
bool          promptArmed    = false;  // a fresh press happened on the prompt
unsigned long promptOpenedAt = 0;

int           lastBarBucket   = -1;    // redraw hold bars only every 5%
unsigned long lastUpdateCheck = 0;

// -----------------------------------------------------------------------------
//  Screen helpers
// -----------------------------------------------------------------------------
MainView mainView() {
  MainView view;
  view.patternIndex    = Patterns::current();
  view.patternCount    = Patterns::count();
  view.patternName     = Patterns::currentName();
  view.number          = Patterns::currentShowsNumber() ? Patterns::currentNumber() : -1;
  view.brightnessIndex = Leds::brightnessIndex();
  view.updateAvailable = Ota::hasPendingUpdate();
  view.autoMode        = Patterns::isAuto();
  return view;
}

void redrawMain() {
  Ui::showMain(mainView(), true);
}

// Returns true when a hold bar should be redrawn (every 5%)
bool barNeedsRedraw(int percent) {
  int bucket = percent / 5;
  if (bucket == lastBarBucket) return false;
  lastBarBucket = bucket;
  return true;
}

void showBootScreen(int lastBuild) {
  char line[32];
  snprintf(line, sizeof(line), "Firmware %s (b%d)", FW_NAME, FW_BUILD);
  bool justUpdated = lastBuild > 0 && lastBuild < FW_BUILD;
  if (justUpdated) Ui::showMessage("LED CONTROLLER", "Updated!", line, "Update installed");
  else             Ui::showMessage("LED CONTROLLER", "Hello!", line, "Starting...");
  delay(justUpdated ? 2500 : 1500);
}

// -----------------------------------------------------------------------------
//  Updates
// -----------------------------------------------------------------------------
void openUpdatePrompt() {
  state          = State::UpdatePrompt;
  promptArmed    = false;              // ignore the press that is still held, if any
  promptOpenedAt = millis();
  lastBarBucket  = -1;
  Ui::showUpdatePrompt(Ota::pending().name.c_str(), -1);
}

void closeUpdatePrompt() {
  state           = State::Normal;
  holdActionDone  = Button::isHeld();   // a press still held from the prompt does nothing
  pressOnlyWoke   = false;
  holdScreenShown = false;
  redrawMain();
}

// userAsked = true when started by the 5 s hold: then every outcome is shown.
// Background checks stay silent unless an update is found.
void checkForUpdate(bool userAsked) {
  lastUpdateCheck = millis();
  if (userAsked) Ui::showMessage("UPDATE", "Checking", "Looking for new", "firmware...");

  String detail;
  Ota::CheckResult result = Ota::check(detail);
  Serial.printf("[UPDATE] Check result %d (%s)\n", (int)result, detail.c_str());

  if (result == Ota::CheckResult::UpdateAvailable) {
    if (Ui::available()) openUpdatePrompt();   // without a screen nobody could confirm
    else                 redrawMain();
    return;
  }

  if (userAsked) {
    char line[32];
    switch (result) {
      case Ota::CheckResult::UpToDate:
        snprintf(line, sizeof(line), "Running %s (b%d)", FW_NAME, FW_BUILD);
        Ui::showMessage("UPDATE", "Up to date", line);
        break;
      case Ota::CheckResult::NoWifi:
        Ui::showMessage("UPDATE", "No WiFi", "Connect to WiFi to", "check for updates");
        break;
      default:
        Ui::showMessage("UPDATE", "Error", detail.c_str(), "Try again later");
        break;
    }
    delay(2000);
  }
  redrawMain();
}

void installUpdate() {
  char line[32];
  snprintf(line, sizeof(line), "%s -> %s", FW_NAME, Ota::pending().name.c_str());
  Ui::showMessage("UPDATE", "Installing", line, "Do not unplug");
  delay(1000);

  String error = Ota::install([](int percent, int doneKB, int totalKB) {
    Leds::setBits((1 << ((percent * LED_COUNT + 99) / 100)) - 1);  // LEDs = progress bar
    Leds::show();
    Ui::showProgress(percent, doneKB, totalKB);
  });

  // Only reached if the update failed; the old version keeps running
  if (error.length() > 21) error = error.substring(0, 21);
  snprintf(line, sizeof(line), "Still on %s", FW_NAME);
  Ui::showMessage("UPDATE", "Failed", error.c_str(), line);
  delay(3000);
  closeUpdatePrompt();
}

// -----------------------------------------------------------------------------
//  Web control (handlers for web.cpp)
// -----------------------------------------------------------------------------
String stateJson() {
  JsonDocument doc;
  doc["version"]    = FW_NAME;
  doc["build"]      = FW_BUILD;
  doc["pattern"]    = Patterns::current();
  doc["playing"]    = Patterns::currentName();
  doc["auto"]       = Patterns::isAuto();
  doc["number"]     = Patterns::currentShowsNumber() ? Patterns::currentNumber() : -1;
  doc["brightness"] = Leds::brightnessIndex();
  doc["rssi"]       = WiFi.RSSI();

  JsonArray names = doc["patterns"].to<JsonArray>();
  for (int i = 0; i < Patterns::count(); i++) names.add(Patterns::name(i));

  JsonArray levels = doc["brightnessLevels"].to<JsonArray>();
  for (int i = 0; i < BRIGHTNESS_COUNT; i++) levels.add(BRIGHTNESS_LEVELS[i]);

  JsonArray leds = doc["leds"].to<JsonArray>();
  for (int i = 0; i < LED_COUNT; i++) leds.add(Leds::level(i));

  doc["updateAvailable"] = Ota::hasPendingUpdate();
  if (Ota::hasPendingUpdate()) doc["updateVersion"] = Ota::pending().name;

  String json;
  serializeJson(doc, json);
  return json;
}

// A change made on the web page: apply it, save it, wake and refresh the screen
void showWebChange() {
  Ui::noteActivity();
  if (state == State::Normal && !holdScreenShown) redrawMain();
}

void selectPatternFromWeb(int index) {
  if (index < 0 || index >= Patterns::count()) return;
  Patterns::select(index);
  Settings::savePattern(index);
  showWebChange();
  Serial.printf("[WEB] Pattern: %s\n", Patterns::currentName());
}

void setBrightnessFromWeb(int index) {
  if (index < 0 || index >= BRIGHTNESS_COUNT) return;
  Leds::setBrightnessIndex(index);
  Leds::show();
  Settings::saveBrightness(index);
  showWebChange();
  Serial.printf("[WEB] Brightness: %d%%\n", BRIGHTNESS_LEVELS[index]);
}

// -----------------------------------------------------------------------------
//  Button handling, per state
// -----------------------------------------------------------------------------
void handleButtonNormal(ButtonEvent event) {
  switch (event) {
    case ButtonEvent::Press:
      if (Ui::isAmbient()) pressOnlyWoke = true;   // first press on the screensaver just wakes
      holdActionDone = false;
      lastBarBucket  = -1;
      Ui::noteActivity();
      if (pressOnlyWoke) redrawMain();
      break;

    case ButtonEvent::Tap:
      if (pressOnlyWoke) { pressOnlyWoke = false; break; }
      Patterns::next();
      Settings::savePattern(Patterns::current());
      redrawMain();
      Serial.printf("[APP] Pattern: %s\n", Patterns::currentName());
      break;

    case ButtonEvent::DoubleTap:
      if (pressOnlyWoke) { pressOnlyWoke = false; break; }
      Leds::nextBrightness();
      Leds::show();
      Settings::saveBrightness(Leds::brightnessIndex());
      redrawMain();
      Serial.printf("[APP] Brightness: %d%%\n", BRIGHTNESS_LEVELS[Leds::brightnessIndex()]);
      break;

    case ButtonEvent::LongRelease:
      pressOnlyWoke   = false;
      holdScreenShown = false;
      redrawMain();
      break;

    case ButtonEvent::None:
      break;
  }

  // Hold 5 s: check for updates (or reopen the prompt if one is already waiting)
  if (Button::isHeld() && !holdActionDone && !pressOnlyWoke) {
    unsigned long held = Button::heldMs();

    if (held >= CHECK_HOLD_MS) {
      holdActionDone  = true;
      holdScreenShown = false;
      if (Ota::hasPendingUpdate()) openUpdatePrompt();
      else                         checkForUpdate(true);
    } else if (held >= CHECK_BAR_DELAY_MS) {
      holdScreenShown = true;
      int percent = (held - CHECK_BAR_DELAY_MS) * 100 / (CHECK_HOLD_MS - CHECK_BAR_DELAY_MS);
      if (barNeedsRedraw(percent)) Ui::showHold("Keep holding to", "check for updates", percent);
    }
  }
}

void handleButtonPrompt(ButtonEvent event) {
  const char* version = Ota::pending().name.c_str();

  switch (event) {
    case ButtonEvent::Press:
      promptArmed   = true;
      lastBarBucket = -1;
      break;

    case ButtonEvent::Tap:
    case ButtonEvent::DoubleTap:
      Serial.println("[UPDATE] Later");
      closeUpdatePrompt();
      return;

    case ButtonEvent::LongRelease:
      if (promptArmed) Ui::showUpdatePrompt(version, -1);   // let go too early
      break;

    case ButtonEvent::None:
      break;
  }

  // Hold 2 s on the prompt: install
  if (promptArmed && Button::isHeld()) {
    unsigned long held = Button::heldMs();

    if (held >= INSTALL_HOLD_MS) {
      installUpdate();
    } else if (held >= INSTALL_BAR_DELAY_MS) {
      int percent = (held - INSTALL_BAR_DELAY_MS) * 100 / (INSTALL_HOLD_MS - INSTALL_BAR_DELAY_MS);
      if (barNeedsRedraw(percent)) Ui::showUpdatePrompt(version, percent);
    }
  }
}

}  // namespace

// =============================================================================
//  Public
// =============================================================================
namespace App {

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.printf("\nLED Controller %s (build %d)\n", FW_NAME, FW_BUILD);

  Leds::begin();
  Button::begin();
  Ui::begin();

  // Holding the button while powering on = set up WiFi again (e.g. new home)
  bool wifiSetupRequested = Button::isPressedNow();

  Settings::Saved saved = Settings::load();
  Leds::setBrightnessIndex(saved.brightness);
  Patterns::select(saved.pattern);   // lights on before the (slow) WiFi step
  showBootScreen(saved.lastBuild);
  Settings::saveBuild(FW_BUILD);

  WifiSetup::connect(wifiSetupRequested);

  Web::Handlers web;
  web.stateJson     = stateJson;
  web.selectPattern = selectPatternFromWeb;
  web.setBrightness = setBrightnessFromWeb;
  Web::begin(web);   // starts serving as soon as WiFi is connected

  checkForUpdate(false);   // quiet; opens the prompt if a new version exists
}

void loop() {
  // 1. Button
  ButtonEvent event = Button::poll();
  if (state == State::Normal) handleButtonNormal(event);
  else                        handleButtonPrompt(event);

  // 2. Web requests from the phone page
  Web::loop();

  // Read the clock after the handlers: they can block (update check) and set
  // timestamps, and "now" must never be older than those timestamps.
  unsigned long now = millis();

  // 3. Patterns (keep running in every state)
  bool frameDrawn = Patterns::update(now);
  if (frameDrawn && state == State::Normal && !holdScreenShown) {
    Ui::showMain(mainView(), false);
  }

  // 4. Prompt timeout: no answer = later
  if (state == State::UpdatePrompt && now - promptOpenedAt >= PROMPT_TIMEOUT_MS) {
    Serial.println("[UPDATE] Prompt timed out (later)");
    closeUpdatePrompt();
  }

  // 5. Screen power (stay awake during the prompt or while the button is held)
  bool keepAwake = (state == State::UpdatePrompt) || Button::isHeld();
  if (Ui::updatePower(keepAwake)) redrawMain();   // just switched to ambient

  // 6. Offline? Quietly try to reconnect now and then
  WifiSetup::maintain(now);

  // 7. Periodic background update check
  if (state == State::Normal && !Button::isHeld() &&
      now - lastUpdateCheck >= UPDATE_CHECK_INTERVAL_MS) {
    checkForUpdate(false);
  }
}

}  // namespace App
