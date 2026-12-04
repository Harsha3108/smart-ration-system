// ------------------------------------------------------------
//  Project‑wide constants – edit to match your wiring/setup
// ------------------------------------------------------------

// ==== Wi‑Fi ==================================================
#define WIFI_SSID "HR3102"
#define WIFI_PASSWORD "11111111"

// ==== Firebase ==============================================
#define FIREBASE_HOST                                                          \
  "beneficiary-details-default-rtdb.asia-southeast1.firebasedatabase.app" // no
                                                                          // https://

// ==== LCD ===================================================
#define I2C_SDA_PIN 25
#define I2C_SCL_PIN 15
#define LCD_I2C_ADDR 0x27 // fallback if auto‑scan fails
#define LCD_COLS 16
#define LCD_ROWS 2

// ==== RFID (MFRC522) ========================================
#define RFID_SS_PIN 5
#define RFID_RST_PIN 4
#define RFID_SCK_PIN 18
#define RFID_MISO_PIN 19
#define RFID_MOSI_PIN 23

// ==== Fingerprint (R307) ====================================
#define R307_RX_PIN 16
#define R307_TX_PIN 17
#define R307_BAUDRATE 9600

// ==== Servo (gate) ==========================================
#define SERVO_PIN 13
#define SERVO_CLOSED_ANGLE 0 // degrees
#define SERVO_OPEN_ANGLE 90  // degrees

// ==== LEDs & Buzzer =========================================
#define GREEN_LED_PIN 26
#define RED_LED_PIN 27
#define BUZZER_PIN 14

// ==== Button (stage‑confirm) ================================
#define STAGE_CONFIRM_BTN 0 // built‑in BOOT button (GPIO0)

// ==== Load‑cell (HX711) =====================================
#define HX711_DATA_PIN 32
#define HX711_SCK_PIN 33

// ==== Misc ==================================================
#define DEFAULT_CALIBRATION 1.0f
#define DEFAULT_DEMO_MODE false
#define DEFAULT_DEMO_RATIO 1.0f