/*
 * Museum Tour Guide — Receiver (MCU B)
 *
 * Parses incoming XBee API frames byte by byte with a small state machine,
 * validates length and checksum, extracts the language level from
 * Receive Packet (0x90) frames and turns a servo-driven placard to the
 * matching position.
 *
 * Target: STM32 Nucleo (NUCLEO-F411RE), Mbed OS 6.
 * XBee S2C in API mode 1 (AP=1, no escaping), 9600 baud.
 */

#include "mbed.h"

BufferedSerial xbee(PA_9, PA_10, 9600);      // USART1 TX/RX -> XBee DIN/DOUT
PwmOut servo(PB_10);                         // placard servo signal

void pointToLanguage(uint8_t level) {
    int angle;
    switch (level) {
        case 0: angle = 0;   break;   // English
        case 1: angle = 90;  break;   // Russian
        case 2: angle = 180; break;   // Mandarin
        default: angle = 0;  break;
    }

    int pulse_us = 1000 + (angle * 1000 / 180);   // 1000-2000 us over 0-180 deg
    servo.pulsewidth_us(pulse_us);
}

const char* languageName(uint8_t level) {
    switch (level) {
        case 0: return "English";
        case 1: return "Russian";
        case 2: return "Mandarin";
        default: return "Unknown";
    }
}

enum ParseState { WAIT_START, READ_LEN1, READ_LEN2, READ_DATA };

int main() {
    printf("Museum Guide - Receiver started.\r\n");

    servo.period_ms(20);
    pointToLanguage(0);

    uint8_t buf[64];
    int idx = 0;
    int frameLen = 0;
    ParseState state = WAIT_START;

    while (true) {
        uint8_t byte;
        if (xbee.readable() && xbee.read(&byte, 1) == 1) {

            switch (state) {
                case WAIT_START:
                    if (byte == 0x7E) state = READ_LEN1;
                    break;

                case READ_LEN1:
                    frameLen = byte << 8;
                    state = READ_LEN2;
                    break;

                case READ_LEN2:
                    frameLen |= byte;
                    idx = 0;
                    // frame data + checksum must fit in buf; otherwise resync
                    state = (frameLen > 0 && frameLen + 1 <= (int)sizeof(buf))
                                ? READ_DATA : WAIT_START;
                    break;

                case READ_DATA:
                    buf[idx++] = byte;
                    if (idx >= frameLen + 1) {
                        // valid frame: sum of data bytes + checksum == 0xFF
                        uint8_t sum = 0;
                        for (int i = 0; i <= frameLen; i++) sum += buf[i];

                        // 0x90 = Receive Packet; RF payload starts at offset 12
                        if (sum == 0xFF && buf[0] == 0x90 && frameLen > 12) {
                            uint8_t level = buf[12] & 0x03;

                            pointToLanguage(level);
                            printf("Guide switched to language: %s\r\n", languageName(level));
                        }
                        state = WAIT_START;
                    }
                    break;
            }
        }
    }
}
