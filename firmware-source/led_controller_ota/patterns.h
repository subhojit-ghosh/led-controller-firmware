// =============================================================================
//  patterns.h - the light patterns
//
//  Each pattern draws one "frame" at a time into Leds. update() is called from
//  loop() and draws the next frame when it is due, so nothing ever blocks.
//
//  "Auto" is a mode in the same list: it plays every pattern in turn
//  (AUTO_SWITCH_MS each). current() is the selected entry (Auto when in auto
//  mode); currentName() is the pattern actually playing.
//
//  To add a pattern: see the PATTERNS table in patterns.cpp.
// =============================================================================
#pragma once

namespace Patterns {

int         count();
int         current();          // selected entry (may be Auto)
const char* name(int index);
const char* currentName();      // pattern playing now (never "Auto")
bool        isAuto();           // Auto mode selected

void select(int index);         // switch to a pattern and restart it
void next();                    // switch to the next pattern (wraps around)

bool update(unsigned long now); // draw the next frame if due (and switch
                                // pattern in Auto); true if it drew

// Some patterns show a number on screen (e.g. Binary counter)
bool currentShowsNumber();
int  currentNumber();

}  // namespace Patterns
