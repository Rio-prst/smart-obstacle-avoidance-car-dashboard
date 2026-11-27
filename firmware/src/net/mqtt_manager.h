#pragma once

#include <Arduino.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

#include "secrets.h"
#include "types.h"
#include "config.h"

typedef void (*CmdCallback)(int seq, const char* cmd, const char* mode, uint32_t exp);
typedef void (*DriveCallback)(int sid, int seq, DriveDir dir, int spd, int ttl_ms);
typedef void (*ConfigCallback)(uint8_t stop_cm, uint8_t resume_cm, uint8_t max_pwm, uint8_t manual_max_pwm, uint8_t pwm_left, uint8_t pwm_right, uint32_t ver);

class MqttManager {
public:
  MqttManager();

  void init();
  void loop();
  bool isConnected();

  void setCmdCallback(CmdCallback cb) { _onCmd = cb; }
  void setDriveCallback(DriveCallback cb) { _onDrive = cb; }
  void setConfigCallback(ConfigCallback cb) { _onConfig = cb; }

  // Publish Helpers
  void publishTelemetry(Mode mode, float dist_cm, bool valid,
                        float left_cm, bool left_valid,
                        float right_cm, bool right_valid,
                        State state, int pwm, int pwm_left, int pwm_right,
                        int avoid_count, int rssi);
  void publishEvent(Mode mode, const char* type, const char* detailKey = nullptr, const char* detailValStr = nullptr, int detailValInt = -999);
  void publishCmdAck(int seq, bool ok, const char* reason = nullptr);
  void publishConfigAck(bool ok, uint32_t ver, const char* reason = nullptr);
  void publishPong(int seq, int64_t t);
  void publishStatusOnline(uint32_t bootTs);

private:
  WiFiClient _tcpClient;
  WiFiClientSecure _tlsClient;
  PubSubClient _mqtt;

  unsigned long _lastReconnectAttempt;
  uint32_t _telemetrySeq;
  uint32_t _eventSeq;

  CmdCallback _onCmd;
  DriveCallback _onDrive;
  ConfigCallback _onConfig;

  void tryConnect();
  void onMessage(char* topic, byte* payload, unsigned int length);
  static void messageRouter(char* topic, byte* payload, unsigned int length);
};

extern MqttManager mqttManager;
