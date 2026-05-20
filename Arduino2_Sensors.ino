#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <SPI.h>
#include <MFRC522.h>
#include <DHT.h>

#define SS_PIN    10
#define RST_PIN    9

#define MQ2_AO        A1
#define MQ2_DO         7
#define GAS_THRESHOLD 400

#define BUZZER_PIN 8

#define FAN1_IN1 2
#define FAN1_IN2 3
#define FAN2_IN3 4
#define FAN2_IN4 5

#define DHTPIN    6
#define DHTTYPE   DHT11
DHT dht(DHTPIN, DHTTYPE);

#define LDR_DO 6

#define TEMP_ON  27
#define TEMP_OFF 25

LiquidCrystal_I2C lcd(0x27, 16, 2);
MFRC522 rfid(SS_PIN, RST_PIN);

bool fan1State   = false;
bool fan2State   = false;
bool fan1Manual  = false;
bool fan2Manual  = false;
bool buzzerState = false;

byte authorizedUID[]  = {0x71, 0x19, 0xC1, 0x01};
byte authorizedSize   = 4;

void setup() {
  Serial.begin(9600);

  Wire.begin();
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.print("Initializing...");

  pinMode(MQ2_DO, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  pinMode(FAN1_IN1, OUTPUT); pinMode(FAN1_IN2, OUTPUT);
  pinMode(FAN2_IN3, OUTPUT); pinMode(FAN2_IN4, OUTPUT);

  dht.begin();
  pinMode(LDR_DO, INPUT);

  SPI.begin();
  rfid.PCD_Init();

  Serial.println("MQ-2 warm-up (20s)...");
  delay(20000);

  showReady();
  Serial.println("Arduino2 Ready");
}

void loop() {

  if (Serial.available()) {
    String cmd = "";
    delay(20);
    while (Serial.available()) {
      char c = Serial.read();
      if (c != '\n' && c != '\r') cmd += c;
    }
    cmd.trim();
    handleCommand(cmd);
  }

  if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
    bool match = checkCard();
    if (match) {
      showOpen();
      Serial.println("RFID:GRANTED");
      delay(3000);
      showReady();
    } else {
      showDenied();
      Serial.println("RFID:DENIED");
      delay(2000);
      showReady();
    }
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
  }

  int   gasLevel    = analogRead(MQ2_AO);
  int   alertPin    = digitalRead(MQ2_DO);
  float temperature = dht.readTemperature();
  int   lightState  = digitalRead(LDR_DO);

  if (!fan1Manual) controlFan1(temperature);
  if (!fan2Manual) controlFan2(gasLevel, alertPin);

  if (alertPin == LOW || gasLevel > GAS_THRESHOLD) {
    if (!buzzerState) {
      gasAlarm();
      Serial.println("ALERT:GAS");
    }
    lcd.clear();
    lcd.setCursor(0, 0); lcd.print("WARNING GAS!");
    lcd.setCursor(0, 1); lcd.print("Ventilate Now!");
  }

  static unsigned long lastSend = 0;
  if (millis() - lastSend >= 3000) {
    lastSend = millis();
    Serial.print("TEMP:");
    Serial.print(temperature);
    Serial.print("|GAS:");
    Serial.print(gasLevel);
    Serial.print("|LIGHT:");
    Serial.print(lightState == LOW ? "Dark" : "Bright");
    Serial.print("|FAN1:");
    Serial.print(fan1State ? "ON" : "OFF");
    Serial.print("|FAN2:");
    Serial.println(fan2State ? "ON" : "OFF");
  }

  delay(500);
}

void handleCommand(String cmd) {

  if (cmd == "F1ON") {
    fan1Manual = true;
    digitalWrite(FAN1_IN1, HIGH); digitalWrite(FAN1_IN2, LOW);
    fan1State = true;

  } else if (cmd == "F1OF") {
    fan1Manual = true;
    digitalWrite(FAN1_IN1, LOW); digitalWrite(FAN1_IN2, LOW);
    fan1State = false;

  } else if (cmd == "F2ON") {
    fan2Manual = true;
    digitalWrite(FAN2_IN3, HIGH); digitalWrite(FAN2_IN4, LOW);
    fan2State = true;

  } else if (cmd == "F2OF") {
    fan2Manual = true;
    digitalWrite(FAN2_IN3, LOW); digitalWrite(FAN2_IN4, LOW);
    fan2State = false;

  } else if (cmd == "BZON") {
    buzzerState = true;
    tone(BUZZER_PIN, 1000);

  } else if (cmd == "BZOF") {
    buzzerState = false;
    noTone(BUZZER_PIN);

  } else if (cmd.startsWith("LCD:")) {
    String msg = cmd.substring(4);
    lcd.clear();
    lcd.setCursor(0, 0);
    if (msg.length() <= 16) {
      lcd.print(msg);
    } else {
      lcd.print(msg.substring(0, 16));
      lcd.setCursor(0, 1);
      lcd.print(msg.substring(16, 32));
    }

  } else if (cmd == "AUTO") {
    fan1Manual = false;
    fan2Manual = false;
  }
}

bool checkCard() {
  if (rfid.uid.size != authorizedSize) return false;
  for (byte i = 0; i < authorizedSize; i++) {
    if (rfid.uid.uidByte[i] != authorizedUID[i]) return false;
  }
  return true;
}

void showReady() {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("Smart Home");
  lcd.setCursor(0, 1); lcd.print("Scan Card...");
}

void showOpen() {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("Access Granted");
}

void showDenied() {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("Access Denied");
  lcd.setCursor(0, 1); lcd.print("Wrong Card!");
}

void gasAlarm() {
  tone(BUZZER_PIN, 1000, 500); delay(600);
  tone(BUZZER_PIN, 1500, 500); delay(600);
  noTone(BUZZER_PIN);
}

void controlFan1(float temperature) {
  if (temperature > TEMP_ON && !fan1State) {
    digitalWrite(FAN1_IN1, HIGH); digitalWrite(FAN1_IN2, LOW);
    fan1State = true;
  } else if (temperature < TEMP_OFF && fan1State) {
    digitalWrite(FAN1_IN1, LOW); digitalWrite(FAN1_IN2, LOW);
    fan1State = false;
  }
}

void controlFan2(int gasLevel, int alertPin) {
  if (alertPin == LOW || gasLevel > GAS_THRESHOLD) {
    if (!fan2State) {
      digitalWrite(FAN2_IN3, HIGH); digitalWrite(FAN2_IN4, LOW);
      fan2State = true;
    }
  } else {
    if (fan2State) {
      digitalWrite(FAN2_IN3, LOW); digitalWrite(FAN2_IN4, LOW);
      fan2State = false;
    }
  }
}
