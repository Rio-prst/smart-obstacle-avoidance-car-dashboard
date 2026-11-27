#pragma once

// =============================================================================
// SECRETS TEMPLATE - SALIN KE secrets.h DAN ISI KREDENSIAL ASLI ANDA
// =============================================================================

// --- Wi-Fi Credentials (2.4 GHz) ---
#define WIFI_SSID             "NAMA_WIFI_2_4GHZ"
#define WIFI_PASSWORD         "PASSWORD_WIFI"

// --- EMQX Cloud Broker Settings ---
#define MQTT_HOST             "your-cluster.emqxsl.com"
#define MQTT_PORT             8883
#define MQTT_USE_TLS          true

// --- MQTT Client Credentials ---
#define MQTT_CLIENT_ID        "car01"
#define MQTT_USERNAME         "username_emqx"
#define MQTT_PASSWORD         "password_emqx"

#define MQTT_TLS_VERIFY_CERT  false
