#include <WiFi.h>
#include <WiFiUdp.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

#include "protocol.h"

Adafruit_MPU6050 mpu;

const char* apSsid = "BikeSignal";
const char* apPass = "bikesignal123";

WiFiUDP Udp;
const uint16_t udpPort = 4210;
IPAddress broadcastIP(192,168,4,255);

SignalState currentState = STATE_IDLE;
SignalPattern currentPattern = PATTERN_STEADY;
uint8_t currentBrightness = 100;

static float gyWindow[5] = {0};
static uint8_t gyWindowIndex = 0;
static uint8_t gyWindowCount = 0;

static unsigned long lastTurnStartMs  = 0;
static SignalState   lastTurnState    = STATE_IDLE;

static unsigned long lastBrakeStartMs = 0;

const unsigned long TURN_DURATION_MS  = 3000;
const unsigned long BRAKE_DURATION_MS = 3000;

void setupWifiAp() {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(apSsid, apPass);
    delay(1000);
    Udp.begin(udpPort);
}

void setup() {
    Serial.begin(115200);
    Wire.begin();

    if (!mpu.begin()) {
        Serial.println("Failed to find MPU6050");
        while (1) delay(1000);
    }

    mpu.setAccelerometerRange(MPU6050_RANGE_4_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

    setupWifiAp();
}

float medianGyWindow() {
    if (gyWindowCount == 0) return 0.0f;

    float temp[5];
    for (uint8_t i = 0; i < gyWindowCount; ++i) {
        temp[i] = gyWindow[i];
    }

    for (uint8_t i = 0; i < gyWindowCount - 1; ++i) {
        for (uint8_t j = 0; j < gyWindowCount - 1 - i; ++j) {
            if (temp[j] > temp[j + 1]) {
                float t = temp[j];
                temp[j] = temp[j + 1];
                temp[j + 1] = t;
            }
        }
    }

    return temp[gyWindowCount / 2];
}

void updateStateFromImu() {
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    float ax = a.acceleration.x;
    float ay = a.acceleration.y;
    float az = a.acceleration.z;

    float gyDeg = g.gyro.y * 180.0f / PI;

    gyWindow[gyWindowIndex] = gyDeg;
    gyWindowIndex = (gyWindowIndex + 1) % 5;
    if (gyWindowCount < 5) gyWindowCount++;

    float gyMedian = medianGyWindow();

    unsigned long nowMs = millis();

    const float BRAKE_ACCEL_THRESHOLD = -3.0f;

    if (ax < BRAKE_ACCEL_THRESHOLD) {
        lastBrakeStartMs = nowMs;
    }

    const float TURN_GY_THRESHOLD = 5.0f;

    if (gyMedian > TURN_GY_THRESHOLD) {
        lastTurnStartMs = nowMs;
        lastTurnState   = STATE_LEFT;
    } else if (gyMedian < -TURN_GY_THRESHOLD) {
        lastTurnStartMs = nowMs;
        lastTurnState   = STATE_RIGHT;
    }

    bool brakeActive = (nowMs - lastBrakeStartMs) < BRAKE_DURATION_MS;
    bool turnActive  = (nowMs - lastTurnStartMs)  < TURN_DURATION_MS;

    SignalState  newState    = STATE_IDLE;
    SignalPattern newPattern = PATTERN_STEADY;

    if (brakeActive) {
        newState   = STATE_BRAKE;
        newPattern = PATTERN_STEADY;
    } else if (turnActive && (lastTurnState == STATE_LEFT || lastTurnState == STATE_RIGHT)) {
        newState   = lastTurnState;
        newPattern = PATTERN_ARROW;
    } else {
        newState   = STATE_IDLE;
        newPattern = PATTERN_STEADY;
    }

    currentState      = newState;
    currentPattern    = newPattern;
    currentBrightness = 100;

    static unsigned long lastPrint = 0;
    if (nowMs - lastPrint > 200) {
        lastPrint = nowMs;

        Serial.print("ax=");
        Serial.print(ax, 2);
        Serial.print(" gyDeg=");
        Serial.print(gyDeg, 2);
        Serial.print(" gyMedian=");
        Serial.print(gyMedian, 2);
        Serial.print(" | state=");
        Serial.println((int)currentState);
    }
}

void sendSignalFrame() {
    SignalFrame frame{};
    frame.state = currentState;
    frame.brightness = currentBrightness;
    frame.pattern = currentPattern;
    frame.reserved = 0;
    finalizeSignalFrame(frame);

    Udp.beginPacket(broadcastIP, udpPort);
    Udp.write(reinterpret_cast<uint8_t*>(&frame), sizeof(frame));
    Udp.endPacket();
}

void loop() {
    static unsigned long lastSample = 0;
    static unsigned long lastTx = 0;
    unsigned long now = millis();

    if (now - lastSample >= 20) {
        lastSample = now;
        updateStateFromImu();
    }

    if (now - lastTx >= 50) {
        lastTx = now;
        sendSignalFrame();
    }
}
