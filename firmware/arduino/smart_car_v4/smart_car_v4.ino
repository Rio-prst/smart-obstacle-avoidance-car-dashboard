#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <time.h>

// =====================================================
// KONFIGURASI WI-FI & EMQX CLOUD
// =====================================================
#include "secrets.h"

// =====================================================
// SMART OBSTACLE-AVOIDANCE CAR V4
// ESP32 + L298N + 3 HC-SR04
// 2 LED SEIN + 1 BUZZER
// AUTONOMOUS + EMQX CLOUD (TLS 8883) + STOP/AUTO CMD
// =====================================================

#define FIRMWARE_VERSION "4.0.0-arduino"

// ==========================================
// 1. PIN MOTOR L298N
// ==========================================

// Motor kiri
#define ENA 25
#define IN1 26
#define IN2 27

// Motor kanan
#define IN3 14
#define IN4 32
#define ENB 33

// ==========================================
// 2. PIN SENSOR ULTRASONIC
// ==========================================

// Depan
#define TRIG_DEPAN 18
#define ECHO_DEPAN 34

// Kiri
#define TRIG_KIRI 19
#define ECHO_KIRI 35

// Kanan
#define TRIG_KANAN 23
#define ECHO_KANAN 39

// ==========================================
// 3. PIN LED DAN BUZZER
// ==========================================

#define LED_SEN_KIRI 21
#define LED_SEN_KANAN 22
#define BUZZER_PIN 13

// ==========================================
// 4. PENGATURAN
// ==========================================

const bool TES_SENSOR_SAJA = false;

const bool BALIK_MOTOR_KIRI = false;
const bool BALIK_MOTOR_KANAN = false;

// Buzzer aktif-HIGH
// Jika modul aktif-LOW, ubah ke false
const bool BUZZER_ACTIVE_HIGH = true;

// Batas jarak
const float MULAI_PELAN_CM = 25.0;
const float BATAS_BERHENTI_CM = 18.0;
const float SAMPING_AMAN_CM = 20.0;

// ==========================================
// ATUR KECEPATAN MOTOR KIRI DAN KANAN DI SINI
// Nilai PWM 0-255. Kiri dan kanan dapat
// dikalibrasi secara terpisah untuk setiap
// gerakan, TANPA mengubah logika sensor.
// ==========================================

// Maju normal: nilai lama 215 kiri / 235 kanan
const int PWM_MAJU_KIRI = 195;
const int PWM_MAJU_KANAN = 235;

// Maju pelan: nilai lama 195 kiri / 215 kanan
const int PWM_PELAN_KIRI = 195;
const int PWM_PELAN_KANAN = 225;

// Mundur: nilai lama 225 kiri / 245 kanan
const int PWM_MUNDUR_KIRI = 225;
const int PWM_MUNDUR_KANAN = 245;

// Belok: kedua motor tetap PWM 225
const int PWM_BELOK_KIRI = 225;
const int PWM_BELOK_KANAN = 225;

// Durasi mundur (estimasi target 15 cm)
const unsigned long DURASI_MUNDUR_MS = 650;

// Durasi belok
const unsigned long DURASI_BELOK_MS = 470;

// Jeda pergerakan
const unsigned long JEDA_SEBELUM_MUNDUR_MS = 200;
const unsigned long JEDA_SETELAH_MUNDUR_MS = 250;
const unsigned long JEDA_SEN_SEBELUM_BELOK_MS = 350;
const unsigned long JEDA_SETELAH_BELOK_MS = 250;
const unsigned long TUNGGU_SAMPING_MS = 800;

// Ultrasonic
const unsigned long JEDA_PING_MS = 70;
const unsigned long TIMEOUT_ECHO_US = 25000;

// Serial Monitor & Telemetri MQTT
const unsigned long INTERVAL_LOG_MS = 1000;
const unsigned long INTERVAL_RECONNECT_MS = 5000;

// Sein: 300 ms ON, 300 ms OFF
const unsigned long JEDA_KEDIP_MS = 300;

// Buzzer: 150 ms ON, 450 ms OFF
const unsigned long BUZZER_ON_MS = 150;
const unsigned long BUZZER_OFF_MS = 450;

// ==========================================
// 5. STATUS DAN DATA SENSOR
// ==========================================

enum StatusSensor {
  BELUM_BACA,
  NONAKTIF,
  SENSOR_OK,
  ECHO_AWAL_HIGH,
  ECHO_TIDAK_NAIK,
  ECHO_TIDAK_TURUN,
  JARAK_TIDAK_VALID
};

struct Sensor {
  const char* nama;
  uint8_t trig;
  uint8_t echo;
  float jarak;
  unsigned long pulsaUs;
  unsigned long tungguNaikUs;
  int status;
  unsigned long jumlahBaca;
};

Sensor sensor[3] = {
  {
    "DEPAN", TRIG_DEPAN, ECHO_DEPAN,
    -1, 0, 0, BELUM_BACA, 0
  },
  {
    "KIRI", TRIG_KIRI, ECHO_KIRI,
    -1, 0, 0, NONAKTIF, 0
  },
  {
    "KANAN", TRIG_KANAN, ECHO_KANAN,
    -1, 0, 0, NONAKTIF, 0
  }
};

unsigned long pingTerakhir = 0;
unsigned long logTerakhir = 0;

// ==========================================
// 6. STATUS MOTOR
// ==========================================

enum Gerak {
  DIAM,
  MAJU,
  MUNDUR,
  KIRI,
  KANAN
};

int gerakSekarang = DIAM;

int pwmKiriAktif = 0;
int pwmKananAktif = 0;

// ==========================================
// 7. STATUS AUTONOMOUS
// ==========================================

enum Tahap {
  CEK_DEPAN,
  TUNGGU_SEBELUM_MUNDUR,
  SEDANG_MUNDUR,
  TUNGGU_SETELAH_MUNDUR,
  SCAN_KIRI,
  SCAN_KANAN,
  PILIH_ARAH,
  SIAP_BELOK,
  SEDANG_BELOK,
  TUNGGU_SETELAH_BELOK,
  SISI_BUNTU
};

int tahap = CEK_DEPAN;
int arahBelok = DIAM;
bool autoAktif = true;
bool modeManual = false;

unsigned long mulaiTahap = 0;
unsigned long avoidCount = 0;

// Status kendali MANUAL
int lastDriveSid = 0;
int lastDriveSeq = 0;
unsigned long manualExpireMs = 0;
bool manualWatchdogAktif = false;
bool manualDepanTerblokir = false;
unsigned long manualBlockedEventTerakhir = 0;

// ==========================================
// 8. JARINGAN WI-FI, NTP & EMQX CLOUD
// ==========================================

WiFiClientSecure tlsClient;
WiFiClient tcpClient;
PubSubClient mqttClient;

unsigned long wifiCobaTerakhir = 0;
unsigned long mqttCobaTerakhir = 0;
unsigned long telemetrySeq = 1;
unsigned long eventSeq = 1;
bool wifiPernahTersambung = false;

uint32_t getEpochUtc() {
  time_t now = time(nullptr);
  if (now < 1700000000) {
    return 0;
  }
  return (uint32_t)now;
}

const char* modeUntukDashboard() {
  return modeManual ? "MANUAL" : "AUTO";
}

const char* stateUntukDashboard() {
  if (modeManual) {
    if (gerakSekarang == MAJU) return "MAJU";
    if (gerakSekarang == KIRI || gerakSekarang == KANAN) return "BELOK";
    return "STOP";
  }

  if (!autoAktif) {
    return "STOP";
  }

  switch (tahap) {
    case SCAN_KIRI:
    case SCAN_KANAN:
    case PILIH_ARAH:
    case SISI_BUNTU:
      return "PINDAI";

    case SIAP_BELOK:
    case SEDANG_BELOK:
    case TUNGGU_SETELAH_BELOK:
      return "BELOK";

    default:
      return (gerakSekarang == MAJU) ? "MAJU" : "STOP";
  }
}

void publishStatusOnline() {
  if (!mqttClient.connected()) return;

  char topic[64];
  snprintf(topic, sizeof(topic), "car/%s/status", MQTT_CLIENT_ID);

  JsonDocument doc;
  doc["online"] = true;
  doc["fw"] = FIRMWARE_VERSION;
  doc["boot_ts"] = getEpochUtc();

  char buf[128];
  serializeJson(doc, buf, sizeof(buf));
  mqttClient.publish(topic, buf, true);
}

void publishEvent(const char* type) {
  if (!mqttClient.connected()) return;

  char topic[64];
  snprintf(topic, sizeof(topic), "car/%s/event", MQTT_CLIENT_ID);

  JsonDocument doc;
  doc["seq"] = eventSeq++;
  doc["ts"] = getEpochUtc();
  doc["mode"] = modeUntukDashboard();
  doc["type"] = type;
  doc["detail"].to<JsonObject>();

  char buf[256];
  serializeJson(doc, buf, sizeof(buf));
  mqttClient.publish(topic, buf, false);
}

void publishCmdAck(int seq, bool ok, const char* reason) {
  if (!mqttClient.connected()) return;

  char topic[64];
  snprintf(topic, sizeof(topic), "car/%s/cmd/ack", MQTT_CLIENT_ID);

  JsonDocument doc;
  doc["seq"] = seq;
  doc["ok"] = ok;
  if (!ok && reason != nullptr) {
    doc["reason"] = reason;
  } else {
    doc["reason"] = nullptr;
  }
  doc["ts"] = getEpochUtc();

  char buf[128];
  serializeJson(doc, buf, sizeof(buf));
  mqttClient.publish(topic, buf, false);
}

void publishPong(int seq, int64_t t) {
  if (!mqttClient.connected()) return;

  char topic[64];
  snprintf(topic, sizeof(topic), "car/%s/pong", MQTT_CLIENT_ID);

  JsonDocument doc;
  doc["seq"] = seq;
  doc["t"] = t;

  char buf[128];
  serializeJson(doc, buf, sizeof(buf));
  mqttClient.publish(topic, buf, false);
}

void publishTelemetry() {
  if (!mqttClient.connected()) return;

  char topic[64];
  snprintf(topic, sizeof(topic), "car/%s/telemetry", MQTT_CLIENT_ID);

  bool depanValid =
    sensor[0].status == SENSOR_OK &&
    sensor[0].jarak >= 2.0f &&
    sensor[0].jarak <= 400.0f;

  bool kiriValid =
    sensor[1].status == SENSOR_OK &&
    sensor[1].jarak >= 2.0f &&
    sensor[1].jarak <= 400.0f;

  bool kananValid =
    sensor[2].status == SENSOR_OK &&
    sensor[2].jarak >= 2.0f &&
    sensor[2].jarak <= 400.0f;

  JsonDocument doc;
  doc["seq"] = telemetrySeq++;
  doc["ts"] = getEpochUtc();
  doc["mode"] = modeUntukDashboard();

  if (depanValid) doc["dist_cm"] = sensor[0].jarak;
  else doc["dist_cm"] = nullptr;
  doc["valid"] = depanValid;

  if (kiriValid) doc["left_cm"] = sensor[1].jarak;
  else doc["left_cm"] = nullptr;
  doc["left_valid"] = kiriValid;

  if (kananValid) doc["right_cm"] = sensor[2].jarak;
  else doc["right_cm"] = nullptr;
  doc["right_valid"] = kananValid;

  doc["state"] = stateUntukDashboard();
  doc["pwm"] = max(pwmKiriAktif, pwmKananAktif);
  doc["pwm_left"] = pwmKiriAktif;
  doc["pwm_right"] = pwmKananAktif;
  doc["avoid_count"] = avoidCount;
  doc["rssi"] = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : -100;

  char buf[512];
  serializeJson(doc, buf, sizeof(buf));
  mqttClient.publish(topic, buf, false);
}

// ==========================================
// 9. PENGATURAN LAMPU SEIN
// ==========================================

int sinyalArah = DIAM;

bool faseLedNyala = false;

unsigned long waktuKedip = 0;

void tulisLampuSen() {

  digitalWrite(
    LED_SEN_KIRI,
    (sinyalArah == KIRI && faseLedNyala)
      ? HIGH : LOW
  );

  digitalWrite(
    LED_SEN_KANAN,
    (sinyalArah == KANAN && faseLedNyala)
      ? HIGH : LOW
  );
}

void setSen(int arah) {

  if (sinyalArah == arah) {
    return;
  }

  sinyalArah = arah;

  // LED langsung menyala ketika arah dipilih
  faseLedNyala = (arah != DIAM);

  waktuKedip = millis();

  tulisLampuSen();
}

void updateSen() {

  if (sinyalArah == DIAM) {
    return;
  }

  if (millis() - waktuKedip >= JEDA_KEDIP_MS) {

    waktuKedip = millis();

    faseLedNyala = !faseLedNyala;

    tulisLampuSen();
  }
}

// ==========================================
// 10. PENGATURAN BUZZER
// ==========================================

bool peringatanAktif = false;
bool faseBuzzerNyala = false;

unsigned long waktuBuzzer = 0;

void tulisBuzzer(bool nyala) {

  digitalWrite(
    BUZZER_PIN,
    (nyala == BUZZER_ACTIVE_HIGH)
      ? HIGH : LOW
  );
}

// Mengaktifkan / menonaktifkan peringatan
void setPeringatan(bool aktif) {

  if (peringatanAktif == aktif) {
    return;
  }

  peringatanAktif = aktif;

  // Langsung bunyi saat obstacle terdeteksi
  faseBuzzerNyala = aktif;

  waktuBuzzer = millis();

  tulisBuzzer(faseBuzzerNyala);
}

// Membuat buzzer berbunyi putus-putus
void updateBuzzer() {

  if (!peringatanAktif) {
    return;
  }

  unsigned long durasiFase =
    faseBuzzerNyala
      ? BUZZER_ON_MS
      : BUZZER_OFF_MS;

  if (millis() - waktuBuzzer >= durasiFase) {

    waktuBuzzer = millis();

    faseBuzzerNyala = !faseBuzzerNyala;

    tulisBuzzer(faseBuzzerNyala);
  }
}

// ==========================================
// 11. STATUS SENSOR
// ==========================================

const char* namaStatusSensor(int status) {

  switch (status) {

    case BELUM_BACA:
      return "BELUM DIBACA";

    case NONAKTIF:
      return "NONAKTIF";

    case SENSOR_OK:
      return "OK";

    case ECHO_AWAL_HIGH:
      return "ECHO HIGH SEBELUM TRIG";

    case ECHO_TIDAK_NAIK:
      return "ECHO TIDAK NAIK";

    case ECHO_TIDAK_TURUN:
      return "ECHO TIDAK TURUN";

    case JARAK_TIDAK_VALID:
      return "JARAK TIDAK VALID";
  }

  return "UNKNOWN";
}

// ==========================================
// 12. WAKTU PING
// ==========================================

bool bolehPing() {

  return millis() - pingTerakhir >=
         JEDA_PING_MS;
}

// ==========================================
// 13. MEMBACA SENSOR ULTRASONIC
// ==========================================

void bacaSensor(int index) {

  Sensor &s = sensor[index];

  s.jarak = -1;
  s.pulsaUs = 0;
  s.tungguNaikUs = 0;

  s.jumlahBaca++;

  digitalWrite(s.trig, LOW);
  delayMicroseconds(3);

  // Pemeriksaan ECHO sebelum TRIG
  if (digitalRead(s.echo) == HIGH) {

    s.status = ECHO_AWAL_HIGH;

    pingTerakhir = millis();
    return;
  }

  // Kirim pulsa TRIG
  digitalWrite(s.trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(s.trig, LOW);

  // Tunggu ECHO menjadi HIGH
  unsigned long awalTunggu = micros();

  while (digitalRead(s.echo) == LOW) {

    if (micros() - awalTunggu >=
        TIMEOUT_ECHO_US) {

      s.status = ECHO_TIDAK_NAIK;

      pingTerakhir = millis();
      return;
    }
  }

  s.tungguNaikUs = micros() - awalTunggu;

  // Ukur durasi ECHO HIGH
  unsigned long awalHigh = micros();

  while (digitalRead(s.echo) == HIGH) {

    if (micros() - awalHigh >=
        TIMEOUT_ECHO_US) {

      s.pulsaUs = micros() - awalHigh;

      s.status = ECHO_TIDAK_TURUN;

      pingTerakhir = millis();
      return;
    }
  }

  s.pulsaUs = micros() - awalHigh;

  // Konversi menjadi cm
  s.jarak = s.pulsaUs * 0.0343f / 2.0f;

  if (s.jarak >= 2.0f &&
      s.jarak <= 400.0f) {

    s.status = SENSOR_OK;

  } else {

    s.status = JARAK_TIDAK_VALID;
    s.jarak = -1;
  }

  pingTerakhir = millis();
}

// ==========================================
// 14. NONAKTIFKAN SENSOR SAMPING
// ==========================================

void nonaktifkanSamping() {

  for (int i = 1; i <= 2; i++) {

    digitalWrite(sensor[i].trig, LOW);

    sensor[i].jarak = -1;
    sensor[i].pulsaUs = 0;
    sensor[i].tungguNaikUs = 0;

    sensor[i].status = NONAKTIF;
  }
}

// ==========================================
// 15. KENDALI MOTOR
// ==========================================

void setMotor(int tujuan, int pwmKiri, int pwmKanan) {

  if (TES_SENSOR_SAJA) {

    tujuan = DIAM;
    pwmKiri = 0;
    pwmKanan = 0;
  }

  if (tujuan == DIAM) {
    pwmKiri = 0;
    pwmKanan = 0;
  }

  // PWM independen kiri dan kanan (0-255)
  pwmKiri = constrain(pwmKiri, 0, 255);
  pwmKanan = constrain(pwmKanan, 0, 255);

  if (gerakSekarang == tujuan &&
      pwmKiriAktif == pwmKiri &&
      pwmKananAktif == pwmKanan) {

    return;
  }

  // Matikan PWM sebelum mengganti arah
  analogWrite(ENA, 0);
  analogWrite(ENB, 0);

  int arahKiri = 0;
  int arahKanan = 0;

  switch (tujuan) {

    case MAJU:

      arahKiri = 1;
      arahKanan = 1;
      break;

    case MUNDUR:

      arahKiri = -1;
      arahKanan = -1;
      break;

    case KIRI:

      arahKiri = -1;
      arahKanan = 1;
      break;

    case KANAN:

      arahKiri = 1;
      arahKanan = -1;
      break;

    default:

      arahKiri = 0;
      arahKanan = 0;
      break;
  }

  if (BALIK_MOTOR_KIRI) {
    arahKiri = -arahKiri;
  }

  if (BALIK_MOTOR_KANAN) {
    arahKanan = -arahKanan;
  }

  digitalWrite(
    IN1, arahKiri > 0 ? HIGH : LOW
  );

  digitalWrite(
    IN2, arahKiri < 0 ? HIGH : LOW
  );

  digitalWrite(
    IN3, arahKanan > 0 ? HIGH : LOW
  );

  digitalWrite(
    IN4, arahKanan < 0 ? HIGH : LOW
  );

  delayMicroseconds(150);

  // PWM terpisah
  analogWrite(ENA, pwmKiri);
  analogWrite(ENB, pwmKanan);

  gerakSekarang = tujuan;

  pwmKiriAktif = pwmKiri;
  pwmKananAktif = pwmKanan;

  Serial.print("[MOTOR] ");

  switch (tujuan) {

    case DIAM:
      Serial.print("STOP");
      break;

    case MAJU:
      Serial.print("MAJU");
      break;

    case MUNDUR:
      Serial.print("MUNDUR");
      break;

    case KIRI:
      Serial.print("PUTAR KIRI");
      break;

    case KANAN:
      Serial.print("PUTAR KANAN");
      break;
  }

  Serial.print(" | PWM KIRI=");
  Serial.print(pwmKiri);

  Serial.print(" | PWM KANAN=");
  Serial.println(pwmKanan);
}

// ==========================================
// 16. CALLBACK & KONEKSI MQTT EMQX CLOUD
// ==========================================

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload, length);
  if (err) {
    Serial.print("[MQTT] Gagal parse JSON pada topic: ");
    Serial.println(topic);
    return;
  }

  char cmdTopic[64];
  char driveTopic[64];
  char pingTopic[64];
  snprintf(cmdTopic, sizeof(cmdTopic), "car/%s/cmd", MQTT_CLIENT_ID);
  snprintf(driveTopic, sizeof(driveTopic), "car/%s/drive", MQTT_CLIENT_ID);
  snprintf(pingTopic, sizeof(pingTopic), "car/%s/ping", MQTT_CLIENT_ID);

  if (strcmp(topic, cmdTopic) == 0) {
    int seq = doc["seq"] | 0;
    const char* cmd = doc["cmd"] | "";
    const char* mode = doc["mode"] | "";
    uint32_t exp = doc["exp"] | 0;
    uint32_t nowEpoch = getEpochUtc();

    if (strcmp(cmd, "STOP") != 0 && exp > 0 && nowEpoch > 0 && nowEpoch > exp) {
      publishCmdAck(seq, false, "EXPIRED");
      return;
    }

    if (strcmp(cmd, "STOP") == 0) {
      autoAktif = false;
      manualWatchdogAktif = false;
      tahap = CEK_DEPAN;
      setMotor(DIAM, 0, 0);
      setSen(DIAM);
      setPeringatan(false);
      publishCmdAck(seq, true, nullptr);
      publishEvent("STOP");
      Serial.println("[MQTT] Perintah STOP diterima");
    } else if (strcmp(cmd, "AUTO") == 0 || strcmp(cmd, "START") == 0) {
      if (modeManual) {
        publishCmdAck(seq, false, "WRONG_MODE");
        return;
      }
      autoAktif = true;
      tahap = CEK_DEPAN;
      publishCmdAck(seq, true, nullptr);
      publishEvent("MAJU");
      Serial.println("[MQTT] Perintah START/AUTO diterima");
    } else if (strcmp(cmd, "SET_MODE") == 0) {
      if (strcmp(mode, "MANUAL") == 0) {
        modeManual = true;
        autoAktif = false;
        manualWatchdogAktif = false;
        manualDepanTerblokir = false;
        lastDriveSid = 0;
        lastDriveSeq = 0;
        setMotor(DIAM, 0, 0);
        setSen(DIAM);
        setPeringatan(false);
        publishCmdAck(seq, true, nullptr);
        publishEvent("MODE_CHANGE");
        Serial.println("[MQTT] Mode diubah ke MANUAL");
      } else if (strcmp(mode, "AUTO") == 0) {
        modeManual = false;
        autoAktif = true;
        manualWatchdogAktif = false;
        tahap = CEK_DEPAN;
        setMotor(DIAM, 0, 0);
        setSen(DIAM);
        setPeringatan(false);
        publishCmdAck(seq, true, nullptr);
        publishEvent("MODE_CHANGE");
        Serial.println("[MQTT] Mode diubah ke AUTO");
      } else {
        publishCmdAck(seq, false, "INVALID");
      }
    } else {
      publishCmdAck(seq, false, "INVALID");
      Serial.print("[MQTT] Perintah tidak didukung: ");
      Serial.println(cmd);
    }
  } else if (strcmp(topic, driveTopic) == 0) {
    if (!modeManual) {
      return;
    }

    int sid = doc["sid"] | 0;
    int seq = doc["seq"] | 0;
    const char* dirStr = doc["dir"] | "S";
    int spd = doc["spd"] | 0;
    int ttlMs = constrain(doc["ttl_ms"] | 500, 100, 500);

    if (!(sid > lastDriveSid || (sid == lastDriveSid && seq > lastDriveSeq))) {
      return;
    }

    lastDriveSid = sid;
    lastDriveSeq = seq;

    if (strcmp(dirStr, "S") == 0 || spd <= 0) {
      manualWatchdogAktif = false;
      setMotor(DIAM, 0, 0);
      setSen(DIAM);
      setPeringatan(false);
      return;
    }

    if (strcmp(dirStr, "F") == 0) {
      bacaSensor(0);
      bool depanValid = (sensor[0].status == SENSOR_OK);
      bool bolehMaju = false;

      if (!depanValid || sensor[0].jarak <= BATAS_BERHENTI_CM) {
        manualDepanTerblokir = true;
      } else if (manualDepanTerblokir) {
        if (sensor[0].jarak > MULAI_PELAN_CM) {
          manualDepanTerblokir = false;
          bolehMaju = true;
        }
      } else {
        bolehMaju = true;
      }

      if (!bolehMaju) {
        manualWatchdogAktif = false;
        setMotor(DIAM, 0, 0);
        setSen(DIAM);
        setPeringatan(depanValid && sensor[0].jarak <= MULAI_PELAN_CM);
        if (millis() - manualBlockedEventTerakhir > 2000) {
          manualBlockedEventTerakhir = millis();
          publishEvent("MANUAL_BLOCKED");
        }
        return;
      }

      setPeringatan(sensor[0].jarak <= MULAI_PELAN_CM);
      setSen(DIAM);
      setMotor(MAJU, PWM_MAJU_KIRI, PWM_MAJU_KANAN);
      manualExpireMs = millis() + ttlMs;
      manualWatchdogAktif = true;
    } else if (strcmp(dirStr, "B") == 0) {
      setPeringatan(false);
      setSen(DIAM);
      setMotor(MUNDUR, PWM_MUNDUR_KIRI, PWM_MUNDUR_KANAN);
      manualExpireMs = millis() + ttlMs;
      manualWatchdogAktif = true;
    } else if (strcmp(dirStr, "L") == 0) {
      setPeringatan(false);
      setSen(KIRI);
      setMotor(KIRI, PWM_BELOK_KIRI, PWM_BELOK_KANAN);
      manualExpireMs = millis() + ttlMs;
      manualWatchdogAktif = true;
    } else if (strcmp(dirStr, "R") == 0) {
      setPeringatan(false);
      setSen(KANAN);
      setMotor(KANAN, PWM_BELOK_KIRI, PWM_BELOK_KANAN);
      manualExpireMs = millis() + ttlMs;
      manualWatchdogAktif = true;
    }
  } else if (strcmp(topic, pingTopic) == 0) {
    int seq = doc["seq"] | 0;
    int64_t t = doc["t"] | (int64_t)0;
    publishPong(seq, t);
  }
}

void setupNetwork() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  wifiCobaTerakhir = millis();

  configTime(0, 0, "pool.ntp.org", "time.nist.gov");

  if (MQTT_USE_TLS) {
    if (!MQTT_TLS_VERIFY_CERT) {
      tlsClient.setInsecure();
    }
    mqttClient.setClient(tlsClient);
  } else {
    mqttClient.setClient(tcpClient);
  }

  mqttClient.setServer(MQTT_HOST, MQTT_PORT);
  mqttClient.setCallback(onMqttMessage);
  mqttClient.setBufferSize(1024);
  mqttClient.setKeepAlive(30);
}

void tryConnectMqtt() {
  Serial.print("[MQTT] Menyambung ke EMQX Cloud ");
  Serial.print(MQTT_HOST);
  Serial.print(":");
  Serial.println(MQTT_PORT);

  char statusTopic[64];
  snprintf(statusTopic, sizeof(statusTopic), "car/%s/status", MQTT_CLIENT_ID);

  const char* lwtPayload = "{\"online\":false}";
  bool ok = false;

  if (strlen(MQTT_USERNAME) > 0) {
    ok = mqttClient.connect(
      MQTT_CLIENT_ID,
      MQTT_USERNAME,
      MQTT_PASSWORD,
      statusTopic,
      1,
      true,
      lwtPayload,
      true
    );
  } else {
    ok = mqttClient.connect(
      MQTT_CLIENT_ID,
      statusTopic,
      1,
      true,
      lwtPayload
    );
  }

  if (ok) {
    Serial.println("[MQTT] Tersambung ke EMQX Cloud!");
    publishStatusOnline();
    publishEvent("BOOT");

    char topicBuf[64];
    snprintf(topicBuf, sizeof(topicBuf), "car/%s/cmd", MQTT_CLIENT_ID);
    mqttClient.subscribe(topicBuf, 1);

    snprintf(topicBuf, sizeof(topicBuf), "car/%s/drive", MQTT_CLIENT_ID);
    mqttClient.subscribe(topicBuf, 0);

    snprintf(topicBuf, sizeof(topicBuf), "car/%s/ping", MQTT_CLIENT_ID);
    mqttClient.subscribe(topicBuf, 0);
  } else {
    Serial.print("[MQTT] Gagal tersambung, rc=");
    Serial.println(mqttClient.state());
  }
}

void loopNetwork() {
  unsigned long now = millis();

  if (WiFi.status() != WL_CONNECTED) {
    wifiPernahTersambung = false;
    if (now - wifiCobaTerakhir >= INTERVAL_RECONNECT_MS) {
      wifiCobaTerakhir = now;
      Serial.print("[WiFi] Menyambung ke ");
      Serial.println(WIFI_SSID);
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
    return;
  }

  if (!wifiPernahTersambung) {
    wifiPernahTersambung = true;
    Serial.print("[WiFi] Tersambung! IP: ");
    Serial.println(WiFi.localIP());
  }

  if (mqttClient.connected()) {
    mqttClient.loop();
  } else if (now - mqttCobaTerakhir >= INTERVAL_RECONNECT_MS) {
    mqttCobaTerakhir = now;
    tryConnectMqtt();
  }
}

// ==========================================
// 17. LOGIKA AUTONOMOUS
// ==========================================

void autonomous() {

  unsigned long sekarang = millis();

  switch (tahap) {

    // ======================================
    // A. CEK SENSOR DEPAN
    // ======================================

    case CEK_DEPAN: {

      if (!bolehPing()) {
        return;
      }

      bacaSensor(0);
      nonaktifkanSamping();

      // Jika sensor depan error
      if (sensor[0].status != SENSOR_OK) {

        setMotor(DIAM, 0, 0);
        setPeringatan(false);

        return;
      }

      float depan = sensor[0].jarak;

      // Buzzer mulai aktif pada <=25 cm
      setPeringatan(
        depan <= MULAI_PELAN_CM
      );

      if (depan > MULAI_PELAN_CM) {

        // Jalan normal
        setMotor(MAJU, PWM_MAJU_KIRI, PWM_MAJU_KANAN);

      } else if (depan > BATAS_BERHENTI_CM) {

        // Jalan pelan dan buzzer berbunyi
        setMotor(MAJU, PWM_PELAN_KIRI, PWM_PELAN_KANAN);

      } else {

        // Obstacle sangat dekat
        setMotor(DIAM, 0, 0);

        Serial.print(
          "[AUTO] OBSTACLE DEPAN: "
        );

        Serial.print(depan, 1);

        Serial.println(" cm - STOP");

        tahap = TUNGGU_SEBELUM_MUNDUR;
        mulaiTahap = millis();
      }

      return;
    }

    // ======================================
    // B. STOP SEBELUM MUNDUR
    // ======================================

    case TUNGGU_SEBELUM_MUNDUR: {

      if (sekarang - mulaiTahap >=
          JEDA_SEBELUM_MUNDUR_MS) {

        Serial.println(
          "[AUTO] MULAI MUNDUR"
        );

        setMotor(MUNDUR, PWM_MUNDUR_KIRI, PWM_MUNDUR_KANAN);

        tahap = SEDANG_MUNDUR;
        mulaiTahap = millis();
      }

      return;
    }

    // ======================================
    // C. MUNDUR
    // ======================================

    case SEDANG_MUNDUR: {

      if (sekarang - mulaiTahap >=
          DURASI_MUNDUR_MS) {

        setMotor(DIAM, 0, 0);

        Serial.println(
          "[AUTO] MUNDUR SELESAI"
        );

        tahap = TUNGGU_SETELAH_MUNDUR;
        mulaiTahap = millis();
      }

      return;
    }

    // ======================================
    // D. JEDA SETELAH MUNDUR
    // ======================================

    case TUNGGU_SETELAH_MUNDUR: {

      if (sekarang - mulaiTahap >=
          JEDA_SETELAH_MUNDUR_MS) {

        Serial.println(
          "[AUTO] SENSOR SAMPING AKTIF"
        );

        tahap = SCAN_KIRI;
      }

      return;
    }

    // ======================================
    // E. SCAN SENSOR KIRI
    // ======================================

    case SCAN_KIRI: {

      if (!bolehPing()) {
        return;
      }

      bacaSensor(1);

      Serial.print("[KIRI] ");

      Serial.print(
        namaStatusSensor(sensor[1].status)
      );

      Serial.print(" | Jarak=");

      Serial.println(sensor[1].jarak, 1);

      tahap = SCAN_KANAN;

      return;
    }

    // ======================================
    // F. SCAN SENSOR KANAN
    // ======================================

    case SCAN_KANAN: {

      if (!bolehPing()) {
        return;
      }

      bacaSensor(2);

      Serial.print("[KANAN] ");

      Serial.print(
        namaStatusSensor(sensor[2].status)
      );

      Serial.print(" | Jarak=");

      Serial.println(sensor[2].jarak, 1);

      tahap = PILIH_ARAH;

      return;
    }

    // ======================================
    // G. MENENTUKAN ARAH BELOK
    // ======================================

    case PILIH_ARAH: {

      bool kiriAman =
        sensor[1].status == SENSOR_OK &&
        sensor[1].jarak > SAMPING_AMAN_CM;

      bool kananAman =
        sensor[2].status == SENSOR_OK &&
        sensor[2].jarak > SAMPING_AMAN_CM;

      if (!kiriAman && !kananAman) {

        setMotor(DIAM, 0, 0);
        setSen(DIAM);

        Serial.println(
          "[AUTO] KEDUA SISI TIDAK AMAN"
        );

        tahap = SISI_BUNTU;
        mulaiTahap = millis();

        return;
      }

      if (kiriAman && kananAman) {

        arahBelok =
          sensor[1].jarak >= sensor[2].jarak
            ? KIRI : KANAN;

      } else {

        arahBelok =
          kiriAman ? KIRI : KANAN;
      }

      // ====================================
      // AKTIFKAN LAMPU SEIN
      // ====================================

      Serial.print("[AUTO] SEIN ");

      Serial.println(
        arahBelok == KIRI
          ? "KIRI"
          : "KANAN"
      );

      setSen(arahBelok);

      // Motor masih berhenti sesaat
      // agar sein terlihat lebih dahulu
      setMotor(DIAM, 0, 0);

      tahap = SIAP_BELOK;
      mulaiTahap = millis();

      return;
    }

    // ======================================
    // H. SEIN AKTIF SEBELUM BERBELOK
    // ======================================

    case SIAP_BELOK: {

      if (sekarang - mulaiTahap >=
          JEDA_SEN_SEBELUM_BELOK_MS) {

        // Mulai berbelok
        setMotor(arahBelok, PWM_BELOK_KIRI, PWM_BELOK_KANAN);

        tahap = SEDANG_BELOK;
        mulaiTahap = millis();
      }

      return;
    }

    // ======================================
    // I. BERBELOK
    // ======================================

    case SEDANG_BELOK: {

      if (sekarang - mulaiTahap >=
          DURASI_BELOK_MS) {

        setMotor(DIAM, 0, 0);

        // Matikan sein setelah berbelok
        setSen(DIAM);

        tahap = TUNGGU_SETELAH_BELOK;
        mulaiTahap = millis();
      }

      return;
    }

    // ======================================
    // J. KEMBALI KE SENSOR DEPAN
    // ======================================

    case TUNGGU_SETELAH_BELOK: {

      if (sekarang - mulaiTahap >=
          JEDA_SETELAH_BELOK_MS) {

        nonaktifkanSamping();
        avoidCount++;
        publishEvent("AVOID_DONE");

        Serial.println(
          "[AUTO] KEMBALI CEK SENSOR DEPAN"
        );

        tahap = CEK_DEPAN;
      }

      return;
    }

    // ======================================
    // K. KEDUA SISI BUNTU
    // ======================================

    case SISI_BUNTU: {

      setMotor(DIAM, 0, 0);

      if (sekarang - mulaiTahap >=
          TUNGGU_SAMPING_MS) {

        tahap = SCAN_KIRI;
      }

      return;
    }
  }
}

// ==========================================
// 18. LOG SERIAL MONITOR & TELEMETRI MQTT
// ==========================================

void tampilkanLog() {

  if (millis() - logTerakhir <
      INTERVAL_LOG_MS) {

    return;
  }

  logTerakhir = millis();

  publishTelemetry();

  Serial.println();
  Serial.println("========== DEBUG ==========");

  for (int i = 0; i < 3; i++) {

    Sensor &s = sensor[i];

    Serial.print("[");
    Serial.print(s.nama);
    Serial.print("] ");

    Serial.print(
      namaStatusSensor(s.status)
    );

    Serial.print(" | TRIG=");
    Serial.print(s.trig);

    Serial.print(" ECHO=");
    Serial.print(s.echo);

    Serial.print(" | PULSA=");
    Serial.print(s.pulsaUs);

    Serial.print("us | JARAK=");

    if (s.status == SENSOR_OK) {

      Serial.print(s.jarak, 1);

    } else {

      Serial.print("-");
    }

    Serial.println("cm");
  }

  Serial.print("[PWM] KIRI=");
  Serial.print(pwmKiriAktif);

  Serial.print(" KANAN=");
  Serial.println(pwmKananAktif);

  Serial.print("[SEIN] ");

  if (sinyalArah == KIRI) {

    Serial.println("KIRI");

  } else if (sinyalArah == KANAN) {

    Serial.println("KANAN");

  } else {

    Serial.println("MATI");
  }

  Serial.print("[KLAKSON] ");

  Serial.println(
    peringatanAktif
      ? "PERINGATAN AKTIF"
      : "MATI"
  );

  Serial.print("[NET] WiFi=");
  Serial.print(WiFi.status() == WL_CONNECTED ? "OK" : "PUTUS");
  Serial.print(" | MQTT=");
  Serial.print(mqttClient.connected() ? "OK" : "PUTUS");
  Serial.print(" | MODE=");
  Serial.println(autoAktif ? "AUTO" : "STOP");

  Serial.println("===========================");
}

// ==========================================
// 19. SETUP
// ==========================================

void setup() {

  Serial.begin(115200);

  // Setup motor
  pinMode(ENA, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);

  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  pinMode(ENB, OUTPUT);

  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);

  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);

  analogWrite(ENA, 0);
  analogWrite(ENB, 0);

  // Setup sensor
  for (int i = 0; i < 3; i++) {

    pinMode(sensor[i].trig, OUTPUT);
    pinMode(sensor[i].echo, INPUT);

    digitalWrite(sensor[i].trig, LOW);
  }

  // Setup LED dan buzzer
  pinMode(LED_SEN_KIRI, OUTPUT);
  pinMode(LED_SEN_KANAN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  // Semua output tambahan awalnya mati
  setSen(DIAM);
  tulisLampuSen();

  setPeringatan(false);
  tulisBuzzer(false);

  nonaktifkanSamping();

  delay(1000);

  // Setup Wi-Fi, NTP & EMQX Cloud
  setupNetwork();

  // Informasi startup
  Serial.println();
  Serial.println("============================");
  Serial.println(" SMART OBSTACLE CAR V4");
  Serial.println(" ESP32 + L298N + HC-SR04");
  Serial.println(" LED SEIN + BUZZER + EMQX");
  Serial.println("============================");

  Serial.println("LED KIRI : GPIO 21");
  Serial.println("LED KANAN: GPIO 22");
  Serial.println("BUZZER   : GPIO 13");

  Serial.print("PWM MAJU KIRI : ");
  Serial.println(PWM_MAJU_KIRI);
  Serial.print("PWM MAJU KANAN: ");
  Serial.println(PWM_MAJU_KANAN);

  Serial.println("BUZZER AKTIF <=25 CM");
  Serial.println("STOP <=18 CM");

  Serial.println(
    "MUNDUR: TIMER 650 MS"
  );

  if (TES_SENSOR_SAJA) {

    Serial.println("MODE: TES SENSOR");

  } else {

    Serial.println("MODE: AUTONOMOUS + EMQX");
  }

  Serial.println("SISTEM SIAP");
}

// ==========================================
// 20. LOOP
// ==========================================

void loop() {

  loopNetwork();

  if (TES_SENSOR_SAJA) {

    if (bolehPing()) {

      bacaSensor(0);

      setPeringatan(
        sensor[0].status == SENSOR_OK &&
        sensor[0].jarak <= MULAI_PELAN_CM
      );
    }

    nonaktifkanSamping();
    setSen(DIAM);
    setMotor(DIAM, 0, 0);

  } else if (modeManual) {

    if (manualWatchdogAktif && (long)(millis() - manualExpireMs) > 0) {
      manualWatchdogAktif = false;
      setMotor(DIAM, 0, 0);
      setSen(DIAM);
      setPeringatan(false);
      publishEvent("MANUAL_TIMEOUT");
      Serial.println("[MANUAL] Watchdog TTL habis - STOP");
    }

  } else if (autoAktif) {

    autonomous();

  } else {

    setMotor(DIAM, 0, 0);
    setSen(DIAM);
    setPeringatan(false);
  }

  // Kedipan LED tanpa delay()
  updateSen();

  // Bunyi buzzer tanpa delay()
  updateBuzzer();

  // Informasi Serial Monitor & Telemetri MQTT
  tampilkanLog();
}
