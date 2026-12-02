# Quick Drone ID

An **Open Drone ID (Remote ID) detector** on an ESP32-S3 (N16R8) board. It listens for the
identification broadcasts that drones send over Bluetooth and Wi-Fi, decodes them, and shows
every drone nearby on a **web page served by the board itself** through its own Wi-Fi network.

This project is also a **training in how to work with AI**: the research, hardware choices and
firmware were built step by step together with an AI assistant. See [docs/design.md](docs/design.md).

## What it does

- Receives Remote ID over **Bluetooth 4** (legacy adverts) and **Wi-Fi beacon and Wi-Fi NAN**
  on channel 6, at the same time.
- Decodes all message types: Basic ID, Location/Vector, System (pilot position, EU class),
  Operator ID, Self-ID, and notes when Authentication is present.
- Merges the messages per drone (by serial number, by MAC until the serial arrives), tracks up
  to **16 drones**, and forgets a drone **120 s** after its last message.
- Opens a Wi-Fi network **`ODID-Detector-XXXX`** (password `dronedemo`, XXXX = end of the board's
  MAC). Join it with a phone or laptop: the page opens by itself, or browse to
  <http://192.168.4.1>. The page shows every field, RSSI, a drone/pilot plot and an
  OpenStreetMap link, refreshes every second and needs no internet.
- RGB LED: breathing blue = scanning, green = drone(s) in range, bright flash = new drone,
  red blink = a drone reports an emergency.
- Serial log at 115200 baud on both USB-C ports: one JSON line per decoded frame and a summary
  every 10 s.
- Nothing is stored. Operator ID and pilot position are personal data (GDPR/AVG).

## Screenshots

The web page with two test drones (one with full data, one reporting an emergency before its Basic ID arrived):

| Phone | Phone, dark mode |
|---|---|
| <img src="docs/screenshots/phone.png" width="300"> | <img src="docs/screenshots/phone-dark.png" width="300"> |

Desktop: [docs/screenshots/desktop.png](docs/screenshots/desktop.png)

## Hardware

- YD-ESP32-S3 style board with ESP32-S3-N16R8 (16 MB flash, 8 MB PSRAM), onboard antenna
- USB-C cable (either port works for flashing and the serial log)

## Build, flash, test

Needs [PlatformIO](https://platformio.org/) (CLI or the VS Code extension).

```bash
pio run -t upload          # build and flash (first build downloads the toolchain)
pio device monitor         # serial log
pio test -e native         # unit tests of the parsers, drone table and JSON on your PC
```

Watch on this computer without joining the board's Wi-Fi: plug the board into its native
USB port and run `~/.platformio/penv/bin/python tools/usb_viewer.py`, then open
<http://localhost:8080>. The firmware sends the drone table as one `@drones {json}` line per
second on native USB, and the script serves the same page as the board. Starting the script
may reset the board once.

No drone at hand? On a Linux PC with Bluetooth, `sudo tools/ble_test_beacon.sh 60` sends a
fixed TEST drone as Bluetooth Remote ID for 60 seconds, at normal Bluetooth power. Use it on
the bench only.

Settings (channel, password, timeout, number of drones, LED brightness) are in
[`src/config.h`](src/config.h).

## How it works

```
BLE scan callback ──┐                                  ┌─ GET /            web page (src/web_page.h)
                    ├─► queue ─► decode ─► drone table ┼─ GET /api/drones JSON, polled every second
Wi-Fi sniffer ch 6 ─┘          (core-c)   (16, 120 s)  ├─ serial log
                                                       └─ RGB LED
Wi-Fi access point on channel 6 + DNS (captive portal) + web server
```

| File | What it does |
|---|---|
| `src/radio.cpp` | Wi-Fi AP + promiscuous sniffer, BLE scan; callbacks only queue the raw bytes |
| `src/odid_parse.cpp` | Finds Remote ID in beacons, NAN frames and BLE adverts, decodes with core-c |
| `src/drone_table.cpp` | Merges messages per drone, re-keys MAC to serial, evicts, expires |
| `src/json_out.cpp` | Drone table to JSON for the web page |
| `src/web_ui.cpp`, `src/web_page.h` | Web server, captive portal, the page itself |
| `src/status_led.cpp` | RGB LED states |
| `test/test_parse/` | Native unit tests using frames built by the core-c encoder |

## Known limits

- **Bluetooth 5 Long Range is not received.** The Arduino core's prebuilt Bluetooth stack has
  extended advertising switched off. Most drones (DJI included) also send Bluetooth 4 and Wi-Fi.
- Wi-Fi Remote ID on 5 GHz (some DJI models) cannot be received by the ESP32-S3.
- The Wi-Fi sniffer stays on channel 6, the Remote ID default.

## Legal note

Receiving Remote ID is passive and is what the broadcasts are for. Use the data for awareness
and education only; never jam or spoof.

## License

MIT, see [LICENSE](LICENSE). `lib/opendroneid-core-c` is Apache-2.0 (see its LICENSE).
