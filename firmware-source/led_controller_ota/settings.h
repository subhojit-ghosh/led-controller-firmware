// =============================================================================
//  settings.h - values that survive reboots and updates (stored in flash)
// =============================================================================
#pragma once

namespace Settings {

struct Saved {
  int pattern    = 0;
  int brightness = 0;
  int lastBuild  = 0;   // build that ran last time: lets us show "Updated!"
};

Saved load();
void  savePattern(int index);
void  saveBrightness(int index);
void  saveBuild(int build);

}  // namespace Settings
