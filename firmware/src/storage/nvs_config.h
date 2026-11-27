#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"

struct DeviceConfig {
  uint8_t stop_cm;
  uint8_t resume_cm;
  uint8_t max_pwm;
  uint8_t manual_max_pwm;
  uint8_t pwm_left;
  uint8_t pwm_right;
  uint32_t cfg_ver;
};

class NvsConfig {
public:
  NvsConfig();

  void init();
  bool updateConfig(uint8_t stop_cm, uint8_t resume_cm, uint8_t max_pwm, uint8_t manual_max_pwm, uint8_t pwm_left, uint8_t pwm_right, uint32_t ver);
  static bool validate(uint8_t stop_cm, uint8_t resume_cm, uint8_t max_pwm, uint8_t manual_max_pwm);

  const DeviceConfig& get() const { return _config; }
  uint8_t getStopCm() const { return _config.stop_cm; }
  uint8_t getResumeCm() const { return _config.resume_cm; }
  uint8_t getMaxPwm() const { return _config.max_pwm; }
  uint8_t getManualMaxPwm() const { return _config.manual_max_pwm; }
  uint8_t getPwmLeft() const { return _config.pwm_left; }
  uint8_t getPwmRight() const { return _config.pwm_right; }
  uint32_t getVersion() const { return _config.cfg_ver; }

private:
  Preferences _prefs;
  DeviceConfig _config;
  void load();
};

extern NvsConfig nvsConfig;
