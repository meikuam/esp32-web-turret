#pragma once
#include <Arduino.h>

// Подсветка: белый LED на GPIO 13 (внешний, AI-Thinker ESP32-CAM), LEDC-PWM
// (onboard-LED платы на GPIO 4 = UART TX — туда трогать нельзя, см. config.h)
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
