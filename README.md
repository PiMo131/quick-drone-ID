# Quick Drone ID

An **Open Drone ID (Remote ID) detector** built on an ESP32-S3 (N16R8) board.
It listens for the drone identification broadcasts that modern drones send over
Wi-Fi (beacon / NAN) and Bluetooth (legacy advertising and Long Range), decodes them
using the ASTM F3411 / ASD-STAN EN 4709-002 message format, and shows what it finds.

This project is also a **training in how to work with AI**: the research, hardware
choices and firmware are built step by step together with an AI assistant, and the
repository keeps the result.

## What it does (planned)

- Receive Open Drone ID broadcasts over Wi-Fi and Bluetooth 5 (LE Long Range).
- Decode Basic ID, Location/Vector, System, Operator ID and Self-ID messages.
- Show detected drones (ID, position, altitude, speed, operator location) on serial
  output, and later on a display or a small web page.

## Hardware

- ESP32-S3 dev board, N16R8 (16 MB flash, 8 MB PSRAM)
- USB-C cable for power and flashing
- Optional: display, external antenna

## Building

The firmware uses [PlatformIO](https://platformio.org/).

```bash
pio run              # build
pio run -t upload    # flash
pio device monitor   # serial output
```

Decoding is based on the [opendroneid-core-c](https://github.com/opendroneid/opendroneid-core-c)
library (Apache-2.0).

## Repository layout

```
firmware/   PlatformIO project for the ESP32-S3 (coming soon)
docs/       Hardware notes and Open Drone ID research
```

## Legal note

Receiving Remote ID broadcasts is passive and intended for awareness and education.
Check your local rules before using detection data for anything beyond that.

## License

MIT, see [LICENSE](LICENSE). Third-party libraries keep their own licenses.
