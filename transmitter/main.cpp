/*
 * Museum Tour Guide — Transmitter (MCU A)
 *
 * Reads a potentiometer "language dial", smooths it (20-sample average),
 * maps it to one of three languages with hysteresis, and broadcasts the
 * selection as a hand-built XBee API Transmit Request (0x10) frame —
 * only when the selection actually changes.
 *
 * Target: STM32 Nucleo (NUCLEO-F411RE), Mbed OS 6.
 * XBee S2C in API mode 1 (AP=1, no escaping), 9600 baud.
 */

#include "mbed.h"

AnalogIn pot(PA_0);                          // language dial (potentiometer)
BufferedSerial xbee(PA_9, PA_10, 9600);      // USART1 TX/RX -> XBee DIN/DOUT

float readSmoothedPot() {
    const int SAMPLES = 20;
    float sum = 0;
    for (int i = 0; i < SAMPLES; i++) {
        sum += pot.read();
        wait_us(500);
    }
    return sum / SAMPLES;
}

// Map the 0..1 reading to 3 equal zones. Stay in the previous zone unless the
// reading crosses a boundary by more than HYSTERESIS (prevents chatter).
uint8_t fuzzifyLanguageWithHysteresis(float raw, uint8_t lastLevel) {
    const float HYSTERESIS = 0.03f;
    const float BOUND_1 = 1.0f / 3.0f;
    const float BOUND_2 = 2.0f / 3.0f;

    uint8_t rawLevel;
    if (raw < BOUND_1) rawLevel = 0;
    else if (raw < BOUND_2) rawLevel = 1;
    else rawLevel = 2;

    if (lastLevel == 0 && raw < BOUND_1 + HYSTERESIS) return 0;
    if (lastLevel == 1 && raw > BOUND_1 - HYSTERESIS && raw < BOUND_2 + HYSTERESIS) return 1;
    if (lastLevel == 2 && raw > BOUND_2 - HYSTERESIS) return 2;

    return rawLevel;
}

const char* languageName(uint8_t level) {
    switch (level) {
        case 0: return "English";
        case 1: return "Russian";
        case 2: return "Mandarin";
        default: return "Unknown";
    }
}

void sendZigbeeFrame(uint8_t payload) {
    uint8_t frame[20];
    int idx = 0;

    frame[idx++] = 0x7E;                     // start delimiter
    int lenIdx = idx;
    idx += 2;                                // length, filled in below

    int frameStart = idx;
    frame[idx++] = 0x10;                     // frame type: Transmit Request
    frame[idx++] = 0x01;                     // frame ID

    // 64-bit destination: 0x000000000000FFFF = broadcast
    frame[idx++] = 0x00; frame[idx++] = 0x00;
    frame[idx++] = 0x00; frame[idx++] = 0x00;
    frame[idx++] = 0x00; frame[idx++] = 0x00;
    frame[idx++] = 0xFF; frame[idx++] = 0xFF;

    frame[idx++] = 0xFF; frame[idx++] = 0xFE; // 16-bit destination: unknown

    frame[idx++] = 0x00;                     // broadcast radius (max)
    frame[idx++] = 0x00;                     // options

    frame[idx++] = payload;                  // 1-byte payload: language level (bits 0-1)

    int frameLen = idx - frameStart;
    frame[lenIdx]   = 0x00;
    frame[lenIdx+1] = frameLen;

    uint32_t sum = 0;
    for (int i = frameStart; i < idx; i++) sum += frame[i];
    frame[idx++] = 0xFF - (sum & 0xFF);      // checksum

    xbee.write(frame, idx);
}

int main() {
    printf("Museum Guide - Transmitter started.\r\n");

    uint8_t lastLevel = 0;

    while (true) {
        float raw = readSmoothedPot();
        uint8_t level = fuzzifyLanguageWithHysteresis(raw, lastLevel);

        if (level != lastLevel) {
            sendZigbeeFrame(level);
            printf("Selected language: %s (level %d)\r\n", languageName(level), level);
            lastLevel = level;
        }

        ThisThread::sleep_for(150ms);
    }
}
