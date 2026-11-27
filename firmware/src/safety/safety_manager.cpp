#include "safety_manager.h"
#include "hal/motor_controller.h"

SafetyManager safety;

volatile bool SafetyManager::_stopButtonPressed = false;
volatile unsigned long SafetyManager::_lastIsrTime = 0;

SafetyManager::SafetyManager()
    : _manualExpireTime(0), _manualWatchdogActive(false),
      _forwardBlocked(false), _lastBlockedEventTime(0) {}

void IRAM_ATTR SafetyManager::onStopButtonIsr() {
  unsigned long now = millis();
  // Software debouncing 200 ms
  if (now - _lastIsrTime > 200) {
    _lastIsrTime = now;
    _stopButtonPressed = true;
    // Matikan motor secara langsung pada level hardware
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, LOW);
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, LOW);
  }
}

void SafetyManager::init() {
  pinMode(PIN_STOP_BTN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_STOP_BTN), SafetyManager::onStopButtonIsr, FALLING);
}

void SafetyManager::loop() {
  // Loop logic jika diperlukan
}

bool SafetyManager::checkAndClearStopButtonPressed() {
  if (_stopButtonPressed) {
    _stopButtonPressed = false;
    return true;
  }
  return false;
}

void SafetyManager::armManualWatchdog(int ttl_ms) {
  ttl_ms = constrain(ttl_ms, 100, 500);
  _manualExpireTime = millis() + ttl_ms;
  _manualWatchdogActive = true;
}

bool SafetyManager::isManualWatchdogExpired() const {
  if (!_manualWatchdogActive) return false;
  return millis() > _manualExpireTime;
}

bool SafetyManager::canDriveForward(int distFront, bool isFrontValid, int stopCm, int resumeCm) {
  // Jika sensor invalid atau jarak kurang dari batas berhenti -> BLOKIR
  if (!isFrontValid || distFront <= stopCm) {
    _forwardBlocked = true;
    return false;
  }

  // Jika sebelumnya diblokir, butuh jarak > resumeCm (hysteresis) untuk boleh maju lagi
  if (_forwardBlocked) {
    if (distFront > resumeCm) {
      _forwardBlocked = false;
      return true;
    } else {
      return false;
    }
  }

  return true;
}
