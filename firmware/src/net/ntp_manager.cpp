#include "ntp_manager.h"

NtpManager ntpManager;

NtpManager::NtpManager() : _synced(false), _lastCheck(0) {}

void NtpManager::init() {
  // Sync dengan server NTP pool.ntp.org (UTC, tanpa offset)
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
}

void NtpManager::loop() {
  unsigned long now = millis();
  if (!_synced && (now - _lastCheck > 2000)) {
    _lastCheck = now;
    time_t rawtime = time(nullptr);
    if (rawtime > 1700000000) { // Valid timestamp setelah akhir 2023
      _synced = true;
      Serial.print("[NTP] Waktu UTC tersinkronisasi: ");
      Serial.println((uint32_t)rawtime);
    }
  }
}

bool NtpManager::isSynced() const {
  return _synced;
}

uint32_t NtpManager::getEpoch() const {
  time_t rawtime = time(nullptr);
  if (rawtime < 1700000000) {
    return 0; // Mengirim 0 jika belum tersinkronisasi
  }
  return (uint32_t)rawtime;
}
