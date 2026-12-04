// =============================================================================
// R307 Fingerprint Enrollment + HX711 Load‑Cell Reader (ESP32 DevKit V1)
// =============================================================================
// UART2 (RX = GPIO16, TX = GPIO17) for the fingerprint sensor
// HX711 pins: DOUT -> GPIO4, SCK -> GPIO5 (configurable)
// =============================================================================

#include "Adafruit_Fingerprint.h"
#include "HX711.h"

// -------------------- Pin definitions --------------------
#define R307_RX_PIN 16          // ESP32 UART2 RX  ← sensor TX (yellow)
#define R307_TX_PIN 17          // ESP32 UART2 TX  ← sensor RX (green)

#define HX711_DOUT_PIN 4        // HX711 data output
#define HX711_SCK_PIN 5         // HX711 clock input

// -------------------- Global objects --------------------
HardwareSerial mySerial(2);               // UART2 for fingerprint
Adafruit_Fingerprint finger(&mySerial);  // Fingerprint wrapper
HX711 scale;                             // Load‑cell ADC

uint8_t id; // fingerprint slot (1‑127)

// -------------------- Configuration --------------------
// Adjust this after calibration (raw reading / known weight)
float calibration_factor = -7050.0; // typical placeholder for 4‑wire cells

// -------------------- Helper: read a non‑zero integer --------------------
uint8_t readNumber(void) {
  uint8_t n = 0;
  while (n == 0) {
    while (!Serial.available()) delay(10);
    n = Serial.parseInt();
  }
  return n;
}

// -------------------- Fingerprint enrollment --------------------
bool enrollFingerprint(void) {
  int p = -1;
  Serial.printf("\n[STEP 1] Waiting for a valid finger to enroll as #%d...\n", id);

  // --- first image --------------------------------------------------------
  while (p != FINGERPRINT_OK) {
    p = finger.getImage();
    switch (p) {
      case FINGERPRINT_OK:        Serial.println("  Image taken successfully!"); break;
      case FINGERPRINT_NOFINGER: /* waiting */ break;
      case FINGERPRINT_PACKETRECIEVEERR: Serial.println("  Communication error."); delay(250); break;
      case FINGERPRINT_IMAGEFAIL: Serial.println("  Imaging error."); break;
      default:                    Serial.println("  Unknown error."); break;
    }
    delay(100);
  }

  // Convert first image to template
  p = finger.image2Tz(1);
  if (p != FINGERPRINT_OK) {
    Serial.println("  Image conversion failed. Try again.");
    return false;
  }

  Serial.println("  Remove finger from sensor.");
  delay(2000);
  while (finger.getImage() != FINGERPRINT_NOFINGER) delay(50);

  // --- second image (same finger) ----------------------------------------
  Serial.println("\n[STEP 2] Place the SAME finger again to confirm...");
  p = -1;
  while (p != FINGERPRINT_OK) {
    p = finger.getImage();
    switch (p) {
      case FINGERPRINT_OK:        Serial.println("  Confirmation image captured!"); break;
      case FINGERPRINT_NOFINGER: /* waiting */ break;
      default:                    Serial.println("  Scan error."); break;
    }
    delay(200);
  }

  // Convert second image to template
  p = finger.image2Tz(2);
  if (p != FINGERPRINT_OK) {
    Serial.println("  Template conversion error.");
    return false;
  }

  // Create model from both images
  Serial.println("  Creating model from both scans...");
  p = finger.createModel();
  if (p == FINGERPRINT_OK) {
    Serial.println("  Fingerprint models matched perfectly!");
  } else if (p == FINGERPRINT_ENROLLMISMATCH) {
    Serial.println("  Fingerprints did NOT match. Enrollment cancelled.");
    return false;
  } else {
    Serial.println("  Error creating model.");
    return false;
  }

  // Store model in flash slot `id`
  Serial.printf("  Storing model in Flash Slot #%d...\n", id);
  p = finger.storeModel(id);
  if (p == FINGERPRINT_OK) {
    Serial.printf("\n>>> SUCCESS! Fingerprint stored in slot #%d <<<\n", id);
    Serial.printf("You can now assign FP ID #%d to the beneficiary in the Web Admin Dashboard.\n", id);
    return true;
  } else {
    Serial.println("  Error writing to flash memory.");
    return false;
  }
}

// -------------------- HX711 weight read --------------------
float readWeightKg(void) {
  if (!scale.wait_ready_timeout(500)) {
    Serial.println("[HX711] Not ready / not connected.");
    return 0.0f;
  }
  long raw = scale.read_average(5); // 5‑sample average for stability
  return (float)raw / calibration_factor; // apply calibration factor (negative for typical wiring)
}

// -------------------- Setup --------------------
void setup() {
  Serial.begin(115200);
  Serial.println("\n=== ENROLL FINGERPRINT + HX711 UTILITY – STARTED ===");

  // ---- Fingerprint sensor initialisation ---------------------------------
  const uint32_t bauds[] = {57600, 115200, 9600};
  bool sensorOk = false;

  for (uint32_t sensorBaud : bauds) {
    if (sensorOk) break;
    delay(150);
    mySerial.begin(sensorBaud, SERIAL_8N1, R307_RX_PIN, R307_TX_PIN);
    delay(50);
    finger.begin(sensorBaud);
    delay(100);
    if (finger.verifyPassword()) {
      Serial.printf("[OK] R307 sensor detected! (RX=GPIO%d, TX=GPIO%d, Baud=%lu)\n",
                    R307_RX_PIN, R307_TX_PIN, (unsigned long)sensorBaud);
      sensorOk = true;
    } else {
      Serial.printf("[WARN] No R307 response at %lu baud...\n", (unsigned long)sensorBaud);
      mySerial.end();
      delay(150);
    }
  }

  if (!sensorOk) {
    Serial.println("[ERROR] Fingerprint sensor not responding after all attempts.");
    Serial.println("Check: R307 TX -> GPIO16, R307 RX -> GPIO17, 5V power, and common GND.");
    while (true) { delay(1000); } // Don't spam Communication error in loop()
  }

  // ---- HX711 initialisation ---------------------------------------------
  Serial.println("\n[HX711] Initialising load‑cell interface...");
  scale.begin(HX711_DOUT_PIN, HX711_SCK_PIN);
  scale.set_scale(calibration_factor);
  if (scale.wait_ready_timeout(1000)) {
    scale.tare(); // reset to zero (no load)
    Serial.println("[HX711] Ready – place a known weight to calibrate later if needed.");
  } else {
    Serial.println("[HX711] Not detected (skipping tare).");
  }
}

// -------------------- Main Loop --------------------
void loop() {
  // ----- Fingerprint enrollment ------------------------------------------
  Serial.println("\n-------------------------------------------------------");
  Serial.println("Ready to enroll a beneficiary fingerprint!");
  Serial.print("Enter the ID # (1‑127) you want to save this finger as: ");
  id = readNumber();
  if (id == 0) return; // safety: 0 is invalid

  Serial.printf("Enrolling ID #%d...\n", id);
  while (!enrollFingerprint()) {
    Serial.println("Retry enrollment? Type a new ID or the same ID to try again.");
    id = readNumber();
    if (id == 0) return;
    Serial.printf("Enrolling ID #%d...\n", id);
  }

  // ----- HX711 weight measurement ----------------------------------------
  Serial.println("\n[HX711] Measuring weight (kg)...");
  float w = readWeightKg();
  Serial.printf("Weight: %.3f kg\n", w);
  Serial.println("[HX711] Press any key to continue to the next enrollment.");
  // wait for any key press before looping back
  while (!Serial.available()) delay(10);
  while (Serial.available()) Serial.read(); // clear buffer
}
