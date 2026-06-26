/*
 * ================================================================
 * ESP8266 IOT ROBOT - BLYNK + LCD 16x2 + PIR SENSOR
 * ================================================================
 * SOLUTION: Fixed speed motors (no PWM control)
 * This frees up D7 and D8 pins for PIR sensor and future expansion
 * 
 * Changes:
 * 1. L298N ENA and ENB connected directly to 5V (full speed always)
 * 2. PIR sensor on reliable GPIO pin (D7)
 * 3. No speed control - motors run at full speed when enabled
 * 4. Simple, reliable operation with PIR obstacle detection
 * 
 * Blynk Virtual Pins:
 * V11 - Forward button
 * V12 - Left button
 * V13 - Right button
 * V14 - Backward button
 * V4  - Stop button
 * V15 - PIR motion status (display)
 * V16 - PIR motion value for chart (0 or 100)
 * V17 - Sound level (display + chart)
 * V18 - SuperChart datastream (PIR + Sound)
 * V9  - Auto mode toggle
 * ================================================================
 */

#define BLYNK_TEMPLATE_ID "TMPL6RY_rpiYl"
#define BLYNK_TEMPLATE_NAME "IOT Bintang"
#define BLYNK_AUTH_TOKEN "mPHL-ev7Ro2vFYzy7bGbpfV52M62eKAC"

#define BLYNK_PRINT Serial
#include <BlynkSimpleEsp8266.h>
#include <ESP8266WiFi.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// --- LCD 16x2 I2C Configuration ---
LiquidCrystal_I2C lcd(0x27, 16, 2);

// --- Wi-Fi Configuration ---
const char* ssid = "oreneksandine";
const char* password = "1122334466";

// --- L298N Motor Driver Pin Configuration ---
// REARRANGED: Cleaner pin layout without ENA/ENB
// Motors connected sequentially on one side
#define L298N_IN1 16 //D0  // GPIO 16 - Steering Direction 1
#define L298N_IN2 5  //D1  // GPIO 5  - Steering Direction 2
#define L298N_IN3 4  //D2  // GPIO 4  - Propulsion Direction 1
#define L298N_IN4 0  //D3  // GPIO 0  - Propulsion Direction 2 (BOOT WARNING)
// ENA connected to 5V directly (steering always full speed)
// ENB connected to 5V directly (propulsion always full speed)

// --- LCD I2C Pin Configuration ---
// Using D6 and D7 for I2C (NO conflict with L298N!)
#define LCD_SDA_PIN 12 //D6 // GPIO 12 - I2C Data
#define LCD_SCL_PIN 13 //D7 // GPIO 13 - I2C Clock

// --- Sensor Pins ---
// Sensors on the other side
#define PIR_SENSOR_PIN 14 //D5 // GPIO 14 - PIR Motion Sensor
#define KY037_A0_PIN A0       //A0  // Sound Sensor Analog
#define SPARE_PIN_1 15        //D8  // GPIO 15 - Available for future use (BOOT WARNING)

// --- Global Variables ---
bool autoMode = false;
bool pirMotionDetected = false;
int soundLevel = 0;
int pirValue = 0; // 0 or 100 for chart display
unsigned long lastPirCheck = 0;
unsigned long lastSoundCheck = 0;
unsigned long lastBlynkUpdate = 0;
unsigned long lastDisplayUpdate = 0;
unsigned long lastChartUpdate = 0; // For chart updates
const unsigned long displayUpdateInterval = 500;
const unsigned long chartUpdateInterval = 1000; // Update chart every 1 second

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
  lcd.print("Initializing...");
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
  
  // Line 1: Motion + Mode
  lcd.setCursor(0, 0);
  if (pirMotionDetected) {
    lcd.print("MOV");
  } else {
    lcd.print("---");
  }
  
  lcd.print(" ");
  
  // Auto mode indicator
  if (autoMode) {
    lcd.print("AUTO");
  } else {
    lcd.print("MANUAL");
  }
  
  lcd.print(" FULL");
  
  // Line 2: Direction + Sound level
  lcd.setCursor(0, 1);
  
  // Direction (8 chars max)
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
  
  // Sound level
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

// V11 - Forward Button
BLYNK_WRITE(V11) {
  int value = param.asInt();
  if (value == 1 && !autoMode) {
    moveForward();
  } else {
    stopPropulsion();
  }
}

// V14 - Backward Button
BLYNK_WRITE(V14) {
  int value = param.asInt();
  if (value == 1 && !autoMode) {
    moveBackward();
  } else {
    stopPropulsion();
  }
}

// V12 - Left Button
BLYNK_WRITE(V12) {
  int value = param.asInt();
  if (value == 1 && !autoMode) {
    turnLeft();
  } else {
    stopSteering();
  }
}

// V13 - Right Button
BLYNK_WRITE(V13) {
  int value = param.asInt();
  if (value == 1 && !autoMode) {
    turnRight();
  } else {
    stopSteering();
  }
}

// V4 - Stop Button
BLYNK_WRITE(V4) {
  int value = param.asInt();
  if (value == 1) {
    stopAllMotors();
  }
}

// V9 - Auto Mode Toggle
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
  
  // Convert boolean to 0 or 100 for better chart visualization
  pirValue = pirMotionDetected ? 100 : 0;
  
  if (Blynk.connected()) {
    if (pirMotionDetected) {
      Serial.println("PIR: Motion DETECTED!");
      Blynk.virtualWrite(V15, "MOTION DETECTED");
      Blynk.setProperty(V15, "color", "#FF0000"); // Red
    } else {
      Blynk.virtualWrite(V15, "No Motion");
      Blynk.setProperty(V15, "color", "#00FF00"); // Green
    }
    
    // Send to chart pin (will be collected by SuperChart)
    Blynk.virtualWrite(V16, pirValue);
  }
}

void readSoundSensor() {
  // Map 10-bit ADC (0-1023) to 0-100 percentage
  int rawValue = analogRead(KY037_A0_PIN);
  soundLevel = map(rawValue, 0, 1023, 0, 100);
  
  if (Blynk.connected()) {
    Blynk.virtualWrite(V17, soundLevel);
    
    // Alert if sound is too high (optional)
    if (soundLevel > 70) {
      // Uncomment if you set up this event in Blynk
      // Blynk.logEvent("high_sound", "High sound level detected!");
    }
  }
}

// ================================================================
//                    AUTO MODE LOGIC
// ================================================================

void handleAutoMode() {
  if (!autoMode) return;
  
  // Simple auto mode: Move forward if no motion detected
  // Stop and avoid if motion is detected
  if (pirMotionDetected) {
    Serial.println("AUTO: Obstacle detected - avoiding");
    stopAllMotors();
    delay(500);
    
    // Back up a bit
    moveBackward();
    delay(700);
    stopAllMotors();
    delay(200);
    
    // Turn right to avoid obstacle
    turnRight();
    delay(500);
    stopSteering();
    delay(200);
  } else {
    // No obstacle - move forward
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
  Serial.println("ESP8266 IoT Robot - FULL SPEED VERSION");
  Serial.println("With PIR Sensor + LCD Display");
  Serial.println("========================================\n");

  // Initialize I2C for LCD on D6 (SDA) and D7 (SCL)
  // NO CONFLICT with L298N - completely separate pins!
  Wire.begin(LCD_SDA_PIN, LCD_SCL_PIN); // SDA=GPIO12(D6), SCL=GPIO13(D7)
  
  // Initialize LCD 16x2
  lcd.init();
  lcd.backlight();
  lcd.clear();
  
  Serial.println("✓ LCD 16x2 Display initialized");
  Serial.println("  I2C Pins: SDA=D6(GPIO12), SCL=D7(GPIO13)");
  Serial.println("  NO PIN CONFLICT - Dedicated I2C pins!");
  
  displayBootScreen();
  delay(1500);

  // Motor pins setup (NO PWM - Digital only)
  pinMode(L298N_IN1, OUTPUT);
  pinMode(L298N_IN2, OUTPUT);
  pinMode(L298N_IN3, OUTPUT);
  pinMode(L298N_IN4, OUTPUT);
  
  stopAllMotors();
  Serial.println("✓ Motor driver L298N initialized");
  Serial.println("  CLEAN PIN LAYOUT:");
  Serial.println("  IN1=D0, IN2=D1, IN3=D2, IN4=D3");
  Serial.println("  ENA=5V, ENB=5V (FULL SPEED)");
  Serial.println("  All L298N pins on one side (D0-D3)!");

  // Sensor pins setup
  pinMode(PIR_SENSOR_PIN, INPUT);
  pinMode(KY037_A0_PIN, INPUT);
  Serial.println("✓ PIR sensor initialized (Pin D5/GPIO14)");
  Serial.println("✓ Sound sensor initialized (Pin A0)");
  Serial.println("✓ Spare pin available: D8");
  Serial.println("  (Can add one more sensor later!)");

  // WiFi connection with watchdog protection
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
    yield(); // Prevent watchdog reset
    ESP.wdtFeed();
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✓ WiFi Connected!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
    Serial.print("Signal Strength: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
    displayWiFiConnected();
  } else {
    Serial.println("\n✗ WiFi Connection FAILED!");
    Serial.println("Please check:");
    Serial.println("  1. SSID: oreneksandine");
    Serial.println("  2. Password is correct");
    Serial.println("  3. Router is 2.4GHz (not 5GHz)");
    Serial.println("  4. Router is in range");
    displayError("WiFi Failed!");
    delay(5000);
  }

  // Blynk connection (only if WiFi connected)
  if (WiFi.status() == WL_CONNECTED) {
    displayBlynkConnecting();
    Serial.println("\nConnecting to Blynk...");
    Blynk.config(BLYNK_AUTH_TOKEN);
    
    bool blynkConnected = false;
    int blynkAttempts = 0;
    
    while (!blynkConnected && blynkAttempts < 3) {
      blynkConnected = Blynk.connect(3333); // 3.3 second timeout
      if (!blynkConnected) {
        Serial.print("Attempt ");
        Serial.print(blynkAttempts + 1);
        Serial.println(" failed. Retrying...");
        blynkAttempts++;
        delay(1000);
      }
      yield();
    }
    
    if (blynkConnected) {
      Serial.println("✓ Blynk Connected Successfully!");
      
      // Initialize Blynk displays
      Blynk.virtualWrite(V15, "Ready");
      Blynk.virtualWrite(V17, 0);
      Blynk.virtualWrite(V9, 0);
      
      displaySystemReady();
      
      Serial.println("\n========================================");
      Serial.println("System Ready! PIR Sensor Active");
      Serial.println("Open Blynk app to control the robot");
      Serial.println("Note: Motors run at FULL SPEED only");
      Serial.println("========================================\n");
    } else {
      Serial.println("✗ Blynk Connection FAILED!");
      Serial.println("Robot will work in offline mode");
      displayError("Blynk Failed!");
      delay(3000);
    }
  } else {
    Serial.println("\n⚠️  Skipping Blynk (No WiFi)");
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
  // Only run Blynk if connected
  if (WiFi.status() == WL_CONNECTED && Blynk.connected()) {
    Blynk.run();
  }
  
  unsigned long currentMillis = millis();
  
  // Read PIR sensor every 200ms
  if (currentMillis - lastPirCheck >= 200) {
    lastPirCheck = currentMillis;
    readPIRSensor();
  }
  
  // Read sound sensor every 100ms
  if (currentMillis - lastSoundCheck >= 100) {
    lastSoundCheck = currentMillis;
    readSoundSensor();
  }
  
  // Update LCD display every 500ms
  if (currentMillis - lastDisplayUpdate >= displayUpdateInterval) {
    lastDisplayUpdate = currentMillis;
    updateMainDisplay();
  }
  
  // Handle auto mode
  if (autoMode) {
    handleAutoMode();
  }
  
  // Update chart data every 1 second
  if (currentMillis - lastChartUpdate >= chartUpdateInterval) {
    lastChartUpdate = currentMillis;
    
    if (Blynk.connected()) {
      // Send data to chart
      // V16 = PIR (0 or 100)
      // V17 = Sound (0-100)
      Blynk.virtualWrite(V16, pirValue);
      Blynk.virtualWrite(V17, soundLevel);
      
      // Optional: Send to terminal for debugging
      // String chartData = "PIR:" + String(pirValue) + " Sound:" + String(soundLevel);
      // Blynk.virtualWrite(V10, chartData);
    }
  }
  
  // Update Blynk status every 1 second
  if (currentMillis - lastBlynkUpdate >= 1000) {
    lastBlynkUpdate = currentMillis;
    
    if (Blynk.connected()) {
      String status = "Dir:" + steeringDir + "/" + propulsionDir +
                     " | PIR:" + String(pirMotionDetected ? "YES" : "NO") +
                     " | Sound:" + String(soundLevel) + "%";
      // Blynk.virtualWrite(V10, status); // Uncomment if using terminal widget
    }
  }
  
  yield(); // Feed watchdog
  delay(10);
}

// ================================================================
//                    CONFIGURATION NOTES
// ================================================================
/*
 * ============================================================
 *         🔧 PERFECT PIN LAYOUT - NO CONFLICTS! 🔧
 * ============================================================
 * 
 * This version uses OPTIMIZED pin arrangement:
 * - All L298N pins grouped together (D0-D3)
 * - LCD I2C on dedicated pins (D6-D7)
 * - PIR sensor on D5
 * - NO PIN CONFLICTS - Everything separate!
 * 
 * ADVANTAGES:
 * ✓ Cleaner physical wiring layout
 * ✓ L298N connections all on one side (D0-D3)
 * ✓ LCD has dedicated I2C pins (D6-D7)
 * ✓ NO sharing conflicts - 100% reliable
 * ✓ Still 1 spare pin for expansion (D8)
 * ✓ Professional looking board layout
 * 
 * ============================================================
 *                 📍 PIN LAYOUT DIAGRAM
 * ============================================================
 * 
 *        ESP8266 NodeMCU - TOP VIEW
 *   
 *   LEFT SIDE                    RIGHT SIDE
 *   (MOTORS)                     (SENSORS & LCD)
 *   
 *   D0 ──────── L298N IN1       D8 ──────── (Spare)
 *   D1 ──────── L298N IN2       D7 ──────── LCD SCL (I2C)
 *   D2 ──────── L298N IN3       D6 ──────── LCD SDA (I2C)
 *   D3 ──────── L298N IN4       D5 ──────── PIR Sensor
 *   D4 ──────── (Built-in LED)  GND
 *   GND                          3V3
 *   5V                           RST
 *   VIN                          A0 ──────── Sound Sensor
 *   
 * ============================================================
 *              ✨ PIN ASSIGNMENT TABLE ✨
 * ============================================================
 * 
 * | Pin | GPIO | Function      | Device         | Status     |
 * |-----|------|---------------|----------------|------------|
 * | D0  | 16   | Motor Control | L298N IN1      | ✓ Dedicated|
 * | D1  | 5    | Motor Control | L298N IN2      | ✓ Dedicated|
 * | D2  | 4    | Motor Control | L298N IN3      | ✓ Dedicated|
 * | D3  | 0    | Motor Control | L298N IN4      | ⚠️ Boot Pin|
 * | D5  | 14   | Sensor Input  | PIR OUT        | ✓ Dedicated|
 * | D6  | 12   | I2C Data      | LCD SDA        | ✓ Dedicated|
 * | D7  | 13   | I2C Clock     | LCD SCL        | ✓ Dedicated|
 * | D8  | 15   | **SPARE**     | Future Sensor  | ⚠️ Boot Pin|
 * | A0  | ADC  | Analog Input  | Sound Sensor   | ✓ Dedicated|
 * 
 * ============================================================
 *                    WIRING DIAGRAM
 * ============================================================
 * 
 * ESP8266 (LEFT SIDE) -> L298N Motor Driver:
 * ┌────────────────────────────────────────────────┐
 * │ D0 (GPIO16) -> IN1 (Steering Direction 1)      │
 * │ D1 (GPIO5)  -> IN2 (Steering Direction 2)      │
 * │ D2 (GPIO4)  -> IN3 (Propulsion Direction 1)    │
 * │ D3 (GPIO0)  -> IN4 (Propulsion Direction 2)    │ ⚠️ Boot
 * │                                                 │
 * │ GND         -> L298N GND                        │
 * │ 5V          -> L298N 5V (Logic)                 │
 * └────────────────────────────────────────────────┘
 * 
 * TIP: Use 4-core cable or ribbon cable for D0-D3
 * 
 * L298N Enable Pins (FULL SPEED MODE):
 * ┌────────────────────────────────────────────────┐
 * │ ENA -> 5V directly (Full speed steering)        │
 * │ ENB -> 5V directly (Full speed propulsion)      │
 * │                                                 │
 * │ OR keep ENA/ENB jumpers ON if available         │
 * └────────────────────────────────────────────────┘
 * 
 * ESP8266 (RIGHT SIDE) -> LCD 16x2 I2C:
 * ┌────────────────────────────────────────────────┐
 * │ D6 (GPIO12) -> SDA (Data Line)                  │
 * │ D7 (GPIO13) -> SCL (Clock Line)                 │
 * │ 5V          -> VCC                              │
 * │ GND         -> GND                              │
 * └────────────────────────────────────────────────┘
 * 
 * ✓ NO CONFLICT - Dedicated I2C pins!
 * 
 * ESP8266 (RIGHT SIDE) -> PIR Sensor HC-SR501:
 * ┌────────────────────────────────────────────────┐
 * │ D5 (GPIO14) -> OUT (Signal/Detection)           │
 * │ 5V          -> VCC                              │
 * │ GND         -> GND                              │
 * └────────────────────────────────────────────────┘
 * 
 * ESP8266 (RIGHT SIDE) -> KY-037 Sound Sensor:
 * ┌────────────────────────────────────────────────┐
 * │ A0          -> A0 (Analog Output)               │
 * │ 3.3V        -> VCC                              │
 * │ GND         -> GND                              │
 * └────────────────────────────────────────────────┘
 * 
 * L298N Motor Driver -> Motors & Power:
 * ┌────────────────────────────────────────────────┐
 * │ OUT1, OUT2  -> Motor A (Steering)               │
 * │ OUT3, OUT4  -> Motor B (Propulsion)             │
 * │                                                 │
 * │ +12V        -> Battery Positive (6-12V)         │
 * │ GND         -> Battery Negative                 │
 * │             -> ESP8266 GND (COMMON GROUND!)     │
 * └────────────────────────────────────────────────┘
 * 
 * ⚠️ CRITICAL: All GND must be connected together!
 * 
 * ============================================================
 *              🎯 PHYSICAL WIRING STRATEGY
 * ============================================================
 * 
 * STEP 1 - MOTOR SIDE (LEFT):
 * ┌────────────────────────────────────────────────┐
 * │ Use ONE 4-wire cable/harness:                   │
 * │ - Wire 1 (Yellow)  : D0 -> L298N IN1           │
 * │ - Wire 2 (Orange)  : D1 -> L298N IN2           │
 * │ - Wire 3 (Green)   : D2 -> L298N IN3           │
 * │ - Wire 4 (Blue)    : D3 -> L298N IN4           │
 * │                                                 │
 * │ Keep these wires together - cleaner routing!    │
 * └────────────────────────────────────────────────┘
 * 
 * STEP 2 - LCD I2C (RIGHT):
 * ┌────────────────────────────────────────────────┐
 * │ Use ONE 4-wire cable:                           │
 * │ - Wire 1 (Red)     : 5V  -> LCD VCC            │
 * │ - Wire 2 (Black)   : GND -> LCD GND            │
 * │ - Wire 3 (Yellow)  : D6  -> LCD SDA            │
 * │ - Wire 4 (White)   : D7  -> LCD SCL            │
 * │                                                 │
 * │ Dedicated I2C - no interference!                │
 * └────────────────────────────────────────────────┘
 * 
 * STEP 3 - PIR SENSOR (RIGHT):
 * ┌────────────────────────────────────────────────┐
 * │ Use 3-wire cable:                               │
 * │ - Wire 1 (Red)     : 5V  -> PIR VCC            │
 * │ - Wire 2 (Black)   : GND -> PIR GND            │
 * │ - Wire 3 (Yellow)  : D5  -> PIR OUT            │
 * └────────────────────────────────────────────────┘
 * 
 * STEP 4 - SOUND SENSOR (RIGHT):
 * ┌────────────────────────────────────────────────┐
 * │ Use 3-wire cable:                               │
 * │ - Wire 1 (Red)     : 3.3V -> KY037 VCC         │
 * │ - Wire 2 (Black)   : GND  -> KY037 GND         │
 * │ - Wire 3 (Yellow)  : A0   -> KY037 A0          │
 * └────────────────────────────────────────────────┘
 * 
 * RESULT: Clean, professional wiring!
 * - Left side: Motor control (1 cable)
 * - Right side: All sensors and LCD (separate cables)
 * - No wire crossing!
 * 
 * ============================================================
 *              🔌 FUTURE EXPANSION
 * ============================================================
 * 
 * Available Spare Pin: D8 (GPIO15)
 * 
 * ⚠️ WARNING: D8 is a boot pin - must be LOW during boot
 * 
 * Can be used for:
 * 1. LED Status Indicator
 *    - Active HIGH LED
 *    - Shows robot status
 * 
 * 2. Buzzer/Beeper
 *    - Alerts and sounds
 *    - Connect with transistor
 * 
 * 3. IR Receiver
 *    - Remote control
 *    - Use TSOP1738 or similar
 * 
 * 4. Second PIR Sensor
 *    - Rear detection
 *    - 360° coverage
 * 
 * Example: Add LED Indicator on D8:
 * ┌────────────────────────────────────────────────┐
 * │ D8 -> 220Ω Resistor -> LED -> GND              │
 * │                                                 │
 * │ Code:                                           │
 * │ #define LED_PIN 15 //D8                         │
 * │ pinMode(LED_PIN, OUTPUT);                       │
 * │ digitalWrite(LED_PIN, HIGH); // LED ON          │
 * └────────────────────────────────────────────────┘
 * 
 * ============================================================
 *              ⚠️ BOOT PIN WARNINGS ⚠️
 * ============================================================
 * 
 * D3 (GPIO0):
 * - Must be HIGH during boot
 * - If ESP8266 won't boot, disconnect L298N IN4 temporarily
 * - Upload code, then reconnect
 * 
 * D8 (GPIO15):
 * - Must be LOW during boot
 * - Only use for future expansion with pull-down resistor
 * - Or use active LOW devices
 * 
 * ============================================================
 *              ✅ TESTING CHECKLIST
 * ============================================================
 * 
 * 1. □ Wire L298N (D0-D3) on left side
 * 2. □ Wire LCD I2C (D6-D7) on right side
 * 3. □ Wire PIR sensor to D5
 * 4. □ Wire sound sensor to A0
 * 5. □ Connect all GND together (CRITICAL!)
 * 6. □ Connect ENA and ENB to 5V
 * 7. □ Upload code with L298N disconnected (boot issue)
 * 8. □ Check Serial Monitor - LCD should initialize
 * 9. □ Reconnect L298N after upload
 * 10. □ Test each button in Blynk app
 * 11. □ Wave hand in front of PIR - check detection
 * 12. □ Clap hands - check sound level chart
 * 13. □ Enable auto mode - test obstacle avoidance
 * 
 * ============================================================
 *            📱 BLYNK APP WIDGET SETUP
 * ============================================================
 * 
 * CONTROL WIDGETS:
 * - Button (V11) - Forward ▲       [Mode: PUSH]
 * - Button (V12) - Left ◄          [Mode: PUSH]
 * - Button (V13) - Right ►         [Mode: PUSH]
 * - Button (V14) - Backward ▼      [Mode: PUSH]
 * - Button (V4)  - Emergency Stop ■ [Mode: PUSH]
 * - Switch (V9)  - Auto Mode
 * 
 * DISPLAY WIDGETS:
 * - Labeled Value (V15) - PIR Motion Status Text
 * - Gauge (V17)         - Sound Level (0-100%)
 * 
 * CHART WIDGETS (NEW!):
 * - SuperChart Widget:
 *   Add Datastream 1: V16 (PIR Motion) - Shows 0 or 100
 *   Add Datastream 2: V17 (Sound Level) - Shows 0-100
 *   
 *   SuperChart Settings:
 *   - Chart Type: Line Chart or Area Chart
 *   - Time Range: 1 minute / 5 minutes / 1 hour (your choice)
 *   - Y-Axis Range: 0-100
 *   - Update interval: 1 second
 *   - Show legend: ON
 *   - Data points: 100-500
 * 
 * Alternative: Use TWO separate Chart widgets:
 * - Chart 1 (V16) - PIR Motion Chart
 *   - Title: "PIR Motion Detection"
 *   - Range: 0-100
 *   - Color: Red
 * 
 * - Chart 2 (V17) - Sound Level Chart
 *   - Title: "Sound Level"
 *   - Range: 0-100
 *   - Color: Blue
 * 
 * ⚠️ NO SPEED SLIDER (V5) - Motors are fixed speed
 * 
 * ============================================================
 *              📊 CARA SETUP GRAFIK DI BLYNK
 * ============================================================
 * 
 * OPSI 1: MENGGUNAKAN SUPERCHART (RECOMMENDED)
 * 
 * 1. Di Blynk App, tap tombol "+" untuk add widget
 * 2. Pilih "SuperChart" (di kategori Display)
 * 3. Tap pada SuperChart untuk settings
 * 4. Tap "Add Datastream"
 * 5. Pilih Virtual Pin V16 (PIR Motion)
 *    - Name: "PIR Motion"
 *    - Color: Merah (#FF0000)
 *    - Type: Line atau Area
 * 6. Tap "Add Datastream" lagi
 * 7. Pilih Virtual Pin V17 (Sound Level)
 *    - Name: "Sound Level"  
 *    - Color: Biru (#0000FF)
 *    - Type: Line atau Area
 * 8. Set Time Range: "1 minute" atau "5 minutes"
 * 9. Set Y-Axis: Min=0, Max=100
 * 10. Save dan Done!
 * 
 * OPSI 2: MENGGUNAKAN 2 CHART TERPISAH
 * 
 * CHART 1 - PIR MOTION:
 * 1. Add widget → Chart
 * 2. Input: Virtual Pin V16
 * 3. Title: "PIR Motion"
 * 4. Color: Red
 * 5. Reading Rate: 1 sec (PUSH)
 * 6. Y-Axis: 0-100
 * 
 * CHART 2 - SOUND LEVEL:
 * 1. Add widget → Chart
 * 2. Input: Virtual Pin V17
 * 3. Title: "Sound Level"
 * 4. Color: Blue
 * 5. Reading Rate: 1 sec (PUSH)
 * 6. Y-Axis: 0-100
 * 
 * ============================================================
 *              📈 PENJELASAN DATA GRAFIK
 * ============================================================
 * 
 * PIR MOTION (V16):
 * - Nilai 0   = Tidak ada gerakan
 * - Nilai 100 = Gerakan terdeteksi
 * - Grafik akan naik ke 100 saat ada motion
 * - Grafik akan turun ke 0 saat tidak ada motion
 * 
 * SOUND LEVEL (V17):
 * - Nilai 0   = Sangat sepi
 * - Nilai 50  = Suara sedang
 * - Nilai 100 = Sangat bising
 * - Grafik berubah sesuai intensitas suara real-time
 * 
 * TIPS MEMBACA GRAFIK:
 * - Spike pada PIR = Robot mendeteksi obstacle
 * - Spike pada Sound = Terdengar suara keras
 * - Gunakan untuk analisis pola gerakan robot
 * 
 * ============================================================
 *              🖥️ LCD DISPLAY FORMAT
 * ============================================================
 * 
 * Line 1: [Motion] [Mode] [Speed Info]
 * Line 2: [Direction] [Sound Level]
 * 
 * Example:
 * ┌────────────────┐
 * │MOV MANUAL FULL │
 * │FWD  SND:  45   │
 * └────────────────┘
 * 
 * Legend:
 * MOV/--- : Motion detected / No motion
 * MANUAL/AUTO : Control mode
 * FULL    : Full speed (no PWM)
 * FWD/BWD/LEFT/RGHT/STOP : Direction
 * SND:XX  : Sound level (0-100)
 * 
 * ============================================================
 *                  PIR SENSOR SETUP
 * ============================================================
 * 
 * PIR HC-SR501 has two potentiometers:
 * 1. Sensitivity (distance): 3-7 meters range
 * 2. Time delay: How long signal stays HIGH
 * 
 * Recommended settings for robot:
 * - Sensitivity: Mid position (5 meters)
 * - Time delay: Minimum (short pulses)
 * - Trigger mode jumper: Repeat trigger (H position)
 * 
 * ============================================================
 */