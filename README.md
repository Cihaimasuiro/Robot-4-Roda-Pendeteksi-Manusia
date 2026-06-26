# 🤖 IoT SAR Robot (ESP8266 & ESP32) with Blynk Telemetry

Sebuah proyek robotika *Search and Rescue* (SAR) berbasis Internet of Things. Robot ini dirancang untuk pemantauan jarak jauh melalui integrasi aplikasi Blynk, dilengkapi dengan sistem deteksi rintangan otomatis, serta pemantauan pergerakan (PIR) dan tingkat kebisingan (Sound) secara *real-time*. 

Repository ini berisi dua versi basis kode yang dikembangkan untuk dua arsitektur mikrokontroler yang berbeda: **ESP8266** (versi original) dan **ESP32** (versi *porting* dengan optimasi ADC dan pinout).

📖 **Artikel Blog & Dokumentasi Perakitan:** [Baca selengkapnya di sini](https://www.gamasti.my.id/blog/ZvGmBn6U8LHY1fqgdEme)

---

## 📂 Struktur Repository

* `/ESP8266_SAR_Robot` - Berisi kode sumber untuk NodeMCU ESP8266.
* `/ESP32_SAR_Robot` - Berisi kode sumber yang dioptimalkan untuk ESP32 Development Board.

## ✨ Fitur Utama

* **Cross-Platform Compatibility:** Tersedia untuk ekosistem ESP8266 dan ESP32.
* **Dual Mode Control:** Mendukung kontrol manual melalui D-Pad di aplikasi Blynk dan mode Otomatis (Auto Mode) untuk menghindari rintangan secara mandiri.
* **Real-time Telemetry (Blynk SuperChart):** Mengirimkan aliran data dari sensor PIR (Motion) dan KY-037 (Sound) ke Blynk SuperChart.
* **Fixed Speed Propulsion:** Modifikasi penggerak L298N beroperasi pada kecepatan penuh (tanpa kontrol PWM) untuk membebaskan pin krusial guna menghindari konflik I/O mikrokontroler.
* **On-board Diagnostics:** Layar LCD 16x2 via I2C untuk menampilkan status pergerakan, mode kontrol, pembacaan tingkat suara (0-100%), dan alamat IP lokal.

## 🔌 Konfigurasi Pin (Pinout Mapping)

Karena perbedaan arsitektur, pemetaan pin disesuaikan agar tidak terjadi konflik I2C, *boot-strapping*, atau interferensi Wi-Fi pada masing-masing *board*.

### Versi ESP8266
| Komponen | Pin Modul | Pin ESP8266 | Keterangan |
| :--- | :--- | :--- | :--- |
| **L298N** | IN1 / IN2 | D0 / D1 | Arah Kemudi |
| **L298N** | IN3 / IN4 | D2 / D3 | Arah Penggerak |
| **PIR Sensor**| OUT | D5 | Deteksi Gerakan |
| **LCD I2C** | SDA / SCL | D6 / D7 | Komunikasi I2C |
| **Sound Sensor**| A0 | A0 | Input Analog (10-bit) |

### Versi ESP32
| Komponen | Pin Modul | Pin ESP32 (GPIO) | Keterangan |
| :--- | :--- | :--- | :--- |
| **L298N** | IN1 / IN2 | GPIO 25 / 26 | Arah Kemudi |
| **L298N** | IN3 / IN4 | GPIO 27 / 14 | Arah Penggerak |
| **PIR Sensor**| OUT | GPIO 13 | Deteksi Gerakan |
| **LCD I2C** | SDA / SCL | GPIO 21 / 22 | Komunikasi I2C Default |
| **Sound Sensor**| A0 | GPIO 34 | Input Analog (12-bit, ADC1) |

> **Catatan Hardware:** Pin ENA dan ENB pada modul L298N dihubungkan langsung ke tegangan 5V menggunakan *jumper* bawaan modul untuk memastikan motor berjalan pada kecepatan penuh (*Full Speed Mode*).

## 📱 Konfigurasi Aplikasi Blynk

Konfigurasikan *Virtual Pins* pada Datastream Blynk Anda sebagai berikut:
* `V4` : Stop Button (Mode: PUSH)
* `V9` : Auto Mode Toggle Switch
* `V11` s/d `V14` : Tombol Arah Forward, Left, Right, Backward (Mode: PUSH)
* `V15` : Labeled Value (Status Sensor PIR)
* `V16` : Datastream SuperChart (Nilai PIR: 0 atau 100)
* `V17` : Gauge / SuperChart (Persentase Tingkat Suara 0-100%)

## 🚀 Cara Penggunaan

1. *Clone* repository ini: `git clone https://github.com/Cihaimasuiro/esp-blynk-sar-robot.git`
2. Buka folder sesuai dengan mikrokontroler yang Anda miliki (ESP8266 atau ESP32).
3. Buka file `.ino` menggunakan **Arduino IDE**.
4. Instal *library* pendukung: `Blynk` dan `LiquidCrystal I2C`.
5. Sesuaikan kredensial di dalam kode:
   ```cpp
   #define BLYNK_AUTH_TOKEN "TOKEN_ANDA"
   const char* ssid = "NAMA_WIFI_ANDA";
   const char* password = "PASSWORD_WIFI_ANDA";