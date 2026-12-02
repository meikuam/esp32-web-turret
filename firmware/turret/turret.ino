// ============================================================
//  ESP32 Web Turret — веб-камера с pan/tilt управлением
//
//  Плата:    AI-Thinker ESP32-CAM (Arduino IDE: "AI Thinker ESP32-CAM")
//  Библиотеки: esp_http_server (MJPEG-поток, как в стандартном CameraWebServer),
//               серво — встроенный 50 Гц LEDC-драйвер (без внешней библиотеки)
//  Пины:     pan=GPIO14, tilt=GPIO15, подсветка=GPIO4 (docs/DESIGN.md §4.3)
//  Питание:  серво — отдельный 5V rail ≥2A, ОБЩИЙ GND с ESP32-CAM!
// ============================================================

#include <Arduino.h>
#include "esp_system.h"
#include "config.h"
#include "servo_ctrl.h"
#include "light_ctrl.h"
#include "camera_setup.h"
#include "api.h"

// Диагностика: причина предыдущего сброса (ключ к зацикливанию/стагнациям)
static const char* resetReasonText(int r) {
  switch (r) {
    case 1:  return "POWERON";
    case 2:  return "EXT (кнопка)";
    case 3:  return "SW (esptool / ESP.restart)";
    case 4:  return "PANIC (краш!)";
    case 5:  return "INT_WDT (watchdog)";
    case 6:  return "TASK_WDT (watchdog)";
    case 7:  return "WDT (watchdog)";
    case 8:  return "DEEPSLEEP";
    case 9:  return "BROWNOUT (нехватка питания!)";
    case 10: return "SDIO";
    case 11: return "GPIO";
    default: return "UNKNOWN";
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== ESP32 Web Turret " FW_VERSION " ===");
  Serial.printf("[boot] причина последнего сброса: %s (код %d)\n",
                resetReasonText((int)esp_reset_reason()), (int)esp_reset_reason());

  servoCtrl.begin();   // сервы: без сигнала до первого движения (см. servo_ctrl.cpp)
  lightCtrl.begin();   // подсветка: выкл по умолчанию
  // Камера — lazy: не инитим при старте, включится по первому видеозапросу
  // (/capture | /stream) или /api/quality | /api/size — см. ensureCamera() в api.cpp.
  // В простое сенсор не крутится, PSRAM-буферы не заняты; первый кадр ~1–2 с.

  apiBegin();          // Wi-Fi + HTTP(:80) + видео(/stream, /capture) + OTA
}

void loop() {
  servoCtrl.loopTick();   // easing серво
  apiLoop();              // OTA
  delay(1);
}
