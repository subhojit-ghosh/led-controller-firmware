#include "settings.h"
#include <Preferences.h>

namespace {

constexpr const char* NAMESPACE = "ledctl";   // keep: existing devices store data here

void saveInt(const char* key, int value) {
  Preferences prefs;
  prefs.begin(NAMESPACE, false);
  prefs.putInt(key, value);
  prefs.end();
}

}  // namespace

namespace Settings {

Saved load() {
  Preferences prefs;
  prefs.begin(NAMESPACE, true);   // read-only
  Saved saved;
  saved.pattern    = prefs.getInt("mode", 0);
  saved.brightness = prefs.getInt("bright", 0);
  saved.lastBuild  = prefs.getInt("build", 0);
  prefs.end();
  return saved;
}

void savePattern(int index)    { saveInt("mode", index); }
void saveBrightness(int index) { saveInt("bright", index); }
void saveBuild(int build)      { saveInt("build", build); }

}  // namespace Settings
