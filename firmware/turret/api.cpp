#include "api.h"
#include "config.h"
#include "camera_setup.h"
#include "servo_ctrl.h"
#include "light_ctrl.h"
#include "ui.h"

#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>

static AsyncWebServer server(80);
static AsyncWebSocket wsCamera("/ws/camera");

static uint16_t camClient = 0;      // id первого WS-клиента (видео)
static uint32_t lastFrameMs = 0;
static int moveStep = 2;            // градусов за тик режима «зажать»

// ---------------- JSON helpers ----------------

static void jsonOk(AsyncWebServerRequest *req) {
  req->send(200, "application/json", "{\"ok\":true}");
}

static void jsonErr(AsyncWebServerRequest *req, const char *msg) {
  String b = String("{\"ok\":false,\"error\":\"") + msg + "\"}";
  req->send(400, "application/json", b);
}

static int paramInt(AsyncWebServerRequest *req, const char *name, int def) {
  if (req->hasParam(name, false)) {
    return (int)strtol(req->getParam(name, false)->value().c_str(), 0, 10);
  }
  return def;
}

// ---------------- Wi-Fi / mDNS / OTA ----------------

static void wifiBegin() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("[wifi] STA: connecting to \"%s\" ... ", WIFI_SSID);

  uint32_t t0 = millis();
  int dots = 0;
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000) {
    delay(250);
    Serial.print('.');
    dots++;
    if (dots >= 4) { dots = 0; }
  }
  Serial.println();

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[wifi] STA timeout -> AP mode");
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASSWORD);
  }

  if (MDNS.begin(MDNS_HOST)) {
    MDNS.addService("http", "tcp", 80);
    Serial.printf("[mdns] http://%s.local\n", MDNS_HOST);
  }

#if ENABLE_OTA
  ArduinoOTA.setHostname(MDNS_HOST);
  ArduinoOTA.onStart([]() { Serial.println("[ota] start"); });
  ArduinoOTA.onEnd([]() { Serial.println("[ota] done"); });
  ArduinoOTA.onProgress([](size_t p, size_t t) {
    static uint32_t last = 0;
    if (millis() - last > 1000) {
      last = millis();
      Serial.printf("[ota] %u%%\n", (uint32_t)(p * 100 / t));
    }
  });
  ArduinoOTA.onError([](ota_error_t e) { Serial.printf("[ota] error %u\n", (unsigned)e); });
  ArduinoOTA.begin();
#endif
}

// ---------------- WebSocket (видео) ----------------

static void onWsEvent(AsyncWebSocket *ws, AsyncWebSocketClient *client, AwsEventType type,
                      void *arg, uint8_t *data, size_t len) {
  switch (type) {
    case WS_EVT_CONNECT:
      if (camClient == 0) {
        camClient = client->id();
      }
      Serial.printf("[ws] camera client %u from %s\n", client->id(),
                    client->remoteIP().toString().c_str());
      break;
    case WS_EVT_DISCONNECT:
      if (camClient == client->id()) {
        camClient = 0;
      }
      Serial.printf("[ws] camera client %u left\n", client->id());
      break;
    default:
      break;
  }
}

// ---------------- REST handlers ----------------

static void handleRoot(AsyncWebServerRequest *req) {
  req->send(200, "text/html", TURRET_UI_HTML);
}

static void handleConfig(AsyncWebServerRequest *req) {
  int w = 0, h = 0;
  uint8_t q = 0;
  cameraStats(w, h, q);

  String b = "{\"ok\":true,\"ip\":\"";
  b += apiIp();
  b += "\",\"mdns\":\"http://";
  b += MDNS_HOST;
  b += ".local/\",\"fw\":\"";
  b += FW_VERSION;
  b += "\",\"psram\":";
  b += psramFound() ? "true" : "false";
  b += ",\"ap\":";
  b += (WiFi.getMode() == WIFI_AP) ? "true" : "false";
  b += ",\"width\":";
  b += w;
  b += ",\"height\":";
  b += h;
  b += ",\"quality\":";
  b += (int)q;
  b += "}";
  req->send(200, "application/json", b);
}

static void handleState(AsyncWebServerRequest *req) {
  String b = "{\"ok\":true,\"pan\":";
  b += servoCtrl.pan();
  b += ",\"tilt\":";
  b += servoCtrl.tilt();
  b += ",\"pan_goal\":";
  b += servoCtrl.goalPan();
  b += ",\"tilt_goal\":";
  b += servoCtrl.goalTilt();
  b += ",\"light_on\":";
  b += lightCtrl.isOn() ? "true" : "false";
  b += ",\"light_val\":";
  b += (int)lightCtrl.brightness();
  b += "}";
  req->send(200, "application/json", b);
}

static void handlePan(AsyncWebServerRequest *req) {
  if (!req->hasParam("deg", false)) { jsonErr(req, "deg required"); return; }
  int d = paramInt(req, "deg", -1);
  if (d < SERVO_MIN_DEG || d > SERVO_MAX_DEG) { jsonErr(req, "deg 0..180"); return; }
  servoCtrl.setPan(d);
  jsonOk(req);
}

static void handleTilt(AsyncWebServerRequest *req) {
  if (!req->hasParam("deg", false)) { jsonErr(req, "deg required"); return; }
  int d = paramInt(req, "deg", -1);
  if (d < SERVO_MIN_DEG || d > SERVO_MAX_DEG) { jsonErr(req, "deg 0..180"); return; }
  servoCtrl.setTilt(d);
  jsonOk(req);
}

static void handleMove(AsyncWebServerRequest *req) {
  int dx = paramInt(req, "dx", 0);
  int dy = paramInt(req, "dy", 0);
  if (dx == 0 && dy == 0) { jsonErr(req, "dx/dy required"); return; }
  if (dx > 0) dx = moveStep; else if (dx < 0) dx = -moveStep;
  if (dy > 0) dy = moveStep; else if (dy < 0) dy = -moveStep;
  servoCtrl.move(dx, dy);
  jsonOk(req);
}

static void handleSpeed(AsyncWebServerRequest *req) {
  int s = paramInt(req, "deg", -1);
  if (s < 1 || s > 10) { jsonErr(req, "deg 1..10"); return; }
  moveStep = s;
  jsonOk(req);
}

static void handlePreset(AsyncWebServerRequest *req) {
  if (!req->hasParam("name", false)) { jsonErr(req, "name required"); return; }
  const String name = req->getParam("name", false)->value();
  for (size_t i = 0; i < PRESET_COUNT; i++) {
    if (name == PRESETS[i].name) {
      servoCtrl.setBoth(PRESETS[i].pan, PRESETS[i].tilt);
      jsonOk(req);
      return;
    }
  }
  jsonErr(req, "unknown preset");
}

static void handleLight(AsyncWebServerRequest *req) {
  if (req->hasParam("on", false)) {
    lightCtrl.setOn(req->getParam("on", false)->value() == "1");
  } else if (req->hasParam("val", false)) {
    int v = paramInt(req, "val", -1);
    if (v < 0 || v > 255) { jsonErr(req, "val 0..255"); return; }
    lightCtrl.setBrightness((uint8_t)v);
  } else {
    jsonErr(req, "need on=0/1 or val=0..255");
    return;
  }
  jsonOk(req);
}

static void handleQuality(AsyncWebServerRequest *req) {
  int q = paramInt(req, "val", -1);
  if (q < 4 || q > 63) { jsonErr(req, "val 4..63"); return; }
  cameraSetQuality((uint8_t)q);
  jsonOk(req);
}

static void handleFps(AsyncWebServerRequest *req) {
  int f = paramInt(req, "val", -1);
  if (f < 5 || f > 30) { jsonErr(req, "val 5..30"); return; }
  cameraSetFps(f);
  jsonOk(req);
}

static void handleSize(AsyncWebServerRequest *req) {
  bool svga = false;
  if (req->hasParam("svga", false)) {
    svga = req->getParam("svga", false)->value() == "1";
  }
  if (!cameraSetFrameSize(svga)) {
    jsonErr(req, svga ? "SVGA needs PSRAM" : "bad size");
    return;
  }
  jsonOk(req);
}

static void handleReboot(AsyncWebServerRequest *req) {
  req->send(200, "application/json", "{\"ok\":true,\"reboot\":true}");
  delay(200);
  ESP.restart();
}

static void handleNotFound(AsyncWebServerRequest *req) {
  req->send(404, "text/plain", "Not Found");
}

// ---------------- init / loop ----------------

void apiBegin() {
  wifiBegin();

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/config", HTTP_GET, handleConfig);
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/pan", HTTP_GET, handlePan);
  server.on("/api/tilt", HTTP_GET, handleTilt);
  server.on("/api/move", HTTP_GET, handleMove);
  server.on("/api/speed", HTTP_GET, handleSpeed);
  server.on("/api/preset", HTTP_GET, handlePreset);
  server.on("/api/light", HTTP_GET, handleLight);
  server.on("/api/quality", HTTP_GET, handleQuality);
  server.on("/api/fps", HTTP_GET, handleFps);
  server.on("/api/size", HTTP_GET, handleSize);
  server.on("/api/reboot", HTTP_GET, handleReboot);
  server.onNotFound(handleNotFound);

  wsCamera.onEvent(onWsEvent);
  server.addHandler(&wsCamera);

  server.begin();
  Serial.printf("[http] server ready at %s (ws: /ws/camera)\n", apiIp());
}

void apiLoop() {
#if ENABLE_OTA
  ArduinoOTA.handle();
#endif

  wsCamera.cleanupClients();

  if (!cameraIsReady() || camClient == 0) {
    return;
  }

  AsyncWebSocketClient *c = wsCamera.client(camClient);
  if (!c) {
    camClient = 0;
    return;
  }

  uint32_t now = millis();
  // backpressure: очередь полна — кадр пропускаем (без блокировок)
  if (c->queueIsFull()) {
    return;
  }
  // fps-лимит
  if (now - lastFrameMs < cameraFrameIntervalMs()) {
    return;
  }

  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    return;
  }
  wsCamera.binary(camClient, fb->buf, fb->len);
  esp_camera_fb_return(fb);
  lastFrameMs = now;
}

const char *apiIp() {
  static String ip;
  if (WiFi.getMode() == WIFI_AP) {
    ip = WiFi.softAPIP().toString();
  } else {
    ip = WiFi.localIP().toString();
  }
  return ip.c_str();
}

bool apiApMode() {
  return WiFi.getMode() == WIFI_AP;
}
