#include <Arduino.h>

#include "pins.h"
#include "config.h"
#include "types.h"
#include "hal/motor_controller.h"
#include "hal/ultrasonic_array.h"
#include "hal/indicator.h"
#include "storage/nvs_config.h"
#include "safety/safety_manager.h"
#include "net/wifi_manager.h"
#include "net/ntp_manager.h"
#include "net/mqtt_manager.h"
#include "fsm/vehicle_fsm.h"

unsigned long lastTelemetryTime = 0;

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("=========================================");
  Serial.println("  SMART OBSTACLE-AVOIDANCE CAR (ESP32)");
  Serial.print("  Firmware Version : ");
  Serial.println(FIRMWARE_VERSION);
  Serial.print("  Device ID        : ");
  Serial.println(DEFAULT_DEVICE_ID);
  Serial.println("=========================================");

  pinMode(PIN_LED_STATUS, OUTPUT);
  digitalWrite(PIN_LED_STATUS, LOW);

  // 1. Inisialisasi Hardware
  sonar.init();
  motor.init();
  indicator.init();

  // 2. Inisialisasi NVS Flash Preferences
  nvsConfig.init();
  Serial.printf("[NVS] Loaded stop_cm=%d, resume_cm=%d, max_pwm=%d, ver=%d\n",
                nvsConfig.getStopCm(), nvsConfig.getResumeCm(),
                nvsConfig.getMaxPwm(), nvsConfig.getVersion());

  // 3. Inisialisasi Safety & Failsafe
  safety.init();

  // 4. Inisialisasi Komunikasi Jaringan
  wifiManager.init();
  ntpManager.init();
  mqttManager.init();

  // 5. Sambungkan Event Listener MQTT ke FSM
  mqttManager.setCmdCallback([](int seq, const char* cmd, const char* mode, uint32_t exp) {
    fsm.handleCommand(seq, cmd, mode, exp);
  });

  mqttManager.setDriveCallback([](int sid, int seq, DriveDir dir, int spd, int ttl_ms) {
    fsm.handleDrive(sid, seq, dir, spd, ttl_ms);
  });

  mqttManager.setConfigCallback([](uint8_t stop_cm, uint8_t resume_cm, uint8_t max_pwm, uint8_t manual_max_pwm, uint8_t pwm_left, uint8_t pwm_right, uint32_t ver) {
    fsm.handleConfig(stop_cm, resume_cm, max_pwm, manual_max_pwm, pwm_left, pwm_right, ver);
  });

  // 6. Inisialisasi Finite State Machine
  fsm.init();

  Serial.println("[SYSTEM] Inisialisasi selesai. Siap beroperasi.");
}

void loop() {
  // 1. Loop subsistem jaringan (non-blocking)
  wifiManager.loop();
  ntpManager.loop();
  mqttManager.loop();

  // 2. Pembacaan 3 sensor ultrasonik bergiliran (non-blocking)
  sonar.update();

  // 3. Loop kendali dan manuver mobil
  if (TES_SENSOR_SAJA) {
    motor.setGerak(GERAK_DIAM, 0, 0);
    indicator.setSein(SEIN_MATI);
    indicator.setAlarm(sonar.sensorValid(0) &&
                       sonar.getSensor(0).jarak <= MULAI_PELAN_CM);
  } else {
    fsm.loop();
  }

  // 4. Update LED sein & buzzer non-blocking
  indicator.updateSein();
  indicator.updateBuzzer();

  // 5. Loop publikasi telemetri periodik (1 Hz)
  unsigned long now = millis();
  if (now - lastTelemetryTime >= TELEMETRY_INTERVAL_MS) {
    lastTelemetryTime = now;

    const SensorReading& depan = sonar.getSensor(0);
    const SensorReading& kiri = sonar.getSensor(1);
    const SensorReading& kanan = sonar.getSensor(2);

    mqttManager.publishTelemetry(
        fsm.getMode(),
        depan.jarak, sonar.sensorValid(0),
        kiri.jarak, sonar.sensorValid(1),
        kanan.jarak, sonar.sensorValid(2),
        fsm.getState(),
        motor.getCurrentPwm(),
        motor.getPwmKiri(),
        motor.getPwmKanan(),
        fsm.getAvoidCount(),
        wifiManager.getRssi()
    );
  }
}
