#pragma once
#include <Arduino.h>

// Wi-Fi (STA → AP fallback) + mDNS + OTA + HTTP API (:80) + MJPEG-видео-поток (:81/stream)
void apiBegin();
void apiLoop();   // вызывать из loop(): ws cleanup + отправка кадров

const char *apiIp();   // "192.168.x.x" (STA) или "192.168.4.1" (AP)
bool apiApMode();
