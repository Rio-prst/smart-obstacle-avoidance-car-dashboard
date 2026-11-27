#pragma once

#include <Arduino.h>
#include "pins.h"
#include "config.h"

enum SeinArah {
  SEIN_MATI = 0,
  SEIN_KIRI,
  SEIN_KANAN
};

class Indicator {
public:
  Indicator();

  void init();
  void setSein(int arah);
  void updateSein();

  void setAlarm(bool aktif);
  void updateBuzzer();

  bool isAlarmActive() const { return _alarm; }
  int getSein() const { return _sein; }

private:
  int _sein;
  bool _ledNyala;
  unsigned long _waktuKedip;

  bool _alarm;
  bool _buzzerNyala;
  unsigned long _waktuBuzzer;

  void tulisSein();
  void tulisBuzzer(bool nyala);
};

extern Indicator indicator;
