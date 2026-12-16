// =============================================================================
//  web.h - local web control at http://led.local
//
//  Serves a phone-friendly control page plus a small JSON API on the local
//  network. Starts by itself as soon as WiFi is connected.
//
//    GET  /                 control page (web_page.h)
//    GET  /api/state        current state as JSON
//    POST /api/pattern      body: index=N   select pattern N
//    POST /api/brightness   body: index=N   select brightness level N
//
//  Like app.cpp's other modules, this one only handles HTTP. What a request
//  actually does is decided by the handlers that app.cpp passes in.
//
//  Note: no password. Anyone on the same WiFi can use the page.
// =============================================================================
#pragma once
#include <Arduino.h>
#include <functional>

namespace Web {

struct Handlers {
  std::function<String()>  stateJson;       // body for GET /api/state
  std::function<void(int)> selectPattern;   // POST /api/pattern
  std::function<void(int)> setBrightness;   // POST /api/brightness
};

void begin(const Handlers& handlers);   // the server starts once WiFi is up
void loop();                            // call every loop()

}  // namespace Web
