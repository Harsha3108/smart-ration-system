// Simple test sketch for R307 fingerprint sensor
// Prints sensor status and tries a single scan

#include <Arduino.h>
#include "../Adafruit_Fingerprint.h"

#define R307_RX_PIN 16 // ESP32 RX2 -> sensor TX
#define R307_TX_PIN 17 // ESP32 TX2 -> sensor RX

HardwareSerial mySerial(2);
Adafruit_Fingerprint finger(&mySerial);

void setup() {
  Serial.begin(115200);
  while (!Serial) { delay(10); }
  Serial.println("\n--- R307 Fingerprint Sensor Test ---");

  const uint32_t baud = 57600;
  // Init UART2 with fixed pins
  mySerial.begin(baud, SERIAL_8N1, R307_RX_PIN, R307_TX_PIN);
  delay(100);
  finger.begin(baud);
  if (finger.verifyPassword()) {
    Serial.println("[OK] Sensor responded to verifyPassword().");
  } else {
    Serial.println("[ERROR] verifyPassword() failed – check wiring / power!");
    while (1) delay(1);
  }

  Serial.println("Place a finger on the sensor now...");
  // Wait for a finger and try to capture an image
  int p = -1;
  unsigned long start = millis();
  while (millis() - start < 10000 && p != FINGERPRINT_OK) { // 10‑s timeout
    p = finger.getImage();
    if (p == FINGERPRINT_OK) {
      Serial.println("[OK] Finger image captured!");
      // Convert to template (just to prove conversion works)
      p = finger.image2Tz(1);
      if (p == FINGERPRINT_OK) {
        Serial.println("[OK] Image converted to template.");
      } else {
        Serial.println("[WARN] Image to template conversion failed.");
      }
    } else if (p == FINGERPRINT_NOFINGER) {
      // keep waiting
    } else {
      Serial.print("[WARN] getImage() returned ");
      Serial.println(p);
    }
    delay(200);
  }

  if (p != FINGERPRINT_OK) {
    Serial.println("[FAIL] No finger detected within timeout.");
  }
}

void loop() {
  // nothing – test runs once in setup()
}
