# LED Controller Firmware

Over-the-air (OTA) firmware updates for an ESP32 LED pattern controller
(5 LEDs, 1 button, 128x64 SSD1306 OLED).

## Hardware

ESP32 + 5 LEDs (220 Ω each) + 1 push button + 0.96" SSD1306 I2C OLED.

- **[docs/HARDWARE.md](docs/HARDWARE.md)**: parts list, pin map, wiring steps, checks, first flash, known gotchas
- **[hardware/wokwi/](hardware/wokwi/)**: the circuit as a Wokwi project (view and simulate)

Pin numbers are defined in `firmware-source/led_controller_ota/config.h`. Keep the docs in sync when they change.

## Layout

- `led-controller/manifest.json` - the file devices check for updates
- `led-controller/firmware-<build>.bin` - compiled firmware (built automatically)
- `firmware-source/led_controller_ota/` - Arduino source code:

| File | What it does |
|---|---|
| `config.h` | Every setting: version, pins, timings, screen levels, update URL |
| `app.cpp` | What happens when: button actions per state, update flow |
| `patterns.cpp` | The light patterns and Auto mode (add new ones in the `PATTERNS` table) |
| `leds.cpp` | PWM output, brightness levels, gamma correction |
| `button.cpp` | Debounced button turned into tap / double tap / long press events |
| `ui.cpp` | Everything drawn on the OLED, plus dimming and the screensaver |
| `ota.cpp` | Checking for and installing updates |
| `wifi_setup.cpp` | WiFi connection and the phone setup hotspot |
| `settings.cpp` | Values saved in flash: pattern, brightness, last build |
| `web.cpp` / `web_page.h` | Local web control page and JSON API at `http://led.local` |
| `led_controller_ota.ino` | Entry point: just calls `App::setup()` and `App::loop()` |

## Button

- Tap: next pattern
- Double tap: brightness 100% / 50% / 20%
- Hold 5 s: check for updates. A found update asks first: hold 2 s to install, tap for later (no answer in 60 s = later).
- Any press while the screensaver shows only wakes the screen.
- Hold the button while powering on: set up WiFi again (opens the LED-Setup hotspot).

## Web control

On the same WiFi, open **http://led.local** (or the IP address shown on the screen)
to choose patterns and brightness. The page updates live when the physical button is used.

**Auto** (in the pattern list) plays every pattern in turn, 10 s each (`AUTO_SWITCH_MS` in `config.h`).

| Endpoint | Method | Body | Does |
|---|---|---|---|
| `/` | GET | | Control page |
| `/api/state` | GET | | Current state as JSON |
| `/api/pattern` | POST | `index=N` | Select pattern N |
| `/api/brightness` | POST | `index=N` | Select brightness level N |

There is no password: anyone on the same WiFi can use it.

## Releasing a new version (automatic)

1. Edit the files in `firmware-source/led_controller_ota/`
2. Bump `FW_BUILD` (and `FW_NAME`) in `config.h`
3. Push to `main`

GitHub Actions (`.github/workflows/build-and-release.yml`) compiles the firmware,
saves `led-controller/firmware-<build>.bin` and updates `manifest.json`.
If `FW_BUILD` is not bumped, the workflow only checks that the code compiles.

Each release adds a bot commit to `main`, so run `git pull` before your next push.
The ESP32 core and library versions are pinned in the workflow; change them deliberately.

Devices check at boot and every 6 hours, and when the button is held for 5 seconds.
A found update is only installed after the user confirms on the device.
