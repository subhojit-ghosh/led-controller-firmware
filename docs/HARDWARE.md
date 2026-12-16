# Hardware

Everything needed to build the LED controller and flash it for the first time.

> **Single source of truth:** the pin numbers live in
> [`firmware-source/led_controller_ota/config.h`](../firmware-source/led_controller_ota/config.h).
> If you change a pin there, update this file and
> [`hardware/wokwi/diagram.json`](../hardware/wokwi/diagram.json) in the same commit.

---

## Bill of materials

| Qty | Part | Value / type | Notes |
|---:|---|---|---|
| 1 | ESP32 dev board | ESP32-WROOM-32 DevKit (30-pin) | Any ESP32 DevKit works; check its pin labels |
| 5 | LED | 5 mm, red recommended | Blue/white LEDs look dim at 3.3 V |
| 5 | Resistor | 220 Ω | One per LED (330 Ω also fine, slightly dimmer) |
| 1 | Push button | 6×6 mm tactile, 4 legs | No resistor needed (internal pull-up) |
| 1 | OLED display | 0.96" 128×64, SSD1306, **I2C**, 4 pins | Pin order varies by seller: read the labels |
| 1 | Breadboard | Full size (830 points) | |
| ~15 | Jumper wires | Male-male + female-male | |
| 1 | USB cable | Micro-USB **data** cable | Charge-only cables won't upload |

---

## Pin map

| ESP32 pin | Board label* | Connects to | Through |
|---|---|---|---|
| GPIO 4 | D4 | LED 1 (+, long leg) | 220 Ω resistor |
| GPIO 16 | RX2 | LED 2 (+) | 220 Ω resistor |
| GPIO 17 | TX2 | LED 3 (+) | 220 Ω resistor |
| GPIO 18 | D18 | LED 4 (+) | 220 Ω resistor |
| GPIO 19 | D19 | LED 5 (+) | 220 Ω resistor |
| GPIO 23 | D23 | Push button, one leg | direct |
| GPIO 21 | D21 | OLED **SDA** | direct |
| GPIO 22 | D22 | OLED **SCK / SCL** | direct |
| 3V3 | 3V3 | OLED **VDD / VCC** | direct |
| GND | GND | GND rail: all LED short legs, button (diagonal leg), OLED GND | |

\* Labels as printed on a common 30-pin ESP32 DevKit. On this board GPIO 16/17 are
labelled **RX2/TX2**. Other boards may differ.

**Pins deliberately avoided:** GPIO 0, 2, 5, 12, 15 (boot "strapping" pins),
6–11 (internal flash), 34–39 (input only), RX0/TX0 (USB serial used for uploads).

---

## Circuit

```
             ESP32                         Breadboard
         ┌───────────┐
         │      GPIO4├──[220Ω]──►|── LED1 ──┐
         │     GPIO16├──[220Ω]──►|── LED2 ──┤
         │     GPIO17├──[220Ω]──►|── LED3 ──┤
         │     GPIO18├──[220Ω]──►|── LED4 ──┤
         │     GPIO19├──[220Ω]──►|── LED5 ──┤
         │           │                      │
         │     GPIO23├────[ button ]────────┤
         │           │                      │
         │     GPIO21├──── OLED SDA         │
         │     GPIO22├──── OLED SCK/SCL     │
         │        3V3├──── OLED VDD         │
         │        GND├──── OLED GND ────────┤
         │        GND├──────────────────────┘ GND rail
         └───────────┘
   ►|  = LED: long leg (+) on the resistor side, short leg (−) to GND
```

An interactive version you can open and simulate is in
[`hardware/wokwi/`](../hardware/wokwi/) (see "Simulate" below).

---

## Wiring, step by step

**Unplug USB while wiring.** Keep the ESP32 off the breadboard (it's too wide) and
connect it with female-male jumpers.

1. **GND rail.** Connect an ESP32 **GND** pin to one long rail of the breadboard.
   On full-size boards the rail is often **split in the middle**: bridge the two
   halves with a short jumper (check with a multimeter's continuity beep).
2. **LEDs (×5).** For each lane:
   resistor from a free column to the next column group → LED **long leg** in the
   resistor's column → LED **short leg** in its own column → jumper to the GND rail.
   Space lanes 3–4 columns apart.
3. **LED signal wires.** GPIO 4, 16, 17, 18, 19 → the free leg of each lane's resistor,
   in that order (lane 1 = GPIO 4).
4. **Button.** Place it so its two internal pairs are **not** joined by the
   breadboard (see "Checks"). GPIO 23 → one leg; the **diagonally opposite** leg →
   GND rail.
5. **OLED.** Push its pins into 4 separate columns. Wire **by the printed labels**:
   GND → GND rail, VDD → **3V3** (not 5V/VIN), SCK → GPIO 22, SDA → GPIO 21.

---

## Checks before powering on

| Check | How |
|---|---|
| Each resistor's legs in **different** columns | Look |
| Each LED's long leg shares a column with its resistor | Look |
| GND rail continuous end to end | Multimeter continuity: beeps from end to end |
| Button not shorted | Continuity between the GPIO 23 leg and the GND leg: **silent**, beeps **only when pressed** |
| OLED power correct | VDD wire goes to **3V3**, GND to GND (swapping them can damage the OLED) |

After powering on:

| Check | Expected |
|---|---|
| OLED found | Serial Monitor (115200): `[UI] Display found` |
| OLED not found | Run an I2C scanner: should report `0x3C`. If nothing: check SDA/SCL, contact, one-hole-off wires |
| 3V3 rail | Multimeter: ~3.3 V between 3V3 and GND |

---

## First flash (once, over USB)

After this, all updates arrive over WiFi.

1. Arduino IDE → board **ESP32 Dev Module**, port `/dev/cu.usbserial-…`
2. **Tools → Partition Scheme → "Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)"**
   (required: OTA needs two app slots of this size)
3. Install libraries: **Adafruit SSD1306** (+ Adafruit GFX), **WiFiManager** (tzapu),
   **ArduinoJson** (Benoit Blanchon)
4. Open `firmware-source/led_controller_ota/` and **Upload**
5. On first boot, join the **LED-Setup** WiFi hotspot from a phone and enter your
   home WiFi (2.4 GHz only)
6. To change WiFi later (e.g. new home), **hold the button while powering on**: the
   LED-Setup hotspot opens again. If the saved WiFi is just unreachable, the device
   runs offline and retries every minute.

---

## Simulate

[`hardware/wokwi/diagram.json`](../hardware/wokwi/diagram.json) describes the exact
circuit for the [Wokwi](https://wokwi.com) simulator.

- **In the browser:** create a new ESP32 project on wokwi.com, open its
  `diagram.json` tab and replace the content with this file. Then add the source
  files from `firmware-source/led_controller_ota/` and install the libraries
  from the Library Manager tab.
- **In VS Code:** with the Wokwi extension, build the firmware into `build/` with
  arduino-cli and open `hardware/wokwi/diagram.json`. `wokwi.toml` points the
  simulator at the build output.

In the simulator there is no saved WiFi, so the device opens its setup hotspot and
then continues offline after 3 minutes. Patterns, button and screen all work.

---

## Known gotchas

- **Split GND rail** on full-size breadboards: LEDs on one half stay dark.
- **One hole off:** the most common reason the OLED "isn't found".
- **LED backwards:** it simply stays dark; flip it. No damage.
- **Button in one column pair:** reads as permanently pressed. Rotate it 90°.
- **OLED pin order** differs between sellers (GND/VDD/SCK/SDA vs VCC/GND/SCL/SDA).
- **5 GHz WiFi** is not supported by the ESP32: use the 2.4 GHz network.
