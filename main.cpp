/*
 * ESP32 Fingerprint Authentication System
 * Features: LCD Display, Register/Verify Modes, Fingerprint Sensor
 * 
 * Hardware Connections:
 * - Fingerprint Sensor (AS608/R307): RX=16, TX=17
 * - LCD I2C (16x2): SDA=21, SCL=22
 * - Mode Button: GPIO 4 (Register/Verify toggle)
 * - Action Button: GPIO 5 (Confirm action)
 * - LED Green: GPIO 2
 * - LED Red: GPIO 15
 */

#include <Arduino.h>
#include <Adafruit_Fingerprint.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Hardware Serial for fingerprint sensor
HardwareSerial mySerial(2); // UART2 on ESP32
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&mySerial);

// LCD Configuration (I2C address 0x27, 16 columns, 2 rows)
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Pin Definitions
#define MODE_BUTTON 4
#define ACTION_BUTTON 5
#define LED_GREEN 2
#define LED_RED 15
#define RX_PIN 16
#define TX_PIN 17

// System States
enum SystemMode {
  MODE_VERIFY,
  MODE_REGISTER
};

SystemMode currentMode = MODE_VERIFY;
bool lastModeButtonState = HIGH;
bool lastActionButtonState = HIGH;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;

// Function Prototypes
void setupHardware();
void displayWelcome();
void updateDisplay();
void handleModeButton();
void handleActionButton();
void registerFingerprint();
void verifyFingerprint();
uint8_t getFingerprintEnroll(uint8_t id);
int getFingerprintID();
void blinkLED(int pin, int times);
void displayMessage(String line1, String line2 = "");

void setup() {
  Serial.begin(115200);
  setupHardware();
  displayWelcome();
  delay(2000);
  updateDisplay();
}

void loop() {
  handleModeButton();
  handleActionButton();
  
  // Auto-verify mode when fingerprint is placed
  if (currentMode == MODE_VERIFY) {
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
  }
  
  delay(50);
}

void setupHardware() {
  // Initialize pins
  pinMode(MODE_BUTTON, INPUT_PULLUP);
  pinMode(ACTION_BUTTON, INPUT_PULLUP);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_RED, LOW);
  
  // Initialize LCD
  lcd.init();
  lcd.backlight();
  
  // Initialize fingerprint sensor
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
    lcd.print("Press Action");
  }
}

void handleModeButton() {
  bool reading = digitalRead(MODE_BUTTON);
  
  if (reading != lastModeButtonState) {
    lastDebounceTime = millis();
  }
  
  if ((millis() - lastDebounceTime) > debounceDelay) {
    if (reading == LOW && lastModeButtonState == HIGH) {
      // Toggle mode
      currentMode = (currentMode == MODE_VERIFY) ? MODE_REGISTER : MODE_VERIFY;
      Serial.print("Mode changed to: ");
      Serial.println(currentMode == MODE_VERIFY ? "VERIFY" : "REGISTER");
      updateDisplay();
      blinkLED(LED_GREEN, 1);
    }
  }
  
  lastModeButtonState = reading;
}

void handleActionButton() {
  bool reading = digitalRead(ACTION_BUTTON);
  
  if (reading != lastActionButtonState) {
    lastDebounceTime = millis();
  }
  
  if ((millis() - lastDebounceTime) > debounceDelay) {
    if (reading == LOW && lastActionButtonState == HIGH) {
      if (currentMode == MODE_REGISTER) {
        registerFingerprint();
      }
    }
  }
  
  lastActionButtonState = reading;
}

void registerFingerprint() {
  displayMessage("Enter ID (1-127)", "Via Serial");
  Serial.println("Enter ID # (1-127) for new fingerprint:");
  
  uint8_t id = 0;
  unsigned long timeout = millis() + 30000; // 30 second timeout
  
  while (id == 0 && millis() < timeout) {
    if (Serial.available()) {
      id = Serial.parseInt();
      if (id < 1 || id > 127) {
        Serial.println("Invalid ID. Enter 1-127:");
        id = 0;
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

uint8_t getFingerprintEnroll(uint8_t id) {
  int p = -1;
  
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
  
  // Convert image
  p = finger.image2Tz(1);
  if (p != FINGERPRINT_OK) {
    displayMessage("Error", "Image Convert");
    return p;
  }
  
  displayMessage("Remove finger", "");
  Serial.println("Remove finger");
  delay(2000);
  
  while (finger.getImage() != FINGERPRINT_NOFINGER);
  
  // Second scan
  displayMessage("Place same", "finger again");
  Serial.println("Place same finger again");
  
  p = -1;
  while (p != FINGERPRINT_OK) {
    p = finger.getImage();
  }
  
  p = finger.image2Tz(2);
  if (p != FINGERPRINT_OK) {
    displayMessage("Error", "Image Convert");
    return p;
  }
  
  // Create model
  displayMessage("Creating", "Model...");
  p = finger.createModel();
  if (p != FINGERPRINT_OK) {
    displayMessage("Error", "Prints mismatch");
    return p;
  }
  
  // Store model
  displayMessage("Storing", "Model...");
  p = finger.storeModel(id);
  if (p == FINGERPRINT_OK) {
    Serial.println("Stored successfully!");
    return FINGERPRINT_OK;
  } else {
    displayMessage("Error", "Storing failed");
    return p;
  }
}

int getFingerprintID() {
  uint8_t p = finger.getImage();
  
  if (p != FINGERPRINT_OK) {
    return -1;
  }
  
  p = finger.image2Tz();
  if (p != FINGERPRINT_OK) {
    return -1;
  }
  
  p = finger.fingerSearch();
  if (p == FINGERPRINT_OK) {
    Serial.print("Found ID #"); 
    Serial.print(finger.fingerID);
    Serial.print(" with confidence of "); 
    Serial.println(finger.confidence);
    return finger.fingerID;
  } else if (p == FINGERPRINT_NOTFOUND) {
    Serial.println("Fingerprint not found");
    return -2;
  } else {
    return -1;
  }
}

void blinkLED(int pin, int times) {
  for (int i = 0; i < times; i++) {
    digitalWrite(pin, HIGH);
    delay(200);
    digitalWrite(pin, LOW);
    delay(200);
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