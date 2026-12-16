// =============================================================================
//  patterns.h - the light patterns
//
//  Each pattern draws one "frame" at a time into Leds. update() is called from
//  loop() and draws the next frame when it is due, so nothing ever blocks.
//
//  To add a pattern: see the PATTERNS table in patterns.cpp.
// =============================================================================
#pragma once

namespace Patterns {

int         count();
int         current();
const char* name(int index);
const char* currentName();

void select(int index);         // switch to a pattern and restart it
void next();                    // switch to the next pattern (wraps around)

bool update(unsigned long now); // draw the next frame if due; true if it did

// Some patterns show a number on screen (e.g. Binary counter)
bool currentShowsNumber();
int  currentNumber();

}  // namespace Patterns
