#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include "secrets.h"

class WifiManager {
public:
  WifiManager();

  void init();
  void loop();
  bool isConnected() const;
  int getRssi() const;

private:
  unsigned long _lastReconnectAttempt;
  bool _connecting;
  void tryConnect();
};

extern WifiManager wifiManager;
