#pragma once
#include <Arduino.h>

enum SignalState : uint8_t {
    STATE_IDLE   = 0,
    STATE_LEFT   = 1,
    STATE_RIGHT  = 2,
    STATE_BRAKE  = 3,
    STATE_HAZARD = 4
};

enum SignalPattern : uint8_t {
    PATTERN_STEADY = 0,
    PATTERN_BLINK  = 1,
    PATTERN_ARROW  = 2
};

struct __attribute__((packed)) SignalFrame {
    uint8_t sof;
    uint8_t version;
    uint8_t state;
    uint8_t brightness;
    uint8_t pattern;
    uint8_t reserved;
    uint8_t checksum;
};

enum PanelTarget : uint8_t {
    TARGET_ALL    = 0,
    TARGET_LEFT   = 1,
    TARGET_CENTER = 2,
    TARGET_RIGHT  = 3
};

struct __attribute__((packed)) PanelFrame {
    uint8_t sof;
    uint8_t target;
    uint8_t state;
    uint8_t brightness;
    uint8_t pattern;
    uint8_t checksum;
};

inline uint8_t computeChecksum(const uint8_t* data, size_t lenMinusChecksum) {
    uint8_t cs = 0;
    for (size_t i = 0; i < lenMinusChecksum; ++i) {
        cs ^= data[i];
    }
    return cs;
}

inline void finalizeSignalFrame(SignalFrame &f) {
    f.sof = 0xAA;
    f.version = 0x01;
    f.checksum = computeChecksum(reinterpret_cast<uint8_t*>(&f),
                                 sizeof(SignalFrame) - 1);
}

inline bool validateSignalFrame(const SignalFrame &f) {
    if (f.sof != 0xAA) return false;
    uint8_t cs = computeChecksum(reinterpret_cast<const uint8_t*>(&f),
                                 sizeof(SignalFrame) - 1);
    return cs == f.checksum;
}

inline void finalizePanelFrame(PanelFrame &f) {
    f.sof = 0xA5;
    f.checksum = computeChecksum(reinterpret_cast<uint8_t*>(&f),
                                 sizeof(PanelFrame) - 1);
}

inline bool validatePanelFrame(const PanelFrame &f) {
    if (f.sof != 0xA5) return false;
    uint8_t cs = computeChecksum(reinterpret_cast<const uint8_t*>(&f),
                                 sizeof(PanelFrame) - 1);
    return cs == f.checksum;
}
