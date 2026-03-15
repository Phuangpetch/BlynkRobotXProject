#define BLYNK_TEMPLATE_ID "TMPL66GIPWECW"
#define BLYNK_TEMPLATE_NAME "RobotX"
#define BLYNK_AUTH_TOKEN "DEOKGJAFxqYpnjasiGPYlYFsEt5gk4fV"

#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>
#include <SoftwareSerial.h>

#define WIFI_SSID "internet"
#define WIFI_PASS "123456789"

#define ESP_RX_PIN D5
#define ESP_TX_PIN D6

#define SERIAL_BAUD 115200
#define LINK_BAUD 9600

#define SEND_INTERVAL_MS 120
#define STATUS_INTERVAL_MS 1000
#define RECONNECT_INTERVAL_MS 2000
#define BLYNK_CONNECT_TIMEOUT_MS 15000
#define DEFAULT_PWM_PERCENT 50

#define VPIN_STOP     V0
#define VPIN_FORWARD  V1
#define VPIN_BACKWARD V2
#define VPIN_RIGHT    V3
#define VPIN_LEFT     V4
#define VPIN_PWM      V5

SoftwareSerial carSerial(ESP_RX_PIN, ESP_TX_PIN); // RX, TX
BlynkTimer timer;

bool btnStop = true;
bool btnForward = false;
bool btnBackward = false;
bool btnRight = false;
bool btnLeft = false;

int currentPWM = DEFAULT_PWM_PERCENT;
int lastSentPWM = -1;

String currentCommand = "STOP";
String lastSentCommand = "";

unsigned long lastSendMillis = 0;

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

void clearAllButtons() {
  btnStop = false;
  btnForward = false;
  btnBackward = false;
  btnRight = false;
  btnLeft = false;
}

void syncButtonsToApp() {
  Blynk.virtualWrite(VPIN_STOP, btnStop ? 1 : 0);
  Blynk.virtualWrite(VPIN_FORWARD, btnForward ? 1 : 0);
  Blynk.virtualWrite(VPIN_BACKWARD, btnBackward ? 1 : 0);
  Blynk.virtualWrite(VPIN_RIGHT, btnRight ? 1 : 0);
  Blynk.virtualWrite(VPIN_LEFT, btnLeft ? 1 : 0);
  Blynk.virtualWrite(VPIN_PWM, currentPWM);
}

void setOnlyStop() {
  clearAllButtons();
  btnStop = true;
  syncButtonsToApp();
}

void setOnlyForward() {
  clearAllButtons();
  btnForward = true;
  syncButtonsToApp();
}

void setOnlyBackward() {
  clearAllButtons();
  btnBackward = true;
  syncButtonsToApp();
}

void setOnlyRight() {
  clearAllButtons();
  btnRight = true;
  syncButtonsToApp();
}

void setOnlyLeft() {
  clearAllButtons();
  btnLeft = true;
  syncButtonsToApp();
}

String computeCommand() {
  if (btnStop) return "STOP";
  if (btnForward) return "FORWARD";
  if (btnBackward) return "BACKWARD";
  if (btnRight) return "RIGHT";
  if (btnLeft) return "LEFT";
  return "STOP";
}

void sendRawLine(const String &text) {
  carSerial.println(text);
  Serial.print("TX : ");
  Serial.println(text);
}

void sendPWMIfChanged(bool forceSend) {
  if (!forceSend) {
    if (currentPWM == lastSentPWM) {
      return;
    }
  }

  String pwmPacket = "PWM:" + String(currentPWM);
  sendRawLine(pwmPacket);
  lastSentPWM = currentPWM;

  printAction("SEND PWM");
  printKVInt("PWM", currentPWM, "%");
}

void sendCommandIfNeeded(bool forceSend) {
  if (!forceSend) {
    if (currentCommand == lastSentCommand && millis() - lastSendMillis < SEND_INTERVAL_MS) {
      return;
    }
  }

  sendRawLine(currentCommand);
  lastSentCommand = currentCommand;
  lastSendMillis = millis();

  printAction("SEND COMMAND");
  printKV("COMMAND", currentCommand);
}

void processCommandLogic() {
  String newCommand = computeCommand();

  if (WiFi.status() != WL_CONNECTED || !Blynk.connected()) {
    newCommand = "STOP";
  }

  currentCommand = newCommand;

  sendPWMIfChanged(false);
  sendCommandIfNeeded(false);
}

void printStatus() {
  printLine();
  printKV("WIFI", WiFi.status() == WL_CONNECTED ? "CONNECTED" : "DISCONNECTED");
  printKV("BLYNK", Blynk.connected() ? "CONNECTED" : "DISCONNECTED");
  printKV("COMMAND", currentCommand);
  printKVInt("PWM", currentPWM, "%");

  Serial.print("BUTTONS : ");
  Serial.print("STOP=");
  Serial.print(btnStop);
  Serial.print("  FORWARD=");
  Serial.print(btnForward);
  Serial.print("  BACKWARD=");
  Serial.print(btnBackward);
  Serial.print("  RIGHT=");
  Serial.print(btnRight);
  Serial.print("  LEFT=");
  Serial.println(btnLeft);

  printLine();
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  printAction("WIFI CONNECT");
  Serial.print("WIFI : CONNECTING");

  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }

  Serial.println();
  printKV("WIFI", "CONNECTED");
  Serial.print("IP : ");
  Serial.println(WiFi.localIP());
}

void connectBlynk() {
  Blynk.config(BLYNK_AUTH_TOKEN);

  printAction("BLYNK CONNECT");
  if (Blynk.connect(BLYNK_CONNECT_TIMEOUT_MS)) {
    printKV("BLYNK", "CONNECTED");
  } else {
    printKV("BLYNK", "CONNECT FAILED");
  }
}

void ensureConnections() {
  if (WiFi.status() != WL_CONNECTED) {
    printAction("WIFI RECONNECT");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    unsigned long startAttempt = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 10000) {
      delay(300);
      Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
      printKV("WIFI", "RECONNECTED");
      Serial.print("IP : ");
      Serial.println(WiFi.localIP());
    } else {
      printKV("WIFI", "RECONNECT FAILED");
    }
  }

  if (WiFi.status() == WL_CONNECTED && !Blynk.connected()) {
    printAction("BLYNK RECONNECT");

    if (Blynk.connect(BLYNK_CONNECT_TIMEOUT_MS)) {
      printKV("BLYNK", "RECONNECTED");
      syncButtonsToApp();
      sendPWMIfChanged(true);
      sendCommandIfNeeded(true);
    } else {
      printKV("BLYNK", "RECONNECT FAILED");
    }
  }
}

BLYNK_CONNECTED() {
  printAction("BLYNK SYNC");
  Blynk.syncVirtual(VPIN_STOP, VPIN_FORWARD, VPIN_BACKWARD, VPIN_RIGHT, VPIN_LEFT, VPIN_PWM);

  if (currentPWM < 0) currentPWM = 0;
  if (currentPWM > 100) currentPWM = 100;

  syncButtonsToApp();
  sendPWMIfChanged(true);
  sendCommandIfNeeded(true);
}

BLYNK_WRITE(VPIN_STOP) {
  if (param.asInt() == 1) {
    setOnlyStop();
    printAction("APP STOP");
  } else {
    btnStop = false;
  }
}

BLYNK_WRITE(VPIN_FORWARD) {
  if (param.asInt() == 1) {
    setOnlyForward();
    printAction("APP FORWARD");
  } else {
    btnForward = false;
  }
}

BLYNK_WRITE(VPIN_BACKWARD) {
  if (param.asInt() == 1) {
    setOnlyBackward();
    printAction("APP BACKWARD");
  } else {
    btnBackward = false;
  }
}

BLYNK_WRITE(VPIN_RIGHT) {
  if (param.asInt() == 1) {
    setOnlyRight();
    printAction("APP RIGHT");
  } else {
    btnRight = false;
  }
}

BLYNK_WRITE(VPIN_LEFT) {
  if (param.asInt() == 1) {
    setOnlyLeft();
    printAction("APP LEFT");
  } else {
    btnLeft = false;
  }
}

BLYNK_WRITE(VPIN_PWM) {
  int value = param.asInt();

  if (value < 0) value = 0;
  if (value > 100) value = 100;

  currentPWM = value;

  printAction("APP PWM UPDATE");
  printKVInt("PWM", currentPWM, "%");
}

void setup() {
  pinMode(ESP_RX_PIN, INPUT);
  pinMode(ESP_TX_PIN, OUTPUT);

  Serial.begin(SERIAL_BAUD);
  carSerial.begin(LINK_BAUD);

  currentCommand = "STOP";
  currentPWM = DEFAULT_PWM_PERCENT;
  lastSentCommand = "";
  lastSentPWM = -1;
  lastSendMillis = 0;

  printLine();
  printKV("DEVICE", "ESP8266 BLYNK ROBOTX SENDER");
  printKV("ACTION", "BOOT");
  printKV("PROJECT", "RobotX");
  printKV("DEFAULT PWM", String(DEFAULT_PWM_PERCENT) + " %");
  printKV("STATUS PRINT", "EVERY 1 SECOND");
  printKV("V0", "STOP");
  printKV("V1", "FORWARD");
  printKV("V2", "BACKWARD");
  printKV("V3", "RIGHT");
  printKV("V4", "LEFT");
  printKV("V5", "PWM 0-100");
  printLine();

  connectWiFi();
  connectBlynk();

  sendPWMIfChanged(true);
  sendCommandIfNeeded(true);

  timer.setInterval(SEND_INTERVAL_MS, processCommandLogic);
  timer.setInterval(STATUS_INTERVAL_MS, printStatus);
  timer.setInterval(RECONNECT_INTERVAL_MS, ensureConnections);
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    Blynk.run();
  } else {
    currentCommand = "STOP";
    sendCommandIfNeeded(false);
  }

  timer.run();
}
