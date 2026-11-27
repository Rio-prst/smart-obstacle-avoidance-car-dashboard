#pragma once

// =============================================================================
// SECRETS CONFIGURATION TEMPLATE - SALIN KE secrets.h DAN ISI KREDENSIAL ANDA
// =============================================================================

// --- Wi-Fi Credentials ---
#define WIFI_SSID         "NAMA_WIFI_ATAU_HOTSPOT"
#define WIFI_PASSWORD     "PASSWORD_WIFI_ANDA"

// --- EMQX Broker Settings ---
#define MQTT_HOST         "x1234567.emqx.cloud" // Dapatkan dari EMQX Cloud console / broker.emqx.io
#define MQTT_PORT         8883                  // 8883 (TLS) atau 1883 (TCP)
#define MQTT_USE_TLS      true                  // true untuk port 8883, false untuk 1883

// --- MQTT Client Credentials ---
#define MQTT_CLIENT_ID    "car01"
#define MQTT_USERNAME     "car01"               // Dibuat di menu Authentication EMQX
#define MQTT_PASSWORD     "password_mobil_anda"

// Mode verifikasi sertifikat TLS:
// false = Gunakan setInsecure() (praktis, tetap terenkripsi TLS 8883 tanpa perlu input sertifikat CA)
// true  = Verifikasi rantai CA ketat
#define MQTT_TLS_VERIFY_CERT false
