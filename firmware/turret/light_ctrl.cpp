#include "light_ctrl.h"
#include "config.h"

LightCtrl lightCtrl;

void LightCtrl::begin() {
  // Новый LEDC API arduino-esp32 3.x (ledcSetup/ledcAttachPin в 3.x отсутствуют)
  ledcAttachChannel(LIGHT_LED_PIN, LIGHT_PWM_FREQ, LIGHT_PWM_RES, LIGHT_PWM_CHANNEL);
  value = LIGHT_DEFAULT_VAL;
  on = false;
  apply();
  Serial.printf("[light] LED on GPIO %d (PWM ch %d, %d Hz)\n",
                LIGHT_LED_PIN, LIGHT_PWM_CHANNEL, LIGHT_PWM_FREQ);
}

void LightCtrl::setOn(bool b) {
  on = b;
  apply();
}

void LightCtrl::setBrightness(uint8_t v) {
  value = v;
  if (v == 0) on = false;
  apply();
}

void LightCtrl::apply() {
  ledcWrite(LIGHT_LED_PIN, on ? value : 0);
}
