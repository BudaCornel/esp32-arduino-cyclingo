#include <ArduinoGraphics.h>
#include <Arduino_MKRRGB.h>
#include <string.h>

#include "protocol.h"

const PanelTarget MY_TARGET = TARGET_RIGHT;

enum RxState {
  RX_WAIT_SOF,
  RX_READ_FRAME
};

RxState rxState = RX_WAIT_SOF;
uint8_t rxBuf[sizeof(PanelFrame)];
uint8_t rxIndex = 0;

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
      if (MY_TARGET == TARGET_LEFT) {
        MATRIX.fill(255, 128, 0);
        MATRIX.rect(0, 0, 12, 7);
      }
      break;

    case STATE_RIGHT:
      if (MY_TARGET == TARGET_RIGHT) {
        MATRIX.fill(255, 128, 0);
        MATRIX.rect(0, 0, 12, 7);
      }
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

void processFrame(const PanelFrame &pf) {
  if (!validatePanelFrame(pf)) return;

  if (pf.target != TARGET_ALL && pf.target != MY_TARGET) return;

  currentState = (SignalState)pf.state;
  currentPattern = (SignalPattern)pf.pattern;
  currentBrightness = pf.brightness;

  rgbShowState(currentState, currentPattern, currentBrightness);
}

void handleUartByte(uint8_t b) {
  switch (rxState) {
    case RX_WAIT_SOF:
      if (b == 0xA5) {
        rxBuf[0] = b;
        rxIndex = 1;
        rxState = RX_READ_FRAME;
      }
      break;

    case RX_READ_FRAME:
      rxBuf[rxIndex++] = b;
      if (rxIndex >= sizeof(PanelFrame)) {
        PanelFrame pf;
        memcpy(&pf, rxBuf, sizeof(PanelFrame));
        processFrame(pf);
        rxState = RX_WAIT_SOF;
        rxIndex = 0;
      }
      break;
  }
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200);

  rgbInit();
}

void loop() {
  while (Serial1.available()) {
    uint8_t b = Serial1.read();
    handleUartByte(b);
  }
}
