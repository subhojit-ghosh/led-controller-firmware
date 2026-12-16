#include "patterns.h"
#include "config.h"
#include "leds.h"

namespace {

// -----------------------------------------------------------------------------
//  Helpers
// -----------------------------------------------------------------------------
constexpr int ALL_ON = (1 << LED_COUNT) - 1;

// 0 1 2 3 4 3 2 1 0 1 ... : a position that bounces between the two ends
int bouncePosition(uint32_t step) {
  int cycle = 2 * (LED_COUNT - 1);
  int pos   = step % cycle;
  return (pos < LED_COUNT) ? pos : cycle - pos;
}

int shownNumber = 0;  // used by patterns that display a number

// -----------------------------------------------------------------------------
//  Frame functions
//  Each one draws a single frame for frame number `step` (0, 1, 2, ...).
// -----------------------------------------------------------------------------
void knightRider(uint32_t step) {
  Leds::setBits(1 << bouncePosition(step));
}

void wave(uint32_t step) {           // comet with a fading tail
  Leds::fadeAll(70);
  Leds::setLevel(bouncePosition(step / 3), 255);
}

void breathe(uint32_t step) {        // everything fades in and out
  int t     = step % 160;            // 160 frames x 20 ms = 3.2 s per breath
  int level = (t < 80) ? t * 255 / 80 : (159 - t) * 255 / 80;
  Leds::setAll(level);
}

void candle(uint32_t) {              // soft random flicker
  for (int i = 0; i < LED_COUNT; i++) {
    int target = 90 + random(166);
    Leds::setLevel(i, (Leds::level(i) * 2 + target) / 3);
  }
}

void bounce(uint32_t step) {         // ends meet in the middle
  static const int FRAMES[] = {0b10001, 0b01010, 0b00100, 0b01010};
  Leds::setBits(FRAMES[step % 4]);
}

void binaryCounter(uint32_t step) {
  shownNumber = step % (ALL_ON + 1);
  Leds::setBits(shownNumber);
}

void blinkAll(uint32_t step) {
  Leds::setBits(step % 2 ? ALL_ON : 0);
}

void fillBar(uint32_t step) {        // fill up one by one, then clear
  Leds::setBits((1 << (step % (LED_COUNT + 1))) - 1);
}

void sparkle(uint32_t) {
  Leds::setBits(random(ALL_ON + 1));
}

void allOff(uint32_t) {
  Leds::clear();
}

// -----------------------------------------------------------------------------
//  Pattern table
//  To add a pattern: write a frame function above and add a row here.
//  Keep names to 8 characters or fewer so they fit on screen.
// -----------------------------------------------------------------------------
struct Pattern {
  const char*   name;
  unsigned long frameMs;            // time between frames
  void (*draw)(uint32_t step);      // nullptr = the Auto entry
  bool          showsNumber;        // show currentNumber() on screen
  bool          inAuto;             // played by Auto mode
};

const Pattern PATTERNS[] = {
  // name        ms    frame function   number  in Auto
  {"Knight",    100,   knightRider,     false,  true },
  {"Wave",       40,   wave,            false,  true },
  {"Breathe",    20,   breathe,         false,  true },
  {"Candle",     60,   candle,          false,  true },
  {"Bounce",    150,   bounce,          false,  true },
  {"Binary",    300,   binaryCounter,   true,   true },
  {"Blink",     400,   blinkAll,        false,  true },
  {"Fill",      200,   fillBar,         false,  true },
  {"Sparkle",   120,   sparkle,         false,  true },
  {"Auto",        0,   nullptr,         false,  false},   // plays all of the above
  {"Off",      1000,   allOff,          false,  false},
};

constexpr int PATTERN_COUNT = sizeof(PATTERNS) / sizeof(PATTERNS[0]);

// -----------------------------------------------------------------------------
//  State
// -----------------------------------------------------------------------------
int           currentIndex = 0;   // selected entry (may be Auto)
int           playingIndex = 0;   // pattern actually drawing (never Auto)
uint32_t      step         = 0;
unsigned long lastFrameAt  = 0;
unsigned long autoSwitchAt = 0;   // when Auto last changed pattern

bool isAutoEntry(int index) {
  return PATTERNS[index].draw == nullptr;
}

// Start drawing a real pattern from its first frame
void play(int index) {
  playingIndex = index;
  step         = 0;
  lastFrameAt  = millis();
  Leds::clear();
  PATTERNS[playingIndex].draw(step);
  Leds::show();
}

// Next pattern Auto should play after `index` (wraps around)
int nextAutoPattern(int index) {
  for (int i = 1; i <= PATTERN_COUNT; i++) {
    int candidate = (index + i) % PATTERN_COUNT;
    if (PATTERNS[candidate].inAuto) return candidate;
  }
  return 0;   // nothing marked inAuto: fall back to the first pattern
}

}  // namespace

namespace Patterns {

int count() {
  return PATTERN_COUNT;
}

int current() {
  return currentIndex;
}

const char* name(int index) {
  return (index >= 0 && index < PATTERN_COUNT) ? PATTERNS[index].name : "?";
}

const char* currentName() {
  return name(playingIndex);
}

bool isAuto() {
  return isAutoEntry(currentIndex);
}

void select(int index) {
  currentIndex = (index >= 0 && index < PATTERN_COUNT) ? index : 0;
  if (isAuto()) {
    autoSwitchAt = millis();
    play(nextAutoPattern(PATTERN_COUNT - 1));   // start from the first one
  } else {
    play(currentIndex);
  }
}

void next() {
  select((currentIndex + 1) % PATTERN_COUNT);
}

bool update(unsigned long now) {
  if (isAuto() && now - autoSwitchAt >= AUTO_SWITCH_MS) {
    autoSwitchAt = now;
    play(nextAutoPattern(playingIndex));
    return true;
  }
  if (now - lastFrameAt < PATTERNS[playingIndex].frameMs) return false;
  lastFrameAt = now;
  step++;
  PATTERNS[playingIndex].draw(step);
  Leds::show();
  return true;
}

bool currentShowsNumber() {
  return PATTERNS[playingIndex].showsNumber;
}

int currentNumber() {
  return shownNumber;
}

}  // namespace Patterns
