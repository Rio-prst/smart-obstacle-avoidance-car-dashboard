#include "nvs_config.h"

NvsConfig nvsConfig;

NvsConfig::NvsConfig() {
  _config.stop_cm = DEFAULT_STOP_CM;
  _config.resume_cm = DEFAULT_RESUME_CM;
  _config.max_pwm = DEFAULT_MAX_PWM;
  _config.manual_max_pwm = DEFAULT_MANUAL_MAX_PWM;
  _config.pwm_left = PWM_MAJU_KIRI;
  _config.pwm_right = PWM_MAJU_KANAN;
  _config.cfg_ver = 1;
}

void NvsConfig::init() {
  _prefs.begin("smartcar", false);
  load();
}

void NvsConfig::load() {
  _config.stop_cm = _prefs.getUChar("stop_cm", DEFAULT_STOP_CM);
  _config.resume_cm = _prefs.getUChar("resume_cm", DEFAULT_RESUME_CM);
  _config.max_pwm = _prefs.getUChar("max_pwm", DEFAULT_MAX_PWM);
  _config.manual_max_pwm = _prefs.getUChar("man_max_pwm", DEFAULT_MANUAL_MAX_PWM);
  _config.pwm_left = _prefs.getUChar("pwm_left", PWM_MAJU_KIRI);
  _config.pwm_right = _prefs.getUChar("pwm_right", PWM_MAJU_KANAN);
  _config.cfg_ver = _prefs.getUInt("cfg_ver", 1);

  // Jika data di NVS tidak valid, kembalikan ke default
  if (!validate(_config.stop_cm, _config.resume_cm, _config.max_pwm, _config.manual_max_pwm)) {
    _config.stop_cm = DEFAULT_STOP_CM;
    _config.resume_cm = DEFAULT_RESUME_CM;
    _config.max_pwm = DEFAULT_MAX_PWM;
    _config.manual_max_pwm = DEFAULT_MANUAL_MAX_PWM;
    _config.pwm_left = PWM_MAJU_KIRI;
    _config.pwm_right = PWM_MAJU_KANAN;
    _config.cfg_ver = 1;
  }
}

bool NvsConfig::validate(uint8_t stop_cm, uint8_t resume_cm, uint8_t max_pwm, uint8_t manual_max_pwm) {
  if (stop_cm < 15 || stop_cm > 100) return false;
  if (resume_cm < (stop_cm + 3) || resume_cm > 150) return false;
  if (max_pwm < 80 || max_pwm > 255) return false;
  if (manual_max_pwm < 80 || manual_max_pwm > 180 || manual_max_pwm > max_pwm) return false;
  return true;
}

bool NvsConfig::updateConfig(uint8_t stop_cm, uint8_t resume_cm, uint8_t max_pwm, uint8_t manual_max_pwm, uint8_t pwm_left, uint8_t pwm_right, uint32_t ver) {
  if (!validate(stop_cm, resume_cm, max_pwm, manual_max_pwm)) {
    return false;
  }

  _config.stop_cm = stop_cm;
  _config.resume_cm = resume_cm;
  _config.max_pwm = max_pwm;
  _config.manual_max_pwm = manual_max_pwm;
  _config.pwm_left = pwm_left;
  _config.pwm_right = pwm_right;
  _config.cfg_ver = ver;

  _prefs.putUChar("stop_cm", stop_cm);
  _prefs.putUChar("resume_cm", resume_cm);
  _prefs.putUChar("max_pwm", max_pwm);
  _prefs.putUChar("man_max_pwm", manual_max_pwm);
  _prefs.putUChar("pwm_left", pwm_left);
  _prefs.putUChar("pwm_right", pwm_right);
  _prefs.putUInt("cfg_ver", ver);

  return true;
}
