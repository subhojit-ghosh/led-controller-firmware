// =============================================================================
//  button.h - one push button, turned into simple events
//
//  poll() is called every loop() and returns at most one event:
//    Press       - button went down (debounced)
//    Tap         - short press, and no second tap followed
//    DoubleTap   - two short presses in quick succession
//    LongRelease - released after a long press
//
//  For "hold for N seconds" actions, check isHeld() and heldMs() each loop.
// =============================================================================
#pragma once

enum class ButtonEvent { None, Press, Tap, DoubleTap, LongRelease };

namespace Button {

void          begin();
ButtonEvent   poll();
bool          isHeld();
bool          isPressedNow();   // raw reading, no debounce (for checks at boot)
unsigned long heldMs();   // length of the current press, 0 if not pressed

}  // namespace Button
