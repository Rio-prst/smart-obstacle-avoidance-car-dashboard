#pragma once

#include <Arduino.h>

// =============================================================================
// PIN DEFINITIONS - ESP32 SMART OBSTACLE CAR
// Sesuai wiring L298N, 3x HC-SR04, LED sein, dan buzzer
// =============================================================================

// --- Motor Driver Pins (L298N / Dual H-Bridge) ---
#define ENA 25   // PWM Motor Kiri
#define IN1 26   // Motor Kiri Maju
#define IN2 27   // Motor Kiri Mundur

#define IN3 14   // Motor Kanan Maju
#define IN4 32   // Motor Kanan Mundur
#define ENB 33   // PWM Motor Kanan

// --- Ultrasonic Sensor (HC-SR04) ---
#define TRIG_DEPAN 18
#define ECHO_DEPAN 34
#define TRIG_KIRI 19
#define ECHO_KIRI 35
#define TRIG_KANAN 23
#define ECHO_KANAN 39

// Alias lama untuk API satu sensor depan (mode MANUAL)
#define TRIG_SENSOR TRIG_DEPAN
#define ECHO_SENSOR ECHO_DEPAN

// --- LED Sein & Buzzer ---
#define LED_KIRI 21
#define LED_KANAN 22
#define BUZZER 13

// --- Safety & Peripherals ---
#define PIN_STOP_BTN 17   // Tombol Stop Fisik (INPUT_PULLUP, Falling Edge)
#define PIN_LED_STATUS 16 // Onboard LED status koneksi
