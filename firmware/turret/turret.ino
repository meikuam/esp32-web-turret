// ============================================================
//  ESP32 Web Turret — веб-камера с pan/tilt управлением
//
//  Плата:    AI-Thinker ESP32-CAM (Arduino IDE: "AI Thinker ESP32-CAM")
//  Библиотеки: ESPAsyncWebServer + ESPAsyncTCP (вендор в firmware/turret/lib),
//               серво — встроенный 50 Гц LEDC-драйвер (без внешней библиотеки)
//  Пины:     pan=GPIO14, tilt=GPIO15, подсветка=GPIO4 (docs/DESIGN.md §4.3)
//  Питание:  серво — отдельный 5V rail ≥2A, ОБЩИЙ GND с ESP32-CAM!
// ============================================================

#include <Arduino.h>
#include "config.h"
#include "servo_ctrl.h"
#include "light_ctrl.h"
#include "camera_setup.h"
#include "api.h"

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== ESP32 Web Turret " FW_VERSION " ===");

  servoCtrl.begin();   // сервы: сразу в центр
  lightCtrl.begin();   // подсветка: выкл по умолчанию

  if (!cameraBegin()) {
    Serial.println("[fatal] camera init failed — управление останется доступным, видео нет");
  }

  apiBegin();          // Wi-Fi + HTTP + WS + OTA
}

void loop() {
  servoCtrl.loopTick();   // easing серво
  apiLoop();              // OTA, ws cleanup, отправка кадров
  delay(1);
}
