#include <SoftwareSerial.h>

#define UNO_RX_PIN 6
#define UNO_TX_PIN 5

#define IN1_PIN 8
#define IN2_PIN 9
#define IN3_PIN 10
#define IN4_PIN 11

#define SERIAL_BAUD 115200
#define LINK_BAUD 9600

#define COMMAND_TIMEOUT_MS 700
#define STATUS_INTERVAL_MS 1000
#define PWM_PERIOD_MS 10
#define DEFAULT_PWM_PERCENT 50

SoftwareSerial espSerial(UNO_RX_PIN, UNO_TX_PIN); // RX, TX

String rxBuffer = "";
String currentCommand = "STOP";

int currentPWM = DEFAULT_PWM_PERCENT;
int pwmDutyPercent = DEFAULT_PWM_PERCENT;

unsigned long lastPacketMillis = 0;
unsigned long lastStatusMillis = 0;
unsigned long pwmWindowStartMillis = 0;

void printLine() {
  Serial.println("============================================================");
}

void printSubLine() {
  Serial.println("------------------------------------------------------------");
}

void printKV(const String &key, const String &value) {
  Serial.print(key);
  Serial.print(" : ");
  Serial.println(value);
}

void printKVInt(const String &key, int value, const String &unit) {
  Serial.print(key);
  Serial.print(" : ");
  Serial.print(value);
  if (unit.length() > 0) {
    Serial.print(" ");
    Serial.print(unit);
  }
  Serial.println();
}

void printAction(const String &actionText) {
  printSubLine();
  printKV("ACTION", actionText);
}

void stopAllOutputs() {
  digitalWrite(IN1_PIN, LOW);
  digitalWrite(IN2_PIN, LOW);
  digitalWrite(IN3_PIN, LOW);
  digitalWrite(IN4_PIN, LOW);
}

void setOutputForward(bool active) {
  digitalWrite(IN1_PIN, active ? HIGH : LOW);
  digitalWrite(IN2_PIN, LOW);
  digitalWrite(IN3_PIN, active ? HIGH : LOW);
  digitalWrite(IN4_PIN, LOW);
}

void setOutputBackward(bool active) {
  digitalWrite(IN1_PIN, LOW);
  digitalWrite(IN2_PIN, active ? HIGH : LOW);
  digitalWrite(IN3_PIN, LOW);
  digitalWrite(IN4_PIN, active ? HIGH : LOW);
}

void setOutputLeft(bool active) {
  digitalWrite(IN1_PIN, active ? HIGH : LOW);
  digitalWrite(IN2_PIN, LOW);
  digitalWrite(IN3_PIN, LOW);
  digitalWrite(IN4_PIN, active ? HIGH : LOW);
}

void setOutputRight(bool active) {
  digitalWrite(IN1_PIN, LOW);
  digitalWrite(IN2_PIN, active ? HIGH : LOW);
  digitalWrite(IN3_PIN, active ? HIGH : LOW);
  digitalWrite(IN4_PIN, LOW);
}

void applyMotorOutputs() {
  if (currentCommand == "STOP" || pwmDutyPercent <= 0) {
    stopAllOutputs();
    return;
  }

  unsigned long now = millis();

  if (now - pwmWindowStartMillis >= PWM_PERIOD_MS) {
    pwmWindowStartMillis = now;
  }

  unsigned long onTime = (unsigned long)(PWM_PERIOD_MS * pwmDutyPercent) / 100;
  bool pwmActive = ((now - pwmWindowStartMillis) < onTime);

  if (currentCommand == "FORWARD") {
    setOutputForward(pwmActive);
  }
  else if (currentCommand == "BACKWARD") {
    setOutputBackward(pwmActive);
  }
  else if (currentCommand == "LEFT") {
    setOutputLeft(pwmActive);
  }
  else if (currentCommand == "RIGHT") {
    setOutputRight(pwmActive);
  }
  else {
    stopAllOutputs();
  }
}

void handleCommandPacket(String commandText) {
  commandText.trim();
  commandText.toUpperCase();

  if (commandText == "FORWARD" || commandText == "BACKWARD" || commandText == "LEFT" || commandText == "RIGHT" || commandText == "STOP") {
    currentCommand = commandText;
    lastPacketMillis = millis();

    printAction("RX COMMAND");
    printKV("COMMAND", currentCommand);
    printKVInt("PWM", pwmDutyPercent, "%");
    return;
  }

  if (commandText.startsWith("PWM:")) {
    int newPWM = commandText.substring(4).toInt();

    if (newPWM < 0) newPWM = 0;
    if (newPWM > 100) newPWM = 100;

    currentPWM = newPWM;
    pwmDutyPercent = newPWM;
    lastPacketMillis = millis();

    printAction("RX PWM UPDATE");
    printKVInt("PWM", pwmDutyPercent, "%");
    return;
  }

  printAction("RX UNKNOWN DATA");
  printKV("RAW", commandText);
}

void readCommandFromESP() {
  while (espSerial.available() > 0) {
    char c = (char)espSerial.read();

    if (c == '\r') {
      continue;
    }

    if (c == '\n') {
      if (rxBuffer.length() > 0) {
        handleCommandPacket(rxBuffer);
        rxBuffer = "";
      }
    } else {
      rxBuffer += c;

      if (rxBuffer.length() > 40) {
        rxBuffer = "";
        printAction("RX BUFFER RESET");
      }
    }
  }
}

void checkTimeout() {
  if (millis() - lastPacketMillis >= COMMAND_TIMEOUT_MS) {
    if (currentCommand != "STOP") {
      currentCommand = "STOP";

      printAction("FAILSAFE STOP");
      printKV("REASON", "COMMAND TIMEOUT");
      printKV("COMMAND", "STOP");
    }

    lastPacketMillis = millis();
  }
}

void printStatus() {
  if (millis() - lastStatusMillis >= STATUS_INTERVAL_MS) {
    lastStatusMillis = millis();

    printLine();
    printKV("STATUS", currentCommand);
    printKVInt("PWM", pwmDutyPercent, "%");
    printKVInt("LINK AGE", millis() - lastPacketMillis, "ms");

    Serial.print("PINS : ");
    Serial.print("IN1=");
    Serial.print(digitalRead(IN1_PIN));
    Serial.print("  IN2=");
    Serial.print(digitalRead(IN2_PIN));
    Serial.print("  IN3=");
    Serial.print(digitalRead(IN3_PIN));
    Serial.print("  IN4=");
    Serial.println(digitalRead(IN4_PIN));
    printLine();
  }
}

void setup() {
  pinMode(UNO_RX_PIN, INPUT);
  pinMode(UNO_TX_PIN, OUTPUT);

  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);
  pinMode(IN3_PIN, OUTPUT);
  pinMode(IN4_PIN, OUTPUT);

  stopAllOutputs();

  Serial.begin(SERIAL_BAUD);
  espSerial.begin(LINK_BAUD);

  currentCommand = "STOP";
  currentPWM = DEFAULT_PWM_PERCENT;
  pwmDutyPercent = DEFAULT_PWM_PERCENT;
  lastPacketMillis = millis();
  lastStatusMillis = millis();
  pwmWindowStartMillis = millis();

  printLine();
  printKV("DEVICE", "UNO ROBOTX RECEIVER");
  printKV("ACTION", "BOOT");
  printKV("SYSTEM", "READY");
  printKV("DEFAULT PWM", String(DEFAULT_PWM_PERCENT) + " %");
  printKV("FAILSAFE", "ENABLED");
  printKV("STATUS PRINT", "EVERY 1 SECOND");
  printLine();
}

void loop() {
  readCommandFromESP();
  checkTimeout();
  applyMotorOutputs();
  printStatus();
}
