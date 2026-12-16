// =============================================================================
//  ui.h - everything on the OLED screen
//
//  Every screen shares one layout:
//    [ TITLE ............ extras  wifi  version ]   header
//    --------------------------------------------   divider
//    body
//
//  The UI only draws; it never decides what happens next (that is app.cpp).
//  If no display is connected, every function is a safe no-op.
// =============================================================================
#pragma once
#include <Arduino.h>

// What the main screen needs to know
struct MainView {
  int         patternIndex;
  int         patternCount;
  const char* patternName;
  int         number;            // shown next to the name; -1 = none
  int         brightnessIndex;
  bool        updateAvailable;
  bool        autoMode;          // Auto selected: patternName is what it plays
};

namespace Ui {

bool begin();
bool available();                      // false if no display is connected

// ---- Screen power: dim, then ambient screensaver, when idle ----
void noteActivity();                   // user did something: full brightness
bool isAmbient();
bool updatePower(bool keepAwake);      // call every loop; true = just entered ambient

// ---- Screens ----
void showMain(const MainView& view, bool force);   // throttled unless force
void showMessage(const char* title, const char* big,
                 const char* line1, const char* line2 = "");
void showHold(const char* line1, const char* line2, int percent);
void showUpdatePrompt(const char* version, int installPercent);  // -1 = not holding
void showProgress(int percent, int doneKB, int totalKB);

}  // namespace Ui
