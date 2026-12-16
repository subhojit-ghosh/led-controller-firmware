#include "ota.h"
#include "config.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <ArduinoJson.h>

namespace {

Ota::Release           pendingRelease;
bool                   pendingAvailable = false;
Ota::ProgressCallback  progressCallback;
int                    lastReportedPercent = -1;

// HTTPUpdate reports bytes; turn that into percent and only report changes
void onDownloadProgress(int done, int total) {
  if (total <= 0 || !progressCallback) return;
  int percent = (int)((long long)done * 100 / total);
  if (percent == lastReportedPercent) return;
  lastReportedPercent = percent;
  progressCallback(percent, done / 1024, total / 1024);
}

}  // namespace

namespace Ota {

CheckResult check(String& detail) {
  if (WiFi.status() != WL_CONNECTED) {
    detail = "no WiFi";
    return CheckResult::NoWifi;
  }

  // Learning shortcut: no certificate check. A real product verifies it.
  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.setConnectTimeout(HTTP_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  http.begin(client, MANIFEST_URL);
  http.addHeader("Accept", "application/vnd.github.raw+json");  // file content only
  http.setUserAgent("led-controller-firmware");                 // required by GitHub API
  int status = http.GET();

  if (status != 200) {
    http.end();
    detail = "Server said: " + String(status);
    return CheckResult::ServerError;
  }

  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, http.getString());
  http.end();
  if (error) {
    detail = error.c_str();
    return CheckResult::BadManifest;
  }

  Release latest;
  latest.build = doc["build"] | 0;
  latest.name  = doc["version"] | "?";
  latest.url   = doc["url"] | "";

  if (latest.build <= FW_BUILD) {
    pendingAvailable = false;   // e.g. a release was rolled back
    detail = "server has build " + String(latest.build);
    return CheckResult::UpToDate;
  }
  if (latest.url.isEmpty()) {
    detail = "manifest has no url";
    return CheckResult::BadManifest;
  }

  pendingRelease   = latest;
  pendingAvailable = true;
  detail = latest.name;
  return CheckResult::UpdateAvailable;
}

bool hasPendingUpdate() {
  return pendingAvailable;
}

const Release& pending() {
  return pendingRelease;
}

String install(ProgressCallback onProgress) {
  if (!pendingAvailable) return "No update pending";

  progressCallback    = onProgress;
  lastReportedPercent = -1;

  WiFiClientSecure client;
  client.setInsecure();

  httpUpdate.onProgress(onDownloadProgress);
  httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  httpUpdate.rebootOnUpdate(true);

  t_httpUpdate_return result = httpUpdate.update(client, pendingRelease.url);

  // Only reached if the update did not happen
  if (result == HTTP_UPDATE_NO_UPDATES) return "Server had no update";
  return httpUpdate.getLastErrorString();
}

}  // namespace Ota
