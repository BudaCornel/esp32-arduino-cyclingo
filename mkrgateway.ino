#include <WiFiNINA.h>
#include <WiFiUdp.h>
#include <ArduinoGraphics.h>
#include <Arduino_MKRRGB.h>

#include "protocol.h"

const char* ssid = "BikeSignal";
const char* pass = "bikesignal123";

WiFiUDP Udp;
const uint16_t udpPort = 4210;

SignalState currentState = STATE_IDLE;
SignalPattern currentPattern = PATTERN_STEADY;
uint8_t currentBrightness = 100;

void rgbInit() {
  MATRIX.begin();
  MATRIX.brightness(50);

  MATRIX.beginDraw();
  MATRIX.clear();
  MATRIX.endDraw();
}

void rgbShowState(SignalState state, SignalPattern pattern, uint8_t brightness) {
  MATRIX.brightness(constrain(brightness, 0, 100));

  MATRIX.beginDraw();
  MATRIX.clear();

  switch (state) {
    case STATE_BRAKE:
      MATRIX.fill(255, 0, 0);
      MATRIX.rect(0, 0, 12, 7);
      break;

    case STATE_LEFT:
      MATRIX.fill(255, 128, 0);
      MATRIX.rect(0, 0, 12, 7);
      break;

    case STATE_RIGHT:
      MATRIX.fill(255, 128, 0);
      MATRIX.rect(0, 0, 12, 7);
      break;

    case STATE_HAZARD:
      MATRIX.fill(255, 255, 0);
      MATRIX.rect(0, 0, 12, 7);
      break;

    case STATE_IDLE:
    default:
      break;
  }

  MATRIX.endDraw();
}

void setupWifiClient() {
  int status = WL_IDLE_STATUS;
  Serial.print("Connecting to AP ");
  Serial.print(ssid);

  while (status != WL_CONNECTED) {
    status = WiFi.begin(ssid, pass);
    delay(1000);
    Serial.print(".");
  }
  Serial.println("\nConnected to ESP32 AP.");
  Udp.begin(udpPort);
}

void sendPanelFrame(PanelTarget target) {
  PanelFrame pf{};
  pf.target = target;
  pf.state = currentState;
  pf.brightness = currentBrightness;
  pf.pattern = currentPattern;
  finalizePanelFrame(pf);

  Serial1.write(reinterpret_cast<uint8_t*>(&pf), sizeof(pf));
}

void handleUdp() {
  int packetSize = Udp.parsePacket();
  if (packetSize <= 0) return;

  if (packetSize < (int)sizeof(SignalFrame)) {
    while (Udp.available()) Udp.read();
    return;
  }

  SignalFrame frame;
  int len = Udp.read((char*)&frame, sizeof(frame));
  if (len != sizeof(frame)) return;

  if (!validateSignalFrame(frame)) return;

  currentState = (SignalState)frame.state;
  currentPattern = (SignalPattern)frame.pattern;
  currentBrightness = frame.brightness;
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200);

  rgbInit();
  setupWifiClient();
}

void loop() {
  static unsigned long lastForward = 0;
  unsigned long now = millis();

  handleUdp();

  rgbShowState(currentState, currentPattern, currentBrightness);

  if (now - lastForward >= 50) {
    lastForward = now;
    sendPanelFrame(TARGET_ALL);
  }
}
