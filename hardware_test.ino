#include <Wire.h>
#include <WiFi.h>
#include <U8g2lib.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
const char *WIFI_NAME = "YOUR_WIFI_NAME";
const char *WIFI_PASS = "YOUR_WIFI_PASSWORD";

int gpsPin = 17, foundPin = 0;
unsigned long bytes = 0, switched = 0;

bool there(int address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void setup() {
  Serial.begin(115200);
  Wire.begin(8, 9);
  Wire.setTimeOut(50);
  oled.begin();
  Serial1.begin(9600, SERIAL_8N1, gpsPin, -1);
  WiFi.begin(WIFI_NAME, WIFI_PASS);
}

void loop() {
  while (Serial1.available()) {
    char c = Serial1.read();
    Serial.write(c);
    bytes++;
    if (c == '$') foundPin = gpsPin;
  }
  if (!foundPin && millis() - switched > 3000) {   // try the other wire
    switched = millis();
    gpsPin = gpsPin == 17 ? 18 : 17;
    Serial1.end();
    Serial1.begin(9600, SERIAL_8N1, gpsPin, -1);
  }

  static unsigned long last = 0;
  if (millis() - last < 500) return;
  last = millis();

  char line[5][28];
  snprintf(line[0], 28, "MPU 0x69: %s", there(0x69) ? "OK" : "MISSING");
  snprintf(line[1], 28, "0x68 (RTC): %s", there(0x68) ? "OK" : "MISSING");

  int ax = 0, ay = 0;
  if (there(0x69)) {
    Wire.beginTransmission(0x69);
    Wire.write(0x6B); Wire.write(0);
    Wire.endTransmission();
    Wire.beginTransmission(0x69);
    Wire.write(0x3B);
    Wire.endTransmission(false);
    Wire.requestFrom(0x69, 4);
    int16_t x = Wire.read() << 8; x |= Wire.read();
    int16_t y = Wire.read() << 8; y |= Wire.read();
    ax = x / 164; ay = y / 164;
  }
  snprintf(line[2], 28, "Tilt x%d y%d", ax, ay);
  if (foundPin) snprintf(line[3], 28, "GPS OK on pin %d", foundPin);
  else snprintf(line[3], 28, "GPS none, bytes %lu", bytes);
  snprintf(line[4], 28, "WiFi: %s",
           WiFi.status() == WL_CONNECTED ? "OK" : "not connected");

  oled.clearBuffer();
  oled.setFont(u8g2_font_6x12_tr);
  for (int i = 0; i < 5; i++) {
    oled.drawStr(0, 11 + i * 12, line[i]);
    Serial.println(line[i]);
  }
  oled.sendBuffer();
}
