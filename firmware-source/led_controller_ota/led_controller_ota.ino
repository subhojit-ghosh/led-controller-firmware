// =============================================================================
//  LED Controller firmware
//
//  5 LEDs, 1 button and an OLED screen on an ESP32, with WiFi setup from a
//  phone and over-the-air updates from GitHub.
//
//  Files:
//    config.h          every setting: pins, timings, version, update URL
//    app.cpp           what happens when (button actions, updates, screens)
//    patterns.cpp      the light patterns  <- add new patterns here
//    leds.cpp          PWM output, brightness, gamma correction
//    button.cpp        debounced button -> tap / double tap / hold events
//    ui.cpp            everything drawn on the OLED
//    ota.cpp           update check + install
//    wifi_setup.cpp    WiFi connection and phone setup hotspot
//    settings.cpp      values saved in flash (pattern, brightness, last build)
//    web.cpp           local web control at http://led.local (page: web_page.h)
//
//  Button:
//    Tap          next pattern
//    Double tap   brightness 100% -> 50% -> 20%
//    Hold 5 s     check for updates; a found update asks first:
//                   hold 2 s = install, tap = later (no answer in 60 s = later)
//    Any press while the screensaver shows only wakes the screen
//    Hold the button while powering on: set up WiFi again (LED-Setup hotspot)
//
//  Phone / laptop on the same WiFi: open http://led.local (or the IP shown on
//  the screen) to pick patterns and brightness.
//
//  "Auto" (in the pattern list, before Off) plays every pattern in turn.
//
//  Libraries: Adafruit SSD1306 + Adafruit GFX, WiFiManager (tzapu), ArduinoJson
//  Partition scheme: Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)
// =============================================================================
#include "app.h"

void setup() {
  App::setup();
}

void loop() {
  App::loop();
}
