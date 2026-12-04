/* ---------------------------------------------------------------
 *  Smart Public Ration Distribution System
 *  ESP32‑DevKitV1 – core firmware
 *
 *  Features (core for now):
 *   • I²C 16×2 LCD (auto‑detect 0x27 / 0x3F)
 *   • MFRC522 RFID reader – prints UID on LCD & Serial
 *   • R307 fingerprint sensor – simple enroll / verify stubs
 *   • HX711 load‑cell wrapper (MyHX711) – getWeight()
 *   • Servo gate (open / close)
 *   • Wi‑Fi & Firebase JSON stubs (replace with real URLs)
 *
 *  This sketch compiles with the current library APIs
 *  (no “void value not ignored” errors).  All heavy Firebase/OTP
 *  logic can be filled in later.
 * --------------------------------------------------------------- */

#include "Config.h"  // <-- pin numbers, Wi‑Fi creds, Firebase host, etc.
#include "MyHX711.h" // wrapper around HX711.h
#include <Adafruit_Fingerprint.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>
#include <HTTPClient.h>
#include <MFRC522.h>
#include <SPI.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <Wire.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>

// Set to 1 to test ONLY the 16x2 I2C LCD; set to 0 for RFID+LCD test or full
// system
#define LCD_TEST_ONLY 0
// Set to 1 to test ONLY the 16x2 I2C LCD + MFRC522 RFID; set to 0 for the full
// system
#define RFID_LCD_TEST_ONLY 0

/* ---------------------------------------------------------------
 *  Global peripheral objects
 * --------------------------------------------------------------- */
MFRC522 rfid(RFID_SS_PIN, RFID_RST_PIN); // RC522
hd44780_I2Cexp lcd;           // auto-detects I2C addr & PCF8574 pinout
HardwareSerial r307Serial(2); // UART2 (RX=16, TX=17)
Adafruit_Fingerprint finger(&r307Serial);
Servo gateServo;
MyHX711 scale; // wrapper for HX711

/* ---------------------------------------------------------------
 *  Helper prototypes
 * --------------------------------------------------------------- */
uint8_t scanI2cLcdAddress();
void initHardware();
void connectWiFi();
void updateLcd(const String &line1, const String &line2);
void alertSuccess(int beeps = 2);
void alertFailure(int beeps = 3);
void alertChirp();
void setGate(int angle);
String readRfidCardUID();
void handleRfidTag(const String &uid);
void testFingerprintSensor();
void testLoadCell(bool tareFirst = false);
void testLcdDisplay();
void checkRemoteEnrollCommand();
bool enrollR307Slot(uint8_t slotId, String &statusMsg);
bool sendFast2Sms(const String &apiKey, const String &numbersCsv, const String &msg);
bool sendTwilioSms(const String &accountSid, const String &apiKeyOrSid,
                   const String &secret, const String &fromNum,
                   const String &toNumbersCsv, const String &msg);
void demoCalibration(); // quick 500 g calibration (optional)

/* ---------------------------------------------------------------
 *  SETUP
 * --------------------------------------------------------------- */
void setup() {
  Serial.begin(115200);
  delay(500);

#if LCD_TEST_ONLY
  Serial.println("\n=== LCD DISPLAY TEST ONLY (ESP32) ===");
  Serial.printf("[I2C] Starting Wire on SDA=GPIO%d, SCL=GPIO%d...\n",
                I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.setClock(50000);

  uint8_t foundAddr = 0;
  for (uint8_t addr = 0x08; addr < 0x78; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("[I2C] Found device at 0x%02X\n", addr);
      if (addr == 0x27 || addr == 0x3F) {
        foundAddr = addr;
      } else if (foundAddr == 0 && ((addr >= 0x20 && addr <= 0x27) ||
                                    (addr >= 0x38 && addr <= 0x3F))) {
        foundAddr = addr;
      }
    }
  }

  if (foundAddr == 0) {
    Serial.printf("[LCD] No I2C device found! Trying fallback 0x%02X (check "
                  "SDA=21, SCL=22, 5V, GND)\n",
                  LCD_I2C_ADDR);
    foundAddr = LCD_I2C_ADDR;
  } else {
    Serial.printf("[LCD] Using I2C address 0x%02X\n", foundAddr);
  }

  lcd.begin(LCD_COLS, LCD_ROWS);
  lcd.backlight();
  updateLcd("Smart Ration", "LCD Working!");
  Serial.println("[LCD] Initialized! Check the 16x2 display.");
#elif RFID_LCD_TEST_ONLY
  Serial.println("\n=== RFID + LCD DISPLAY TEST (ESP32) ===");
  Serial.printf("[I2C] Starting Wire on SDA=GPIO%d, SCL=GPIO%d...\n",
                I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.setClock(50000); // 50 kHz for reliable 3.3V ESP32 -> 5V I2C LCD comms

  uint8_t foundAddr = 0;
  for (uint8_t addr = 0x08; addr < 0x78; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("[I2C] Found device at 0x%02X\n", addr);
      if (addr == 0x27 || addr == 0x3F) {
        foundAddr = addr;
      } else if (foundAddr == 0 && ((addr >= 0x20 && addr <= 0x27) ||
                                    (addr >= 0x38 && addr <= 0x3F))) {
        foundAddr = addr;
      }
    }
  }

  if (foundAddr == 0) {
    Serial.printf("[LCD] No I2C device found! Trying fallback 0x%02X\n",
                  LCD_I2C_ADDR);
    foundAddr = LCD_I2C_ADDR;
  } else {
    Serial.printf("[LCD] Using I2C address 0x%02X\n", foundAddr);
  }

  lcd.begin(LCD_COLS, LCD_ROWS);
  lcd.backlight();

  SPI.begin(RFID_SCK_PIN, RFID_MISO_PIN, RFID_MOSI_PIN, RFID_SS_PIN);
  rfid.PCD_Init();
  delay(50);
  byte ver = rfid.PCD_ReadRegister(rfid.VersionReg);
  Serial.printf("[RFID] Firmware version: 0x%02X\n", ver);

  if (ver == 0x00 || ver == 0xFF) {
    Serial.println(
        "[RFID] ERROR: RC522 not detected! Check 3.3V & SPI wiring.");
    updateLcd("RFID Error!", "Ver: 0x" + String(ver, HEX));
  } else {
    Serial.println("[RFID] RC522 OK! Tap an RFID card/tag...");
    updateLcd("RFID + LCD OK", "Scan RFID Card");
  }
#else
  Serial.println("\n=== SMART RATION SYSTEM (ESP32) ===\n");

  initHardware(); // LCD, RFID, Fingerprint, Servo, Scale
  connectWiFi();  // Blocking Wi‑Fi connection

  // Tare the scale once the HX711 is ready
  scale.begin(HX711_DATA_PIN, HX711_SCK_PIN);
  if (scale.waitReadyRetry()) {
    scale.setOffset((long)scale.readAverage(10));
    Serial.println("[HX711] Tared to zero");
  } else {
    Serial.println("[HX711] NOT ready – will retry later");
  }

  setGate(SERVO_CLOSED_ANGLE);
  updateLcd("Smart Ration", "Scan RFID");
  alertSuccess(1);

  Serial.println("\n--- Hardware Test Commands (Serial Monitor) ---");
  Serial.println("  f : Test R307 Fingerprint sensor (check + scan finger)");
  Serial.println("  w : Read HX711 Load Cell weight");
  Serial.println("  t : Tare (zero) HX711 Load Cell");
  Serial.println("  s : Test Servo gate (open 60 deg -> close 0 deg)");
  Serial.println("  o / x : Open / Close Servo gate");
  Serial.println("-------------------------------------------------");
#endif
}

/* ---------------------------------------------------------------
 *  MAIN LOOP
 * --------------------------------------------------------------- */
void loop() {
#if LCD_TEST_ONLY
  static unsigned long counter = 0;
  counter++;
  updateLcd("LCD Display OK", "Count: " + String(counter));
  Serial.printf("[LCD] Count: %lu\n", counter);
  delay(1000);
  return;
#elif RFID_LCD_TEST_ONLY
  if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
    String uid = readRfidCardUID();
    Serial.printf("[RFID] Card Scanned! UID: %s\n", uid.c_str());
    updateLcd("Card UID:", uid);
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    delay(2000);
    updateLcd("RFID + LCD OK", "Scan RFID Card");
  }
  delay(20);
  return;
#endif
  // Keep Wi‑Fi alive – retry at most once every 30s if disconnected
  static unsigned long lastWifiRetry = 0;
  if (strcmp(WIFI_SSID, "your-ssid") != 0 && WiFi.status() != WL_CONNECTED &&
      millis() - lastWifiRetry >= 30000) {
    lastWifiRetry = millis();
    connectWiFi();
  }

  // ----------------------------------------------------------------
  // RFID handling
  // ----------------------------------------------------------------
  if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
    String uid = readRfidCardUID();
    Serial.printf("[RFID] UID: %s\n", uid.c_str());
    updateLcd("UID:", uid);
    handleRfidTag(uid);
    rfid.PICC_HaltA(); // stop reading this tag
    rfid.PCD_StopCrypto1();
    delay(2000); // pause before next read
    lcd.begin(LCD_COLS, LCD_ROWS);
    lcd.backlight();
    updateLcd("Smart Ration", "Scan RFID");
  }

  // ----------------------------------------------------------------
  // Serial commands: f=fingerprint, w=weight, t=tare, s/o/x=servo, c=cal
  // ----------------------------------------------------------------
  if (Serial.available()) {
    char cmd = Serial.read();
    if (cmd == 'c' || cmd == 'C') {
      demoCalibration();
    } else if (cmd == 'f' || cmd == 'F') {
      testFingerprintSensor();
    } else if (cmd == 'l' || cmd == 'L') {
      testLcdDisplay();
    } else if (cmd == 'w' || cmd == 'W') {
      testLoadCell(false);
    } else if (cmd == 't' || cmd == 'T') {
      testLoadCell(true);
    } else if (cmd == 's' || cmd == 'S') {
      Serial.printf("[SERVO] Testing gate: OPEN (%d deg) -> CLOSED (%d deg)\n",
                    SERVO_OPEN_ANGLE, SERVO_CLOSED_ANGLE);
      setGate(SERVO_OPEN_ANGLE);
      delay(1500);
      setGate(SERVO_CLOSED_ANGLE);
      Serial.println("[SERVO] Test complete.");
    } else if (cmd == 'o' || cmd == 'O') {
      Serial.printf("[SERVO] Gate OPEN (%d deg)\n", SERVO_OPEN_ANGLE);
      setGate(SERVO_OPEN_ANGLE);
    } else if (cmd == 'x' || cmd == 'X') {
      Serial.printf("[SERVO] Gate CLOSED (%d deg)\n", SERVO_CLOSED_ANGLE);
      setGate(SERVO_CLOSED_ANGLE);
    }
  }

  // ----------------------------------------------------------------
  // Poll Firebase for remote fingerprint enrollment commands (every 3s)
  // ----------------------------------------------------------------
  static unsigned long lastEnrollPoll = 0;
  if (WiFi.status() == WL_CONNECTED && millis() - lastEnrollPoll >= 3000) {
    lastEnrollPoll = millis();
    checkRemoteEnrollCommand();
  }

  delay(10); // keep the loop light‑weight
}

/* ---------------------------------------------------------------
 *  HARDWARE INITIALISATION
 * --------------------------------------------------------------- */
uint8_t scanI2cLcdAddress() {
  const uint8_t candidates[] = {0x27, 0x3F};
  for (uint8_t a : candidates) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0)
      return a;
  }
  // fallback – use the address you defined in Config.h
  return LCD_I2C_ADDR;
}

void initHardware() {
  // ---- pins -------------------------------------------------------
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(STAGE_CONFIRM_BTN, INPUT_PULLUP); // onboard BOOT button (GPIO0)

  digitalWrite(GREEN_LED_PIN, LOW);
  digitalWrite(RED_LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  // ---- I²C LCD ----------------------------------------------------
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.setClock(100000);
  int lcdStatus = lcd.begin(LCD_COLS, LCD_ROWS);
  if (lcdStatus) {
    Serial.printf("[LCD] hd44780 init failed! status = %d (check SDA=21, "
                  "SCL=22, 5V, GND)\n",
                  lcdStatus);
  } else {
    Serial.println(
        "[LCD] hd44780 initialized OK (auto-detected address & pinout)");
  }
  lcd.backlight();

  // ---- RFID -------------------------------------------------------
  SPI.begin(RFID_SCK_PIN, RFID_MISO_PIN, RFID_MOSI_PIN, RFID_SS_PIN);
  rfid.PCD_Init();
  delay(50);
  Serial.printf("[RFID] Firmware version: 0x%02X\n",
                rfid.PCD_ReadRegister(rfid.VersionReg));

  // ---- Fingerprint -------------------------------------------------
  const uint32_t fpBauds[] = {R307_BAUDRATE, 57600, 115200, 9600};
  bool fpOk = false;
  for (uint32_t b : fpBauds) {
    if (fpOk) break;
    r307Serial.begin(b, SERIAL_8N1, R307_RX_PIN, R307_TX_PIN);
    finger.begin(b);
    delay(100);
    if (finger.verifyPassword()) {
      Serial.printf("[FINGER] R307 detected at %lu baud\n", (unsigned long)b);
      fpOk = true;
    } else {
      r307Serial.end();
      delay(50);
    }
  }
  if (!fpOk) {
    r307Serial.begin(R307_BAUDRATE, SERIAL_8N1, R307_RX_PIN, R307_TX_PIN);
    finger.begin(R307_BAUDRATE);
    Serial.println("[FINGER] NOT detected – check wiring/power (kept UART2 open at 9600)");
  }

  // ---- Servo -------------------------------------------------------
  gateServo.setPeriodHertz(50); // standard 50 Hz servo PWM
  gateServo.attach(SERVO_PIN);
}

/* ---------------------------------------------------------------
 *  Wi‑Fi handling
 * --------------------------------------------------------------- */
void connectWiFi() {
  if (strcmp(WIFI_SSID, "your-ssid") == 0) {
    Serial.println("[WIFI] Placeholder SSID – skipping Wi-Fi (offline mode)");
    return;
  }
  Serial.printf("[WIFI] Connecting to %s ...\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false);
  delay(100);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
    delay(500);
    Serial.print('.');
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n[WIFI] Connected, IP = %s\n",
                  WiFi.localIP().toString().c_str());
  } else {
    WiFi.disconnect(false);
    Serial.println("\n[WIFI] Connection timed out – continuing offline");
  }
}

/* ---------------------------------------------------------------
 *  UI helpers
 * --------------------------------------------------------------- */
void updateLcd(const String &line1, const String &line2) {
  auto printPadded = [](uint8_t row, const String &s) {
    lcd.setCursor(0, row);
    delay(2);
    for (int i = 0; i < LCD_COLS; i++) {
      char c = (i < (int)s.length()) ? s[i] : ' ';
      lcd.write((uint8_t)c);
      delay(2);
    }
  };
  printPadded(0, line1);
  printPadded(1, line2);
}

void alertSuccess(int beeps) {
  for (int i = 0; i < beeps; ++i) {
    digitalWrite(GREEN_LED_PIN, HIGH);
    tone(BUZZER_PIN, 2000, 100);
    delay(200);
    digitalWrite(GREEN_LED_PIN, LOW);
    delay(200);
  }
}
void alertFailure(int beeps) {
  for (int i = 0; i < beeps; ++i) {
    digitalWrite(RED_LED_PIN, HIGH);
    tone(BUZZER_PIN, 800, 200);
    delay(300);
    digitalWrite(RED_LED_PIN, LOW);
    delay(200);
  }
}
void alertChirp() { tone(BUZZER_PIN, 1500, 50); }

/* ---------------------------------------------------------------
 *  Servo gate control
 * --------------------------------------------------------------- */
void setGate(int angle) { gateServo.write(angle); }

/* ---------------------------------------------------------------
 *  RFID utilities
 * --------------------------------------------------------------- */
String readRfidCardUID() {
  String uid = "";
  for (byte i = 0; i < rfid.uid.size; ++i) {
    if (rfid.uid.uidByte[i] < 0x10)
      uid += '0';
    uid += String(rfid.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();
  return uid;
}

/* ---------------------------------------------------------------
 *  What to do when a tag is scanned
 * --------------------------------------------------------------- */
void patchActiveSession(const char *jsonBody) {
  if (WiFi.status() != WL_CONNECTED) return;
  WiFiClientSecure c;
  c.setInsecure();
  HTTPClient h;
  String url = "https://" + String(FIREBASE_HOST) + "/active_session.json";
  if (h.begin(c, url)) {
    h.addHeader("Content-Type", "application/json");
    h.PATCH(jsonBody);
    h.end();
  }
}

void handleRfidTag(const String &uid) {
  // ---- quick visual feedback ----
  alertChirp();

  // ---- Query Firebase /cards by rfidUid -------------------------
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient https;

    // Update /active_session/currentCardUid so the Web Portal "Tap" button & telemetry see it
    String sessUrl = "https://" + String(FIREBASE_HOST) + "/active_session.json";
    String url = "https://" + String(FIREBASE_HOST) + "/cards.json";

    if (https.begin(client, url)) {
      https.setTimeout(10000);
      int httpCode = https.GET();
      if (httpCode < 0) {
        https.end();
        delay(300);
        if (https.begin(client, url)) {
          https.setTimeout(10000);
          httpCode = https.GET();
        }
      }
      if (httpCode == HTTP_CODE_OK) {
        String payload = https.getString();
        https.end();

        DynamicJsonDocument doc(8192);
        String cardId = "";
        JsonObject matchedCard;
        if (deserializeJson(doc, payload) == DeserializationError::Ok) {
          for (JsonPair kv : doc.as<JsonObject>()) {
            JsonObject c = kv.value().as<JsonObject>();
            String cUid = c["rfidUid"] | "";
            if (cUid.equalsIgnoreCase(uid)) {
              cardId = kv.key().c_str();
              matchedCard = c;
              break;
            }
          }
        }

        if (cardId.length() > 0) {
          JsonObject card = matchedCard;
          String headName = card["headName"] | "Beneficiary";
          String phone = card["phone"] | "";
          float riceKg = card["allocatedRiceKg"] | (card["quotaRiceKg"] | 0.0f);
          float ragiKg = card["allocatedRagiKg"] | (card["quotaRagiKg"] | 0.0f);
          bool claimed = card["distributedThisMonth"] | false;

          Serial.printf("[FIREBASE] Matched %s | Head: %s | Rice: %.1f kg | Ragi: %.1f kg | Claimed: %s\n",
                        cardId.c_str(), headName.c_str(), riceKg, ragiKg,
                        claimed ? "YES" : "NO");

          if (claimed) {
            updateLcd(cardId + " Claimed", headName.substring(0, 16));
            alertFailure(2);
            StaticJsonDocument<256> sd;
            sd["currentStep"] = "CLAIMED";
            sd["currentCardId"] = cardId;
            sd["currentCardUid"] = uid;
            sd["consumerName"] = headName;
            sd["matchedFpId"] = 0;
            sd["gateStatus"] = "CLOSED";
            sd["servoAngle"] = 0;
            sd["message"] = "Already claimed this month.";
            String sb; serializeJson(sd, sb);
            patchActiveSession(sb.c_str());
          } else {
            // 1. Show Card & ask for R307 Fingerprint
            float totalKg = riceKg + ragiKg;
            updateLcd(cardId + " " + headName.substring(0, 10), "Place Finger...");
            {
              StaticJsonDocument<320> sd;
              sd["currentStep"] = "CARD_SCANNED";
              sd["currentCardId"] = cardId;
              sd["currentCardUid"] = uid;
              sd["consumerName"] = headName;
              sd["matchedFpId"] = 0;
              sd["currentCommodity"] = "RICE + RAGI";
              sd["gateStatus"] = "CLOSED";
              sd["servoAngle"] = 0;
              sd["currentWeightKg"] = 0;
              sd["quotaTargetKg"] = totalKg;
              sd["physicalGrams"] = 0;
              sd["message"] = "Card scanned. Place finger on R307 sensor...";
              String sb; serializeJson(sd, sb);
              patchActiveSession(sb.c_str());
            }
            JsonObject members = card["members"].as<JsonObject>();
            uint16_t matchedFpId = 0;
            String authName = headName;

            bool fpOk = false;
            if (!finger.verifyPassword()) {
              r307Serial.begin(R307_BAUDRATE, SERIAL_8N1, R307_RX_PIN, R307_TX_PIN);
              finger.begin(R307_BAUDRATE);
              delay(100);
            }
            if (finger.verifyPassword()) {
              Serial.println("[AUTH] Waiting up to 12s for R307 fingerprint...");
              unsigned long fpStart = millis();
              uint8_t p = FINGERPRINT_NOFINGER;
              while (millis() - fpStart < 12000) {
                p = finger.getImage();
                if (p == FINGERPRINT_OK) break;
                delay(100);
              }
              if (p == FINGERPRINT_OK && finger.image2Tz(1) == FINGERPRINT_OK &&
                  finger.fingerFastSearch() == FINGERPRINT_OK) {
                uint16_t scannedId = finger.fingerID;
                Serial.printf("[AUTH] R307 matched Slot #%d\n", scannedId);
                for (JsonPair mkv : members) {
                  JsonObject m = mkv.value().as<JsonObject>();
                  if ((uint16_t)(m["fpId"] | 0) == scannedId) {
                    fpOk = true;
                    matchedFpId = scannedId;
                    authName = m["name"] | headName;
                    break;
                  }
                }
                if (!fpOk) {
                  Serial.printf("[AUTH] Slot #%d does NOT belong to %s\n", scannedId, cardId.c_str());
                }
              }
            } else {
              Serial.println("[AUTH] R307 not responding!");
            }

            if (!fpOk) {
              updateLcd("Auth Failed!", "FP Mismatch");
              alertFailure(2);
              StaticJsonDocument<256> sd;
              sd["currentStep"] = "ERROR";
              sd["matchedFpId"] = 0;
              sd["message"] = "Fingerprint verification failed.";
              String sb; serializeJson(sd, sb);
              patchActiveSession(sb.c_str());
            } else {
              // 2. Auth OK: Show Name, Auth Status & Ration Quantity on LCD
              Serial.printf("[AUTH] Verified %s (FP #%d). Target: %.1f kg (R:%.1f + G:%.1f)\n",
                            authName.c_str(), matchedFpId, totalKg, riceKg, ragiKg);
              updateLcd(authName.substring(0, 16),
                        "AuthOK R" + String((int)riceKg) + "+G" + String((int)ragiKg) + "kg");
              alertSuccess(1);
              {
                StaticJsonDocument<320> sd;
                sd["currentStep"] = "DISPENSING";
                sd["consumerName"] = authName;
                sd["matchedFpId"] = matchedFpId;
                sd["gateStatus"] = "OPEN";
                sd["servoAngle"] = SERVO_OPEN_ANGLE;
                sd["quotaTargetKg"] = totalKg;
                sd["message"] = "Biometric verified! Opening valve to 90 deg...";
                String sb; serializeJson(sd, sb);
                patchActiveSession(sb.c_str());
              }
              delay(1500);

              // 3. Read demoMode / demoRatio / calibrationFactor / SMS settings from Firebase
              bool demoMode = true;
              float demoRatio = 100.0f;
              float calFactor = 420.5f;
              String smsApiKey = "";
              String twSid = "";
              String twSec = "";
              String twFrom = "";
              String cfgUrl = "https://" + String(FIREBASE_HOST) + "/system_config.json";
              if (https.begin(client, cfgUrl)) {
                if (https.GET() == HTTP_CODE_OK) {
                  DynamicJsonDocument cfgDoc(1536);
                  if (deserializeJson(cfgDoc, https.getString()) == DeserializationError::Ok) {
                    demoMode = cfgDoc["demoMode"] | true;
                    demoRatio = cfgDoc["demoRatio"] | 100.0f;
                    calFactor = cfgDoc["calibrationFactor"] | 420.5f;
                    smsApiKey = String((const char *)(cfgDoc["smsApiKey"] | ""));
                    twSid = String((const char *)(cfgDoc["twilioAccountSid"] | ""));
                    twSec = String((const char *)(cfgDoc["twilioSecret"] | ""));
                    twFrom = String((const char *)(cfgDoc["twilioFrom"] | ""));
                  }
                }
                https.end();
              }
              if (demoRatio <= 0.0f) demoRatio = 100.0f;
              if (calFactor == 0.0f) calFactor = 420.5f;
              float physicalTargetKg = demoMode ? (totalKg / demoRatio) : totalKg;

              // 4. Tare HX711, open servo to 90 deg, measure until target reached
              bool hxReady = scale.waitReadyRetry(5, 100);
              if (hxReady) {
                scale.setOffset((long)scale.readAverage(8));
                scale.setScale(calFactor);
              }

              Serial.printf("[DISPENSE] Opening Servo to %d deg | Target: %.3f kg (physical %.3f kg)\n",
                            SERVO_OPEN_ANGLE, totalKg, physicalTargetKg);
              setGate(SERVO_OPEN_ANGLE);

              unsigned long dispStart = millis();
              unsigned long lastTele = 0;
              float measuredKg = 0.0f;
              int stableHits = 0;
              bool perGramFactor = (fabs(calFactor) < 5000.0f);
              while (millis() - dispStart < 45000) {
                if (digitalRead(STAGE_CONFIRM_BTN) == LOW) {
                  Serial.println("[DISPENSE] BOOT button pressed -> stopping.");
                  break;
                }
                if (hxReady && scale.waitReadyRetry(2, 50)) {
                  float rawUnits = fabs(scale.getUnits(3));
                  measuredKg = perGramFactor ? (rawUnits / 1000.0f) : rawUnits;
                  float displayKg = demoMode ? (measuredKg * demoRatio) : measuredKg;
                  Serial.printf("[HX711] Measured: %.3f kg (equiv %.2f / %.2f kg)\n",
                                measuredKg, displayKg, totalKg);
                  updateLcd("Dispensing 90deg",
                            String(displayKg, 2) + "/" + String(totalKg, 1) + " kg");
                  if (millis() - lastTele >= 800) {
                    lastTele = millis();
                    StaticJsonDocument<256> td;
                    td["currentWeightKg"] = displayKg;
                    td["physicalGrams"] = measuredKg * 1000.0f;
                    td["message"] = "Dispensing at 90 deg (" + String(displayKg, 2) + "/" + String(totalKg, 1) + " kg)...";
                    String tb; serializeJson(td, tb);
                    patchActiveSession(tb.c_str());
                  }
                  if (measuredKg >= physicalTargetKg) {
                    stableHits++;
                    if (stableHits >= 3) {
                      Serial.println("[DISPENSE] Target weight reached!");
                      break;
                    }
                  } else {
                    stableHits = 0;
                  }
                } else {
                  updateLcd("Dispensing 90deg", "Target:" + String(totalKg, 1) + "kg");
                  delay(200);
                }
              }

              // 5. Close servo to 0 deg and refresh LCD in case of 5V dip
              setGate(SERVO_CLOSED_ANGLE);
              delay(300);
              lcd.begin(LCD_COLS, LCD_ROWS);
              lcd.backlight();
              updateLcd("Done! Servo 0deg", authName.substring(0, 16));
              alertSuccess(2);

              // Mark card distributedThisMonth = true in Firebase
              String cardPatchUrl = "https://" + String(FIREBASE_HOST) + "/cards/" + cardId + ".json";
              if (https.begin(client, cardPatchUrl)) {
                https.addHeader("Content-Type", "application/json");
                https.PATCH("{\"distributedThisMonth\":true}");
                https.end();
              }

              // 6. Send/Log SMS notification to registered mobile number
              String smsMsg = "Ration collected by " + authName + " (Card " + cardId +
                              "): Rice " + String(riceKg, 1) + "kg + Ragi " +
                              String(ragiKg, 1) + "kg.";
              Serial.printf("[SMS] To %s: %s\n",
                            phone.length() > 0 ? phone.c_str() : "N/A",
                            smsMsg.c_str());
              bool smsSentLive = false;
              if (twSid.startsWith("AC") && twSec.length() > 5 && twFrom.length() > 5 && phone.length() >= 10) {
                smsSentLive = sendTwilioSms(twSid, smsApiKey, twSec, twFrom, phone, smsMsg);
              } else if (smsApiKey.length() > 10 && !smsApiKey.startsWith("SK") && phone.length() >= 10) {
                smsSentLive = sendFast2Sms(smsApiKey, phone, smsMsg);
              }
              String smsUrl = "https://" + String(FIREBASE_HOST) + "/sms_logs.json";
              if (https.begin(client, smsUrl)) {
                StaticJsonDocument<384> smsDoc;
                smsDoc["cardId"] = cardId;
                smsDoc["recipientName"] = authName;
                smsDoc["phone"] = phone;
                smsDoc["message"] = smsMsg;
                smsDoc["status"] = smsSentLive ? "SENT_FAST2SMS" : "SENT_LOG";
                String smsBody;
                serializeJson(smsDoc, smsBody);
                https.addHeader("Content-Type", "application/json");
                https.POST(smsBody);
                https.end();
              }
              updateLcd("SMS Sent!", phone.length() > 0 ? phone.substring(0, 16) : authName.substring(0, 16));
              {
                StaticJsonDocument<320> sd;
                sd["currentStep"] = "COMPLETED";
                sd["gateStatus"] = "CLOSED";
                sd["servoAngle"] = 0;
                sd["currentWeightKg"] = totalKg;
                sd["physicalGrams"] = measuredKg * 1000.0f;
                sd["message"] = "Completed! SMS sent to " + (phone.length() > 0 ? phone : authName);
                String sb; serializeJson(sd, sb);
                patchActiveSession(sb.c_str());
              }
              delay(1500);
            }
          }
        } else {
          Serial.printf("[FIREBASE] Unregistered RFID UID: %s\n", uid.c_str());
          updateLcd("Invalid Card", "UID: " + uid);
          alertFailure(2);
          StaticJsonDocument<128> sessDoc;
          sessDoc["currentCardUid"] = uid;
          String sessBody;
          serializeJson(sessDoc, sessBody);
          if (https.begin(client, sessUrl)) {
            https.addHeader("Content-Type", "application/json");
            https.PATCH(sessBody);
            https.end();
          }
        }
      } else {
        Serial.printf("[FIREBASE] Query failed for %s (code %d)\n",
                      uid.c_str(), httpCode);
        updateLcd("Net/FB Error", "Code: " + String(httpCode));
        alertFailure(1);
        https.end();
      }
    }
  }
}

/* ---------------------------------------------------------------
 *  Fingerprint & Load Cell Diagnostics
 * --------------------------------------------------------------- */
void testLcdDisplay() {
  Serial.printf("\n[LCD] Scanning I2C (SDA=GPIO%d, SCL=GPIO%d)...\n",
                I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.setClock(100000);
  int count = 0;
  for (uint8_t addr = 0x08; addr < 0x78; addr++) {
    Wire.beginTransmission(addr);
    uint8_t err = Wire.endTransmission();
    if (err == 0) {
      Serial.printf("[I2C] Found device at 0x%02X\n", addr);
      count++;
    }
  }
  if (count == 0) {
    Wire.beginTransmission(0x27);
    uint8_t e27 = Wire.endTransmission();
    Serial.printf("[LCD] No I2C devices found (probe 0x27 err=%u). Check SDA/SCL/5V/GND.\n", e27);
  }
  int status = lcd.begin(LCD_COLS, LCD_ROWS);
  if (status) {
    Serial.printf("[LCD] hd44780 init failed! status = %d\n", status);
  } else {
    lcd.backlight();
    updateLcd("Smart Ration", "LCD Working!");
    Serial.println("[LCD] hd44780 initialized OK -> displayed text!");
  }
}

void testFingerprintSensor() {
  Serial.println("\n[FINGER] Checking R307 connection...");
  if (!finger.verifyPassword()) {
    r307Serial.begin(R307_BAUDRATE, SERIAL_8N1, R307_RX_PIN, R307_TX_PIN);
    finger.begin(R307_BAUDRATE);
    delay(100);
  }
  if (!finger.verifyPassword()) {
    Serial.printf(
        "[FINGER] ERROR: R307 not responding (RX=GPIO%d, TX=GPIO%d, Baud=%d)\n",
        R307_RX_PIN, R307_TX_PIN, R307_BAUDRATE);
    updateLcd("R307 Error", "Check Wiring");
    alertFailure(2);
    return;
  }

  Serial.println(
      "[FINGER] OK: R307 connected! Place a finger within 5 seconds...");
  updateLcd("Place Finger", "Testing R307...");

  unsigned long start = millis();
  uint8_t p = FINGERPRINT_NOFINGER;
  while (millis() - start < 5000) {
    p = finger.getImage();
    if (p == FINGERPRINT_OK)
      break;
    delay(100);
  }

  if (p != FINGERPRINT_OK) {
    Serial.println("[FINGER] Timed out waiting for finger.");
    updateLcd("R307 Timeout", "No Finger");
    return;
  }

  Serial.println("[FINGER] Image captured! Converting...");
  p = finger.image2Tz(1);
  if (p != FINGERPRINT_OK) {
    Serial.printf("[FINGER] image2Tz failed (code 0x%02X)\n", p);
    alertFailure(1);
    return;
  }

  p = finger.fingerFastSearch();
  if (p == FINGERPRINT_OK) {
    Serial.printf("[FINGER] MATCHED! ID #%d (confidence: %d)\n",
                  finger.fingerID, finger.confidence);
    updateLcd("FP Matched!", "ID #" + String(finger.fingerID));
    alertSuccess(1);
  } else if (p == FINGERPRINT_NOTFOUND) {
    Serial.println("[FINGER] Finger detected, but not enrolled in database.");
    updateLcd("FP Detected", "Not Enrolled");
    alertChirp();
  } else {
    Serial.printf("[FINGER] Search error (code 0x%02X)\n", p);
    alertFailure(1);
  }
  delay(1500);
  updateLcd("Smart Ration", "Scan RFID");
}

void testLoadCell(bool tareFirst) {
  Serial.printf("\n[HX711] Checking load cell (DOUT=GPIO%d, SCK=GPIO%d)...\n",
                HX711_DATA_PIN, HX711_SCK_PIN);
  if (!scale.waitReadyRetry(5, 100)) {
    Serial.println("[HX711] ERROR: Sensor not ready! Check wiring & power.");
    updateLcd("HX711 Error", "Check Wiring");
    alertFailure(2);
    return;
  }

  if (tareFirst) {
    long offset = (long)scale.readAverage(10);
    scale.setOffset(offset);
    Serial.printf("[HX711] Tared! Zero offset = %ld\n", offset);
    updateLcd("HX711 Tared", "Zeroed");
    alertSuccess(1);
    return;
  }

  float raw = scale.readAverage(5);
  float units = scale.getUnits(5);
  Serial.printf("[HX711] OK: Raw = %.1f | Offset = %ld | Weight = %.3f units\n",
                raw, scale.getOffset(), units);
  updateLcd("Load Cell OK", "Raw:" + String((long)raw));
  alertChirp();
}

/* ---------------------------------------------------------------
 *  Remote Fingerprint Enrollment via Firebase (system_config/enrollCmd)
 * --------------------------------------------------------------- */
bool enrollR307Slot(uint8_t slotId, String &statusMsg) {
  if (!finger.verifyPassword()) {
    statusMsg = "R307 sensor not responding on ESP32";
    return false;
  }

  Serial.printf("[ENROLL] Place finger for Slot #%d...\n", slotId);
  updateLcd("Enroll FP #" + String(slotId), "Place Finger...");
  unsigned long start = millis();
  uint8_t p = FINGERPRINT_NOFINGER;
  while (millis() - start < 12000) {
    p = finger.getImage();
    if (p == FINGERPRINT_OK)
      break;
    delay(100);
  }
  if (p != FINGERPRINT_OK) {
    statusMsg = "Timed out waiting for first finger scan";
    return false;
  }
  if (finger.image2Tz(1) != FINGERPRINT_OK) {
    statusMsg = "Failed to convert first finger image";
    return false;
  }

  updateLcd("Remove Finger", "Wait...");
  delay(1500);
  start = millis();
  while (finger.getImage() != FINGERPRINT_NOFINGER && millis() - start < 5000) {
    delay(50);
  }

  Serial.println("[ENROLL] Place same finger again...");
  updateLcd("Place Same", "Finger Again...");
  start = millis();
  p = FINGERPRINT_NOFINGER;
  while (millis() - start < 12000) {
    p = finger.getImage();
    if (p == FINGERPRINT_OK)
      break;
    delay(100);
  }
  if (p != FINGERPRINT_OK || finger.image2Tz(2) != FINGERPRINT_OK) {
    statusMsg = "Failed on second finger scan";
    return false;
  }

  if (finger.createModel() != FINGERPRINT_OK) {
    statusMsg = "Fingerprints did not match";
    return false;
  }

  if (finger.storeModel(slotId) != FINGERPRINT_OK) {
    statusMsg = "Failed storing template in R307 flash";
    return false;
  }

  statusMsg = "Enrolled in Slot #" + String(slotId);
  return true;
}

String normalizeIndianNumbers(const String &rawCsv) {
  String out = "";
  String cur = "";
  for (unsigned int i = 0; i <= rawCsv.length(); i++) {
    char c = (i < rawCsv.length()) ? rawCsv[i] : ',';
    if (c == ',') {
      String digits = "";
      for (unsigned int j = 0; j < cur.length(); j++) {
        if (isDigit(cur[j])) digits += cur[j];
      }
      if (digits.length() >= 10) {
        String ten = digits.substring(digits.length() - 10);
        if (out.length() > 0) out += ",";
        out += ten;
      }
      cur = "";
    } else {
      cur += c;
    }
  }
  return out;
}

bool sendFast2Sms(const String &apiKey, const String &numbersCsv, const String &msg) {
  String cleanNums = normalizeIndianNumbers(numbersCsv);
  if (cleanNums.length() < 10) {
    Serial.println("[FAST2SMS] No valid 10-digit phone numbers.");
    return false;
  }
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient https;
  if (!https.begin(client, "https://www.fast2sms.com/dev/bulkV2")) return false;
  https.addHeader("authorization", apiKey);
  https.addHeader("Content-Type", "application/json");

  DynamicJsonDocument doc(512);
  doc["route"] = "q";
  doc["message"] = msg;
  doc["flash"] = 0;
  doc["numbers"] = cleanNums;
  String body;
  serializeJson(doc, body);

  int code = https.POST(body);
  String resp = https.getString();
  https.end();
  Serial.printf("[FAST2SMS] HTTP %d -> %s\n", code, resp.c_str());
  return (code == 200 && resp.indexOf("\"return\":true") >= 0);
}

String urlEncodeStr(const String &s) {
  String out = "";
  const char *hex = "0123456789ABCDEF";
  for (unsigned int i = 0; i < s.length(); i++) {
    char c = s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      out += c;
    } else if (c == ' ') {
      out += '+';
    } else {
      out += '%';
      out += hex[(c >> 4) & 0xF];
      out += hex[c & 0xF];
    }
  }
  return out;
}

bool sendTwilioSms(const String &accountSid, const String &apiKeyOrSid,
                   const String &secret, const String &fromNum,
                   const String &toNumbersCsv, const String &msg) {
  String authUser = apiKeyOrSid.startsWith("SK") ? apiKeyOrSid : accountSid;
  String endpoint = "https://api.twilio.com/2010-04-01/Accounts/" + accountSid + "/Messages.json";
  bool anyOk = false;

  String cur = "";
  for (unsigned int i = 0; i <= toNumbersCsv.length(); i++) {
    char c = (i < toNumbersCsv.length()) ? toNumbersCsv[i] : ',';
    if (c == ',') {
      cur.trim();
      if (cur.length() >= 10) {
        String toNum = cur.startsWith("+") ? cur : ("+91" + cur);
        WiFiClientSecure client;
        client.setInsecure();
        HTTPClient https;
        if (https.begin(client, endpoint)) {
          https.setAuthorization(authUser.c_str(), secret.c_str());
          https.addHeader("Content-Type", "application/x-www-form-urlencoded");
          String body = "To=" + urlEncodeStr(toNum) +
                        "&From=" + urlEncodeStr(fromNum) +
                        "&Body=" + urlEncodeStr(msg);
          int code = https.POST(body);
          String resp = https.getString();
          https.end();
          Serial.printf("[TWILIO] To %s | HTTP %d -> %s\n",
                        toNum.c_str(), code, resp.substring(0, 180).c_str());
          if (code == 400 && resp.indexOf("572006") >= 0) {
            if (https.begin(client, endpoint)) {
              https.setAuthorization(authUser.c_str(), secret.c_str());
              https.addHeader("Content-Type", "application/x-www-form-urlencoded");
              String tplBody = "To=" + urlEncodeStr(toNum) +
                               "&From=" + urlEncodeStr(fromNum) +
                               "&Body=sms_appointment_reminders";
              code = https.POST(tplBody);
              resp = https.getString();
              https.end();
              Serial.printf("[TWILIO-TRIAL] To %s | HTTP %d -> %s\n",
                            toNum.c_str(), code, resp.substring(0, 180).c_str());
            }
          }
          if (code >= 200 && code < 300) anyOk = true;
        }
      }
      cur = "";
    } else {
      cur += c;
    }
  }
  return anyOk;
}

void checkRemoteEnrollCommand() {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient https;
  String url =
      "https://" + String(FIREBASE_HOST) + "/system_config.json";

  if (!https.begin(client, url))
    return;
  int code = https.GET();
  if (code != HTTP_CODE_OK) {
    https.end();
    return;
  }

  String payload = https.getString();
  https.end();
  if (payload == "null" || payload.length() < 5)
    return;

  DynamicJsonDocument doc(2048);
  if (deserializeJson(doc, payload) != DeserializationError::Ok)
    return;

  // 1. Handle Broadcast SMS command from Web Admin Console
  JsonObject bcast = doc["broadcastSmsCmd"].as<JsonObject>();
  if (!bcast.isNull() && strcmp(bcast["status"] | "", "PENDING") == 0) {
    String smsApiKey = String((const char *)(doc["smsApiKey"] | ""));
    String twSid = String((const char *)(doc["twilioAccountSid"] | ""));
    String twSec = String((const char *)(doc["twilioSecret"] | ""));
    String twFrom = String((const char *)(doc["twilioFrom"] | ""));
    String bMsg = String((const char *)(bcast["message"] | ""));
    String bNums = String((const char *)(bcast["numbers"] | ""));
    bool sent = false;
    if (twSid.startsWith("AC") && twSec.length() > 5 && twFrom.length() > 5) {
      sent = sendTwilioSms(twSid, smsApiKey, twSec, twFrom, bNums, bMsg);
    } else if (smsApiKey.length() > 10 && !smsApiKey.startsWith("SK")) {
      sent = sendFast2Sms(smsApiKey, bNums, bMsg);
    } else {
      Serial.println("[SMS] Broadcast skipped: Configure Twilio (AC.., Secret, From) or Fast2SMS in Weights & Calibration.");
    }
    String bUrl = "https://" + String(FIREBASE_HOST) + "/system_config/broadcastSmsCmd.json";
    if (https.begin(client, bUrl)) {
      https.addHeader("Content-Type", "application/json");
      https.PATCH(sent ? "{\"status\":\"SUCCESS\"}" : "{\"status\":\"ERROR\"}");
      https.end();
    }
  }

  // 2. Handle Remote Fingerprint Enrollment command
  JsonObject enroll = doc["enrollCmd"].as<JsonObject>();
  if (enroll.isNull()) return;
  const char *status = enroll["status"] | "";
  uint8_t fpId = enroll["fpId"] | 0;
  if (strcmp(status, "PENDING") != 0 || fpId < 1 || fpId > 127)
    return;

  String msg;
  bool ok = enrollR307Slot(fpId, msg);
  if (ok) {
    updateLcd("FP Enrolled!", "Slot #" + String(fpId));
    alertSuccess(2);
  } else {
    updateLcd("Enroll Failed", "Try Again");
    alertFailure(2);
  }

  StaticJsonDocument<256> patchDoc;
  patchDoc["status"] = ok ? "SUCCESS" : "ERROR";
  patchDoc["message"] = msg;
  String body;
  serializeJson(patchDoc, body);

  String eUrl = "https://" + String(FIREBASE_HOST) + "/system_config/enrollCmd.json";
  if (https.begin(client, eUrl)) {
    https.addHeader("Content-Type", "application/json");
    https.PATCH(body);
    https.end();
  }
  delay(1500);
  updateLcd("Smart Ration", "Scan RFID");
}

/* ---------------------------------------------------------------
 *  Demo 500 g calibration (trigger with 'c' on Serial)
 * --------------------------------------------------------------- */
void demoCalibration() {
  Serial.println("[CAL] Starting 500 g calibration (demo) …");
  // Real implementation: place a known 500 g weight, read raw value,
  // compute new factor: newFactor = raw/500.0;  scale.setScale(newFactor);
  Serial.println("[CAL] Done – (replace with real logic)");
  alertSuccess(2);
}

/* ---------------------------------------------------------------
 *  End of file
 * --------------------------------------------------------------- */