#pragma once
#include <Arduino.h>
#include <ESP32Servo.h>

// Обёртка над ESP32Servo: clamp + плавное доведение (easing)
class ServoCtrl {
 public:
  void begin();
  void loopTick();             // вызывать из loop(): один шаг easing

  void setPan(int deg);
  void setTilt(int deg);
  void setBoth(int pan, int tilt);
  void move(int dx, int dy);   // относительный шаг (стрелки)

  int  pan()      const { return curPan; }
  int  tilt()     const { return curTilt; }
  int  goalPan()  const { return goalPan; }
  int  goalTilt() const { return goalTilt; }

 private:
  void stepEasing();

  Servo panServo, tiltServo;
  int curPan = 0, curTilt = 0;
  int goalPan = 0, goalTilt = 0;
  uint32_t lastTick = 0;
};

extern ServoCtrl servoCtrl;
