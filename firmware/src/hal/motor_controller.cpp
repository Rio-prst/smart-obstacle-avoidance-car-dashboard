#include "motor_controller.h"
#include <esp_arduino_version.h>

#if !defined(ESP_ARDUINO_VERSION_MAJOR) || (ESP_ARDUINO_VERSION_MAJOR < 3)
const int LEDC_CH_LEFT = 0;
const int LEDC_CH_RIGHT = 1;
#endif

MotorController motor;

MotorController::MotorController()
    : _currentPwm(0), _speedLimit(DEFAULT_MAX_PWM),
      _pwmKiri(0), _pwmKanan(0), _gerak(GERAK_DIAM) {}

void MotorController::init() {
  pinMode(ENA, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);

  pinMode(ENB, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);

  setupPWM();

  _gerak = GERAK_MAJU; // paksa berhenti() menulis kondisi STOP
  berhenti();
}

void MotorController::setupPWM() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcAttach(ENA, PWM_FREQ, PWM_RES);
  ledcAttach(ENB, PWM_FREQ, PWM_RES);
#else
  ledcSetup(LEDC_CH_LEFT, PWM_FREQ, PWM_RES);
  ledcSetup(LEDC_CH_RIGHT, PWM_FREQ, PWM_RES);

  ledcAttachPin(ENA, LEDC_CH_LEFT);
  ledcAttachPin(ENB, LEDC_CH_RIGHT);
#endif
}

void MotorController::pwmKiri(int nilai) {
  nilai = constrain(nilai, 0, 255);
  _pwmKiri = nilai;

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcWrite(ENA, nilai);
#else
  ledcWrite(LEDC_CH_LEFT, nilai);
#endif
}

void MotorController::pwmKanan(int nilai) {
  nilai = constrain(nilai, 0, 255);
  _pwmKanan = nilai;

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcWrite(ENB, nilai);
#else
  ledcWrite(LEDC_CH_RIGHT, nilai);
#endif
}

void MotorController::writePwm(int speedKiri, int speedKanan) {
  pwmKiri(speedKiri);
  pwmKanan(speedKanan);
}

void MotorController::setSpeedLimit(int maxSpeed) {
  _speedLimit = constrain(maxSpeed, 0, 255);
}

void MotorController::motorKiri(int speed) {
  if (BALIK_MOTOR_KIRI) speed = -speed;
  speed = constrain(speed, -255, 255);

  if (speed > 0) {
    digitalWrite(IN1, HIGH);
    digitalWrite(IN2, LOW);
  } else if (speed < 0) {
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, HIGH);
  } else {
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, LOW);
  }

  pwmKiri(abs(speed));
}

void MotorController::motorKanan(int speed) {
  if (BALIK_MOTOR_KANAN) speed = -speed;
  speed = constrain(speed, -255, 255);

  if (speed > 0) {
    digitalWrite(IN3, HIGH);
    digitalWrite(IN4, LOW);
  } else if (speed < 0) {
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, HIGH);
  } else {
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, LOW);
  }

  pwmKanan(abs(speed));
}

void MotorController::gerak(int speedKiri, int speedKanan) {
  motorKiri(speedKiri);
  motorKanan(speedKanan);
  _currentPwm = (abs(speedKiri) + abs(speedKanan)) / 2;

  if (speedKiri > 0 && speedKanan > 0) {
    _gerak = GERAK_MAJU;
  } else if (speedKiri < 0 && speedKanan < 0) {
    _gerak = GERAK_MUNDUR;
  } else if (speedKiri < 0 && speedKanan > 0) {
    _gerak = GERAK_KIRI;
  } else if (speedKiri > 0 && speedKanan < 0) {
    _gerak = GERAK_KANAN;
  } else {
    _gerak = GERAK_DIAM;
  }
}

void MotorController::setGerak(int arah, int pwmKiriVal, int pwmKananVal) {
  if (arah == GERAK_DIAM) {
    pwmKiriVal = 0;
    pwmKananVal = 0;
  }

  pwmKiriVal = constrain(pwmKiriVal, 0, 255);
  pwmKananVal = constrain(pwmKananVal, 0, 255);

  if (_gerak == arah &&
      _pwmKiri == pwmKiriVal &&
      _pwmKanan == pwmKananVal) {
    return;
  }

  // Matikan PWM sebelum mengganti arah
  pwmKiri(0);
  pwmKanan(0);

  int arahKiri = 0;
  int arahKanan = 0;

  switch (arah) {
    case GERAK_MAJU:
      arahKiri = 1;
      arahKanan = 1;
      break;

    case GERAK_MUNDUR:
      arahKiri = -1;
      arahKanan = -1;
      break;

    case GERAK_KIRI:
      arahKiri = -1;
      arahKanan = 1;
      break;

    case GERAK_KANAN:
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

  digitalWrite(IN1, arahKiri > 0 ? HIGH : LOW);
  digitalWrite(IN2, arahKiri < 0 ? HIGH : LOW);
  digitalWrite(IN3, arahKanan > 0 ? HIGH : LOW);
  digitalWrite(IN4, arahKanan < 0 ? HIGH : LOW);

  delayMicroseconds(150);

  pwmKiri(pwmKiriVal);
  pwmKanan(pwmKananVal);

  _gerak = arah;
  _currentPwm = (abs(pwmKiriVal) + abs(pwmKananVal)) / 2;

  if (arah == GERAK_KIRI || arah == GERAK_KANAN) {
    Serial.print(arah == GERAK_KANAN ? "[PIVOT KANAN] " : "[PIVOT KIRI] ");
    Serial.print("RODA KIRI=");
    Serial.print(arahKiri > 0 ? "MAJU" : (arahKiri < 0 ? "MUNDUR" : "STOP"));
    Serial.print(" | RODA KANAN=");
    Serial.println(arahKanan > 0 ? "MAJU" : (arahKanan < 0 ? "MUNDUR" : "STOP"));
  }
}

void MotorController::berhenti() {
  setGerak(GERAK_DIAM, 0, 0);
}

void MotorController::maju() {
  gerak(_speedLimit, _speedLimit);
}

void MotorController::majuSpeed(int speed) {
  int s = constrain(speed, 0, _speedLimit);
  gerak(s, s);
}

void MotorController::mundur(int durasiMs) {
  int spd = (durasiMs > 0) ? SPEED_MUNDUR : _speedLimit;
  gerak(-spd, -spd);
  if (durasiMs > 0) {
    delay(durasiMs);
    berhenti();
  }
}

void MotorController::putarKiri(int durasiMs) {
  int spd = (durasiMs > 0) ? SPEED_PUTAR : _speedLimit;
  gerak(-spd, spd);
  if (durasiMs > 0) {
    delay(durasiMs);
    berhenti();
  }
}

void MotorController::putarKanan(int durasiMs) {
  int spd = (durasiMs > 0) ? SPEED_PUTAR : _speedLimit;
  gerak(spd, -spd);
  if (durasiMs > 0) {
    delay(durasiMs);
    berhenti();
  }
}
