# SISTEM KERAN AIR OTOMATIS DAN PEMANTAUAN KETINGGIAN TANGKI BERBASIS IoT MENGGUNAKAN ESP32

## 1. Deskripsi Project

Smart Water System merupakan project berbasis Internet of Things (IoT) yang dirancang untuk mengotomatisasi penggunaan air dan memantau ketinggian air pada tangki menggunakan mikrokontroler ESP32.

Sistem ini menggunakan sensor infrared untuk mendeteksi keberadaan tangan dan sensor ultrasonic untuk mengukur jarak serta ketinggian air. Data hasil pembacaan sensor dikirimkan melalui MQTT dan dapat dipantau menggunakan aplikasi Blynk.

## 2. Tujuan Project

- Membuat sistem keran air otomatis menggunakan ESP32.
- Mendeteksi keberadaan tangan menggunakan sensor infrared.
- Mengukur ketinggian air menggunakan sensor ultrasonic.
- Mengontrol pompa air secara otomatis.
- Memberikan peringatan menggunakan buzzer.
- Memantau kondisi sistem melalui teknologi IoT.

## 3. Komponen Hardware

- ESP32 DevKit V1
- Sensor Infrared (IR)
- Sensor Ultrasonic HC-SR04
- Buzzer
- Relay
- Pompa air
- Kabel jumper dan breadboard

## 4. Software dan Teknologi

- Arduino IDE
- Bahasa pemrograman C/C++
- MQTT
- MQTTX
- HiveMQ Cloud
- Blynk IoT

## 5. Fitur Sistem

1. Deteksi tangan secara otomatis menggunakan sensor infrared.
2. Pengukuran ketinggian air menggunakan sensor ultrasonic.
3. Pengendalian pompa air berdasarkan kondisi sistem.
4. Peringatan kondisi air menggunakan buzzer.
5. Pengiriman data sensor melalui MQTT.
6. Pemantauan kondisi sistem melalui Blynk.

## 6. File Project

- `Project_UAS_IOT_5.ino` : File program utama untuk ESP32.

## 7. Identitas Project

**Nama Project:** Smart Water System

**Kelompok:** 5

**Platform:** ESP32

**Bidang:** Internet of Things (IoT)
