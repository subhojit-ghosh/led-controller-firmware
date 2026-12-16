# LED Controller Firmware

Over-the-air (OTA) firmware updates for an ESP32 LED pattern controller
(5 LEDs, 1 button, 128x64 SSD1306 OLED).

## Layout

- `led-controller/manifest.json` - the file devices check for updates
- `led-controller/firmware-<build>.bin` - compiled firmware binaries
- `firmware-source/led_controller_ota/` - Arduino source code

## Releasing a new version

1. Edit the source, bump `FW_BUILD` (and `FW_NAME`) in the `.ino`
2. Arduino IDE: Sketch -> Export Compiled Binary
3. Upload the `.bin` as `led-controller/firmware-<build>.bin`
4. Update `led-controller/manifest.json` with the new `version`, `build` and `url`

Devices check at boot, every 6 hours, or when the button is held for 2 seconds.
