#include "button.h"
#include "config.h"

namespace {

bool          pressed        = false;  // debounced state
int           lastRaw        = HIGH;   // last raw pin reading
unsigned long lastRawChange  = 0;
unsigned long pressStartedAt = 0;

bool          tapPending     = false;  // a tap happened; waiting to see if a second follows
unsigned long tapReleasedAt  = 0;

}  // namespace

namespace Button {

void begin() {
  pinMode(BUTTON_PIN, INPUT_PULLUP);   // pressed = LOW (button connects pin to GND)
}

ButtonEvent poll() {
  unsigned long now = millis();
  int raw = digitalRead(BUTTON_PIN);

  // Debounce: accept a new state only after the pin has been steady for DEBOUNCE_MS
  if (raw != lastRaw) {
    lastRaw       = raw;
    lastRawChange = now;
  }
  bool rawPressed = (raw == LOW);

  if (rawPressed != pressed && now - lastRawChange >= DEBOUNCE_MS) {
    pressed = rawPressed;

    if (pressed) {
      pressStartedAt = now;
      return ButtonEvent::Press;
    }

    // Released
    unsigned long heldFor = now - pressStartedAt;
    if (heldFor >= TAP_MAX_MS) {
      tapPending = false;
      return ButtonEvent::LongRelease;
    }
    if (tapPending) {
      tapPending = false;
      return ButtonEvent::DoubleTap;
    }
    tapPending    = true;              // decide later: single or double tap?
    tapReleasedAt = now;
    return ButtonEvent::None;
  }

  // No second press in time: it was a single tap
  if (tapPending && !pressed && now - tapReleasedAt > DOUBLE_TAP_WINDOW_MS) {
    tapPending = false;
    return ButtonEvent::Tap;
  }

  return ButtonEvent::None;
}

bool isHeld() {
  return pressed;
}

bool isPressedNow() {
  return digitalRead(BUTTON_PIN) == LOW;
}

unsigned long heldMs() {
  return pressed ? millis() - pressStartedAt : 0;
}

}  // namespace Button
