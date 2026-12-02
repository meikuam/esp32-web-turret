#pragma once
#include <Arduino.h>
#include <esp_camera.h>

// Инициализация камеры (AI-Thinker ESP32-CAM, карта из config.h)
bool cameraBegin();            // идемпотентна; lazy — вызывается по первому видеозапросу (см. api.cpp)
bool cameraIsReady();

bool cameraSetQuality(uint8_t q);   // 4..63
bool cameraSetFps(int fps);         // 5..30 (лимит на сервере)
bool cameraSetFrameSize(bool svga); // false=VGA(640x480), true=SVGA(800x600, нужен PSRAM)

uint32_t cameraFrameIntervalMs();  // период отправки кадра

void cameraStats(int &width, int &height, uint8_t &quality);
