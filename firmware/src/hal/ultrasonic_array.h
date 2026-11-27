#pragma once

#include <Arduino.h>
#include "pins.h"
#include "config.h"

enum SensorStatus {
  SENSOR_BELUM_BACA = 0,
  SENSOR_NONAKTIF,
  SENSOR_OK,
  SENSOR_ECHO_AWAL_HIGH,
  SENSOR_ECHO_TIDAK_NAIK,
  SENSOR_ECHO_TIDAK_TURUN,
  SENSOR_JARAK_TIDAK_VALID
};

struct SensorReading {
  const char* nama;
  uint8_t trig;
  uint8_t echo;
  float jarak;
  unsigned long pulsaUs;
  unsigned long tungguNaikUs;
  int status;
  unsigned long jumlahBaca;
  unsigned long waktuBaca;
};

class UltrasonicArray {
public:
  UltrasonicArray();

  void init();
  void update();
  void bacaSensor(int index);

  int bacaJarak(int trigPin = TRIG_SENSOR, int echoPin = ECHO_SENSOR);
  void tampilJarak(int depan);
  void tampilJarak(int depan, int kiri, int kanan);
  void readAll(int& depan, int& kiri, int& kanan);

  const SensorReading& getSensor(int index) const { return _sensor[index]; }
  bool sensorValid(int index) const;
  const char* namaStatus(int status) const;

  int getLatestDepan() const { return (int)_sensor[0].jarak; }
  int getLatestKiri() const { return (int)_sensor[1].jarak; }
  int getLatestKanan() const { return (int)_sensor[2].jarak; }
  bool isDepanValid() const { return sensorValid(0); }
  bool isKiriValid() const { return sensorValid(1); }
  bool isKananValid() const { return sensorValid(2); }

private:
  SensorReading _sensor[3];
  uint8_t _nextSensor;
  unsigned long _lastPing;

  void resetSensor(int index, int status);
};

extern UltrasonicArray sonar;
