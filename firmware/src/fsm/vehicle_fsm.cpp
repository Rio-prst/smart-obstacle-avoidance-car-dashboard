#include "vehicle_fsm.h"
#include "hal/motor_controller.h"
#include "hal/ultrasonic_array.h"
#include "hal/indicator.h"
#include "storage/nvs_config.h"
#include "safety/safety_manager.h"
#include "net/mqtt_manager.h"
#include "net/ntp_manager.h"
#include "config.h"

VehicleFsm fsm;

VehicleFsm::VehicleFsm()
    : _mode(MODE_AUTO), _state(STATE_STOP), _lastReason(REASON_BOOT),
      _avoidCount(0), _lastCmdSeq(0), _lastDriveSid(0), _lastDriveSeq(0),
      _tahap(ST_CEK_DEPAN), _mulaiTahap(0), _arahDipilih(GERAK_DIAM),
      _depanTerproses(0), _scanKiriAwal(0), _scanKananAwal(0),
      _lastBlockedEvent(0), _sensorFailReported(false) {}

void VehicleFsm::init() {
  _mode = MODE_AUTO;
  _state = STATE_STOP;
  _lastReason = REASON_BOOT;
  _avoidCount = 0;

  _tahap = ST_CEK_DEPAN;
  _mulaiTahap = millis();
  _arahDipilih = GERAK_DIAM;
  _depanTerproses = sonar.getSensor(0).jumlahBaca;
  _sensorFailReported = false;

  motor.berhenti();
  motor.setSpeedLimit(nvsConfig.getMaxPwm());

  indicator.setSein(SEIN_MATI);
  indicator.setAlarm(false);

  // Kirim event BOOT
  mqttManager.publishEvent(_mode, "BOOT");
}

void VehicleFsm::loop() {
  // 1. Cek tombol STOP fisik
  if (safety.checkAndClearStopButtonPressed()) {
    motor.setGerak(GERAK_DIAM, 0, 0);
    indicator.setSein(SEIN_MATI);
    indicator.setAlarm(false);

    _state = STATE_STOP;
    _lastReason = REASON_BUTTON;

    Serial.println("[SAFETY] Tombol STOP fisik ditekan!");
    mqttManager.publishEvent(_mode, "STOP_BUTTON");
    mqttManager.publishEvent(_mode, "STOP", "reason", "BUTTON");
    return;
  }

  // 2. Jalankan FSM sesuai mode aktif
  if (_mode == MODE_AUTO) {
    loopAuto();
  } else {
    loopManual();
  }
}

void VehicleFsm::masukiTahap(AutoStage tahap) {
  _tahap = tahap;
  _mulaiTahap = millis();
}

void VehicleFsm::setSeinDariGerak(int gerak) {
  if (gerak == GERAK_KIRI) {
    indicator.setSein(SEIN_KIRI);
  } else if (gerak == GERAK_KANAN) {
    indicator.setSein(SEIN_KANAN);
  } else {
    indicator.setSein(SEIN_MATI);
  }
}

void VehicleFsm::loopManual() {
  // Mode MANUAL: Periksa watchdog TTL
  if (_state != STATE_STOP && safety.isManualWatchdogExpired()) {
    motor.setGerak(GERAK_DIAM, 0, 0);
    _state = STATE_STOP;
    _lastReason = REASON_MANUAL_IDLE;
    Serial.println("[MANUAL] Watchdog TTL terlewati: STOP");
    mqttManager.publishEvent(_mode, "MANUAL_TIMEOUT");
    mqttManager.publishEvent(_mode, "STOP", "reason", "MANUAL_IDLE");
  }
}

void VehicleFsm::loopAuto() {
  if (_state == STATE_STOP) {
    return;
  }

  unsigned long sekarang = millis();

  switch (_tahap) {

    // ======================================
    // A. CEK SENSOR DEPAN
    // ======================================

    case ST_CEK_DEPAN: {
      indicator.setSein(SEIN_MATI);

      const SensorReading& depanSensor = sonar.getSensor(0);

      if (!sonar.sensorValid(0)) {
        motor.setGerak(GERAK_DIAM, 0, 0);
        indicator.setAlarm(false);

        if (!_sensorFailReported) {
          _sensorFailReported = true;
          Serial.println("[AUTO] SENSOR DEPAN TIDAK VALID");
          mqttManager.publishEvent(_mode, "SENSOR_FAIL");
        }
        return;
      }

      _sensorFailReported = false;

      // Hanya proses data depan yang baru
      if (depanSensor.jumlahBaca == _depanTerproses) {
        return;
      }
      _depanTerproses = depanSensor.jumlahBaca;

      float depan = depanSensor.jarak;

      indicator.setAlarm(depan <= MULAI_PELAN_CM);

      if (depan > MULAI_PELAN_CM) {
        motor.setGerak(GERAK_MAJU, nvsConfig.getPwmLeft(), nvsConfig.getPwmRight());

        if (_state != STATE_MAJU) {
          _state = STATE_MAJU;
          mqttManager.publishEvent(_mode, "MAJU");
        }
      } else if (depan > BATAS_BERHENTI_CM) {
        motor.setGerak(GERAK_MAJU, PWM_PELAN_KIRI, PWM_PELAN_KANAN);

        if (_state != STATE_MAJU) {
          _state = STATE_MAJU;
          mqttManager.publishEvent(_mode, "MAJU");
        }
      } else {
        motor.setGerak(GERAK_DIAM, 0, 0);

        Serial.print("[AUTO] OBSTACLE DEPAN: ");
        Serial.print(depan, 1);
        Serial.println(" cm - STOP");

        mqttManager.publishEvent(_mode, "STOP", "reason", "OBSTACLE");

        _state = STATE_PINDAI;
        mqttManager.publishEvent(_mode, "PINDAI");

        masukiTahap(ST_TUNGGU_SEBELUM_MUNDUR);
      }

      return;
    }

    // ======================================
    // B. STOP SEBELUM MUNDUR
    // ======================================

    case ST_TUNGGU_SEBELUM_MUNDUR: {
      if (sekarang - _mulaiTahap >= JEDA_SEBELUM_MUNDUR_MS) {
        Serial.println("[AUTO] MULAI MUNDUR");
        motor.setGerak(GERAK_MUNDUR, PWM_MUNDUR_KIRI, PWM_MUNDUR_KANAN);
        masukiTahap(ST_SEDANG_MUNDUR);
      }
      return;
    }

    // ======================================
    // C. MUNDUR
    // ======================================

    case ST_SEDANG_MUNDUR: {
      if (sekarang - _mulaiTahap >= DURASI_MUNDUR_MS) {
        motor.setGerak(GERAK_DIAM, 0, 0);
        Serial.println("[AUTO] MUNDUR SELESAI");
        masukiTahap(ST_TUNGGU_SETELAH_MUNDUR);
      }
      return;
    }

    // ======================================
    // D. JEDA SETELAH MUNDUR
    // ======================================

    case ST_TUNGGU_SETELAH_MUNDUR: {
      if (sekarang - _mulaiTahap >= JEDA_SETELAH_MUNDUR_MS) {
        _scanKiriAwal = sonar.getSensor(1).jumlahBaca;
        _scanKananAwal = sonar.getSensor(2).jumlahBaca;

        Serial.println("[AUTO] SCAN SENSOR SAMPING");
        masukiTahap(ST_SCAN_KIRI);
      }
      return;
    }

    // ======================================
    // E. SCAN SENSOR KIRI
    // ======================================

    case ST_SCAN_KIRI: {
      const SensorReading& kiri = sonar.getSensor(1);

      if (kiri.jumlahBaca <= _scanKiriAwal) {
        return;
      }
      _scanKiriAwal = kiri.jumlahBaca;

      Serial.print("[SCAN KIRI] ");
      Serial.print(sonar.namaStatus(kiri.status));
      Serial.print(" | ");
      Serial.println(kiri.jarak, 1);

      masukiTahap(ST_SCAN_KANAN);
      return;
    }

    // ======================================
    // F. SCAN SENSOR KANAN
    // ======================================

    case ST_SCAN_KANAN: {
      const SensorReading& kanan = sonar.getSensor(2);

      if (kanan.jumlahBaca <= _scanKananAwal) {
        return;
      }
      _scanKananAwal = kanan.jumlahBaca;

      Serial.print("[SCAN KANAN] ");
      Serial.print(sonar.namaStatus(kanan.status));
      Serial.print(" | ");
      Serial.println(kanan.jarak, 1);

      masukiTahap(ST_PILIH_ARAH);
      return;
    }

    // ======================================
    // G. MENENTUKAN ARAH BELOK
    // ======================================

    case ST_PILIH_ARAH: {
      const SensorReading& kiri = sonar.getSensor(1);
      const SensorReading& kanan = sonar.getSensor(2);

      bool kiriAman = sonar.sensorValid(1) && kiri.jarak > SAMPING_AMAN_CM;
      bool kananAman = sonar.sensorValid(2) && kanan.jarak > SAMPING_AMAN_CM;

      Serial.print("[KEPUTUSAN] KIRI=");
      Serial.print(kiri.jarak, 1);
      Serial.print(" cm | KANAN=");
      Serial.print(kanan.jarak, 1);
      Serial.println(" cm");

      if (!kiriAman && !kananAman) {
        motor.setGerak(GERAK_DIAM, 0, 0);
        indicator.setSein(SEIN_MATI);

        Serial.println("[AUTO] KEDUA SISI TIDAK AMAN");
        mqttManager.publishEvent(_mode, "STOP", "reason", "NO_PATH");

        masukiTahap(ST_SISI_BUNTU);
        return;
      }

      if (kiriAman && kananAman) {
        _arahDipilih = (kiri.jarak >= kanan.jarak) ? GERAK_KIRI : GERAK_KANAN;
        Serial.println("[KEPUTUSAN] KEDUA SISI AMAN - PILIH SISI LEBIH LAPANG");
      } else {
        _arahDipilih = kiriAman ? GERAK_KIRI : GERAK_KANAN;
        Serial.println(kiriAman ? "[KEPUTUSAN] KANAN TERHALANG - BELOK KIRI"
                                : "[KEPUTUSAN] KIRI TERHALANG - BELOK KANAN");
      }

      motor.setGerak(GERAK_DIAM, 0, 0);
      setSeinDariGerak(_arahDipilih);

      masukiTahap(ST_SIAP_BELOK);
      return;
    }

    // ======================================
    // H. SEIN AKTIF SEBELUM BERBELOK
    // ======================================

    case ST_SIAP_BELOK: {
      if (sekarang - _mulaiTahap >= JEDA_SEN_SEBELUM_BELOK_MS) {
        _state = STATE_BELOK;
        mqttManager.publishEvent(_mode, "BELOK", "direction",
                                 _arahDipilih == GERAK_KIRI ? "KIRI" : "KANAN");

        motor.setGerak(_arahDipilih, PWM_BELOK_KIRI, PWM_BELOK_KANAN);
        masukiTahap(ST_SEDANG_BELOK);
      }
      return;
    }

    // ======================================
    // I. BERBELOK
    // ======================================

    case ST_SEDANG_BELOK: {
      if (sekarang - _mulaiTahap >= DURASI_BELOK_MS) {
        motor.setGerak(GERAK_DIAM, 0, 0);
        indicator.setSein(SEIN_MATI);
        masukiTahap(ST_TUNGGU_SETELAH_BELOK);
      }
      return;
    }

    // ======================================
    // J. KEMBALI KE SENSOR DEPAN
    // ======================================

    case ST_TUNGGU_SETELAH_BELOK: {
      if (sekarang - _mulaiTahap >= JEDA_SETELAH_BELOK_MS) {
        _avoidCount++;
        mqttManager.publishEvent(_mode, "AVOID_DONE");

        _state = STATE_MAJU;
        mqttManager.publishEvent(_mode, "MAJU");

        _depanTerproses = sonar.getSensor(0).jumlahBaca;
        masukiTahap(ST_CEK_DEPAN);
      }
      return;
    }

    // ======================================
    // K. KEDUA SISI BUNTU
    // ======================================

    case ST_SISI_BUNTU: {
      motor.setGerak(GERAK_DIAM, 0, 0);

      if (sekarang - _mulaiTahap >= TUNGGU_SAMPING_MS) {
        _scanKiriAwal = sonar.getSensor(1).jumlahBaca;
        _scanKananAwal = sonar.getSensor(2).jumlahBaca;
        masukiTahap(ST_SCAN_KIRI);
      }
      return;
    }
  }
}

void VehicleFsm::handleCommand(int seq, const char* cmd, const char* modeStr, uint32_t exp) {
  uint32_t nowEpoch = ntpManager.getEpoch();

  // 1. Perintah STOP selalu diterima di mode dan state apa pun tanpa cek exp/NTP
  if (strcmp(cmd, "STOP") == 0) {
    motor.setGerak(GERAK_DIAM, 0, 0);
    indicator.setSein(SEIN_MATI);
    indicator.setAlarm(false);

    _state = STATE_STOP;
    _lastReason = REASON_CMD;
    mqttManager.publishCmdAck(seq, true, nullptr);
    mqttManager.publishEvent(_mode, "STOP", "reason", "CMD");
    return;
  }

  // 2. Perintah START
  if (strcmp(cmd, "START") == 0) {
    if (_mode != MODE_AUTO) {
      mqttManager.publishCmdAck(seq, false, "WRONG_MODE");
      return;
    }
    if (nowEpoch > 0 && exp > 0 && nowEpoch > exp) {
      mqttManager.publishCmdAck(seq, false, "EXPIRED");
      return;
    }
    if (!ntpManager.isSynced()) {
      mqttManager.publishCmdAck(seq, false, "TIME_NOT_SYNCED");
      return;
    }
    if (seq <= _lastCmdSeq) {
      mqttManager.publishCmdAck(seq, false, "DUPLICATE");
      return;
    }
    if (!sonar.sensorValid(0)) {
      mqttManager.publishCmdAck(seq, false, "SENSOR_NOT_READY");
      return;
    }

    _lastCmdSeq = seq;
    _state = STATE_MAJU;
    _tahap = ST_CEK_DEPAN;
    _mulaiTahap = millis();
    _depanTerproses = sonar.getSensor(0).jumlahBaca;
    _sensorFailReported = false;

    indicator.setSein(SEIN_MATI);
    motor.setSpeedLimit(nvsConfig.getMaxPwm());
    motor.setGerak(GERAK_MAJU, nvsConfig.getPwmLeft(), nvsConfig.getPwmRight());

    mqttManager.publishCmdAck(seq, true, nullptr);
    mqttManager.publishEvent(_mode, "MAJU");
    return;
  }

  // 3. Perintah SET_MODE
  if (strcmp(cmd, "SET_MODE") == 0) {
    if (_state != STATE_STOP) {
      mqttManager.publishCmdAck(seq, false, "NOT_STOPPED");
      return;
    }
    if (nowEpoch > 0 && exp > 0 && nowEpoch > exp) {
      mqttManager.publishCmdAck(seq, false, "EXPIRED");
      return;
    }
    if (seq <= _lastCmdSeq) {
      mqttManager.publishCmdAck(seq, false, "DUPLICATE");
      return;
    }

    Mode targetMode = _mode;
    if (strcmp(modeStr, "AUTO") == 0) {
      targetMode = MODE_AUTO;
    } else if (strcmp(modeStr, "MANUAL") == 0) {
      targetMode = MODE_MANUAL;
    } else {
      mqttManager.publishCmdAck(seq, false, "INVALID");
      return;
    }

    Mode prevMode = _mode;
    _mode = targetMode;
    _lastCmdSeq = seq;
    _lastDriveSid = 0;
    _lastDriveSeq = 0;

    motor.setGerak(GERAK_DIAM, 0, 0);
    indicator.setSein(SEIN_MATI);
    indicator.setAlarm(false);

    motor.setSpeedLimit((_mode == MODE_AUTO) ? nvsConfig.getMaxPwm() : nvsConfig.getManualMaxPwm());

    mqttManager.publishCmdAck(seq, true, nullptr);
    mqttManager.publishEvent(_mode, "MODE_CHANGE", "from", modeToString(prevMode));
    return;
  }

  // Perintah tidak dikenal
  mqttManager.publishCmdAck(seq, false, "INVALID");
}

void VehicleFsm::handleConfig(uint8_t stop_cm, uint8_t resume_cm, uint8_t max_pwm, uint8_t manual_max_pwm, uint8_t pwm_left, uint8_t pwm_right, uint32_t ver) {
  bool ok = nvsConfig.updateConfig(stop_cm, resume_cm, max_pwm, manual_max_pwm, pwm_left, pwm_right, ver);
  if (ok) {
    motor.setSpeedLimit((_mode == MODE_AUTO) ? nvsConfig.getMaxPwm() : nvsConfig.getManualMaxPwm());
    mqttManager.publishConfigAck(true, ver, nullptr);
  } else {
    mqttManager.publishConfigAck(false, ver, "INVALID");
  }
}

void VehicleFsm::handleDrive(int sid, int seq, DriveDir dir, int spd, int ttl_ms) {
  if (_mode != MODE_MANUAL) {
    return; // Dibuang jika bukan mode manual
  }

  // Cek validitas monotonik sid & seq
  if (!(sid > _lastDriveSid || (sid == _lastDriveSid && seq > _lastDriveSeq))) {
    return; // Paket kadaluarsa / duplikat dibuang
  }

  _lastDriveSid = sid;
  _lastDriveSeq = seq;

  if (dir == DIR_S || spd <= 0) {
    motor.setGerak(GERAK_DIAM, 0, 0);
    indicator.setSein(SEIN_MATI);
    _state = STATE_STOP;
    return;
  }

  if (dir == DIR_F) {
    int depan = sonar.bacaJarak(TRIG_DEPAN, ECHO_DEPAN);
    bool valid = (depan != -1);

    if (!safety.canDriveForward(depan, valid, nvsConfig.getStopCm(), nvsConfig.getResumeCm())) {
      motor.setGerak(GERAK_DIAM, 0, 0);
      indicator.setSein(SEIN_MATI);
      _state = STATE_STOP;
      unsigned long now = millis();
      if (now - _lastBlockedEvent > 2000) {
        _lastBlockedEvent = now;
        mqttManager.publishEvent(_mode, "MANUAL_BLOCKED");
      }
      return;
    }

    indicator.setSein(SEIN_MATI);
    motor.setGerak(GERAK_MAJU, nvsConfig.getPwmLeft(), nvsConfig.getPwmRight());
    _state = STATE_MAJU;
    safety.armManualWatchdog(ttl_ms);
  } else if (dir == DIR_B) {
    indicator.setSein(SEIN_MATI);
    motor.setGerak(GERAK_MUNDUR, PWM_MUNDUR_KIRI, PWM_MUNDUR_KANAN);
    _state = STATE_MAJU;
    safety.armManualWatchdog(ttl_ms);
  } else if (dir == DIR_L) {
    indicator.setSein(SEIN_KIRI);
    motor.setGerak(GERAK_KIRI, PWM_BELOK_KIRI, PWM_BELOK_KANAN);
    _state = STATE_BELOK;
    safety.armManualWatchdog(ttl_ms);
  } else if (dir == DIR_R) {
    indicator.setSein(SEIN_KANAN);
    motor.setGerak(GERAK_KANAN, PWM_BELOK_KIRI, PWM_BELOK_KANAN);
    _state = STATE_BELOK;
    safety.armManualWatchdog(ttl_ms);
  }
}
