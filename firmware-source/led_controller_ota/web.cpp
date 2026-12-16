#include "web.h"
#include "config.h"
#include "web_page.h"

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>

namespace {

WebServer     server(WEB_PORT);
Web::Handlers handlers;
bool          configured = false;   // begin() was called
bool          started    = false;   // server is listening
bool          wasOnline  = false;   // WiFi state at the last loop()

// Reads the "index" form field. Rejects missing or non-numeric values.
bool readIndex(int& index) {
  if (!server.hasArg("index")) return false;
  String value = server.arg("index");
  if (value.isEmpty()) return false;
  for (char c : value) {
    if (!isDigit(c)) return false;
  }
  index = value.toInt();
  return true;
}

void sendError(int status, const char* message) {
  server.send(status, "application/json", String("{\"error\":\"") + message + "\"}");
}

// ---- Routes -----------------------------------------------------------------

void handlePage() {
  server.send(200, "text/html", WEB_PAGE);
}

void handleState() {
  server.send(200, "application/json", handlers.stateJson());
}

void handlePattern() {
  int index;
  if (!readIndex(index)) return sendError(400, "index required");
  handlers.selectPattern(index);
  handleState();                    // reply with the new state
}

void handleBrightness() {
  int index;
  if (!readIndex(index)) return sendError(400, "index required");
  handlers.setBrightness(index);
  handleState();
}

void handleNotFound() {
  sendError(404, "not found");
}

void start() {
  server.on("/",               HTTP_GET,  handlePage);
  server.on("/api/state",      HTTP_GET,  handleState);
  server.on("/api/pattern",    HTTP_POST, handlePattern);
  server.on("/api/brightness", HTTP_POST, handleBrightness);
  server.onNotFound(handleNotFound);
  server.begin();
  started = true;
}

// mDNS lets phones and laptops find the device as "led.local".
// Restarted after every WiFi reconnect, since the old announcement is lost.
void startMdns() {
  MDNS.end();
  if (MDNS.begin(MDNS_HOSTNAME)) {
    MDNS.addService("http", "tcp", WEB_PORT);
    Serial.printf("[WEB] http://%s.local\n", MDNS_HOSTNAME);
  } else {
    Serial.println("[WEB] mDNS failed; use the IP address instead");
  }
  Serial.printf("[WEB] http://%s\n", WiFi.localIP().toString().c_str());
}

}  // namespace

namespace Web {

void begin(const Handlers& newHandlers) {
  handlers   = newHandlers;
  configured = true;
}

void loop() {
  if (!configured) return;

  // WiFi may come up late, or drop and come back: (re)announce led.local
  bool online = WiFi.status() == WL_CONNECTED;
  if (online && !wasOnline) {
    if (!started) start();
    startMdns();
  } else if (!online && wasOnline) {
    Serial.println("[WEB] WiFi lost; page unavailable until it reconnects");
  }
  wasOnline = online;

  if (started && online) server.handleClient();
}

}  // namespace Web
