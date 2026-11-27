#pragma once

#include <Arduino.h>
#include "pins.h"
#include "types.h"

class SafetyManager {
public:
  SafetyManager();

  void init();
  void loop();

  // Watchdog manual
  void armManualWatchdog(int ttl_ms);
  bool isManualWatchdogExpired() const;

  // Obstacle blocker
  bool canDriveForward(int distFront, bool isFrontValid, int stopCm, int resumeCm);

  // Stop button handling
  bool checkAndClearStopButtonPressed();
  static void IRAM_ATTR onStopButtonIsr();

private:
  static volatile bool _stopButtonPressed;
  static volatile unsigned long _lastIsrTime;

  unsigned long _manualExpireTime;
  bool _manualWatchdogActive;

  bool _forwardBlocked;
  unsigned long _lastBlockedEventTime;
};

extern SafetyManager safety;
