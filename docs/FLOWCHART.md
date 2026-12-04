# System Flowcharts — Smart Public Ration Distribution System

## 1. End-to-End Authentication & Dispensing Flowchart

```mermaid
flowchart TD
    A(["Start / ESP32 Boot"]) --> B["Init Hardware: LCD (GPIO 25/15), RC522 RFID, R307 (9600 baud), HX711 (GPIO 32/33), Servo (0°)"]
    B --> C["Connect 2.4 GHz Wi-Fi & Sync Firebase RTDB"]
    C --> D["LCD: 'Smart Ration / Scan RFID'"]
    D --> E{"RFID Card Scanned?"}
    E -- No --> F{"Remote Enroll Cmd PENDING?"}
    F -- Yes --> G["Run 2-Scan R307 Enrollment -> Patch Firebase"]
    G --> D
    F -- No --> E
    E -- Yes --> H["Read Card UID -> Fetch /cards.json & Match rfidUid"]
    H --> I{"Card Registered?"}
    I -- No --> J["LCD: 'Invalid Card' + Red LED + Buzzer (Servo 0°)"]
    J --> D
    I -- Yes --> K{"distributedThisMonth == true?"}
    K -- Yes --> L["LCD: 'Claimed' + Reject (Servo 0°)"]
    L --> D
    K -- No --> M["LCD: 'Place Finger...' -> Scan R307 (12s window)"]
    M --> N{"R307 Template Matches Member fpId?"}
    N -- No --> O["LCD: 'Auth Failed!' + Red LED + Buzzer (Servo 0°)"]
    O --> D
    N -- Yes --> P["LCD: Name, AuthOK & Quota (Rice + Ragi)"]
    P --> Q["Tare HX711 -> Rotate Servo to 90° (OPEN)"]
    Q --> R["Update Live Telemetry (/active_session) & LCD Weight"]
    R --> S{"Measured Weight >= Target (3 stable reads)?"}
    S -- No --> R
    S -- Yes --> T["Rotate Servo to 0° (CLOSED) -> Re-sync LCD"]
    T --> U["Mark distributedThisMonth = true & Log SMS (/sms_logs.json)"]
    U --> V["LCD: 'SMS Sent!' -> Return to 'Smart Ration / Scan RFID'"]
    V --> D
```

## 2. Remote Fingerprint Enrollment Flowchart (Web Portal + ESP32)

```mermaid
flowchart LR
    A["Admin Opens Edit Ration Card"] --> B["Sets Member FP# (1..127) & Clicks Enroll"]
    B --> C["Web App Writes system_config/enrollCmd = PENDING"]
    C --> D["ESP32 Polls Firebase (every 3s)"]
    D --> E["R307 Captures Scan 1 & Scan 2 (9600 baud)"]
    E --> F{"Templates Match?"}
    F -- Yes --> G["Store Model in R307 Flash Slot #"]
    G --> H["ESP32 Patches status = SUCCESS"]
    F -- No --> I["ESP32 Patches status = ERROR"]
    H --> J["Web UI Updates Button to 'Enrolled' -> Admin Saves Card"]
    I --> K["Web UI Updates Button to 'Retry'"]
```

## 3. System Architecture Diagram

```mermaid
flowchart TB
    subgraph Hardware["ESP32 Hardware Unit"]
        ESP["ESP32 DevKit V1"]
        RFID["RC522 RFID (VSPI, 3.3V)"]
        FP["R307 Fingerprint (UART2, 9600 baud)"]
        LC["HX711 + Load Cell (GPIO 32/33)"]
        LCD["16x2 I2C LCD (GPIO 25/15)"]
        SRV["Servo Gate (GPIO 13, 0°/90°)"]
        IND["Green/Red LEDs + Buzzer"]
        RFID <--> ESP
        FP <--> ESP
        LC --> ESP
        ESP --> LCD
        ESP --> SRV
        ESP --> IND
    end

    subgraph Cloud["Cloud Backend"]
        FB["Firebase Realtime Database & Auth"]
        SMS["SMS Logs & Gateway Config"]
    end

    subgraph Web["Web Portal (GitHub Pages)"]
        ADM["Super Admin Dashboard"]
        OPR["Store Operator Console"]
    end

    ESP <-- "HTTPS REST" --> FB
    ADM <-- "Firebase JS SDK" --> FB
    OPR <-- "Firebase JS SDK" --> FB
    FB --> SMS
```
