#include "api.h"
#include "config.h"
#include "camera_setup.h"
#include "servo_ctrl.h"
#include "light_ctrl.h"
#include "ui.h"

#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>

// ============================================================
//  Веб: esp_http_server (lwIP-BSD-сокеты — корректный API для
//  prebuilt lwIP core 3.x, который жёстко проверяет TCPIP-core-лок).
//  Тот же стек, что в рабочем стандартном примере CameraWebServer:
//    :80 — UI + REST /api/* + /stream (MJPEG) + /capture (один JPEG)
//  AsyncTCP/ESPAsyncWebServer убран: raw lwIP API (tcp_new/tcp_arg/...)
//  из пользовательской задачи = LWIP_ASSERT_CORE_LOCKED -> panic.
//
//  ВАЖНО: esp_http_server обслуживает ВСЕ соединения одной задачей.
//  Долгоживущий /stream в ней блокирует всё остальное (проверено:
//  /api/* не отвечает, пока стрим открыт). Поэтому:
//   - «видео + управление одновременно» — только через /capture (опрос);
//   - health watchdog ниже ловит случай, когда задача зависает в
//     socket send (полусоткрытое соединение через прокси) и авто-
//     перезагружает плату, оставляя след в логе после бута.
// ============================================================
#include "esp_http_server.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"

static httpd_handle_t uiHttpd = NULL;      // :80 — UI + /api/* + /stream (MJPEG) + /capture

static uint32_t streamIntervalMs = 1000UL / CAM_DEFAULT_FPS;  // fps-лимит видео: /stream и /capture
static int moveStep = 2;            // градусов за тик режима «зажать»
static esp_timer_handle_t rebootTimer = NULL;

// --- метки живости видео (для health watchdog) ---
static volatile bool    streamActive = false;   // /stream в работе
static volatile int64_t lastFrameUs  = 0;       // время последнего успешно отосланного кадра

// След «авто-перезагрузки» для лога следующего бута (RTC-память переживает soft-reset)
RTC_DATA_ATTR static uint32_t healthAutoRestartFlag = 0;

// ---------------- JSON / query helpers ----------------

static esp_err_t jsonOk(httpd_req_t *req) {
  httpd_resp_set_type(req, "application/json");
  return httpd_resp_send(req, "{\"ok\":true}", HTTPD_RESP_USE_STRLEN);
}

static esp_err_t jsonErr(httpd_req_t *req, int code, const char *msg) {
  char b[96];
  snprintf(b, sizeof(b), "{\"ok\":false,\"error\":\"%s\"}", msg);
  httpd_resp_set_type(req, "application/json");
  return httpd_resp_send_err(req, (httpd_err_code_t)code, b);
}

// query-параметр (тот же приём, что в рабочем примере: httpd_query_key_value)
static bool queryStr(httpd_req_t *req, const char *key, char *out, size_t outSz) {
  size_t len = httpd_req_get_url_query_len(req) + 1;
  if (len <= 1) return false;
  char *q = (char *)malloc(len);
  if (!q) return false;
  bool ok = false;
  if (httpd_req_get_url_query_str(req, q, len) == ESP_OK) {
    ok = (httpd_query_key_value(q, key, out, outSz) == ESP_OK);
  }
  free(q);
  return ok;
}

static bool queryInt(httpd_req_t *req, const char *key, int *out) {
  char v[16];
  if (!queryStr(req, key, v, sizeof(v))) return false;
  *out = atoi(v);
  return true;
}

static void regGet(httpd_handle_t h, const char *uri, esp_err_t (*handler)(httpd_req_t *)) {
  httpd_uri_t u;
  memset(&u, 0, sizeof(u));
  u.uri = uri;
  u.method = HTTP_GET;
  u.handler = handler;
  httpd_register_uri_handler(h, &u);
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
  WiFi.setSleep(false);   // стабильный latency для потока (как в рабочем примере)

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
      Serial.printf("[ota] %u%%\n", (unsigned)(p * 100 / t));
    }
  });
  ArduinoOTA.onError([](ota_error_t e) { Serial.printf("[ota] error %u\n", (unsigned)e); });
  ArduinoOTA.begin();
#endif
}

// ---------------- REST handlers (:80) ----------------

static esp_err_t handleIndex(httpd_req_t *req) {
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  return httpd_resp_send(req, TURRET_UI_HTML, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t handleConfig(httpd_req_t *req) {
  int w = 0, h = 0;
  uint8_t q = 0;
  cameraStats(w, h, q);
  char b[256];
  int n = snprintf(b, sizeof(b),
    "{\"ok\":true,\"ip\":\"%s\",\"mdns\":\"http://%s.local/\",\"fw\":\"%s\","
    "\"psram\":%s,\"ap\":%s,\"width\":%d,\"height\":%d,\"quality\":%d}",
    apiIp(), MDNS_HOST, FW_VERSION,
    psramFound() ? "true" : "false",
    (WiFi.getMode() == WIFI_AP) ? "true" : "false",
    w, h, (int)q);
  httpd_resp_set_type(req, "application/json");
  return httpd_resp_send(req, b, (size_t)n);
}

static esp_err_t handleState(httpd_req_t *req) {
  char b[192];
  int n = snprintf(b, sizeof(b),
    "{\"ok\":true,\"pan\":%d,\"tilt\":%d,\"pan_goal\":%d,\"tilt_goal\":%d,"
    "\"light_on\":%s,\"light_val\":%d}",
    servoCtrl.pan(), servoCtrl.tilt(), servoCtrl.goalPan(), servoCtrl.goalTilt(),
    lightCtrl.isOn() ? "true" : "false", (int)lightCtrl.brightness());
  httpd_resp_set_type(req, "application/json");
  return httpd_resp_send(req, b, (size_t)n);
}

static esp_err_t handlePan(httpd_req_t *req) {
  int d = -1;
  if (!queryInt(req, "deg", &d) || d < SERVO_MIN_DEG || d > SERVO_MAX_DEG) {
    return jsonErr(req, 400, "deg 0..180");
  }
  servoCtrl.setPan(d);
  return jsonOk(req);
}

static esp_err_t handleTilt(httpd_req_t *req) {
  int d = -1;
  if (!queryInt(req, "deg", &d) || d < SERVO_MIN_DEG || d > SERVO_MAX_DEG) {
    return jsonErr(req, 400, "deg 0..180");
  }
  servoCtrl.setTilt(d);
  return jsonOk(req);
}

static esp_err_t handleMove(httpd_req_t *req) {
  int dx = 0, dy = 0;
  if (!queryInt(req, "dx", &dx) && !queryInt(req, "dy", &dy)) {
    return jsonErr(req, 400, "dx/dy required");
  }
  if (dx == 0 && dy == 0) {
    return jsonErr(req, 400, "dx/dy required");
  }
  if (dx > 0) dx = moveStep; else if (dx < 0) dx = -moveStep;
  if (dy > 0) dy = moveStep; else if (dy < 0) dy = -moveStep;
  servoCtrl.move(dx, dy);
  return jsonOk(req);
}

static esp_err_t handleSpeed(httpd_req_t *req) {
  int s = -1;
  if (!queryInt(req, "deg", &s) || s < 1 || s > 10) {
    return jsonErr(req, 400, "deg 1..10");
  }
  moveStep = s;
  return jsonOk(req);
}

static esp_err_t handlePreset(httpd_req_t *req) {
  char name[32];
  if (!queryStr(req, "name", name, sizeof(name))) {
    return jsonErr(req, 400, "name required");
  }
  for (size_t i = 0; i < PRESET_COUNT; i++) {
    if (strcmp(name, PRESETS[i].name) == 0) {
      servoCtrl.setBoth(PRESETS[i].pan, PRESETS[i].tilt);
      return jsonOk(req);
    }
  }
  return jsonErr(req, 400, "unknown preset");
}

static esp_err_t handleLight(httpd_req_t *req) {
  char v[8];
  if (queryStr(req, "on", v, sizeof(v))) {
    lightCtrl.setOn(v[0] == '1');
  } else if (queryStr(req, "val", v, sizeof(v))) {
    int n = atoi(v);
    if (n < 0 || n > 255) return jsonErr(req, 400, "val 0..255");
    lightCtrl.setBrightness((uint8_t)n);
  } else {
    return jsonErr(req, 400, "need on=0/1 or val=0..255");
  }
  return jsonOk(req);
}

static esp_err_t handleQuality(httpd_req_t *req) {
  int q = -1;
  if (!queryInt(req, "val", &q) || q < 4 || q > 63) {
    return jsonErr(req, 400, "val 4..63");
  }
  cameraSetQuality((uint8_t)q);
  return jsonOk(req);
}

static esp_err_t handleFps(httpd_req_t *req) {
  int f = -1;
  if (!queryInt(req, "val", &f) || f < 5 || f > 30) {
    return jsonErr(req, 400, "val 5..30");
  }
  // лимит частоты ОТПРАВКИ видео: /stream и /capture (сенсор не трогаем)
  streamIntervalMs = 1000UL / (uint32_t)f;
  return jsonOk(req);
}

static esp_err_t handleSize(httpd_req_t *req) {
  char v[8];
  if (!queryStr(req, "svga", v, sizeof(v))) {
    return jsonErr(req, 400, "svga required");
  }
  bool svga = (v[0] == '1');
  if (!cameraSetFrameSize(svga)) {
    return jsonErr(req, 400, svga ? "SVGA needs PSRAM" : "bad size");
  }
  return jsonOk(req);
}

static void rebootCb(void *arg) {
  (void)arg;
  esp_restart();
}

static esp_err_t handleReboot(httpd_req_t *req) {
  httpd_resp_set_type(req, "application/json");
  esp_err_t res = httpd_resp_send(req, "{\"ok\":true,\"reboot\":true}", HTTPD_RESP_USE_STRLEN);
  // 300 мс на доставку ответа, перезапуск из таймера (не блокируем httpd)
  if (rebootTimer) {
    esp_timer_start_once(rebootTimer, 300 * 1000);
  }
  return res;
}

// ---------------- MJPEG-стрим (/stream на :80) — как в рабочем примере ----------------

#define STREAM_BOUNDARY_ID "turret-stream-boundary"
static const char *STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=" STREAM_BOUNDARY_ID;
static const char *STREAM_BOUNDARY = "\r\n--" STREAM_BOUNDARY_ID "\r\n";
static const char *STREAM_PART = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

static esp_err_t streamHandler(httpd_req_t *req) {
  if (!cameraIsReady()) {
    return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "camera not ready");
  }
  streamActive = true;
  lastFrameUs = esp_timer_get_time();

  esp_err_t res = httpd_resp_set_type(req, STREAM_CONTENT_TYPE);
  if (res != ESP_OK) return res;
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

  Serial.println("[stream] client connected");

  static int64_t lastFrame = 0;
  int64_t t0 = esp_timer_get_time();
  while (true) {
    // Жёсткий лимит жизни сессии: «забытая» вкладка не держит стрим вечно
    // (UI и так сам останавливает видео после 3 мин бездействия).
    if (esp_timer_get_time() - t0 > 180 * 1000000LL) {
      streamActive = false;
      Serial.println("[stream] лимит 3 мин — соединение закрыто");
      return ESP_OK;
    }
    // fps-лимит (время потока, сенсор не трогаем)
    if (streamIntervalMs) {
      int64_t now = esp_timer_get_time();
      if (lastFrame && (now - lastFrame) < (int64_t)streamIntervalMs * 1000LL) {
        vTaskDelay(pdMS_TO_TICKS(5));
        continue;
      }
    }

    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
      streamActive = false;
      return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "capture failed");
    }

    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(req, STREAM_BOUNDARY, strlen(STREAM_BOUNDARY));
    }
    if (res == ESP_OK) {
      char part[96];
      int plen = snprintf(part, sizeof(part), STREAM_PART, (unsigned)fb->len);
      res = httpd_resp_send_chunk(req, part, (size_t)plen);
    }
    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len);
    }
    esp_camera_fb_return(fb);
    if (res != ESP_OK) {
      streamActive = false;
      Serial.println("[stream] client left (send failed)");
      return res;
    }
    lastFrame = esp_timer_get_time();
    lastFrameUs = lastFrame;
  }
}

// ---------------- Одиночный кадр (/capture) — режим опроса кадров ----------------
// Один JPEG за короткий запрос, вместо долгоживущего MJPEG-соединения.
// Это для прокси с ОДНОЙ линией на плату: вечный /stream захватывает её,
// и все /api/* встают в очередь за ним («работает либо видео, либо кнопки»).
// Короткие /capture-запросы чередуются с /api/* даже по одной линии.

static esp_err_t captureHandler(httpd_req_t *req) {
  if (!cameraIsReady()) {
    return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "camera not ready");
  }

  // Тот же fps-лимит, что у /stream (streamIntervalMs = /api/fps):
  // не даём опрашивать быстрее, чем сенсор производит кадры
  static int64_t lastCap = 0;
  if (streamIntervalMs && lastCap) {
    int64_t wait_us = (int64_t)streamIntervalMs * 1000LL - (esp_timer_get_time() - lastCap);
    if (wait_us > 0) {
      vTaskDelay(pdMS_TO_TICKS((wait_us + 999) / 1000));
    }
  }

  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "capture failed");
  }

  esp_err_t res = httpd_resp_set_type(req, "image/jpeg");
  if (res == ESP_OK) {
    httpd_resp_set_hdr(req, "Content-Disposition", "inline; filename=capture.jpg");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    res = httpd_resp_send(req, (const char *)fb->buf, fb->len);
  }
  esp_camera_fb_return(fb);
  lastCap = esp_timer_get_time();
  if (res == ESP_OK) {
    lastFrameUs = lastCap;   // кадр дошёл до клиента — для health watchdog
  }
  return res;
}

// ---------------- Health watchdog: «веб-стек жив?» ----------------
// Симптом, против которого работаем: «через время работы плата зависает».
// Кандидат №1: задача httpd вечно блокируется в socket send — клиент
// исчез, соединение полусоткрытое (особенно через прокси), TCP-ретрансми-
// ссия висит минуты. Всё веб-обслуживание платы мертво (выглядит как hang),
// а чип жив — и ничего её не перезапускает.
//
// Механика: раз в 5 с — self-request к СВОЙМУ же серверу через loopback
// (127.0.0.1, Wi-Fi не нужен). Canary — /capture: он ходит и через веб-стек,
// и через камеру. Ответа нет 2 раза подряд => авто-перезагрузка.
// Исключение: здоровый /stream легитимно занимает единственную задачу
// сервера (self-request в очереди) — если кадры текут (lastFrameUs свежий),
// это не зависание.

static bool httpSelfTest() {
  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0) return false;
  struct timeval tv = { 2, 0 };
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
  struct sockaddr_in a;
  memset(&a, 0, sizeof(a));
  a.sin_family = AF_INET;
  a.sin_port = htons(80);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (connect(s, (struct sockaddr *)&a, sizeof(a)) != 0) {
    close(s);
    return false;
  }
  const char *req = "GET /capture HTTP/1.0\r\nHost: 127.0.0.1\r\n\r\n";
  if (send(s, req, strlen(req), 0) < 0) {
    close(s);
    return false;
  }
  char b[16];
  int n = recv(s, b, sizeof(b), 0);   // достаточно статус-строки "HTTP/1.x NNN"
  close(s);
  return n > 9 && memcmp(b, "HTTP/1.", 7) == 0;
}

static void healthTask(void *arg) {
  (void)arg;
  int bad = 0;
  while (true) {
    vTaskDelay(pdMS_TO_TICKS(5000));
    bool ok = httpSelfTest();
    if (!ok && streamActive && (esp_timer_get_time() - lastFrameUs) < 5 * 1000000LL) {
      ok = true;   // здоровый стрим: задача сервера занята легитимно
    }
    if (ok) {
      bad = 0;
      continue;
    }
    if (++bad < 2) continue;   // 2 сбоя подряд (дебаунс)
    int64_t frameAgeMs = lastFrameUs ? (esp_timer_get_time() - lastFrameUs) / 1000LL : -1;
    Serial.printf("\n[health] ВЕБ-СТЕК НЕ ОТВЕЧАЕТ: stream=%d lastFrame=%lldms heap=%u psramFree=%u — авто-перезагрузка\n",
                  (int)streamActive, (long long)frameAgeMs,
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
    healthAutoRestartFlag = 1;
    vTaskDelay(pdMS_TO_TICKS(100));
    esp_restart();
  }
}

// ---------------- init / loop ----------------

void apiBegin() {
  if (healthAutoRestartFlag) {
    Serial.println("[boot] предыдущая перезагрузка: АВТО health watchdog (веб-стек не отвечал)");
    healthAutoRestartFlag = 0;
  }

  wifiBegin();

  esp_timer_create_args_t targs;
  memset(&targs, 0, sizeof(targs));
  targs.callback = rebootCb;
  targs.name = "reboot";
  esp_timer_create(&targs, &rebootTimer);

  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.max_uri_handlers = 16;

  if (httpd_start(&uiHttpd, &cfg) != ESP_OK) {
    Serial.println("[http] ОШИБКА: не запустился UI-сервер (:80)");
    return;
  }
  regGet(uiHttpd, "/",             handleIndex);
  regGet(uiHttpd, "/api/config",   handleConfig);
  regGet(uiHttpd, "/api/state",    handleState);
  regGet(uiHttpd, "/api/pan",      handlePan);
  regGet(uiHttpd, "/api/tilt",     handleTilt);
  regGet(uiHttpd, "/api/move",     handleMove);
  regGet(uiHttpd, "/api/speed",    handleSpeed);
  regGet(uiHttpd, "/api/preset",   handlePreset);
  regGet(uiHttpd, "/api/light",    handleLight);
  regGet(uiHttpd, "/api/quality",  handleQuality);
  regGet(uiHttpd, "/api/fps",      handleFps);
  regGet(uiHttpd, "/api/size",     handleSize);
  regGet(uiHttpd, "/api/reboot",   handleReboot);
  regGet(uiHttpd, "/stream",       streamHandler);
  regGet(uiHttpd, "/capture",      captureHandler);

  xTaskCreate(healthTask, "turret-health", 4096, NULL, 5, NULL);

  Serial.printf("[http] UI+API ready at %s (видео: /stream = MJPEG, /capture = кадр)\n", apiIp());
}

void apiLoop() {
#if ENABLE_OTA
  ArduinoOTA.handle();
#endif
}

const char *apiIp() {
  static char ip[16];
  if (WiFi.getMode() == WIFI_AP) {
    strlcpy(ip, WiFi.softAPIP().toString().c_str(), sizeof(ip));
  } else {
    strlcpy(ip, WiFi.localIP().toString().c_str(), sizeof(ip));
  }
  return ip;
}

bool apiApMode() {
  return WiFi.getMode() == WIFI_AP;
}
