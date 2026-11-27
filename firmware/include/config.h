#pragma once

#include <Arduino.h>

// =============================================================================
// GLOBAL CONFIGURATION & DEFAULTS
// Nilai AUTO mengikuti firmware autonomous terbaru (V4).
// =============================================================================

#define FIRMWARE_VERSION       "0.2.0"
#define DEFAULT_DEVICE_ID      "car01"

// --- Nilai Ambang Default (Bisa diperbarui dinamis via topic config) ---
#define DEFAULT_STOP_CM        18
#define DEFAULT_RESUME_CM      25
#define DEFAULT_MAX_PWM        235
#define DEFAULT_MANUAL_MAX_PWM 150

// --- Ambang Jarak AUTO (cm) ---
#define MULAI_PELAN_CM         25.0f
#define BATAS_BERHENTI_CM      18.0f
#define SAMPING_AMAN_CM        20.0f

// --- PWM AUTO (0-255), kiri/kanan terpisah ---
#define PWM_MAJU_KIRI          195
#define PWM_MAJU_KANAN         235
#define PWM_PELAN_KIRI         195
#define PWM_PELAN_KANAN        225
#define PWM_MUNDUR_KIRI        225
#define PWM_MUNDUR_KANAN       245
#define PWM_BELOK_KIRI         225
#define PWM_BELOK_KANAN        225

// --- Durasi Manuver AUTO (ms) ---
#define DURASI_MUNDUR_MS             650UL
#define DURASI_BELOK_MS              470UL
#define JEDA_SEBELUM_MUNDUR_MS       200UL
#define JEDA_SETELAH_MUNDUR_MS       250UL
#define JEDA_SEN_SEBELUM_BELOK_MS    350UL
#define JEDA_SETELAH_BELOK_MS        250UL
#define TUNGGU_SAMPING_MS            800UL

// --- Ultrasonic ---
#define JEDA_PING_MS           70UL
#define TIMEOUT_ECHO_US        25000UL
#define SENSOR_MAX_AGE_MS      750UL

// --- LED Sein & Buzzer ---
#define JEDA_KEDIP_MS          300UL
#define BUZZER_ON_MS           150UL
#define BUZZER_OFF_MS          450UL
#define BUZZER_ACTIVE_HIGH     true

// --- Opsi Uji / Kalibrasi ---
#define TES_SENSOR_SAJA        false
#define BALIK_MOTOR_KIRI       false
#define BALIK_MOTOR_KANAN      false

// --- Kecepatan API MANUAL (legacy, non-blocking API tetap tersedia) ---
#define SPEED_MUNDUR           165
#define SPEED_PUTAR            190
#define WAKTU_MUNDUR           250
#define WAKTU_PUTAR            400

// --- Konfigurasi PWM ---
#define PWM_FREQ               1500
#define PWM_RES                8

// --- Timing Interval Telemetri & Loop ---
#define TELEMETRY_INTERVAL_MS  1000UL
#define SENSOR_READ_DELAY_MS   50UL
