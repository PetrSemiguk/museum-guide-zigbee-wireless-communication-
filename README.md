# Museum Tour Guide: Zigbee Language Indicator

![Mbed OS](https://img.shields.io/badge/Mbed%20OS-6-blue)
![MCU](https://img.shields.io/badge/MCU-STM32%20Nucleo--F411RE-03234b)
![Radio](https://img.shields.io/badge/radio-XBee%20S2C%20(Zigbee)-red)
![License: MIT](https://img.shields.io/badge/license-MIT-green)

**Turn a dial on one board and a servo-driven sign on another board turns to the selected
tour language over Zigbee.** The system has two STM32 microcontrollers and two XBee S2C
radios. The XBee API frames are built and parsed by hand, byte by byte, with no XBee
library.

<p align="center">
  <img src="docs/media/demo.webp" width="720" alt="demo">
</p>

## The idea

Museum tour groups often run in parallel, each in a different language, and visitors
can't tell which language a nearby guide is speaking. Here a staff member turns a dial to
set the tour language, and a rotating placard visible across the room shows it
immediately.

Only the category matters, not the exact dial position. So the analogue reading is
*fuzzified* into three discrete levels (**English**, **Russian**, **Mandarin**), and only
that level is sent over the air.

## How it works

```mermaid
flowchart LR
    subgraph A["MCU A: transmitter"]
        P[Potentiometer] --> S["Smooth<br/>20-sample avg"] --> F["Fuzzify<br/>3 zones + hysteresis"] --> E["Build API frame 0x10<br/>(only on change)"]
    end
    E -- "XBee S2C, broadcast" --> R
    subgraph B["MCU B: receiver"]
        R["Byte-wise parser<br/>length + checksum"] --> X["Frame 0x90:<br/>extract 2-bit level"] --> M["Servo<br/>0° / 90° / 180°"]
    end
```

**Transmitter** ([`transmitter/main.cpp`](transmitter/main.cpp))
- **Noise filtering.** It averages 20 ADC samples spaced 500 µs apart, about 10 ms per
  reading. Spreading the samples in time averages out jumper-wire and radio noise instead
  of reading the same noisy value 20 times.
- **Hysteresis.** The dial range is split into three equal zones. The level changes only
  when the reading crosses a boundary by more than ±3 %, so a dial resting near a
  boundary doesn't make the servo chatter.
- **Send on change only.** A frame goes out only when the level actually changes, which
  keeps radio traffic to a minimum.
- **Hand-built XBee API frame.** It's a Transmit Request (`0x10`): start delimiter, length
  filled in after the body is known, 64-bit broadcast address, a 1-byte payload and a
  checksum.

**Receiver** ([`receiver/main.cpp`](receiver/main.cpp))
- **Parser state machine** `WAIT_START → READ_LEN1 → READ_LEN2 → READ_DATA`. It
  resynchronises on the `0x7E` delimiter, rejects frames that don't fit the buffer and
  drops frames whose checksum is wrong.
- **Actuation.** On a Receive Packet (`0x90`) it reads the level from the payload and
  sets the servo pulse to 1000–2000 µs (0°, 90° or 180°).

### Payload encoding

| Bit 7–2 | Bit 1–0 |
|---|---|
| reserved (e.g. group ID, counters) | language level `00` English · `01` Russian · `10` Mandarin |

Three languages need 2 bits, and the format leaves room for a fourth without any change.

### Example frame (Mandarin selected)

```
7E 00 0F | 10 01 | 00 00 00 00 00 00 FF FF | FF FE | 00 00 | 02 | F1
start len  type id  64-bit dest: broadcast   16-bit  rad opt  data checksum
```

## Hardware

<img src="docs/media/hardware.jpg" width="420" align="right" alt="hardware setup">

| Part | Qty |
|---|---|
| STM32 Nucleo-F411RE | 2 |
| Digi XBee S2C (Zigbee) + breakout | 2 |
| Potentiometer | 1 |
| Hobby servo (50 Hz, 1–2 ms) | 1 |

**Wiring** (the same pins on both boards where they apply)

| Signal | Nucleo pin |
|---|---|
| XBee DIN ← MCU TX | `PA_9` (USART1 TX) |
| XBee DOUT → MCU RX | `PA_10` (USART1 RX) |
| Potentiometer wiper (MCU A) | `PA_0` (ADC) |
| Servo signal (MCU B) | `PB_10` (PWM) |

<br clear="right">

**XBee configuration** (in XCTU): both modules on the same PAN ID, one set up as
Coordinator and one as Router, **API mode 1** (`AP=1`, no escaping) and **9600 baud**.

## Build and flash

1. In [Keil Studio Cloud](https://studio.keil.arm.com/) or Mbed Studio, create two empty
   **Mbed OS 6** projects for the `NUCLEO_F411RE` target.
2. Put [`transmitter/main.cpp`](transmitter/main.cpp) in the first project and
   [`receiver/main.cpp`](receiver/main.cpp) in the second.
3. Build both and flash one to each board. Open the serial console at 9600 baud on the
   receiver board to watch the log:

<p align="center"><img src="docs/media/serial-output.jpg" width="520" alt="serial output"></p>

## Repository structure

```
├── transmitter/main.cpp   # MCU A: dial → fuzzification → XBee TX frame
├── receiver/main.cpp      # MCU B: XBee RX parser → servo
└── docs/media/            # demo animation, photos
```

## License

[MIT](LICENSE)
