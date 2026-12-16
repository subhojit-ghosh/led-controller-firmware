#include "leds.h"
#include "config.h"

namespace {

int levels[LED_COUNT] = {0};
int brightIndex       = 0;

// Our eyes see brightness non-linearly: without this, fades rush through the
// dark end and sit at "almost full" for most of the time.
int gammaCorrect(int value) {
  return (value * value + 254) / 255;
}

bool validIndex(int index) {
  return index >= 0 && index < LED_COUNT;
}

}  // namespace

namespace Leds {

void begin() {
  for (int i = 0; i < LED_COUNT; i++) pinMode(LED_PINS[i], OUTPUT);
  clear();
  show();
}

void setLevel(int index, int level) {
  if (validIndex(index)) levels[index] = constrain(level, 0, 255);
}

void setAll(int level) {
  for (int i = 0; i < LED_COUNT; i++) setLevel(i, level);
}

void setBits(int bits) {
  for (int i = 0; i < LED_COUNT; i++) levels[i] = ((bits >> i) & 1) ? 255 : 0;
}

void fadeAll(int keepPercent) {
  for (int i = 0; i < LED_COUNT; i++) levels[i] = levels[i] * keepPercent / 100;
}

void clear() {
  setAll(0);
}

int level(int index) {
  return validIndex(index) ? levels[index] : 0;
}

void show() {
  int percent = BRIGHTNESS_LEVELS[brightIndex];
  for (int i = 0; i < LED_COUNT; i++) {
    analogWrite(LED_PINS[i], gammaCorrect(levels[i] * percent / 100));
  }
}

void setBrightnessIndex(int index) {
  brightIndex = (index >= 0 && index < BRIGHTNESS_COUNT) ? index : 0;
}

int brightnessIndex() {
  return brightIndex;
}

void nextBrightness() {
  brightIndex = (brightIndex + 1) % BRIGHTNESS_COUNT;
}

}  // namespace Leds
