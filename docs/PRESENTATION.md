# Presentation Deck — Smart Public Ration Distribution System

Use this 12-slide outline directly in **PowerPoint**, **Google Slides**, or **Canva**.

---

## Slide 1: Title Slide
- **Title:** Smart Public Ration Distribution System Using RFID Authentication and Real-Time SMS Notifications
- **Subtitle:** IoT-Enabled Automated e-PDS Platform (ESP32 + Firebase + GitHub Pages)
- **Presenter / Team:** *[Your Name / Roll No / Department]*

---

## Slide 2: Problem Statement
- Manual registers and paper ration cards enable **proxy collection** and **ghost beneficiaries**.
- Manual weighing causes **under-weighing** and consumer disputes.
- No real-time check against **duplicate monthly claims**.
- Citizens lack instant digital receipts or SMS confirmation.

---

## Slide 3: Proposed Solution
- **Dual-Factor Authentication:** RFID Ration Card + R307 Biometric Fingerprint verification.
- **Closed-Loop Gravimetric Dispensing:** HX711 Load Cell + Servo Gate (`0°` closed / `90°` open).
- **Cloud-Synced e-PDS Portal:** Role-based Admin & Store Operator dashboards on GitHub Pages + Firebase RTDB.
- **Real-Time Telemetry & SMS Logs:** Live dispensing progress, automatic monthly lock, and SMS notification logs.

---

## Slide 4: System Architecture
- *(Embed Diagram from `docs/FLOWCHART.md` Section 3)*
- **Edge Layer:** ESP32 DevKit V1 + RC522 + R307 + HX711 + 16×2 I²C LCD + Servo.
- **Cloud Layer:** Firebase Authentication & Realtime Database (HTTPS REST).
- **Application Layer:** Zero-build Web Portal (`index.html` + `app.js`) hosted on GitHub Pages.

---

## Slide 5: Components Details & Pinout
- **ESP32 DevKit V1:** Main controller (`2.4 GHz` Wi-Fi, 3.3V logic)
- **RC522 RFID (`3.3V`):** `SS=5, RST=4, SCK=18, MISO=19, MOSI=23`
- **R307 Fingerprint (UART2, `9600` baud):** `RX2=16` (to R307 TX), `TX2=17` (to R307 RX)
- **HX711 Load Cell:** `DOUT=32, SCK=33`
- **16×2 I²C LCD (`5V`):** `SDA=25, SCL=15` (`hd44780` auto-detect)
- **Servo Gate & Indicators:** `Servo=13` (`0°`/`90°`), `Green LED=26`, `Red LED=27`, `Buzzer=14`

---

## Slide 6: Methodology (3-Phase Design)
1. **Enrollment Phase:** Admin links RFID UID + member photos + 1-click remote R307 **`Enroll`** (`FP# 1..127`).
2. **Authentication Phase:** RFID tap → Firebase `/cards.json` lookup → `distributedThisMonth` check → R307 finger match.
3. **Dispensing & Audit Phase:** Tare HX711 → Servo `90°` → Continuous weight loop → Auto close `0°` → Mark claimed + SMS log.

---

## Slide 7: Working Flowchart
- *(Embed Flowchart from `docs/FLOWCHART.md` Section 1)*
- Tap RFID → Valid & Unclaimed? → Scan R307 Finger → Display Name/Auth/Quota → Servo `90°` → HX711 Reaches Target → Servo `0°` → SMS & Reset LCD.

---

## Slide 8: Role-Based Web Portal
- **Super Admin:** Manage Ration Cards, Family Members + Photos, Remote R307 **`Enroll`** button, Stores (GPS), Operators, Quotas, Broadcast SMS, and Calibration.
- **Store Operator:** Store-locked dashboard, card lookup, member photo verification, Biometric/OTP authorization, and **Live Hardware Telemetry**.

---

## Slide 9: Key Engineering Features
- **Duplicate Claim Prevention:** `distributedThisMonth` lock enforced before dispensing.
- **Remote Fingerprint Enrollment:** One-click `Enroll` in Web UI triggers 2-scan R307 capture on ESP32 via Firebase.
- **Noise-Immune Weight Engine:** Supports `1:100` tabletop demo ratio, per-gram/kg calibration factors, and 3-reading debounce.

---

## Slide 10: Prototype Testing & Results
- **ESP32 & Wi-Fi:** Flashed via PlatformIO (`COM8`); connected to 2.4 GHz Wi-Fi.
- **RFID & R307:** Verified RC522 (`0x92`, UID `40831958` / `11BCA469`) and R307 (`9600` baud, remote slot enrollment & matching).
- **LCD, HX711 & Servo:** Verified `hd44780` LCD (`GPIO 25/15`), HX711 tare/scaling, and live web telemetry.

---

## Slide 11: Advantages & Applications
- **Advantages:** High accuracy, zero proxy fraud, transparent audit trail, low-cost hardware.
- **Applications:** Government Fair Price Shops (e-PDS), cooperative grain banks, subsidized relief distribution.

---

## Slide 12: Future Scope & Conclusion
- **Future Scope:** Direct carrier SMS via Twilio/Fast2SMS Cloud Function, dual-hopper simultaneous dispensing, ultrasonic stock alerts.
- **Conclusion:** Delivers an end-to-end, tamper-resistant, automated smart ration distribution prototype.
