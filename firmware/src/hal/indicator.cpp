#include "indicator.h"

Indicator indicator;

Indicator::Indicator()
    : _sein(SEIN_MATI), _ledNyala(false), _waktuKedip(0),
      _alarm(false), _buzzerNyala(false), _waktuBuzzer(0) {}

void Indicator::init() {
  pinMode(LED_KIRI, OUTPUT);
  pinMode(LED_KANAN, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  _sein = SEIN_MATI;
  _ledNyala = false;
  _alarm = false;
  _buzzerNyala = false;

  tulisSein();
  tulisBuzzer(false);
}

void Indicator::tulisSein() {
  digitalWrite(LED_KIRI,
               (_sein == SEIN_KIRI && _ledNyala) ? HIGH : LOW);
  digitalWrite(LED_KANAN,
               (_sein == SEIN_KANAN && _ledNyala) ? HIGH : LOW);
}

void Indicator::setSein(int arah) {
  if (_sein == arah) {
    return;
  }

  _sein = arah;
  _ledNyala = (arah != SEIN_MATI);
  _waktuKedip = millis();

  tulisSein();
}

void Indicator::updateSein() {
  if (_sein == SEIN_MATI) {
    return;
  }

  if (millis() - _waktuKedip >= JEDA_KEDIP_MS) {
    _waktuKedip = millis();
    _ledNyala = !_ledNyala;
    tulisSein();
  }
}

void Indicator::tulisBuzzer(bool nyala) {
  digitalWrite(BUZZER,
               (nyala == BUZZER_ACTIVE_HIGH) ? HIGH : LOW);
}

void Indicator::setAlarm(bool aktif) {
  if (_alarm == aktif) {
    return;
  }

  _alarm = aktif;
  _buzzerNyala = aktif;
  _waktuBuzzer = millis();

  tulisBuzzer(_buzzerNyala);
}

void Indicator::updateBuzzer() {
  if (!_alarm) {
    return;
  }

  unsigned long interval = _buzzerNyala ? BUZZER_ON_MS : BUZZER_OFF_MS;

  if (millis() - _waktuBuzzer >= interval) {
    _waktuBuzzer = millis();
    _buzzerNyala = !_buzzerNyala;
    tulisBuzzer(_buzzerNyala);
  }
}
