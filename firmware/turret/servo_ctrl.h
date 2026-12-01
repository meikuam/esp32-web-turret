#pragma once
#include <Arduino.h>

// Управление серво: встроенный 50 Гц LEDC-драйвер (новый API arduino-esp32 3.x)
// + плавное доведение (easing). Внешняя библиотека не нужна.
class ServoCtrl {
 public:
  void begin();
  void loopTick();             // вызывать из loop(): один шаг easing

  void setPan(int deg);
  void setTilt(int deg);
  void setBoth(int pan, int tilt);
  void move(int dx, int dy);   // относительный шаг (стрелки)

  int  pan()      const { return curPan_; }
  int  tilt()     const { return curTilt_; }
  int  goalPan()  const { return goalPan_; }
  int  goalTilt() const { return goalTilt_; }

 private:
  void stepEasing();

  int curPan_ = 0, curTilt_ = 0;
  int goalPan_ = 0, goalTilt_ = 0;
  uint32_t lastTick = 0;
  uint32_t lastActive_ = 0;   // время последнего импульса движения
  bool released_ = true;      // сервы отпущены (нет сигнала)
};

extern ServoCtrl servoCtrl;
