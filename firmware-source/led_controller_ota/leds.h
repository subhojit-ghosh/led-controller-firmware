// =============================================================================
//  leds.h - the 5 LEDs
//
//  Patterns write a brightness level (0-255) per LED, then call show().
//  show() applies the global brightness setting and gamma correction, and
//  drives the pins with PWM.
// =============================================================================
#pragma once

namespace Leds {

void begin();

// ---- Write levels (nothing changes on the pins until show()) ----
void setLevel(int index, int level);  // one LED, 0-255
void setAll(int level);               // every LED
void setBits(int bits);               // bit i set = LED i fully on, else off
void fadeAll(int keepPercent);        // scale every level, e.g. 70 = keep 70%
void clear();                         // all off

int level(int index);                 // current level of one LED

// ---- Output ----
void show();                          // push levels to the pins

// ---- Global brightness ----
void setBrightnessIndex(int index);   // index into BRIGHTNESS_LEVELS
int  brightnessIndex();
void nextBrightness();                // 100% -> 50% -> 20% -> 100% ...

}  // namespace Leds
