#pragma once

#include <Arduino.h>
#include "pins.h"
#include "config.h"

enum GerakArah {
  GERAK_DIAM = 0,
  GERAK_MAJU,
  GERAK_MUNDUR,
  GERAK_KIRI,
  GERAK_KANAN
};

class MotorController {
public:
  MotorController();

  void init();
  void setupPWM();

  void motorKiri(int speed);
  void motorKanan(int speed);
  void gerak(int speedKiri, int speedKanan);
  void maju();
  void majuSpeed(int speed);
  void mundur(int durasiMs = WAKTU_MUNDUR);
  void berhenti();
  void putarKiri(int durasiMs = WAKTU_PUTAR);
  void putarKanan(int durasiMs = WAKTU_PUTAR);

  // Kendali AUTO non-blocking dengan PWM kiri/kanan terpisah.
  void setGerak(int arah, int pwmKiri, int pwmKanan);

  void pwmKiri(int nilai);
  void pwmKanan(int nilai);

  void setSpeedLimit(int maxSpeed);
  int getCurrentPwm() const { return _currentPwm; }
  int getPwmKiri() const { return _pwmKiri; }
  int getPwmKanan() const { return _pwmKanan; }
  int getGerakSekarang() const { return _gerak; }

private:
  int _currentPwm;
  int _speedLimit;
  int _pwmKiri;
  int _pwmKanan;
  int _gerak;
  void writePwm(int speedKiri, int speedKanan);
};

extern MotorController motor;
