# Project Report — Smart Public Ration Distribution System Using RFID Authentication and Real-Time SMS Notifications

## 1. Abstract
The Public Distribution System (PDS) supplies subsidized staples such as Rice and Ragi to eligible households. Traditional Fair Price Shops rely on manual registers, manual weighing, and paper ration cards, which are vulnerable to proxy collection, inaccurate measurement, and duplicate monthly claims. This project implements an IoT-enabled **Smart Public Ration Distribution System** built around an **ESP32 DevKit V1**, **MFRC522 RFID reader**, **R307 optical fingerprint sensor**, **HX711 24-bit load cell amplifier**, **16×2 I²C LCD**, and **servo-controlled dispensing gate (`0°` closed / `90°` open)**, integrated with **Firebase Realtime Database** and a role-based **e-PDS Web Portal** hosted on **GitHub Pages**.

---

## 2. Problem Statement
1. **Ghost Beneficiaries & Proxy Collection:** Paper cards can be misused without biometric verification.
2. **Quantity Manipulation:** Manual weighing leads to under-weighing and consumer disputes.
3. **Duplicate Monthly Claims:** Lack of centralized real-time tracking allows duplicate distributions within the same cycle.
4. **No Transparency:** Citizens receive no instant confirmation of disbursed quantities.

---

## 3. Objectives
- Authenticate beneficiaries using **RFID smart cards** paired with **R307 biometric fingerprint matching** (against member `fpId` slots stored in Firebase).
- Automate gravimetric dispensing using an **HX711 load cell** and **servo gate (`90°` open → `0°` closed)**.
- Prevent duplicate monthly claims using real-time cloud validation (`distributedThisMonth`).
- Provide a role-based web portal for **Super Admins** (cards, members, photos, remote `Enroll`, stores, operators, quotas, SMS) and **Store Operators** with live hardware telemetry.
- Log distribution SMS notifications and receipts to Firebase `/sms_logs`.

---

## 4. Components Details (Hardware & Software)

### 4.1 Hardware Components & Pinout
| Component | Specification / Model | Purpose | ESP32 Connections |
|---|---|---|---|
| **ESP32 DevKit V1** | Dual-core 240 MHz, Wi-Fi 2.4 GHz, 3.3V logic | Main controller & HTTPS cloud client | USB / VIN `5V`, Common `GND` |
| **MFRC522 RFID Reader** | 13.56 MHz SPI (`3.3V` strict) | Reads consumer Ration Card UID | `SS=5`, `RST=4`, `SCK=18`, `MISO=19`, `MOSI=23` |
| **R307 Fingerprint Sensor** | Optical module, 127 flash slots, `9600` baud | Enrolls & verifies beneficiary fingerprints | `TX→GPIO 16 (RX2)`, `RX→GPIO 17 (TX2)`, `5V`, `GND` |
| **HX711 + Load Cell** | 24-bit ADC + strain-gauge load cell | Measures dispensed ration weight continuously | `DOUT=GPIO 32`, `SCK=GPIO 33`, `VCC`, `GND` |
| **16×2 I²C LCD** | HD44780 + PCF8574 I²C backpack (`0x27`) | Displays card details, auth status & weight | `SDA=GPIO 25`, `SCL=GPIO 15`, `5V`, `GND` |
| **Servo Motor** | SG90 / MG995 (`50 Hz` PWM) | Opens (`90°`) and closes (`0°`) dispensing valve | `PWM=GPIO 13`, External `5V`, Common `GND` |
| **LEDs & Buzzer** | Green LED, Red LED, Active Buzzer | Audio/visual pass & fail alerts | `Green=26`, `Red=27`, `Buzzer=14` |
| **BOOT Button** | Onboard tactile switch | Manual override stop during dispensing | `GPIO 0` |

### 4.2 Software Stack
- **Firmware:** C++ / Arduino Framework on **PlatformIO** (`espressif32`, `MFRC522`, `ESP32Servo`, `ArduinoJson`, `hd44780`, bundled `HX711` & `Adafruit_Fingerprint`).
- **Frontend:** Vanilla HTML5, Tailwind CSS (CDN), Lucide Icons, modular JavaScript (`assets/js/app.js`), hosted on **GitHub Pages**.
- **Backend:** **Firebase Realtime Database** + **Firebase Authentication**.

---

## 5. Methodology
1. **Enrollment Phase (Admin Portal + ESP32):**
   - Admin creates/edits a Ration Card (`RC101`), assigns the RFID UID (`11BCA469`), adds family members with photos, and clicks **`Enroll`** next to each member's **`FP#`** slot (`1–127`).
   - The web portal writes a `PENDING` command to `system_config/enrollCmd`; the ESP32 polls every `3 s`, captures two scans on the R307 sensor, stores the template in flash, and patches `SUCCESS` back to Firebase.
2. **Authentication Phase (Dual-Factor):**
   - Consumer scans RFID card → ESP32 fetches `/cards.json` and matches `rfidUid`.
   - Unregistered cards show **`Invalid Card`**; already-claimed cards show **`Claimed`**; both keep the servo at `0°`.
   - Eligible cards prompt **`Place Finger...`** on the LCD and verify that the scanned R307 slot ID belongs to a registered member on that card.
3. **Dispensing & Feedback Phase:**
   - On biometric match, LCD displays the consumer's **name**, **`AuthOK`**, and **Rice + Ragi quantity**.
   - ESP32 tares the HX711, rotates the servo to **`90°`**, and streams live weight to the LCD and Firebase `/active_session` (**Live Hardware Telemetry**).
   - Once 3 consecutive HX711 readings reach the target weight (`demoRatio` `1:100` in demo mode or `1:1` full scale), the servo returns to **`0°`**, `distributedThisMonth` is set to `true`, an SMS notification record is logged to `/sms_logs.json`, and the LCD returns to **`Smart Ration / Scan RFID`**.

---

## 6. Working Principle
1. **Initialization:** ESP32 initializes I²C LCD (`GPIO 25/15`), SPI RC522 (`0x92`), UART2 R307 (`9600` baud), HX711 (`GPIO 32/33`), Servo (`0°`), and 2.4 GHz Wi-Fi.
2. **Card Detection & Lookup:** RC522 detects a 13.56 MHz tag UID and queries Firebase `/cards.json`.
3. **Biometric Verification:** R307 captures and matches the finger against stored templates (`1..127`) and cross-checks ownership against the card's `members` list.
4. **Closed-Loop Gravimetric Dispensing:** Servo opens to `90°`; HX711 samples weight continuously (`calFactor` counts/gram or counts/kg) until target is reached, then closes to `0°`.
5. **Cloud Sync & Notification:** Firebase `/active_session`, `/cards/<id>/distributedThisMonth`, and `/sms_logs` update in real time, and the LCD resets to **`Smart Ration / Scan RFID`** for the next citizen.

---

## 7. Testing & Verification Results
- **PlatformIO Firmware Build:** Compiled cleanly for `esp32dev` (`RAM: 15.5%`, `Flash: 83.0%`).
- **Wi-Fi & Cloud:** Connected to 2.4 GHz Wi-Fi (`HR3102`) and synced `/cards.json`, `/system_config`, `/active_session`, and `/sms_logs.json`.
- **RC522 RFID:** Verified SPI version `0x92` and live card UID reads (`11BCA469`, `40831958`, `538D46DA`).
- **R307 Fingerprint:** Verified UART2 communication at `9600` baud, remote web enrollment (`Slot #3`), and member verification (`Muktha Patel`).
- **16×2 I²C LCD:** Verified display output via `hd44780` on `SDA=GPIO 25`, `SCL=GPIO 15`.
- **HX711 Load Cell & Servo:** Verified tare, per-gram scaling with 3-sample debounce, and `0°`/`90°` servo gate control.

---

## 8. Advantages, Applications & Future Scope
- **Advantages:** Eliminates proxy collection, prevents duplicate monthly claims, ensures accurate weighing, and provides live cloud telemetry.
- **Applications:** Government Fair Price Shops (e-PDS), cooperative grain banks, and automated relief distribution centers.
- **Future Scope:** Live carrier SMS dispatch via Twilio/Fast2SMS Cloud Function, dual-hopper simultaneous Rice/Ragi dispensing, and ultrasonic hopper stock alerts.
