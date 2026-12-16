# LED Controller Firmware

Over-the-air (OTA) firmware updates for an ESP32 LED pattern controller
(5 LEDs, 1 button, 128x64 SSD1306 OLED).

## Layout

- `led-controller/manifest.json` - the file devices check for updates
- `led-controller/firmware-<build>.bin` - compiled firmware binaries
- `firmware-source/led_controller_ota/` - Arduino source code

## Releasing a new version (automatic)

1. Edit `firmware-source/led_controller_ota/led_controller_ota.ino`
2. Bump `FW_BUILD` (and `FW_NAME`)
3. Push to `main`

GitHub Actions (`.github/workflows/build-and-release.yml`) compiles the firmware,
saves `led-controller/firmware-<build>.bin` and updates `manifest.json`.
If `FW_BUILD` is not bumped, the workflow only checks that the code compiles.

Devices check at boot, every 6 hours, or when the button is held for 5 seconds.
