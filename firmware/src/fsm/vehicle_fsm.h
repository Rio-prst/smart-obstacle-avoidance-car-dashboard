#pragma once

#include <Arduino.h>
#include "types.h"

enum AutoStage {
  ST_CEK_DEPAN = 0,
  ST_TUNGGU_SEBELUM_MUNDUR,
  ST_SEDANG_MUNDUR,
  ST_TUNGGU_SETELAH_MUNDUR,
  ST_SCAN_KIRI,
  ST_SCAN_KANAN,
  ST_PILIH_ARAH,
  ST_SIAP_BELOK,
  ST_SEDANG_BELOK,
  ST_TUNGGU_SETELAH_BELOK,
  ST_SISI_BUNTU
};

class VehicleFsm {
public:
  VehicleFsm();

  void init();
  void loop();

  // Command handlers
  void handleCommand(int seq, const char* cmd, const char* mode, uint32_t exp);
  void handleConfig(uint8_t stop_cm, uint8_t resume_cm, uint8_t max_pwm, uint8_t manual_max_pwm, uint8_t pwm_left, uint8_t pwm_right, uint32_t ver);
  void handleDrive(int sid, int seq, DriveDir dir, int spd, int ttl_ms);

  // Getters
  Mode getMode() const { return _mode; }
  State getState() const { return _state; }
  int getAvoidCount() const { return _avoidCount; }

private:
  Mode _mode;
  State _state;
  StopReason _lastReason;
  int _avoidCount;

  int _lastCmdSeq;
  int _lastDriveSid;
  int _lastDriveSeq;

  AutoStage _tahap;
  unsigned long _mulaiTahap;
  int _arahDipilih;

  unsigned long _depanTerproses;
  unsigned long _scanKiriAwal;
  unsigned long _scanKananAwal;

  unsigned long _lastBlockedEvent;
  bool _sensorFailReported;

  void loopAuto();
  void loopManual();
  void masukiTahap(AutoStage tahap);
  void setSeinDariGerak(int gerak);
};

extern VehicleFsm fsm;
