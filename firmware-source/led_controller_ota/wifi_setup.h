// =============================================================================
//  wifi_setup.h - connect to WiFi, or let the user set it up from a phone
//
//  - Saved network: connect to it. If it can't be reached (router still
//    booting, moved house...) carry on offline and retry in the background.
//  - No saved network, or setup requested (button held at power-on): open the
//    "LED-Setup" hotspot with a setup page for WIFI_PORTAL_TIMEOUT_S seconds.
//  The lights keep working either way.
// =============================================================================
#pragma once

namespace WifiSetup {

bool connect(bool forceSetup);   // true if connected
void maintain(unsigned long now); // call every loop: reconnects when offline

}  // namespace WifiSetup
