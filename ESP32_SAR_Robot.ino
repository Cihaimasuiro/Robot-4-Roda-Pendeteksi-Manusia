/*
 * ================================================================
 * ESP32 IOT ROBOT - BLYNK + LCD 16x2 + PIR SENSOR
 * ================================================================
 * PORTED TO ESP32
 * SOLUTION: Fixed speed motors (no PWM control)
 * 
 * Changes for ESP32:
 * 1. WiFi.h and BlynkSimpleEsp32.h libraries used
 * 2. Pin layout updated for safe ESP32 GPIOs
 * 3. ADC resolution changed from 10-bit (1023) to 12-bit (4095) for sound sensor
 * 4. Default ESP32 I2C pins (21, 22) used for LCD
 * ================================================================
 */

#define BLYNK_TEMPLATE_ID "TMPL6RY_rpiYl"
#define BLYNK_TEMPLATE_NAME "IOT Bintang"
#define BLYNK_AUTH_TOKEN "mPHL-ev7Ro2vFYzy7bGbpfV52M62eKAC"

#define BLYNK_PRINT Serial
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// --- LCD 16x2 I2C Configuration ---
LiquidCrystal_I2C lcd(0x27, 16, 2);

// --- Wi-Fi Configuration ---
const char* ssid = "oreneksandine";
const char* password = "1122334466";

// --- L298N Motor Driver Pin Configuration (ESP32 Safe Pins) ---
#define L298N_IN1 19 // GPIO 19 - Steering Direction 1
#define L298N_IN2 18 // GPIO 18 - Steering Direction 2
#define L298N_IN3 5  // GPIO 5  - Propulsion Direction 1
#define L298N_IN4 17 // GPIO 17 - Propulsion Direction 2
// ENA connected to 5V directly (steering always full speed)
// ENB connected to 5V directly (propulsion always full speed)

// --- LCD I2C Pin Configuration (ESP32 Default I2C) ---
#define LCD_SDA_PIN 21 // GPIO 21 - I2C Data
#define LCD_SCL_PIN 22 // GPIO 22 - I2C Clock

// --- Sensor Pins ---
#define PIR_SENSOR_PIN 16 // GPIO 16 - PIR Motion Sensor
#define KY037_A0_PIN 34   // GPIO 34 - Sound Sensor Analog (ADC1_CH6 - Input Only Pin)
#define SPARE_PIN_1 32    // GPIO 32 - Available for future use

// --- Global Variables ---
bool autoMode = false;
bool pirMotionDetected = false;
int soundLevel = 0;
int pirValue = 0; // 0 or 100 for chart display
unsigned long lastPirCheck = 0;
unsigned long lastSoundCheck = 0;
unsigned long lastBlynkUpdate = 0;
unsigned long lastDisplayUpdate = 0;
unsigned long lastChartUpdate = 0;
const unsigned long displayUpdateInterval = 500;
const unsigned long chartUpdateInterval = 1000;

// Motor status
String steeringDir = "CENTER";
String propulsionDir = "STOP";

// ================================================================
//                    LCD 16x2 DISPLAY FUNCTIONS
// ================================================================

void displayBootScreen() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("  ROBOT SAR  ");
  lcd.setCursor(0, 1);
  lcd.print("ESP32 Init...");
}

void displayWiFiConnecting() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Connecting WiFi");
  lcd.setCursor(0, 1);
  lcd.print("Please wait...");
}

void displayWiFiConnected() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("WiFi Connected!");
  lcd.setCursor(0, 1);
  lcd.print(WiFi.localIP());
  delay(2000);
}

void displayBlynkConnecting() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Connecting");
  lcd.setCursor(0, 1);
  lcd.print("Blynk...");
}

void displaySystemReady() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("   READY!   ");
  lcd.setCursor(0, 1);
  lcd.print("Open Blynk App");
  delay(2000);
}

void updateMainDisplay() {
  lcd.clear();
  
  lcd.setCursor(0, 0);
  if (pirMotionDetected) {
    lcd.print("MOV");
  } else {
    lcd.print("---");
  }
  
  lcd.print(" ");
  
  if (autoMode) {
    lcd.print("AUTO");
  } else {
    lcd.print("MANUAL");
  }
  
  lcd.print(" FULL");
  
  lcd.setCursor(0, 1);
  
  if (propulsionDir != "STOP") {
    if (propulsionDir == "FORWARD") {
      lcd.print("FWD ");
    } else if (propulsionDir == "BACKWARD") {
      lcd.print("BWD ");
    }
  } else if (steeringDir != "CENTER") {
    if (steeringDir == "LEFT") {
      lcd.print("LEFT");
    } else if (steeringDir == "RIGHT") {
      lcd.print("RGHT");
    }
  } else {
    lcd.print("STOP");
  }
  
  lcd.print(" SND:");
  if (soundLevel < 100) lcd.print(" ");
  if (soundLevel < 10) lcd.print(" ");
  lcd.print(soundLevel);
}

void displayError(String errorMsg) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("ERROR!");
  lcd.setCursor(0, 1);
  lcd.print(errorMsg);
}

// ================================================================
//                    BLYNK VIRTUAL PIN HANDLERS
// ================================================================

BLYNK_WRITE(V11) {
  int value = param.asInt();
  if (value == 1 && !autoMode) moveForward();
  else stopPropulsion();
}

BLYNK_WRITE(V14) {
  int value = param.asInt();
  if (value == 1 && !autoMode) moveBackward();
  else stopPropulsion();
}

BLYNK_WRITE(V12) {
  int value = param.asInt();
  if (value == 1 && !autoMode) turnLeft();
  else stopSteering();
}

BLYNK_WRITE(V13) {
  int value = param.asInt();
  if (value == 1 && !autoMode) turnRight();
  else stopSteering();
}

BLYNK_WRITE(V4) {
  int value = param.asInt();
  if (value == 1) stopAllMotors();
}

BLYNK_WRITE(V9) {
  autoMode = param.asInt();
  if (autoMode) {
    Serial.println("Auto mode ENABLED");
    Blynk.virtualWrite(V15, "AUTO MODE ON");
  } else {
    Serial.println("Auto mode DISABLED");
    stopAllMotors();
    Blynk.virtualWrite(V15, "Manual Control");
  }
}

// ================================================================
//                    MOTOR CONTROL FUNCTIONS
// ================================================================

void setSteering(String direction) {
  if (direction == "left") {
    digitalWrite(L298N_IN1, HIGH);
    digitalWrite(L298N_IN2, LOW);
    steeringDir = "LEFT";
  } else if (direction == "right") {
    digitalWrite(L298N_IN1, LOW);
    digitalWrite(L298N_IN2, HIGH);
    steeringDir = "RIGHT";
  } else {
    digitalWrite(L298N_IN1, LOW);
    digitalWrite(L298N_IN2, LOW);
    steeringDir = "CENTER";
  }
}

void setPropulsion(String direction) {
  if (direction == "forward") {
    digitalWrite(L298N_IN3, HIGH);
    digitalWrite(L298N_IN4, LOW);
    propulsionDir = "FORWARD";
  } else if (direction == "backward") {
    digitalWrite(L298N_IN3, LOW);
    digitalWrite(L298N_IN4, HIGH);
    propulsionDir = "BACKWARD";
  } else {
    digitalWrite(L298N_IN3, LOW);
    digitalWrite(L298N_IN4, LOW);
    propulsionDir = "STOP";
  }
}

void moveForward() {
  setPropulsion("forward");
  Serial.println("Moving FORWARD (Full Speed)");
}

void moveBackward() {
  setPropulsion("backward");
  Serial.println("Moving BACKWARD (Full Speed)");
}

void turnLeft() {
  setSteering("left");
  Serial.println("Turning LEFT (Full Speed)");
}

void turnRight() {
  setSteering("right");
  Serial.println("Turning RIGHT (Full Speed)");
}

void stopSteering() {
  setSteering("stop");
}

void stopPropulsion() {
  setPropulsion("stop");
}

void stopAllMotors() {
  stopSteering();
  stopPropulsion();
  Serial.println("All motors STOPPED");
}

// ================================================================
//                    SENSOR READING FUNCTIONS
// ================================================================

void readPIRSensor() {
  pirMotionDetected = digitalRead(PIR_SENSOR_PIN);
  pirValue = pirMotionDetected ? 100 : 0;
  
  if (Blynk.connected()) {
    if (pirMotionDetected) {
      Blynk.virtualWrite(V15, "MOTION DETECTED");
      Blynk.setProperty(V15, "color", "#FF0000"); // Red
    } else {
      Blynk.virtualWrite(V15, "No Motion");
      Blynk.setProperty(V15, "color", "#00FF00"); // Green
    }
    Blynk.virtualWrite(V16, pirValue);
  }
}

void readSoundSensor() {
  // ESP32 ADC is 12-bit (0-4095) unlike ESP8266's 10-bit
  int rawValue = analogRead(KY037_A0_PIN);
  soundLevel = map(rawValue, 0, 4095, 0, 100);
  
  if (Blynk.connected()) {
    Blynk.virtualWrite(V17, soundLevel);
  }
}

// ================================================================
//                    AUTO MODE LOGIC
// ================================================================

void handleAutoMode() {
  if (!autoMode) return;
  
  if (pirMotionDetected) {
    Serial.println("AUTO: Obstacle detected - avoiding");
    stopAllMotors();
    delay(500);
    
    moveBackward();
    delay(700);
    stopAllMotors();
    delay(200);
    
    turnRight();
    delay(500);
    stopSteering();
    delay(200);
  } else {
    moveForward();
  }
}

// ================================================================
//                         MAIN SETUP
// ================================================================

void setup() {
  Serial.begin(115200);
  delay(100);
  
  Serial.println("\n\n========================================");
  Serial.println("ESP32 IoT Robot - FULL SPEED VERSION");
  Serial.println("With PIR Sensor + LCD Display");
  Serial.println("========================================\n");

  // Initialize I2C for LCD
  Wire.begin(LCD_SDA_PIN, LCD_SCL_PIN); 
  
  lcd.init();
  lcd.backlight();
  lcd.clear();
  
  Serial.println("✓ LCD 16x2 Display initialized");
  Serial.println("  I2C Pins: SDA=21, SCL=22");
  
  displayBootScreen();
  delay(1500);

  // Motor pins setup
  pinMode(L298N_IN1, OUTPUT);
  pinMode(L298N_IN2, OUTPUT);
  pinMode(L298N_IN3, OUTPUT);
  pinMode(L298N_IN4, OUTPUT);
  
  stopAllMotors();
  Serial.println("✓ Motor driver L298N initialized");
  Serial.println("  IN1=19, IN2=18, IN3=5, IN4=17");

  // Sensor pins setup
  pinMode(PIR_SENSOR_PIN, INPUT);
  // ADC pins on ESP32 do not strictly need pinMode, but good practice
  pinMode(KY037_A0_PIN, INPUT); 
  
  Serial.println("✓ PIR sensor initialized (GPIO 16)");
  Serial.println("✓ Sound sensor initialized (GPIO 34 - ADC)");

  // WiFi connection
  displayWiFiConnecting();
  Serial.print("\nConnecting to WiFi: ");
  Serial.println(ssid);
  
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  
  int wifiAttempts = 0;
  while (WiFi.status() != WL_CONNECTED && wifiAttempts < 30) {
    delay(500);
    Serial.print(".");
    wifiAttempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✓ WiFi Connected!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
    displayWiFiConnected();
  } else {
    Serial.println("\n✗ WiFi Connection FAILED!");
    displayError("WiFi Failed!");
    delay(5000);
  }

  // Blynk connection
  if (WiFi.status() == WL_CONNECTED) {
    displayBlynkConnecting();
    Serial.println("\nConnecting to Blynk...");
    Blynk.config(BLYNK_AUTH_TOKEN);
    
    bool blynkConnected = false;
    int blynkAttempts = 0;
    
    while (!blynkConnected && blynkAttempts < 3) {
      blynkConnected = Blynk.connect(); 
      if (!blynkConnected) {
        Serial.print("Attempt ");
        Serial.print(blynkAttempts + 1);
        Serial.println(" failed. Retrying...");
        blynkAttempts++;
        delay(1000);
      }
    }
    
    if (blynkConnected) {
      Serial.println("✓ Blynk Connected Successfully!");
      Blynk.virtualWrite(V15, "Ready");
      Blynk.virtualWrite(V17, 0);
      Blynk.virtualWrite(V9, 0);
      displaySystemReady();
    } else {
      Serial.println("✗ Blynk Connection FAILED!");
      displayError("Blynk Failed!");
      delay(3000);
    }
  } else {
    Serial.println("\n⚠️ Skipping Blynk (No WiFi)");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("NO WIFI");
    lcd.setCursor(0, 1);
    lcd.print("Check Router");
  }
}

// ================================================================
//                          MAIN LOOP
// ================================================================

void loop() {
  if (WiFi.status() == WL_CONNECTED && Blynk.connected()) {
    Blynk.run();
  }
  
  unsigned long currentMillis = millis();
  
  if (currentMillis - lastPirCheck >= 200) {
    lastPirCheck = currentMillis;
    readPIRSensor();
  }
  
  if (currentMillis - lastSoundCheck >= 100) {
    lastSoundCheck = currentMillis;
    readSoundSensor();
  }
  
  if (currentMillis - lastDisplayUpdate >= displayUpdateInterval) {
    lastDisplayUpdate = currentMillis;
    updateMainDisplay();
  }
  
  if (autoMode) {
    handleAutoMode();
  }
  
  if (currentMillis - lastChartUpdate >= chartUpdateInterval) {
    lastChartUpdate = currentMillis;
    if (Blynk.connected()) {
      Blynk.virtualWrite(V16, pirValue);
      Blynk.virtualWrite(V17, soundLevel);
    }
  }
  
  if (currentMillis - lastBlynkUpdate >= 1000) {
    lastBlynkUpdate = currentMillis;
  }
  
  delay(10); // FreeRTOS yield / watchdog feed
}

// ================================================================
//            ✨ ESP32 PIN ASSIGNMENT TABLE ✨
// ================================================================
/*
 * | Pin | Function      | Device         | Status     |
 * |-----|---------------|----------------|------------|
 * | 19  | Motor Control | L298N IN1      | ✓ Safe     |
 * | 18  | Motor Control | L298N IN2      | ✓ Safe     |
 * | 5   | Motor Control | L298N IN3      | ✓ Safe     |
 * | 17  | Motor Control | L298N IN4      | ✓ Safe     |
 * | 16  | Sensor Input  | PIR OUT        | ✓ Safe     |
 * | 21  | I2C Data      | LCD SDA        | ✓ Default  |
 * | 22  | I2C Clock     | LCD SCL        | ✓ Default  |
 * | 34  | Analog Input  | Sound Sensor   | ✓ InputOnly|
 * 
 * ============================================================
 *                    WIRING DIAGRAM (ESP32)
 * ============================================================
 * 
 * ESP32 -> L298N Motor Driver:
 * GPIO 19 -> IN1
 * GPIO 18 -> IN2
 * GPIO 5  -> IN3
 * GPIO 17 -> IN4
 * GND     -> L298N GND
 * 
 * ESP32 -> LCD 16x2 I2C:
 * GPIO 21 -> SDA
 * GPIO 22 -> SCL
 * 5V (VIN) -> VCC (Make sure ESP32 is powered via USB or 5V source)
 * GND     -> GND
 * 
 * ESP32 -> PIR Sensor HC-SR501:
 * GPIO 16 -> OUT
 * 5V/3.3V -> VCC 
 * GND     -> GND
 * 
 * ESP32 -> KY-037 Sound Sensor:
 * GPIO 34 -> A0 (Analog Output)
 * 3.3V    -> VCC
 * GND     -> GND
 * 
 * L298N Enable Pins (FULL SPEED MODE):
 * ENA -> 5V (Atau biarkan Jumper terpasang)
 * ENB -> 5V (Atau biarkan Jumper terpasang)
 */