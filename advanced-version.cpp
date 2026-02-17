/*
 * ESP32 Fingerprint Authentication System
 * Features: LCD Display, Register/Verify Modes, Fingerprint Sensor,
 *           3x4 Keypad PIN Protection for Registration
 *
 * Hardware Connections:
 * - Fingerprint Sensor (AS608/R307): RX=16, TX=17
 * - LCD I2C (16x2):    SDA=21, SCL=22
 * - Mode Button:        GPIO 4  (Register/Verify toggle)
 * - LED Green:          GPIO 2
 * - LED Red:            GPIO 15
 * - 3x4 Keypad Rows:    R1=GPIO 12, R2=GPIO 13, R3=GPIO 14, R4=GPIO 27
 * - 3x4 Keypad Cols:    C1=GPIO 26, C2=GPIO 25, C3=GPIO 33
 *
 * Keypad layout:
 *   1 2 3
 *   4 5 6
 *   7 8 9
 *   * 0 #
 *
 * '#' = Confirm / Submit PIN
 * '*' = Backspace / Erase last character
 */

#include <Arduino.h>
#include <Adafruit_Fingerprint.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>

// ─────────────────────────────────────────────────────────────
// PIN / Security
// ─────────────────────────────────────────────────────────────
const String ADMIN_PIN = "8573624191235789";

// ─────────────────────────────────────────────────────────────
// Hardware Serial for fingerprint sensor
// ─────────────────────────────────────────────────────────────
HardwareSerial mySerial(2);  // UART2 on ESP32
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&mySerial);

// ─────────────────────────────────────────────────────────────
// LCD  (I2C address 0x27, 16 columns, 2 rows)
// ─────────────────────────────────────────────────────────────
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ─────────────────────────────────────────────────────────────
// Pin Definitions
// ─────────────────────────────────────────────────────────────
#define MODE_BUTTON  4
#define LED_GREEN    2
#define LED_RED      15
#define RX_PIN       16
#define TX_PIN       17

// ─────────────────────────────────────────────────────────────
// 3×4 Keypad
// ─────────────────────────────────────────────────────────────
const byte ROWS = 4;
const byte COLS = 3;

char keys[ROWS][COLS] = {
  {'1', '2', '3'},
  {'4', '5', '6'},
  {'7', '8', '9'},
  {'*', '0', '#'}
};

// Adjust these GPIOs to match your wiring
byte rowPins[ROWS] = {12, 13, 14, 27};
byte colPins[COLS] = {26, 25, 33};

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// ─────────────────────────────────────────────────────────────
// System States
// ─────────────────────────────────────────────────────────────
enum SystemMode {
  MODE_VERIFY,
  MODE_REGISTER
};

SystemMode currentMode      = MODE_VERIFY;
bool lastModeButtonState    = HIGH;
unsigned long lastDebounce  = 0;
const unsigned long DEBOUNCE_DELAY = 50;

// ─────────────────────────────────────────────────────────────
// Function Prototypes
// ─────────────────────────────────────────────────────────────
void  setupHardware();
void  displayWelcome();
void  updateDisplay();
void  handleModeButton();
bool  requestPIN();
void  registerFingerprint();
uint8_t getFingerprintEnroll(uint8_t id);
int   getFingerprintID();
void  blinkLED(int pin, int times);
void  displayMessage(String line1, String line2 = "");

// ─────────────────────────────────────────────────────────────
// setup()
// ─────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  setupHardware();
  displayWelcome();
  delay(2000);
  updateDisplay();
}

// ─────────────────────────────────────────────────────────────
// loop()
// ─────────────────────────────────────────────────────────────
void loop() {
  handleModeButton();

  if (currentMode == MODE_VERIFY) {
    // Continuous passive verification
    int result = getFingerprintID();
    if (result >= 0) {
      displayMessage("Access Granted!", "ID: " + String(result));
      blinkLED(LED_GREEN, 3);
      delay(2000);
      updateDisplay();
    } else if (result == -2) {
      displayMessage("Access Denied!", "Unknown Finger");
      blinkLED(LED_RED, 3);
      delay(2000);
      updateDisplay();
    }

  } else {
    // REGISTER mode: wait for '#' on keypad to initiate
    char k = keypad.getKey();
    if (k == '#') {
      registerFingerprint();
    }
  }

  delay(50);
}

// ─────────────────────────────────────────────────────────────
// Hardware Initialisation
// ─────────────────────────────────────────────────────────────
void setupHardware() {
  pinMode(MODE_BUTTON, INPUT_PULLUP);
  pinMode(LED_GREEN,   OUTPUT);
  pinMode(LED_RED,     OUTPUT);
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_RED,   LOW);

  lcd.init();
  lcd.backlight();

  mySerial.begin(57600, SERIAL_8N1, RX_PIN, TX_PIN);

  if (finger.verifyPassword()) {
    Serial.println("Fingerprint sensor detected!");
  } else {
    Serial.println("Fingerprint sensor not found!");
    displayMessage("Sensor Error!", "Check Connection");
    while (1) {
      blinkLED(LED_RED, 1);
      delay(1000);
    }
  }

  finger.getTemplateCount();
  Serial.print("Sensor contains ");
  Serial.print(finger.templateCount);
  Serial.println(" templates");
}

// ─────────────────────────────────────────────────────────────
// Display Helpers
// ─────────────────────────────────────────────────────────────
void displayWelcome() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Fingerprint");
  lcd.setCursor(0, 1);
  lcd.print("System Ready");
}

void updateDisplay() {
  lcd.clear();
  lcd.setCursor(0, 0);
  if (currentMode == MODE_VERIFY) {
    lcd.print("Mode: VERIFY");
    lcd.setCursor(0, 1);
    lcd.print("Place Finger...");
  } else {
    lcd.print("Mode: REGISTER");
    lcd.setCursor(0, 1);
    lcd.print("Press # to Start");
  }
}

void displayMessage(String line1, String line2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(line1);
  if (line2.length() > 0) {
    lcd.setCursor(0, 1);
    lcd.print(line2);
  }
}

// ─────────────────────────────────────────────────────────────
// Mode Button (toggle Verify ↔ Register)
// ─────────────────────────────────────────────────────────────
void handleModeButton() {
  bool reading = digitalRead(MODE_BUTTON);

  if (reading != lastModeButtonState) {
    lastDebounce = millis();
  }

  if ((millis() - lastDebounce) > DEBOUNCE_DELAY) {
    if (reading == LOW && lastModeButtonState == HIGH) {
      currentMode = (currentMode == MODE_VERIFY) ? MODE_REGISTER : MODE_VERIFY;
      Serial.print("Mode changed to: ");
      Serial.println(currentMode == MODE_VERIFY ? "VERIFY" : "REGISTER");
      updateDisplay();
      blinkLED(LED_GREEN, 1);
    }
  }

  lastModeButtonState = reading;
}

// ─────────────────────────────────────────────────────────────
// PIN Entry via 3×4 Keypad
//   Returns true  – correct PIN entered
//   Returns false – wrong PIN or timed out (30 s)
// ─────────────────────────────────────────────────────────────
bool requestPIN() {
  String entered = "";
  unsigned long timeout = millis() + 30000UL;  // 30-second window

  displayMessage("Enter PIN:", "");

  while (millis() < timeout) {
    char k = keypad.getKey();

    if (k) {
      if (k == '#') {
        // Submit
        if (entered == ADMIN_PIN) {
          displayMessage("PIN Correct", "");
          blinkLED(LED_GREEN, 2);
          delay(800);
          return true;
        } else {
          displayMessage("Wrong PIN!", "Access Denied");
          blinkLED(LED_RED, 3);
          delay(2000);
          updateDisplay();
          return false;
        }

      } else if (k == '*') {
        // Backspace
        if (entered.length() > 0) {
          entered.remove(entered.length() - 1);
        }

      } else {
        // Digit
        entered += k;
      }

      // Show masked input (dots), truncated to 16 chars for display
      lcd.setCursor(0, 1);
      lcd.print("                ");  // clear row
      lcd.setCursor(0, 1);
      String mask = "";
      int displayLen = min((int)entered.length(), 16);
      for (int i = 0; i < displayLen; i++) mask += '*';
      lcd.print(mask);
    }
  }

  // Timed out
  displayMessage("PIN Timeout", "Try Again");
  blinkLED(LED_RED, 2);
  delay(2000);
  updateDisplay();
  return false;
}

// ─────────────────────────────────────────────────────────────
// Registration Flow
// ─────────────────────────────────────────────────────────────
void registerFingerprint() {
  // Step 1: Authenticate with PIN
  if (!requestPIN()) {
    return;
  }

  // Step 2: Get ID via Serial (or keypad numeric entry)
  displayMessage("Enter ID 1-127", "Via Serial");
  Serial.println("Enter ID # (1-127) for new fingerprint:");

  uint8_t id = 0;
  unsigned long timeout = millis() + 30000UL;

  while (id == 0 && millis() < timeout) {
    // Allow numeric entry from keypad as well
    char k = keypad.getKey();
    if (k && k >= '0' && k <= '9') {
      // Simple single/double-digit entry: accumulate and confirm with '#'
      String numStr = "";
      numStr += k;
      lcd.setCursor(0, 1);
      lcd.print("ID: " + numStr + "           ");

      unsigned long innerTimeout = millis() + 5000UL;
      while (millis() < innerTimeout) {
        char k2 = keypad.getKey();
        if (k2 == '#') {
          break;
        } else if (k2 && k2 >= '0' && k2 <= '9' && numStr.length() < 3) {
          numStr += k2;
          lcd.setCursor(0, 1);
          lcd.print("ID: " + numStr + "         ");
        } else if (k2 == '*' && numStr.length() > 0) {
          numStr.remove(numStr.length() - 1);
          lcd.setCursor(0, 1);
          lcd.print("ID: " + numStr + "         ");
        }
      }
      id = (uint8_t)numStr.toInt();
      if (id < 1 || id > 127) {
        displayMessage("Invalid ID", "Use 1-127");
        delay(1500);
        displayMessage("Enter ID 1-127", "Via Keypad/#=OK");
        id = 0;
      }
    }

    // Also accept from Serial monitor
    if (Serial.available()) {
      uint8_t serialID = (uint8_t)Serial.parseInt();
      if (serialID >= 1 && serialID <= 127) {
        id = serialID;
      } else {
        Serial.println("Invalid ID. Enter 1-127:");
      }
    }
  }

  if (id == 0) {
    displayMessage("Registration", "Cancelled");
    delay(2000);
    updateDisplay();
    return;
  }

  Serial.print("Enrolling ID #");
  Serial.println(id);

  // Step 3: Enroll fingerprint
  if (getFingerprintEnroll(id) == FINGERPRINT_OK) {
    displayMessage("Registration", "Success!");
    blinkLED(LED_GREEN, 3);
  } else {
    displayMessage("Registration", "Failed!");
    blinkLED(LED_RED, 3);
  }

  delay(2000);
  updateDisplay();
}

// ─────────────────────────────────────────────────────────────
// Fingerprint Enrolment (two-scan model)
// ─────────────────────────────────────────────────────────────
uint8_t getFingerprintEnroll(uint8_t id) {
  int p = -1;

  // ── First scan ──────────────────────────────────────────────
  displayMessage("Place finger", "ID: " + String(id));
  Serial.println("Waiting for finger...");

  while (p != FINGERPRINT_OK) {
    p = finger.getImage();
    switch (p) {
      case FINGERPRINT_OK:
        Serial.println("Image taken");
        break;
      case FINGERPRINT_NOFINGER:
        break;
      case FINGERPRINT_PACKETRECIEVEERR:
        Serial.println("Communication error");
        return p;
      case FINGERPRINT_IMAGEFAIL:
        Serial.println("Imaging error");
        return p;
      default:
        Serial.println("Unknown error");
        return p;
    }
  }

  p = finger.image2Tz(1);
  if (p != FINGERPRINT_OK) {
    displayMessage("Error", "Image Convert 1");
    return p;
  }

  displayMessage("Remove Finger", "");
  Serial.println("Remove finger");
  delay(2000);
  while (finger.getImage() != FINGERPRINT_NOFINGER);

  // ── Second scan ─────────────────────────────────────────────
  displayMessage("Same finger", "again please");
  Serial.println("Place same finger again");

  p = -1;
  while (p != FINGERPRINT_OK) {
    p = finger.getImage();
    switch (p) {
      case FINGERPRINT_OK:
        Serial.println("Image taken");
        break;
      case FINGERPRINT_NOFINGER:
        break;
      case FINGERPRINT_PACKETRECIEVEERR:
        Serial.println("Communication error");
        return p;
      case FINGERPRINT_IMAGEFAIL:
        Serial.println("Imaging error");
        return p;
      default:
        Serial.println("Unknown error");
        return p;
    }
  }

  p = finger.image2Tz(2);
  if (p != FINGERPRINT_OK) {
    displayMessage("Error", "Image Convert 2");
    return p;
  }

  // ── Create & store model ─────────────────────────────────────
  displayMessage("Creating", "Model...");
  p = finger.createModel();
  if (p != FINGERPRINT_OK) {
    displayMessage("Error", "Prints Mismatch");
    return p;
  }

  displayMessage("Storing", "Model...");
  p = finger.storeModel(id);
  if (p == FINGERPRINT_OK) {
    Serial.println("Stored successfully!");
    return FINGERPRINT_OK;
  } else {
    displayMessage("Error", "Store Failed");
    return p;
  }
}

// ─────────────────────────────────────────────────────────────
// Fingerprint Verification (non-blocking single check)
//   Returns: finger.fingerID  (≥0) on match
//            -2               on known-sensor-no-match
//            -1               on no finger / other
// ─────────────────────────────────────────────────────────────
int getFingerprintID() {
  uint8_t p = finger.getImage();
  if (p != FINGERPRINT_OK) return -1;

  p = finger.image2Tz();
  if (p != FINGERPRINT_OK) return -1;

  p = finger.fingerSearch();
  if (p == FINGERPRINT_OK) {
    Serial.print("Found ID #");
    Serial.print(finger.fingerID);
    Serial.print(" confidence ");
    Serial.println(finger.confidence);
    return finger.fingerID;
  } else if (p == FINGERPRINT_NOTFOUND) {
    Serial.println("Fingerprint not found");
    return -2;
  }
  return -1;
}

// ─────────────────────────────────────────────────────────────
// LED Blink Helper
// ─────────────────────────────────────────────────────────────
void blinkLED(int pin, int times) {
  for (int i = 0; i < times; i++) {
    digitalWrite(pin, HIGH);
    delay(200);
    digitalWrite(pin, LOW);
    delay(200);
  }
}