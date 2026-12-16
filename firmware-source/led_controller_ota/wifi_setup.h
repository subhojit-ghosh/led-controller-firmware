// =============================================================================
//  wifi_setup.h - connect to WiFi, or let the user set it up from a phone
//
//  Uses the saved network if there is one. Otherwise (or if it can't be
//  reached) it opens a "LED-Setup" hotspot with a setup page. If nobody sets
//  it up in time, the device carries on offline - the lights still work.
// =============================================================================
#pragma once

namespace WifiSetup {

bool connect();   // true if connected

}  // namespace WifiSetup
