#include "wifi_setup.h"
#include "config.h"
#include "ui.h"

#include <WiFi.h>
#include <WiFiManager.h>

namespace WifiSetup {

bool connect() {
  WiFiManager manager;
  manager.setConnectTimeout(WIFI_CONNECT_TIMEOUT_S);
  manager.setConfigPortalTimeout(WIFI_PORTAL_TIMEOUT_S);
  manager.setAPCallback([](WiFiManager*) {
    Ui::showMessage("WIFI SETUP", "Setup", "1. Join: LED-Setup", "2. Open 192.168.4.1");
  });

  String savedNetwork = manager.getWiFiSSID(true);
  if (savedNetwork.length() > 0) {
    Ui::showMessage("WIFI", "Connecting", savedNetwork.c_str(), "please wait...");
  } else {
    Ui::showMessage("WIFI", "No WiFi", "Starting setup", "hotspot...");
  }

  if (!manager.autoConnect(SETUP_HOTSPOT_NAME)) {
    Ui::showMessage("WIFI", "Offline", "Lights still work.", "Restart to set up");
    delay(2500);
    return false;
  }

  WiFi.mode(WIFI_STA);   // setup done: turn the hotspot off
  Ui::showMessage("WIFI", "Connected", WiFi.SSID().c_str(),
                  WiFi.localIP().toString().c_str());
  delay(2000);
  return true;
}

}  // namespace WifiSetup
