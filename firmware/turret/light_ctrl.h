#pragma once
#include <Arduino.h>

// Подсветка: onboard белый LED (GPIO 4 на AI-Thinker ESP32-CAM), LEDC-PWM
class LightCtrl {
 public:
  void begin();
  void setOn(bool on);
  void setBrightness(uint8_t v);   // 0..255 (0 = выкл)
  void apply();

  bool    isOn()       const { return on; }
  uint8_t brightness() const { return value; }

 private:
  bool    on    = false;
  uint8_t value = 0;
};

extern LightCtrl lightCtrl;
