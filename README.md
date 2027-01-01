# Bloomberry OS

ESP32-S3 watch: games, music, GPS map, world clock and a Bluetooth website.

## Install
1. Arduino libraries: U8g2, RTClib, TinyGPSPlus. Board: ESP32S3 Dev Module (Huge APP partition).
2. Upload `adventure_watch/adventure_watch.ino`.
3. Open `index.html` in Chrome or Edge and connect. PIN 1234.

## Wiring
OLED, DS3231, MPU6050: SDA 8, SCL 9. MPU6050 AD0 to 3V3.
Encoder: CLK 4, DT 5, SW 6. Buzzer: 7. GPS: TX to 17, RX to 18.
