#include "ultrasonic_array.h"

UltrasonicArray sonar;

UltrasonicArray::UltrasonicArray()
    : _nextSensor(0), _lastPing(0) {
  _sensor[0] = {"DEPAN", TRIG_DEPAN, ECHO_DEPAN, -1, 0, 0, SENSOR_BELUM_BACA, 0, 0};
  _sensor[1] = {"KIRI", TRIG_KIRI, ECHO_KIRI, -1, 0, 0, SENSOR_NONAKTIF, 0, 0};
  _sensor[2] = {"KANAN", TRIG_KANAN, ECHO_KANAN, -1, 0, 0, SENSOR_NONAKTIF, 0, 0};
}

void UltrasonicArray::resetSensor(int index, int status) {
  SensorReading& s = _sensor[index];
  s.jarak = -1;
  s.pulsaUs = 0;
  s.tungguNaikUs = 0;
  s.status = status;
}

void UltrasonicArray::init() {
  for (int i = 0; i < 3; i++) {
    pinMode(_sensor[i].trig, OUTPUT);
    pinMode(_sensor[i].echo, INPUT);
    digitalWrite(_sensor[i].trig, LOW);
  }

  _nextSensor = 0;
  _lastPing = 0;
}

void UltrasonicArray::update() {
  if (millis() - _lastPing < JEDA_PING_MS) {
    return;
  }

  bacaSensor(_nextSensor);
  _nextSensor = (_nextSensor + 1) % 3;
}

void UltrasonicArray::bacaSensor(int index) {
  if (index < 0 || index > 2) {
    return;
  }

  SensorReading& s = _sensor[index];

  s.jarak = -1;
  s.pulsaUs = 0;
  s.tungguNaikUs = 0;
  s.jumlahBaca++;

  digitalWrite(s.trig, LOW);
  delayMicroseconds(3);

  // Jangan ping jika ECHO sudah HIGH (sisa pulsa / wiring bermasalah)
  if (digitalRead(s.echo) == HIGH) {
    s.status = SENSOR_ECHO_AWAL_HIGH;
    s.waktuBaca = millis();
    _lastPing = millis();
    return;
  }

  digitalWrite(s.trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(s.trig, LOW);

  // Tunggu ECHO menjadi HIGH
  unsigned long awalTunggu = micros();
  while (digitalRead(s.echo) == LOW) {
    if (micros() - awalTunggu >= TIMEOUT_ECHO_US) {
      s.status = SENSOR_ECHO_TIDAK_NAIK;
      s.waktuBaca = millis();
      _lastPing = millis();
      return;
    }
  }

  s.tungguNaikUs = micros() - awalTunggu;

  // Ukur durasi ECHO HIGH
  unsigned long awalHigh = micros();
  while (digitalRead(s.echo) == HIGH) {
    if (micros() - awalHigh >= TIMEOUT_ECHO_US) {
      s.pulsaUs = micros() - awalHigh;
      s.status = SENSOR_ECHO_TIDAK_TURUN;
      s.waktuBaca = millis();
      _lastPing = millis();
      return;
    }
  }

  s.pulsaUs = micros() - awalHigh;
  s.jarak = s.pulsaUs * 0.0343f / 2.0f;

  if (s.jarak >= 2.0f && s.jarak <= 400.0f) {
    s.status = SENSOR_OK;
  } else {
    s.status = SENSOR_JARAK_TIDAK_VALID;
    s.jarak = -1;
  }

  s.waktuBaca = millis();
  _lastPing = millis();
}

int UltrasonicArray::bacaJarak(int trigPin, int echoPin) {
  int index = -1;

  if (trigPin == TRIG_DEPAN && echoPin == ECHO_DEPAN) {
    index = 0;
  } else if (trigPin == TRIG_KIRI && echoPin == ECHO_KIRI) {
    index = 1;
  } else if (trigPin == TRIG_KANAN && echoPin == ECHO_KANAN) {
    index = 2;
  }

  if (index < 0) {
    return -1;
  }

  bacaSensor(index);
  return (int)_sensor[index].jarak;
}

bool UltrasonicArray::sensorValid(int index) const {
  if (index < 0 || index > 2) {
    return false;
  }

  const SensorReading& s = _sensor[index];
  return s.jumlahBaca > 0 &&
         s.status == SENSOR_OK &&
         millis() - s.waktuBaca <= SENSOR_MAX_AGE_MS;
}

const char* UltrasonicArray::namaStatus(int status) const {
  switch (status) {
    case SENSOR_BELUM_BACA:
      return "BELUM DIBACA";
    case SENSOR_NONAKTIF:
      return "NONAKTIF";
    case SENSOR_OK:
      return "OK";
    case SENSOR_ECHO_AWAL_HIGH:
      return "ECHO HIGH SEBELUM TRIG";
    case SENSOR_ECHO_TIDAK_NAIK:
      return "ECHO TIDAK NAIK";
    case SENSOR_ECHO_TIDAK_TURUN:
      return "ECHO TIDAK TURUN";
    default:
      return "JARAK TIDAK VALID";
  }
}

void UltrasonicArray::tampilJarak(int depan) {
  Serial.println("-------------------------");
  Serial.print("Jarak Depan: ");
  if (depan != -1) {
    Serial.print(depan);
    Serial.println(" cm");
  } else {
    Serial.println("INVALID");
  }
}

void UltrasonicArray::tampilJarak(int depan, int /*kiri*/, int /*kanan*/) {
  tampilJarak(depan);
}

void UltrasonicArray::readAll(int& depan, int& kiri, int& kanan) {
  bacaSensor(0);
  bacaSensor(1);
  bacaSensor(2);

  depan = (int)_sensor[0].jarak;
  kiri = (int)_sensor[1].jarak;
  kanan = (int)_sensor[2].jarak;
}
