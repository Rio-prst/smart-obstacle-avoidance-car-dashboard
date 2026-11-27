#include "wifi_manager.h"
#include "pins.h"

WifiManager wifiManager;

WifiManager::WifiManager()
    : _lastReconnectAttempt(0), _connecting(false) {}

void WifiManager::init() {
  WiFi.mode(WIFI_STA);
  tryConnect();
}

void WifiManager::tryConnect() {
  Serial.print("[WiFi] Menyambung ke SSID: ");
  Serial.println(WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  _lastReconnectAttempt = millis();
  _connecting = true;
}

void WifiManager::loop() {
  if (WiFi.status() == WL_CONNECTED) {
    if (_connecting) {
      Serial.print("[WiFi] Tersambung! IP: ");
      Serial.println(WiFi.localIP());
      digitalWrite(PIN_LED_STATUS, HIGH);
      _connecting = false;
    }
  } else {
    digitalWrite(PIN_LED_STATUS, LOW);
    unsigned long now = millis();
    // Non-blocking reconnect: coba setiap 5 detik
    if (now - _lastReconnectAttempt > 5000) {
      Serial.println("[WiFi] Terputus. Mencoba rekoneksi...");
      tryConnect();
    }
  }
}

bool WifiManager::isConnected() const {
  return WiFi.status() == WL_CONNECTED;
}

int WifiManager::getRssi() const {
  if (!isConnected()) return -100;
  return WiFi.RSSI();
}
