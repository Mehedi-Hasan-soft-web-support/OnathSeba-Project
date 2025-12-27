#include <WiFi.h>
#include <HTTPClient.h>
#include <SPI.h>
#include <MFRC522.h>
#include <ESP32Servo.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ============ OLED Configuration ============
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C  // Change to 0x3D if needed

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ============ WiFi Configuration ============
const char* ssid = "Me";
const char* password = "mehedi113";

// ============ ThingSpeak Configuration ============
String writeAPIKey = "GBXT4KBVZHFMJV2Q";

// ============ Pin Configuration ============
#define RST_PIN 4       // RFID Reset - CHANGED FROM 22 TO 4
#define SS_PIN 5        // RFID SS
#define SERVO_PIN 13    // Servo Motor
#define BUZZER_PIN 12   // Buzzer
#define EMERGENCY_PIN 14  // Emergency Button
#define FIRE_PIN 27     // Fire Sensor

// ============ Objects ============
MFRC522 rfid(SS_PIN, RST_PIN);
Servo doorServo;

// ============ Authorized Cards ============
String authorizedUIDs[] = {
  "233B1FBE",
  "63698205", 
  "A58C8F02",
  "9D8B3602",
  "87069002",
  "A242CA01"
};

String employeeNames[] = {
  "Harun Rashid",
  "Abdul Karim",
  "Sadia Rahman",
  "Tanvir Ahmed",
  "Nusrat Jahan",
  "Rafiul Islam"
};

// ============ Card Data Structure ============
struct CardData {
  String uid;
  int mealCount;
  unsigned long lastScanTime;
  unsigned long dailyResetTime;
};

CardData cards[6];

// ============ Constants ============
const int TOTAL_CARDS = 6;
const unsigned long MEAL_INTERVAL = 4UL * 60UL * 60UL * 1000UL;
const unsigned long DAILY_RESET = 24UL * 60UL * 60UL * 1000UL;

// ============ Fire Sensor Variables ============
bool fireAlertSent = false;
unsigned long lastFireCheck = 0;
const unsigned long FIRE_CHECK_INTERVAL = 2000;

// ============ Helper function to update display ============
void updateDisplay(String line1, String line2 = "", String line3 = "", String line4 = "") {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  
  display.setCursor(0, 0);
  display.println(line1);
  
  if (line2 != "") {
    display.setCursor(0, 16);
    display.println(line2);
  }
  
  if (line3 != "") {
    display.setCursor(0, 32);
    display.println(line3);
  }
  
  if (line4 != "") {
    display.setCursor(0, 48);
    display.println(line4);
  }
  
  display.display();
}

// ============ Setup ============
void setup() {
  Serial.begin(115200);
  delay(2000);
  
  Serial.println("\n========================================");
  Serial.println("Food Distribution System");
  Serial.println("========================================\n");
  
  // Step 1: Initialize OLED FIRST
  Serial.println("Step 1: Initializing OLED...");
  Wire.begin(21, 22);  // SDA=21, SCL=22
  
  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println("OLED FAILED! Check wiring!");
    Serial.println("- GND to GND");
    Serial.println("- VCC to 3.3V");
    Serial.println("- SDA to GPIO 21");
    Serial.println("- SCL to GPIO 22");
    while(1) { delay(1000); }
  }
  
  Serial.println("✓ OLED OK");
  updateDisplay("System Starting...", "Initializing...");
  delay(1000);
  
  // Step 2: Initialize Pins
  Serial.println("\nStep 2: Initializing Pins...");
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(EMERGENCY_PIN, INPUT_PULLUP);
  pinMode(FIRE_PIN, INPUT_PULLUP);
  digitalWrite(BUZZER_PIN, LOW);
  Serial.println("✓ Pins OK");
  updateDisplay("System Starting...", "Pins OK");
  delay(500);
  
  // Step 3: Initialize SPI for RFID
  Serial.println("\nStep 3: Initializing SPI...");
  SPI.begin();
  Serial.println("✓ SPI OK");
  updateDisplay("System Starting...", "Pins OK", "SPI OK");
  delay(500);
  
  // Step 4: Initialize RFID
  Serial.println("\nStep 4: Initializing RFID...");
  Serial.println("RFID Pin Configuration:");
  Serial.println("  SS (SDA) : GPIO " + String(SS_PIN));
  Serial.println("  RST      : GPIO " + String(RST_PIN) + " *** CHANGED FROM 22 TO 4 ***");
  Serial.println("  SCK      : GPIO 18");
  Serial.println("  MOSI     : GPIO 23");
  Serial.println("  MISO     : GPIO 19");
  Serial.println("  VCC      : 3.3V");
  Serial.println("  GND      : GND");
  Serial.println("\nOLED Pin Configuration:");
  Serial.println("  SDA      : GPIO 21");
  Serial.println("  SCL      : GPIO 22");
  Serial.println("  VCC      : 3.3V");
  Serial.println("  GND      : GND");
  
  updateDisplay("System Starting...", "Pins OK", "SPI OK", "Init RFID...");
  
  rfid.PCD_Init();
  delay(500);
  
  Serial.println("\nChecking RFID module...");
  byte version = rfid.PCD_ReadRegister(rfid.VersionReg);
  
  Serial.print("RFID Version: 0x");
  Serial.println(version, HEX);
  
  if (version == 0x00 || version == 0xFF) {
    Serial.println("\n✗✗✗ RFID NOT DETECTED! ✗✗✗");
    Serial.println("\nTROUBLESHOOTING:");
    Serial.println("1. Check all RFID wiring");
    Serial.println("2. Make sure RFID has 3.3V power");
    Serial.println("3. Check SPI connections:");
    Serial.println("   - SS (SDA) to GPIO 5");
    Serial.println("   - RST to GPIO 4 (CHANGED!)");
    Serial.println("   - SCK to GPIO 18");
    Serial.println("   - MOSI to GPIO 23");
    Serial.println("   - MISO to GPIO 19");
    
    updateDisplay("RFID ERROR!", "", "Check wiring", "RST -> GPIO 4");
    
    while(1) {
      digitalWrite(BUZZER_PIN, HIGH);
      delay(100);
      digitalWrite(BUZZER_PIN, LOW);
      delay(100);
      digitalWrite(BUZZER_PIN, HIGH);
      delay(100);
      digitalWrite(BUZZER_PIN, LOW);
      delay(2000);
    }
  }
  
  Serial.println("✓ RFID OK (Version: 0x" + String(version, HEX) + ")");
  updateDisplay("System Starting...", "Pins OK", "SPI OK", "RFID OK!");
  delay(1000);
  
  // Step 5: Initialize Servo
  Serial.println("\nStep 5: Initializing Servo...");
  ESP32PWM::allocateTimer(0);
  doorServo.setPeriodHertz(50);
  doorServo.attach(SERVO_PIN, 500, 2400);
  doorServo.write(0);
  Serial.println("✓ Servo OK");
  updateDisplay("System Starting...", "RFID OK", "Servo OK");
  delay(500);
  
  // Step 6: Connect WiFi
  Serial.println("\nStep 6: Connecting WiFi...");
  updateDisplay("Connecting WiFi...", ssid);
  connectWiFi();
  
  // Step 7: Initialize card database
  Serial.println("\nStep 7: Initializing database...");
  for (int i = 0; i < TOTAL_CARDS; i++) {
    cards[i].uid = authorizedUIDs[i];
    cards[i].mealCount = 0;
    cards[i].lastScanTime = 0;
    cards[i].dailyResetTime = millis();
  }
  Serial.println("✓ Database OK (" + String(TOTAL_CARDS) + " cards)");
  
  // Test buzzer
  tone(BUZZER_PIN, 1000);
  delay(200);
  noTone(BUZZER_PIN);
  
  // Ready screen
  showReadyScreen();
  
  Serial.println("\n========================================");
  Serial.println("✓✓✓ SYSTEM READY! ✓✓✓");
  Serial.println("========================================");
  Serial.println("Waiting for RFID card...\n");
}

// ============ Main Loop ============
void loop() {
  // Check emergency button
  if (digitalRead(EMERGENCY_PIN) == LOW) {
    Serial.println("Emergency pressed!");
    handleEmergency();
    delay(2000);
    showReadyScreen();
  }
  
  // Check fire sensor
  if (millis() - lastFireCheck > FIRE_CHECK_INTERVAL) {
    lastFireCheck = millis();
    int fireState = digitalRead(FIRE_PIN);
    
    if (fireState == LOW && !fireAlertSent) {
      Serial.println("Fire detected!");
      handleFire();
      fireAlertSent = true;
    }
    else if (fireState == HIGH && fireAlertSent) {
      fireAlertSent = false;
      showReadyScreen();
    }
  }
  
  // Check for RFID card
  if (rfid.PICC_IsNewCardPresent()) {
    if (rfid.PICC_ReadCardSerial()) {
      String uid = getCardUID();
      Serial.println("\n>>> Card: " + uid);
      processCard(uid);
      rfid.PICC_HaltA();
      rfid.PCD_StopCrypto1();
      delay(4000);
      showReadyScreen();
    }
  }
  
  delay(50);
}

// ============ WiFi Connection ============
void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  
  int attempt = 0;
  while (WiFi.status() != WL_CONNECTED && attempt < 20) {
    delay(500);
    Serial.print(".");
    attempt++;
  }
  
  Serial.println();
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("✓ WiFi Connected!");
    Serial.println("IP: " + WiFi.localIP().toString());
    updateDisplay("WiFi Connected!", WiFi.localIP().toString());
    delay(2000);
  } else {
    Serial.println("✗ WiFi Failed");
    updateDisplay("WiFi Failed", "Continuing...");
    delay(2000);
  }
}

// ============ Get Card UID ============
String getCardUID() {
  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(rfid.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();
  return uid;
}

// ============ Process Card ============
void processCard(String uid) {
  int cardIndex = -1;
  
  for (int i = 0; i < TOTAL_CARDS; i++) {
    if (authorizedUIDs[i] == uid) {
      cardIndex = i;
      break;
    }
  }
  
  if (cardIndex == -1) {
    Serial.println("✗ UNAUTHORIZED!");
    display.clearDisplay();
    display.setTextSize(2);
    display.setCursor(0, 0);
    display.println("ACCESS");
    display.println("DENIED!");
    display.setTextSize(1);
    display.setCursor(0, 40);
    display.println("Unauthorized");
    display.display();
    playError();
    sendToThingSpeak(uid, 0, "UNAUTHORIZED", 0, 0);
    return;
  }
  
  Serial.println("✓ User: " + employeeNames[cardIndex]);
  
  if (millis() - cards[cardIndex].dailyResetTime > DAILY_RESET) {
    cards[cardIndex].mealCount = 0;
    cards[cardIndex].dailyResetTime = millis();
  }
  
  if (cards[cardIndex].mealCount >= 3) {
    Serial.println("✗ Limit reached!");
    updateDisplay("LIMIT REACHED!", employeeNames[cardIndex], "Daily: 3/3", "Try Tomorrow");
    playError();
    sendToThingSpeak(uid, 3, "LIMIT_REACHED", 0, 0);
    return;
  }
  
  if (cards[cardIndex].lastScanTime > 0) {
    unsigned long elapsed = millis() - cards[cardIndex].lastScanTime;
    if (elapsed < MEAL_INTERVAL) {
      unsigned long waitMin = (MEAL_INTERVAL - elapsed) / 60000;
      Serial.println("✗ Too soon!");
      updateDisplay("TOO SOON!", employeeNames[cardIndex], "Wait: " + String(waitMin) + " min", "4-hour gap needed");
      playError();
      sendToThingSpeak(uid, cards[cardIndex].mealCount, "TOO_SOON", 0, 0);
      return;
    }
  }
  
  // GRANT ACCESS
  cards[cardIndex].mealCount++;
  cards[cardIndex].lastScanTime = millis();
  
  Serial.println("✓✓✓ ACCESS GRANTED!");
  
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(0, 0);
  display.println("ACCESS");
  display.println("GRANTED!");
  display.setTextSize(1);
  display.setCursor(0, 40);
  display.println(employeeNames[cardIndex]);
  display.setCursor(0, 52);
  display.print("Meal: ");
  display.print(cards[cardIndex].mealCount);
  display.println("/3");
  display.display();
  
  playSuccess();
  delay(2000);
  
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(0, 20);
  display.println("Opening");
  display.println("Door...");
  display.display();
  
  openDoor();
  
  updateDisplay("Enjoy Your Meal!", "", "", "");
  sendToThingSpeak(uid, cards[cardIndex].mealCount, "SUCCESS", 0, 0);
}

// ============ Open Door ============
void openDoor() {
  Serial.println(">>> Opening door");
  for (int pos = 0; pos <= 90; pos += 5) {
    doorServo.write(pos);
    delay(20);
  }
  delay(5000);
  Serial.println(">>> Closing door");
  for (int pos = 90; pos >= 0; pos -= 5) {
    doorServo.write(pos);
    delay(20);
  }
}

// ============ Emergency Handler ============
void handleEmergency() {
  Serial.println("\n!!! EMERGENCY !!!");
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(10, 0);
  display.println("!!!!!!");
  display.setCursor(0, 20);
  display.println("EMERGENCY");
  display.setCursor(10, 45);
  display.println("!!!!!!");
  display.display();
  
  for (int i = 0; i < 5; i++) {
    tone(BUZZER_PIN, 2000);
    delay(300);
    noTone(BUZZER_PIN);
    delay(200);
  }
  sendToThingSpeak("EMERGENCY", 0, "EMERGENCY", 1, 0);
}

// ============ Fire Handler ============
void handleFire() {
  Serial.println("\n!!! FIRE !!!");
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(20, 0);
  display.println("FIRE!");
  display.setCursor(10, 20);
  display.println("ALERT");
  display.setTextSize(1);
  display.setCursor(0, 45);
  display.println("EVACUATE NOW!");
  display.display();
  
  for (int i = 0; i < 5; i++) {
    tone(BUZZER_PIN, 1800);
    delay(400);
    noTone(BUZZER_PIN);
    delay(100);
  }
  sendToThingSpeak("FIRE", 0, "FIRE_ALERT", 0, 1);
}

// ============ Send to ThingSpeak ============
void sendToThingSpeak(String uid, int meals, String status, int emerg, int fire) {
  if (WiFi.status() != WL_CONNECTED) return;
  
  HTTPClient http;
  String url = "http://api.thingspeak.com/update?api_key=" + writeAPIKey;
  url += "&field1=" + uid;
  url += "&field2=" + String(meals);
  url += "&field3=" + status;
  url += "&field4=VM-DHK-01";
  url += "&field5=" + String(emerg);
  url += "&field6=" + String(fire);
  
  http.begin(url);
  http.GET();
  http.end();
  delay(1000);
}

// // ============ Ready Screen ============
// void showReadyScreen() {
//   display.clearDisplay();
//   display.setTextSize(1);
//   display.setCursor(10, 0);
//   display.println("OnthSeba Food Dist.");
//   display.drawLine(0, 12, 128, 12, SSD1306_WHITE);
//   display.setTextSize(2);
//   display.setCursor(15, 20);
//   display.println("Scan");
//   display.setCursor(10, 38);
//   display.println("Card");
//   display.setTextSize(1);
//   display.setCursor(0, 56);
//   display.print("VM-DHK-01");
//   display.setCursor(80, 56);
//   display.print("Online");
//   display.display();
// }
   

// ============ Ready Screen ============
void showReadyScreen() {
  display.clearDisplay();

  // ═══════════════════════════════════════
  // FRAME: Rounded Border
  // ═══════════════════════════════════════
  display.drawRoundRect(2, 2, 124, 60, 8, SSD1306_WHITE);

  // ═══════════════════════════════════════
  // TOP TITLE (Centered)
  // ═══════════════════════════════════════
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  String title = "  OnathSeba Food .";
  int titleX = (128 - (title.length() * 6)) / 2;
  display.setCursor(titleX, 10);
  display.print(title);

  // Divider line
  display.drawLine(8, 22, 120, 22, SSD1306_WHITE);

  // ═══════════════════════════════════════
  // CENTER MESSAGE
  // ═══════════════════════════════════════
  display.setTextSize(1);

  String msg = "Scan Your Card";
  int msgX = (128 - (msg.length() * 6)) / 2;
  display.setCursor(msgX, 34);
  display.print(msg);

  // ═══════════════════════════════════════
  // BOTTOM STATUS BAR
  // ═══════════════════════════════════════
  display.setTextSize(1);

  // Machine ID (Left)
   display.setCursor(10, 54);
  display.print("Online");

  // Online indicator (Right)
  // display.fillCircle(98, 56, 2, SSD1306_WHITE);
  // display.setCursor(104, 54);
  // display.print("Online");

  display.display();
}


// ============ Sounds ============
void playSuccess() {
  tone(BUZZER_PIN, 1500);
  delay(150);
  noTone(BUZZER_PIN);
  delay(50);
  tone(BUZZER_PIN, 2000);
  delay(150);
  noTone(BUZZER_PIN);
  delay(50);
  tone(BUZZER_PIN, 2500);
  delay(200);
  noTone(BUZZER_PIN);
}

void playError() {
  for (int i = 0; i < 3; i++) {
    tone(BUZZER_PIN, 400);
    delay(200);
    noTone(BUZZER_PIN);
    delay(150);
  }
}
