// =============================================================================
//  config.h - every setting in one place
//
//  Pins, timings, screen levels, update server. Change behaviour here instead
//  of hunting through the code.
// =============================================================================
#pragma once
#include <Arduino.h>

// -----------------------------------------------------------------------------
//  Firmware version
//  Bump FW_BUILD by 1 (and update FW_NAME) for every release.
//  The GitHub Actions workflow reads these two lines - keep this format.
// -----------------------------------------------------------------------------
constexpr int         FW_BUILD = 10;
constexpr const char* FW_NAME  = "v10";

// -----------------------------------------------------------------------------
//  Update server
//  Read through the GitHub API (cached ~60 s) rather than raw.githubusercontent
//  (cached ~5 min). Unauthenticated limit: 60 requests/hour per IP.
// -----------------------------------------------------------------------------
constexpr const char* MANIFEST_URL =
    "https://api.github.com/repos/subhojit-ghosh/led-controller-firmware/"
    "contents/led-controller/manifest.json?ref=main";

constexpr unsigned long UPDATE_CHECK_INTERVAL_MS = 6UL * 60 * 60 * 1000;  // 6 hours

// -----------------------------------------------------------------------------
//  WiFi setup
// -----------------------------------------------------------------------------
constexpr const char* SETUP_HOTSPOT_NAME     = "LED-Setup";
constexpr int         WIFI_CONNECT_TIMEOUT_S = 20;   // try saved WiFi this long
constexpr int         WIFI_PORTAL_TIMEOUT_S  = 180;  // setup hotspot stays open this long
constexpr unsigned long WIFI_RETRY_INTERVAL_MS = 60000;  // offline: retry WiFi this often
constexpr unsigned long HTTP_TIMEOUT_MS        = 5000;   // update check network timeout

// -----------------------------------------------------------------------------
//  Local web control
// -----------------------------------------------------------------------------
constexpr const char* MDNS_HOSTNAME = "led";   // page at http://led.local
constexpr int         WEB_PORT      = 80;

// -----------------------------------------------------------------------------
//  Pins
//  OLED uses the ESP32's default I2C pins: SDA = 21, SCL = 22.
// -----------------------------------------------------------------------------
constexpr int LED_PINS[]   = {4, 16, 17, 18, 19};
constexpr int LED_COUNT    = sizeof(LED_PINS) / sizeof(LED_PINS[0]);
constexpr int BUTTON_PIN   = 23;
constexpr int OLED_ADDRESS = 0x3C;

// -----------------------------------------------------------------------------
//  Button timing
// -----------------------------------------------------------------------------
constexpr unsigned long DEBOUNCE_MS           = 50;
constexpr unsigned long TAP_MAX_MS            = 500;    // shorter press = tap
constexpr unsigned long DOUBLE_TAP_WINDOW_MS  = 300;    // second tap within this = double tap
constexpr unsigned long CHECK_BAR_DELAY_MS    = 600;    // "keep holding" bar appears after this
constexpr unsigned long CHECK_HOLD_MS         = 5000;   // hold = check for updates
constexpr unsigned long INSTALL_BAR_DELAY_MS  = TAP_MAX_MS;  // install bar appears after this
constexpr unsigned long INSTALL_HOLD_MS       = 2000;   // hold on the prompt = install
constexpr unsigned long PROMPT_TIMEOUT_MS     = 60000;  // prompt closes by itself (= later)

// -----------------------------------------------------------------------------
//  Screen
// -----------------------------------------------------------------------------
constexpr unsigned long SCREEN_DIM_AFTER_MS     = 8000;   // dim after this long idle
constexpr unsigned long SCREEN_AMBIENT_AFTER_MS = 15000;  // ambient screensaver after this
constexpr unsigned long MAIN_FRAME_MS           = 100;    // main screen redraw limit (10 fps)
constexpr unsigned long AMBIENT_FRAME_MS        = 200;    // ambient redraw limit (5 fps)
constexpr unsigned long AMBIENT_SHIFT_MS        = 20000;  // move ambient content (burn-in)

// -----------------------------------------------------------------------------
//  Auto mode
// -----------------------------------------------------------------------------
constexpr unsigned long AUTO_SWITCH_MS = 10000;   // time per pattern in Auto

constexpr uint8_t CONTRAST_NORMAL  = 0xCF;
constexpr uint8_t CONTRAST_DIM     = 0x30;
constexpr uint8_t CONTRAST_AMBIENT = 0x18;

// -----------------------------------------------------------------------------
//  LED brightness levels (percent), cycled with a double tap
// -----------------------------------------------------------------------------
constexpr int BRIGHTNESS_LEVELS[] = {100, 50, 20};
constexpr int BRIGHTNESS_COUNT    = sizeof(BRIGHTNESS_LEVELS) / sizeof(BRIGHTNESS_LEVELS[0]);
