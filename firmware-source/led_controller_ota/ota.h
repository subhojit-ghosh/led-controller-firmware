// =============================================================================
//  ota.h - over-the-air updates
//
//  check()   asks the update server whether a newer build exists.
//  install() downloads it into the spare flash slot, then reboots into it.
//            If anything fails, the device keeps running the current version.
//
//  This module only does networking. What to show on screen is decided by
//  app.cpp, so the update logic stays easy to read and test.
// =============================================================================
#pragma once
#include <Arduino.h>
#include <functional>

namespace Ota {

enum class CheckResult { UpToDate, UpdateAvailable, NoWifi, ServerError, BadManifest };

struct Release {
  int    build = 0;
  String name;
  String url;
};

using ProgressCallback = std::function<void(int percent, int doneKB, int totalKB)>;

CheckResult    check(String& detail);   // detail: short human-readable info
bool           hasPendingUpdate();
const Release& pending();

// Reboots on success, so it only returns on failure (with the reason).
String install(ProgressCallback onProgress);

}  // namespace Ota
