#include "servo_ctrl.h"
#include "config.h"

ServoCtrl servoCtrl;

void ServoCtrl::begin() {
  panServo.attach(SERVO_PAN_PIN);
  tiltServo.attach(SERVO_TILT_PIN);

  curPan = goalPan = constrain(PAN_HOME_DEG, SERVO_MIN_DEG, SERVO_MAX_DEG);
  curTilt = goalTilt = constrain(TILT_HOME_DEG, SERVO_MIN_DEG, SERVO_MAX_DEG);

  panServo.write(curPan);
  tiltServo.write(curTilt);
  Serial.printf("[servo] init pan=%d tilt=%d (pins %d/%d)\n", curPan, curTilt,
                SERVO_PAN_PIN, SERVO_TILT_PIN);
}

void ServoCtrl::setPan(int deg) {
  goalPan = constrain(deg, SERVO_MIN_DEG, SERVO_MAX_DEG);
}

void ServoCtrl::setTilt(int deg) {
  goalTilt = constrain(deg, SERVO_MIN_DEG, SERVO_MAX_DEG);
}

void ServoCtrl::setBoth(int pan, int tilt) {
  setPan(pan);
  setTilt(tilt);
}

void ServoCtrl::move(int dx, int dy) {
  setPan(goalPan + dx);
  setTilt(goalTilt + dy);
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
  if (curPan == goalPan && curTilt == goalTilt) return;

  curPan = easeStep(curPan, goalPan);
  curTilt = easeStep(curTilt, goalTilt);

  panServo.write(curPan);
  tiltServo.write(curTilt);
}

void ServoCtrl::loopTick() {
  uint32_t now = millis();
  if (now - lastTick >= EASING_INTERVAL_MS) {
    lastTick = now;
    stepEasing();
  }
}
