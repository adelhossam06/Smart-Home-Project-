#include <SoftwareSerial.h>
#include <Servo.h>
#include <IRremote.h>

SoftwareSerial BT(10, 11);

#define CURRENT_PIN  A0
#define WATER_PIN    A1
#define LDR_PIN      A2
#define IR_PIN        3
#define SERVO_PIN     9
#define RELAY_PIN     6

Servo myServo;

String currentMode      = "";
bool   lampState        = false;
bool   lampManual       = false;
String dataFromArduino2 = "";

#define WATER_THRESHOLD    400
#define CURRENT_THRESHOLD  500
#define LDR_THRESHOLD      500

void lampON() {
  digitalWrite(RELAY_PIN, LOW);
  lampState = true;
  BT.print("Lamp ON\r\n");
}

void lampOFF() {
  digitalWrite(RELAY_PIN, HIGH);
  lampState = false;
  BT.print("Lamp OFF\r\n");
}

void sendToArduino2(String cmd) {
  Serial.println(cmd);
}

void setup() {
  Serial.begin(9600);
  BT.begin(9600);

  pinMode(RELAY_PIN, OUTPUT);
  lampOFF();

  myServo.attach(SERVO_PIN);
  myServo.write(0);

  IrReceiver.begin(IR_PIN, ENABLE_LED_FEEDBACK);

  BT.print("Smart Home Ready!\r\n");
  BT.print("Modes: a1 a2 a3 a4\r\n");
}

void loop() {

  if (Serial.available()) {
    String data = "";
    delay(20);
    while (Serial.available()) {
      char c = Serial.read();
      if (c != '\n' && c != '\r') data += c;
    }
    if (data.length() > 0) {
      dataFromArduino2 = data;
    }
  }

  if (BT.available()) {
    String cmd = "";
    delay(20);
    while (BT.available()) {
      char c = BT.read();
      if (c != '\n' && c != '\r') cmd += c;
    }
    cmd.trim();

    String cmdLower = cmd;
    cmdLower.toLowerCase();

    if      (cmdLower == "a1")    { currentMode = "HOME";  activateHome(); }
    else if (cmdLower == "a2")    { currentMode = "AWAY";  activateAway(); }
    else if (cmdLower == "a3")    { currentMode = "VENT";  activateVent(); }
    else if (cmdLower == "a4")    { currentMode = "SLEEP"; activateSleep(); }

    else if (cmdLower == "lon")   { lampManual = true;  lampON(); }
    else if (cmdLower == "loff")  { lampManual = true;  lampOFF(); }
    else if (cmdLower == "lauto") { lampManual = false;  BT.print("Lamp Auto\r\n"); }

    else if (cmdLower == "f1on")  { sendToArduino2("F1ON"); BT.print("Fan1 ON\r\n"); }
    else if (cmdLower == "f1of")  { sendToArduino2("F1OF"); BT.print("Fan1 OFF\r\n"); }
    else if (cmdLower == "f2on")  { sendToArduino2("F2ON"); BT.print("Fan2 ON\r\n"); }
    else if (cmdLower == "f2of")  { sendToArduino2("F2OF"); BT.print("Fan2 OFF\r\n"); }
    else if (cmdLower == "bzon")  { sendToArduino2("BZON"); BT.print("Buzzer ON\r\n"); }
    else if (cmdLower == "bzof")  { sendToArduino2("BZOF"); BT.print("Buzzer OFF\r\n"); }

    else if (cmd.startsWith("LCD:") || cmd.startsWith("lcd:")) {
      String msg = cmd.substring(4);
      sendToArduino2("LCD:" + msg);
      BT.print("LCD: " + msg + "\r\n");
    }

    else if (cmdLower == "stat")  { sendStatus(); }
    else {
      BT.print("Unknown: " + cmd + "\r\n");
    }
  }

  if (currentMode == "HOME")  loopHome();
  if (currentMode == "AWAY")  loopAway();
  if (currentMode == "VENT")  loopVent();
  if (currentMode == "SLEEP") loopSleep();

  static unsigned long lastSend = 0;
  if (millis() - lastSend >= 3000) {
    lastSend = millis();
    BT.print("=== SENSORS ===\r\n");
    BT.print("Water  : "); BT.print(analogRead(WATER_PIN));   BT.print("\r\n");
    BT.print("LDR    : "); BT.print(analogRead(LDR_PIN));     BT.print("\r\n");
    BT.print("Current: "); BT.print(analogRead(CURRENT_PIN)); BT.print("\r\n");
    if (dataFromArduino2.length() > 0) {
      BT.print("--- Arduino2 ---\r\n");
      BT.print(dataFromArduino2); BT.print("\r\n");
    } else {
      BT.print("Arduino2: No data\r\n");
    }
    BT.print("Mode: "); BT.print(currentMode == "" ? "None" : currentMode); BT.print("\r\n");
    BT.print("Lamp: "); BT.print(lampState ? "ON" : "OFF");                 BT.print("\r\n");
    BT.print("===============\r\n");
  }

  delay(300);
}

void activateHome() {
  myServo.write(90);
  lampManual = false;
  sendToArduino2("LCD:Welcome Home!");
  sendToArduino2("F1ON");
  sendToArduino2("F2ON");
  BT.print("Mode: HOME\r\n");
}

void loopHome() {
  int ldr   = analogRead(LDR_PIN);
  int water = analogRead(WATER_PIN);

  if (!lampManual) {
    if (ldr < LDR_THRESHOLD && !lampState) lampON();
    if (ldr >= LDR_THRESHOLD && lampState) lampOFF();
  }

  if (water > WATER_THRESHOLD) {
    BT.print("HOME: Water!\r\n");
    sendToArduino2("LCD:Water Alert!");
    sendToArduino2("BZON");
  }

  if (IrReceiver.decode()) {
    BT.print("HOME: IR signal\r\n");
    IrReceiver.resume();
  }
}

void activateAway() {
  myServo.write(0);
  lampManual = true;
  lampOFF();
  sendToArduino2("LCD:AWAY - Security");
  sendToArduino2("F1OF");
  sendToArduino2("F2OF");
  BT.print("Mode: AWAY\r\n");
}

void loopAway() {
  int water   = analogRead(WATER_PIN);
  int current = analogRead(CURRENT_PIN);

  if (IrReceiver.decode()) {
    BT.print("AWAY: Intruder!\r\n");
    sendToArduino2("LCD:INTRUDER!");
    sendToArduino2("BZON");
    IrReceiver.resume();
  }
  if (water > WATER_THRESHOLD) {
    BT.print("AWAY: Water!\r\n");
    sendToArduino2("LCD:Water Leak!");
    sendToArduino2("BZON");
  }
  if (current > CURRENT_THRESHOLD) {
    BT.print("AWAY: Power!\r\n");
    sendToArduino2("LCD:Power Alert!");
  }
}

void activateVent() {
  lampManual = false;
  sendToArduino2("LCD:VENT Mode ON");
  sendToArduino2("F1ON");
  sendToArduino2("F2ON");
  BT.print("Mode: VENT\r\n");
}

void loopVent() {
  int ldr   = analogRead(LDR_PIN);
  int water = analogRead(WATER_PIN);

  if (ldr < LDR_THRESHOLD) {
    myServo.write(0);
    if (!lampState) lampON();
  } else {
    myServo.write(90);
    if (lampState) lampOFF();
  }

  if (water > WATER_THRESHOLD) {
    BT.print("VENT: Water!\r\n");
    sendToArduino2("LCD:Water Alert!");
    sendToArduino2("BZON");
  }
}

void activateSleep() {
  myServo.write(0);
  lampManual = true;
  lampOFF();
  sendToArduino2("LCD:Sleep Mode...");
  sendToArduino2("F1OF");
  sendToArduino2("F2OF");
  BT.print("Mode: SLEEP\r\n");
}

void loopSleep() {
  int water = analogRead(WATER_PIN);
  if (water > WATER_THRESHOLD) {
    BT.print("SLEEP: Water!\r\n");
    sendToArduino2("LCD:Water! WakeUp!");
    sendToArduino2("BZON");
  }
}

void sendStatus() {
  BT.print("=== STATUS ===\r\n");
  BT.print("Mode   : "); BT.print(currentMode == "" ? "None" : currentMode); BT.print("\r\n");
  BT.print("Lamp   : "); BT.print(lampState ? "ON" : "OFF");                 BT.print("\r\n");
  BT.print("Water  : "); BT.print(analogRead(WATER_PIN));                     BT.print("\r\n");
  BT.print("LDR    : "); BT.print(analogRead(LDR_PIN));                       BT.print("\r\n");
  BT.print("Current: "); BT.print(analogRead(CURRENT_PIN));                   BT.print("\r\n");
  if (dataFromArduino2.length() > 0) {
    BT.print("-- Arduino2 ---\r\n");
    BT.print(dataFromArduino2); BT.print("\r\n");
  }
  BT.print("==============\r\n");
}
