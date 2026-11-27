#pragma once

#include <Arduino.h>

// =============================================================================
// ENUMS & TYPES DEFINITIONS SINKRON DENGAN MQTT_SPEC.md & API_CONTRACT.md
// =============================================================================

enum Mode {
  MODE_AUTO,
  MODE_MANUAL
};

enum State {
  STATE_STOP,
  STATE_MAJU,
  STATE_PINDAI,
  STATE_BELOK
};

enum StopReason {
  REASON_NONE,
  REASON_OBSTACLE,
  REASON_NO_PATH,
  REASON_CMD,
  REASON_SENSOR_FAIL,
  REASON_BUTTON,
  REASON_BOOT,
  REASON_MANUAL_IDLE
};

enum DriveDir {
  DIR_S,
  DIR_F,
  DIR_B,
  DIR_L,
  DIR_R
};

inline const char* modeToString(Mode m) {
  switch (m) {
    case MODE_AUTO: return "AUTO";
    case MODE_MANUAL: return "MANUAL";
    default: return "AUTO";
  }
}

inline const char* stateToString(State s) {
  switch (s) {
    case STATE_STOP: return "STOP";
    case STATE_MAJU: return "MAJU";
    case STATE_PINDAI: return "PINDAI";
    case STATE_BELOK: return "BELOK";
    default: return "STOP";
  }
}

inline const char* reasonToString(StopReason r) {
  switch (r) {
    case REASON_OBSTACLE: return "OBSTACLE";
    case REASON_NO_PATH: return "NO_PATH";
    case REASON_CMD: return "CMD";
    case REASON_SENSOR_FAIL: return "SENSOR_FAIL";
    case REASON_BUTTON: return "BUTTON";
    case REASON_BOOT: return "BOOT";
    case REASON_MANUAL_IDLE: return "MANUAL_IDLE";
    default: return nullptr;
  }
}
