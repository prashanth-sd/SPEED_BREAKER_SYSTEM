#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ESP32Servo.h>

// ---------------- PIN DEFINITIONS ----------------

// RFID readers
#define ENTRY_SS   5
#define EXIT_SS    32
#define RFID_RST   22

#define RFID_SCK   21
#define RFID_MISO  19
#define RFID_MOSI  23

// OLED
#define OLED_SDA   13
#define OLED_SCL   14

// Outputs
#define SERVO_PIN  18
#define RED_LED    25
#define GREEN_LED  26
#define BUZZER     27

// ---------------- OBJECTS ----------------

MFRC522 entryRFID(ENTRY_SS, RFID_RST);
MFRC522 exitRFID(EXIT_SS, RFID_RST);

Adafruit_SSD1306 display(128, 64, &Wire, -1);

Servo breakerServo;

// ---------------- RFID CARD UIDs ----------------

// REPLACE WITH YOUR ACTUAL CARD UIDs
String ENTRY_UID = "A1B2C3D4";
String EXIT_UID  = "11223344";

// ---------------- SYSTEM STATE ----------------

bool emergencyActive = false;

unsigned long lastScanTime = 0;
const unsigned long SCAN_DELAY = 1500;

// ---------------- OLED FUNCTION ----------------

void showOLED(String line1, String line2, String line3) {

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 5);
  display.println(line1);

  display.setCursor(0, 25);
  display.println(line2);

  display.setCursor(0, 45);
  display.println(line3);

  display.display();
}

// ---------------- RFID FUNCTION ----------------

bool readCard(MFRC522 &reader, byte otherSS, String &uid) {

  // Keep the other reader disabled
  digitalWrite(ENTRY_SS, HIGH);
  digitalWrite(EXIT_SS, HIGH);

  if (!reader.PICC_IsNewCardPresent()) {
    return false;
  }

  if (!reader.PICC_ReadCardSerial()) {
    return false;
  }

  uid = "";

  for (byte i = 0; i < reader.uid.size; i++) {

    if (reader.uid.uidByte[i] < 0x10) {
      uid += "0";
    }

    uid += String(reader.uid.uidByte[i], HEX);
  }

  uid.toUpperCase();

  Serial.print("Detected UID: ");
  Serial.println(uid);

  reader.PICC_HaltA();
  reader.PCD_StopCrypto1();

  return true;
}

// ---------------- ENTRY ACTION ----------------

void emergencyEntry() {

  if (emergencyActive) {
    Serial.println("Emergency already active");
    return;
  }

  emergencyActive = true;

  digitalWrite(RED_LED, HIGH);
  digitalWrite(GREEN_LED, LOW);
  digitalWrite(BUZZER, HIGH);

  breakerServo.write(180);

  showOLED(
    "EMERGENCY VEHICLE",
    "DETECTED",
    "SPEED BREAKER FLAT"
  );

  Serial.println("ENTRY: Emergency vehicle detected");
}

// ---------------- EXIT ACTION ----------------

void emergencyExit() {

  if (!emergencyActive) {
    Serial.println("No active emergency");
    return;
  }

  emergencyActive = false;

  digitalWrite(RED_LED, LOW);
  digitalWrite(GREEN_LED, HIGH);
  digitalWrite(BUZZER, LOW);

  breakerServo.write(0);

  showOLED(
    "EMERGENCY VEHICLE",
    "PASSED",
    "BREAKER NORMAL"
  );

  Serial.println("EXIT: Emergency vehicle passed");
}

// ---------------- SETUP ----------------

void setup() {

  Serial.begin(115200);

  // Output setup
  pinMode(RED_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  digitalWrite(RED_LED, LOW);
  digitalWrite(GREEN_LED, LOW);
  digitalWrite(BUZZER, LOW);

  // RFID chip select setup
  pinMode(ENTRY_SS, OUTPUT);
  pinMode(EXIT_SS, OUTPUT);

  digitalWrite(ENTRY_SS, HIGH);
  digitalWrite(EXIT_SS, HIGH);

  // OLED setup
  Wire.begin(OLED_SDA, OLED_SCL);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED ERROR - CHECK CONNECTION");
    while (true) {
      delay(100);
    }
  }

  showOLED("ResQRoad", "Starting System", "Please Wait");

  // Servo setup
  breakerServo.setPeriodHertz(50);
  breakerServo.attach(SERVO_PIN, 500, 2400);
  breakerServo.write(0);

  // SPI setup
  SPI.begin(RFID_SCK, RFID_MISO, RFID_MOSI);

  // Initialize both RFID readers
  entryRFID.PCD_Init();
  exitRFID.PCD_Init();

  digitalWrite(ENTRY_SS, HIGH);
  digitalWrite(EXIT_SS, HIGH);

  delay(500);

  Serial.println("ResQRoad System Ready");
  Serial.println("Waiting for RFID cards");

  showOLED("ResQRoad READY", "Scan Entry Card", "BREAKER NORMAL");
}

// ---------------- MAIN LOOP ----------------

void loop() {

  String uid;

  // Check entrance RFID reader
  if (readCard(entryRFID, EXIT_SS, uid)) {

    if (millis() - lastScanTime >= SCAN_DELAY) {

      lastScanTime = millis();

      if (uid == ENTRY_UID) {
        emergencyEntry();
      }
      else {
        Serial.println("Invalid entrance card");
      }
    }
  }

  // Check exit RFID reader
  if (readCard(exitRFID, ENTRY_SS, uid)) {

    if (millis() - lastScanTime >= SCAN_DELAY) {

      lastScanTime = millis();

      if (uid == EXIT_UID) {
        emergencyExit();
      }
      else {
        Serial.println("Invalid exit card");
      }
    }
  }

  delay(30);
}