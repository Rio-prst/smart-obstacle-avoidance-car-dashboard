#include "mqtt_manager.h"
#include "ntp_manager.h"
#include "wifi_manager.h"

MqttManager mqttManager;

MqttManager::MqttManager()
    : _lastReconnectAttempt(0), _telemetrySeq(1), _eventSeq(1),
      _onCmd(nullptr), _onDrive(nullptr), _onConfig(nullptr) {}

void MqttManager::init() {
  if (MQTT_USE_TLS) {
    if (!MQTT_TLS_VERIFY_CERT) {
      _tlsClient.setInsecure();
    }
    _mqtt.setClient(_tlsClient);
  } else {
    _mqtt.setClient(_tcpClient);
  }

  _mqtt.setServer(MQTT_HOST, MQTT_PORT);
  _mqtt.setCallback(MqttManager::messageRouter);
  _mqtt.setBufferSize(1024);
  _mqtt.setKeepAlive(30);
}

void MqttManager::messageRouter(char* topic, byte* payload, unsigned int length) {
  mqttManager.onMessage(topic, payload, length);
}

void MqttManager::loop() {
  if (!wifiManager.isConnected()) return;

  if (_mqtt.connected()) {
    _mqtt.loop();
  } else {
    unsigned long now = millis();
    // Non-blocking reconnect: coba setiap 5 detik
    if (now - _lastReconnectAttempt > 5000) {
      _lastReconnectAttempt = now;
      tryConnect();
    }
  }
}

bool MqttManager::isConnected() {
  return _mqtt.connected();
}

void MqttManager::tryConnect() {
  Serial.print("[MQTT] Menyambung ke broker ");
  Serial.print(MQTT_HOST);
  Serial.print(":");
  Serial.println(MQTT_PORT);

  char statusTopic[64];
  snprintf(statusTopic, sizeof(statusTopic), "car/%s/status", MQTT_CLIENT_ID);

  // LWT payload: {"online":false} (QoS 1, Retain true)
  const char* lwtPayload = "{\"online\":false}";

  bool ok = false;
  if (strlen(MQTT_USERNAME) > 0) {
    ok = _mqtt.connect(MQTT_CLIENT_ID, MQTT_USERNAME, MQTT_PASSWORD,
                       statusTopic, 1, true, lwtPayload, true);
  } else {
    ok = _mqtt.connect(MQTT_CLIENT_ID, statusTopic, 1, true, lwtPayload);
  }

  if (ok) {
    Serial.println("[MQTT] Tersambung!");

    // 1. Publish status online retained
    publishStatusOnline(ntpManager.getEpoch());

    // 2. Subscribe ke topic perintah, config, drive, ping
    char topicBuf[64];

    snprintf(topicBuf, sizeof(topicBuf), "car/%s/cmd", MQTT_CLIENT_ID);
    _mqtt.subscribe(topicBuf, 1);

    snprintf(topicBuf, sizeof(topicBuf), "car/%s/config", MQTT_CLIENT_ID);
    _mqtt.subscribe(topicBuf, 1);

    snprintf(topicBuf, sizeof(topicBuf), "car/%s/drive", MQTT_CLIENT_ID);
    _mqtt.subscribe(topicBuf, 0);

    snprintf(topicBuf, sizeof(topicBuf), "car/%s/ping", MQTT_CLIENT_ID);
    _mqtt.subscribe(topicBuf, 0);

    Serial.println("[MQTT] Berhasil subscribe ke semua topic kendali.");
  } else {
    Serial.print("[MQTT] Gagal tersambung, rc=");
    Serial.println(_mqtt.state());
  }
}

void MqttManager::publishStatusOnline(uint32_t bootTs) {
  char topic[64];
  snprintf(topic, sizeof(topic), "car/%s/status", MQTT_CLIENT_ID);

  StaticJsonDocument<128> doc;
  doc["online"] = true;
  doc["fw"] = FIRMWARE_VERSION;
  doc["boot_ts"] = bootTs;

  char buf[128];
  serializeJson(doc, buf);
  _mqtt.publish(topic, buf, true); // Retained = true
}

void MqttManager::publishTelemetry(Mode mode, float dist_cm, bool valid,
                                   float left_cm, bool left_valid,
                                   float right_cm, bool right_valid,
                                   State state, int pwm, int pwm_left, int pwm_right,
                                   int avoid_count, int rssi) {
  if (!_mqtt.connected()) return;

  char topic[64];
  snprintf(topic, sizeof(topic), "car/%s/telemetry", MQTT_CLIENT_ID);

  StaticJsonDocument<512> doc;
  doc["seq"] = _telemetrySeq++;
  doc["ts"] = ntpManager.getEpoch();
  doc["mode"] = modeToString(mode);

  if (valid && dist_cm >= 2.0f && dist_cm <= 400.0f) {
    doc["dist_cm"] = dist_cm;
  } else {
    doc["dist_cm"] = nullptr;
  }
  doc["valid"] = valid;

  if (left_valid && left_cm >= 2.0f && left_cm <= 400.0f) {
    doc["left_cm"] = left_cm;
  } else {
    doc["left_cm"] = nullptr;
  }
  doc["left_valid"] = left_valid;

  if (right_valid && right_cm >= 2.0f && right_cm <= 400.0f) {
    doc["right_cm"] = right_cm;
  } else {
    doc["right_cm"] = nullptr;
  }
  doc["right_valid"] = right_valid;

  doc["state"] = stateToString(state);
  doc["pwm"] = pwm;
  doc["pwm_left"] = pwm_left;
  doc["pwm_right"] = pwm_right;
  doc["avoid_count"] = avoid_count;
  doc["rssi"] = rssi;

  char buf[512];
  serializeJson(doc, buf);
  _mqtt.publish(topic, buf, false); // QoS 0, retain false
}

void MqttManager::publishEvent(Mode mode, const char* type, const char* detailKey, const char* detailValStr, int detailValInt) {
  if (!_mqtt.connected()) return;

  char topic[64];
  snprintf(topic, sizeof(topic), "car/%s/event", MQTT_CLIENT_ID);

  StaticJsonDocument<256> doc;
  doc["seq"] = _eventSeq++;
  doc["ts"] = ntpManager.getEpoch();
  doc["mode"] = modeToString(mode);
  doc["type"] = type;

  JsonObject detail = doc.createNestedObject("detail");
  if (detailKey != nullptr) {
    if (detailValStr != nullptr) {
      detail[detailKey] = detailValStr;
    } else if (detailValInt != -999) {
      detail[detailKey] = detailValInt;
    }
  }

  char buf[256];
  serializeJson(doc, buf);
  _mqtt.publish(topic, buf, false); // QoS 1, retain false
}

void MqttManager::publishCmdAck(int seq, bool ok, const char* reason) {
  if (!_mqtt.connected()) return;

  char topic[64];
  snprintf(topic, sizeof(topic), "car/%s/cmd/ack", MQTT_CLIENT_ID);

  StaticJsonDocument<128> doc;
  doc["seq"] = seq;
  doc["ok"] = ok;
  if (!ok && reason != nullptr) {
    doc["reason"] = reason;
  } else {
    doc["reason"] = nullptr;
  }
  doc["ts"] = ntpManager.getEpoch();

  char buf[128];
  serializeJson(doc, buf);
  _mqtt.publish(topic, buf, false);
}

void MqttManager::publishConfigAck(bool ok, uint32_t ver, const char* reason) {
  if (!_mqtt.connected()) return;

  char topic[64];
  snprintf(topic, sizeof(topic), "car/%s/cmd/ack", MQTT_CLIENT_ID);

  StaticJsonDocument<128> doc;
  doc["seq"] = 0;
  doc["ok"] = ok;
  if (!ok && reason != nullptr) {
    doc["reason"] = reason;
  } else {
    doc["reason"] = nullptr;
  }
  doc["cfg_ver"] = ver;
  doc["ts"] = ntpManager.getEpoch();

  char buf[128];
  serializeJson(doc, buf);
  _mqtt.publish(topic, buf, false);
}

void MqttManager::publishPong(int seq, int64_t t) {
  if (!_mqtt.connected()) return;

  char topic[64];
  snprintf(topic, sizeof(topic), "car/%s/pong", MQTT_CLIENT_ID);

  StaticJsonDocument<128> doc;
  doc["seq"] = seq;
  doc["t"] = t;

  char buf[128];
  serializeJson(doc, buf);
  _mqtt.publish(topic, buf, false);
}

void MqttManager::onMessage(char* topic, byte* payload, unsigned int length) {
  StaticJsonDocument<512> doc;
  DeserializationError err = deserializeJson(doc, payload, length);
  if (err) {
    Serial.print("[MQTT] Error parse JSON dari topic ");
    Serial.println(topic);
    return;
  }

  // Cek topic tujuan
  char cmdTopic[64], cfgTopic[64], driveTopic[64], pingTopic[64];
  snprintf(cmdTopic, sizeof(cmdTopic), "car/%s/cmd", MQTT_CLIENT_ID);
  snprintf(cfgTopic, sizeof(cfgTopic), "car/%s/config", MQTT_CLIENT_ID);
  snprintf(driveTopic, sizeof(driveTopic), "car/%s/drive", MQTT_CLIENT_ID);
  snprintf(pingTopic, sizeof(pingTopic), "car/%s/ping", MQTT_CLIENT_ID);

  if (strcmp(topic, cmdTopic) == 0) {
    int seq = doc["seq"] | -1;
    const char* cmd = doc["cmd"] | "";
    const char* mode = doc["mode"] | "";
    uint32_t exp = doc["exp"] | 0;

    if (_onCmd) {
      _onCmd(seq, cmd, mode, exp);
    }
  } else if (strcmp(topic, cfgTopic) == 0) {
    uint8_t stop_cm = doc["stop_cm"] | (doc["stopCm"] | 0);
    uint8_t resume_cm = doc["resume_cm"] | (doc["resumeCm"] | 0);
    uint8_t max_pwm = doc["max_pwm"] | (doc["maxPwm"] | 0);
    uint8_t manual_max_pwm = doc["manual_max_pwm"] | (doc["manualMaxPwm"] | 0);
    uint8_t pwm_left = doc["pwm_left"] | (doc["pwmLeft"] | PWM_MAJU_KIRI);
    uint8_t pwm_right = doc["pwm_right"] | (doc["pwmRight"] | PWM_MAJU_KANAN);
    uint32_t ver = doc["ver"] | 0;

    if (_onConfig) {
      _onConfig(stop_cm, resume_cm, max_pwm, manual_max_pwm, pwm_left, pwm_right, ver);
    }
  } else if (strcmp(topic, driveTopic) == 0) {
    int sid = doc["sid"] | 0;
    int seq = doc["seq"] | 0;
    const char* dirStr = doc["dir"] | "S";
    int spd = doc["spd"] | 0;
    int ttl_ms = doc["ttl_ms"] | 500;

    DriveDir dir = DIR_S;
    if (strcmp(dirStr, "F") == 0) dir = DIR_F;
    else if (strcmp(dirStr, "B") == 0) dir = DIR_B;
    else if (strcmp(dirStr, "L") == 0) dir = DIR_L;
    else if (strcmp(dirStr, "R") == 0) dir = DIR_R;

    if (_onDrive) {
      _onDrive(sid, seq, dir, spd, ttl_ms);
    }
  } else if (strcmp(topic, pingTopic) == 0) {
    int seq = doc["seq"] | 0;
    int64_t t = doc["t"] | (int64_t)0;
    publishPong(seq, t);
  }
}
