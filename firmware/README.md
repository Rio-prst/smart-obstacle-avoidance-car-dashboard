# Smart Obstacle-Avoidance Car - ESP32 Firmware

Firmware ESP32 berbasis PlatformIO & Arduino framework untuk robot mobil otonom penghindar rintangan
dengan 3 sensor ultrasonik, LED sein, buzzer, dan telemetri realtime via MQTT.

---

## 1. Spesifikasi Hardware & Pinout

### A. Driver Motor (L298N / Dual H-Bridge)
| Sinyal | Pin ESP32 | Keterangan |
|---|---|---|
| **ENA** | GPIO 25 | PWM Motor Kiri |
| **IN1** | GPIO 26 | Motor Kiri Maju |
| **IN2** | GPIO 27 | Motor Kiri Mundur |
| **IN3** | GPIO 14 | Motor Kanan Maju |
| **IN4** | GPIO 32 | Motor Kanan Mundur |
| **ENB** | GPIO 33 | PWM Motor Kanan |

### B. Sensor Ultrasonik (HC-SR04)
| Sensor | TRIG Pin | ECHO Pin | Keterangan |
|---|---|---|---|
| **Depan** | GPIO 18 | GPIO 34 | Sensor utama penghindar rintangan |
| **Kiri** | GPIO 19 | GPIO 35 | Pemilihan arah belok |
| **Kanan** | GPIO 23 | GPIO 39 | Pemilihan arah belok |

*Catatan*: ECHO HC-SR04 berlevel 5V. Gunakan voltage divider (1kΩ & 2kΩ) ke GPIO 3.3V.
GPIO 34/35/39 adalah input-only.

### C. LED Sein, Buzzer, dan Keselamatan
| Komponen | Pin ESP32 | Keterangan |
|---|---|---|
| **LED Sein Kiri** | GPIO 21 | Aktif HIGH |
| **LED Sein Kanan** | GPIO 22 | Aktif HIGH |
| **Buzzer** | GPIO 13 | Aktif HIGH (ubah `BUZZER_ACTIVE_HIGH` bila aktif-LOW) |
| **Tombol STOP Fisik** | GPIO 17 | INPUT_PULLUP, falling edge |
| **Status LED** | GPIO 16 | Onboard LED indikator koneksi |

---

## 2. Perilaku Otonom (AUTO)

Logika mengikuti firmware autonomous terbaru:

1. Sensor depan membaca terus-menerus.
2. Depan > 25 cm: maju normal (PWM 205/235).
3. 18–25 cm: maju pelan (PWM 195/215), buzzer aktif.
4. ≤ 18 cm: STOP, mundur 650 ms, lalu scan kiri/kanan.
5. Sisi dengan jarak > 20 cm dianggap aman. Bila kedua sisi aman, pilih sisi yang lebih lapang.
6. LED sein menyala 350 ms sebelum pivot turn (PWM 225/225).
7. Bila kedua sisi tidak aman, mobil STOP dan scan ulang setiap 800 ms.
8. Ketiga sensor dibaca bergiliran setiap 70 ms agar telemetri kiri/kanan tetap live.

Nilai ambang dan PWM dapat diubah di `include/config.h`.

---

## 3. Konfigurasi Wi-Fi & EMQX Broker

1. Buka file `firmware/include/secrets.h` (atau salin dari `secrets.example.h` jika belum ada):
   ```cpp
   #define WIFI_SSID     "Nama_Hotspot_Anda"
   #define WIFI_PASSWORD "Password_Hotspot"

   #define MQTT_HOST     "x1234567.emqx.cloud"
   #define MQTT_PORT     8883
   #define MQTT_USE_TLS  true

   #define MQTT_CLIENT_ID "car01"
   #define MQTT_USERNAME  "car01"
   #define MQTT_PASSWORD  "password_mobil"
   ```
2. Pastikan username dan password yang sama sudah ditambahkan di **EMQX Dashboard → Authentication**.
3. Di backend (`backend/.env`), gunakan host yang sama dengan username `backend`.

---

## 4. Kompilasi dan Flash Firmware

### Menggunakan VSCode (Ekstensi PlatformIO IDE)
1. Buka folder `firmware` di VSCode dengan ekstensi **PlatformIO IDE** terpasang.
2. Klik ikon PlatformIO di sisi kiri:
   - **Build**: mengompilasi kode.
   - **Upload**: flash ke board ESP32.
   - **Monitor**: Serial Monitor (baud rate `115200`).

### Menggunakan Terminal / CLI
```bash
cd firmware

pio run              # kompilasi
pio run -t upload    # flash ke ESP32
pio device monitor -b 115200
```

---

## 5. Topik MQTT

| Topik | Arah | QoS | Deskripsi |
|---|---|---|---|
| `car/car01/telemetry` | ESP32 → BE | 0 | Telemetri 1 Hz (`dist_cm`, `left_cm`, `right_cm`, `pwm_left`, `pwm_right`, `state`, dll.) |
| `car/car01/status` | ESP32 → BE | 1 (Retain) | Status online & LWT |
| `car/car01/event` | ESP32 → BE | 1 | Event transisi (`BOOT`, `STOP`, `MAJU`, `PINDAI`, `BELOK`, `AVOID_DONE`, dll.) |
| `car/car01/cmd` | BE → ESP32 | 1 | Perintah (`START`, `STOP`, `SET_MODE`) |
| `car/car01/cmd/ack` | ESP32 → BE | 1 | Jawaban eksekusi perintah |
| `car/car01/config` | BE → ESP32 | 1 (Retain) | Pembaruan konfigurasi |
| `car/car01/drive` | BE → ESP32 | 0 | Kendali manual hold-to-move |
| `car/car01/ping` / `pong` | BE ↔ ESP32 | 0 | Pengukuran latensi RTT |

Detail payload ada di `docs/MQTT_SPEC.md`.
