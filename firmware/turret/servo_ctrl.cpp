#include "servo_ctrl.h"
#include "config.h"
#include "esp32-hal-ledc.h"

ServoCtrl servoCtrl;

// ---------- Встроенный драйвер серво (новый LEDC API, arduino-esp32 3.x) ----------
// 13 бит @ 50 Гц: период = 8192 тика = 20 мс, 1 тик = 20000/8192 мкс
static inline uint32_t degToDuty(int deg) {
  int us = map(deg, SERVO_MIN_DEG, SERVO_MAX_DEG, SERVO_MIN_US, SERVO_MAX_US);
  return (uint32_t)us * (1UL << SERVO_PWM_RES) / 20000UL;
}

static inline void servoWriteDeg(int pin, int deg) {
  ledcWrite((uint8_t)pin, degToDuty(deg));
}

void ServoCtrl::begin() {
  ledcAttachChannel(SERVO_PAN_PIN,  SERVO_PWM_FREQ, SERVO_PWM_RES, SERVO_PAN_LEDCH);
  ledcAttachChannel(SERVO_TILT_PIN, SERVO_PWM_FREQ, SERVO_PWM_RES, SERVO_TILT_LEDCH);

  curPan_ = goalPan_ = constrain(PAN_HOME_DEG, SERVO_MIN_DEG, SERVO_MAX_DEG);
  curTilt_ = goalTilt_ = constrain(TILT_HOME_DEG, SERVO_MIN_DEG, SERVO_MAX_DEG);

  // ВАЖНО: при старте сигнал НЕ подаём. Старт-импульс «в центр» заставляет
  // сервы тянуть с пиковым током: на слабом 5V это просаживает питание ->
  // BROWNOUT-сброс -> цикл перезагрузок (досыхает только от тыканья RST).
  // Каналы приаттачены, duty=0 -> линии низкие, ток серв = 0.
  ledcWrite((uint8_t)SERVO_PAN_PIN, 0);
  ledcWrite((uint8_t)SERVO_TILT_PIN, 0);
  released_ = true;
  Serial.printf("[servo] init pan=%d tilt=%d (pins %d/%d) — без сигнала до первого движения\n",
                curPan_, curTilt_, SERVO_PAN_PIN, SERVO_TILT_PIN);
}

void ServoCtrl::setPan(int deg) {
  goalPan_ = constrain(deg, SERVO_MIN_DEG, SERVO_MAX_DEG);
}

void ServoCtrl::setTilt(int deg) {
  goalTilt_ = constrain(deg, SERVO_MIN_DEG, SERVO_MAX_DEG);
}

void ServoCtrl::setBoth(int pan, int tilt) {
  setPan(pan);
  setTilt(tilt);
}

void ServoCtrl::move(int dx, int dy) {
  setPan(goalPan_ + dx);
  setTilt(goalTilt_ + dy);
}

// Один шаг: дойти на EASING_STEP_PCT% оставшегося расстояния (минимум 1°)
static int easeStep(int cur, int goal) {
  int d = goal - cur;
  if (d == 0) return cur;
  int step = d * EASING_STEP_PCT / 100;
  if ((step >= 0 && step < 1) || (step < 0 && step > -1)) {
    step = (d > 0) ? 1 : -1;
  }
  int next = cur + step;
  if (next < SERVO_MIN_DEG) next = SERVO_MIN_DEG;
  if (next > SERVO_MAX_DEG) next = SERVO_MAX_DEG;
  return next;
}

void ServoCtrl::stepEasing() {
  if (curPan_ == goalPan_ && curTilt_ == goalTilt_) return;

  curPan_ = easeStep(curPan_, goalPan_);
  curTilt_ = easeStep(curTilt_, goalTilt_);

  servoWriteDeg(SERVO_PAN_PIN, curPan_);
  servoWriteDeg(SERVO_TILT_PIN, curTilt_);
  released_ = false;
  lastActive_ = millis();
}

void ServoCtrl::loopTick() {
  uint32_t now = millis();
  if (now - lastTick >= EASING_INTERVAL_MS) {
    lastTick = now;
    stepEasing();
  }
  // Движение завершено: удерживаем SERVO_RELEASE_HOLD_MS (сглаживает
  // «зажать стрелку» — короткие паузы между командами), затем отпускаем:
  // duty 0 = нет импульсов 50 Гц = сервы разжимаются, ток ~0.
  if (!released_ && curPan_ == goalPan_ && curTilt_ == goalTilt_
      && now - lastActive_ >= SERVO_RELEASE_HOLD_MS) {
    ledcWrite((uint8_t)SERVO_PAN_PIN, 0);
    ledcWrite((uint8_t)SERVO_TILT_PIN, 0);
    released_ = true;
    Serial.println("[servo] released (сигнал выключен)");
  }
}
