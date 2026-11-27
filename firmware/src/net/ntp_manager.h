#pragma once

#include <Arduino.h>
#include <time.h>

class NtpManager {
public:
  NtpManager();

  void init();
  void loop();
  bool isSynced() const;
  uint32_t getEpoch() const;

private:
  bool _synced;
  unsigned long _lastCheck;
};

extern NtpManager ntpManager;
