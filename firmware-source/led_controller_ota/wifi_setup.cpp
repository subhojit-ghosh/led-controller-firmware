#include "wifi_setup.h"
#include "config.h"
#include "ui.h"

#include <WiFi.h>
#include <WiFiManager.h>

namespace {

unsigned long lastRetryAt = 0;

void showSetupInstructions(WiFiManager*) {
  Ui::showMessage("WIFI SETUP", "Setup", "1. Join: LED-Setup", "2. Open 192.168.4.1");
}

bool finish(bool connected) {
  if (!connected) {
    Ui::showMessage("WIFI", "Offline", "Lights still work.", "Will retry WiFi");
    delay(2000);
    return false;
  }
  WiFi.mode(WIFI_STA);   // turn the setup hotspot off

  // Keep the radio fully awake. In power-save mode it naps between router
  // beacons and misses incoming requests and led.local lookups, so the web
  // page stops responding after a while. Costs ~80 mA more (fine on USB).
  WiFi.setSleep(false);
  Ui::showMessage("WIFI", "Connected", WiFi.SSID().c_str(),
                  WiFi.localIP().toString().c_str());
  delay(2000);
  return true;
}

}  // namespace

namespace WifiSetup {

bool connect(bool forceSetup) {
  WiFiManager manager;
  manager.setConnectTimeout(WIFI_CONNECT_TIMEOUT_S);
  manager.setConfigPortalTimeout(WIFI_PORTAL_TIMEOUT_S);
  manager.setAPCallback(showSetupInstructions);

  // Button held at power-on: always open the setup hotspot
  if (forceSetup) {
    Ui::showMessage("WIFI", "Setup", "Button held:", "opening setup...");
    return finish(manager.startConfigPortal(SETUP_HOTSPOT_NAME));
  }

  String savedNetwork = manager.getWiFiSSID(true);
  if (savedNetwork.length() > 0) {
    // Known network: don't open the hotspot if it's just slow; retry later instead
    manager.setEnableConfigPortal(false);
    Ui::showMessage("WIFI", "Connecting", savedNetwork.c_str(), "please wait...");
  } else {
    Ui::showMessage("WIFI", "No WiFi", "Starting setup", "hotspot...");
  }

  return finish(manager.autoConnect(SETUP_HOTSPOT_NAME));
}

void maintain(unsigned long now) {
  if (WiFi.status() == WL_CONNECTED) return;
  if (now - lastRetryAt < WIFI_RETRY_INTERVAL_MS) return;
  lastRetryAt = now;
  Serial.println("[WIFI] Offline, retrying saved network");
  if (WiFi.getMode() != WIFI_STA) WiFi.mode(WIFI_STA);
  WiFi.begin();   // uses the saved network; non-blocking
  WiFi.setSleep(false);
}

}  // namespace WifiSetup
