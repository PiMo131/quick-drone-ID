# Open Drone ID detector: minimum features and 40 design questions

Written 1 December 2026. Based on `docs/hardware.md` and `docs/open-drone-id-reference.md`.

**How to answer:** reply with "defaults ok", or only the numbers you want to change, e.g. `7b, 15c, 31: no buzzer`. Anything you skip takes the **default** (marked ★).

---

## Proposed minimum feature set (MVP)

The MVP is the smallest detector that is useful, demonstrable in a training session, and legal to run.

| # | Feature | Why it is in the MVP |
|---|---|---|
| M1 | **BLE 4 legacy scan** for ODID (Service Data UUID 0xFFFA), decoded with the bundled `opendroneid-core-c` | Easiest transport, and almost every consumer drone (DJI included) sends it. First visible win in the training. |
| M2 | **Wi-Fi beacon + NAN on channel 6** via promiscuous mode | Second mandatory EU transport, also sent by DJI. Same decoder, different framing: a good "extend what we built" step. |
| M3 | **Per-drone table**: merge messages by serial number (fallback MAC), keep last position, pilot position, RSSI, last-seen; expire after 30 s silence | BT4 sends message types separately, so without merging there is no usable "drone" to show. |
| M4 | **Serial output**: one JSON line per drone update plus a readable summary every few seconds | Zero extra hardware, easy to inspect, and any later UI (web, PC, map) can consume the same JSON. |
| M5 | **RGB LED status** on GPIO48: idle / scanning / drone seen / emergency status | Shows the detector works without a laptop. The LED is already on the board. |
| M6 | **Privacy by design**: live display only, no storage of operator ID or pilot location | Operator ID and pilot position are personal data under GDPR (AVG). Not logging keeps the project simple and lawful. |
| M7 | **Test path**: verified against a phone app or real drone, plus offline decoder tests on known byte samples | Proves the detector is right, not just "prints something". |

**Deliberately left out of the MVP** (candidates for later): BLE 5 Long Range (Coded PHY), a display, a web UI or map, logging, battery power, enclosure, alarms, networking. Each is a separate question below so you can pull it in.

---

## A. Scope and goals (1 to 5)

1. **Primary goal of the device?**
   ★ a) Training demo that really works · b) Field tool you carry around · c) Fixed monitoring station
2. **Who is the training audience?**
   ★ a) Technical people new to AI-assisted development · b) Non-programmers · c) Embedded developers
3. **Accept the MVP above as phase 1?**
   ★ a) Yes · b) Yes, but add items (name them) · c) Smaller: BLE only
4. **Time box for the MVP?**
   ★ a) One training day · b) A few evenings · c) No limit
5. **Which regions' drones must decode correctly?**
   ★ a) EU/NL (also gets US for free) · b) EU only · c) Also China GB 46750 (not wire-compatible, extra work)

## B. Radio and reception (6 to 11)

6. **BLE 5 Long Range (Coded PHY)?**
   a) In MVP · ★ b) Phase 2 · c) Never
7. **Wi-Fi channel strategy?**
   ★ a) Stay on channel 6 (ODID default) · b) Hop all 2.4 GHz channels · c) Mostly 6, hop occasionally
8. **BLE and Wi-Fi time sharing (one radio)?**
   ★ a) Fixed split, tune later · b) Configurable at runtime · c) One transport at a time, switchable
9. **Antenna?**
   ★ a) Onboard PCB antenna for now · b) Rework the 0 ohm resistor to IPEX and add an external 2 to 5 dBi antenna
10. **Run radio tasks on separate cores?**
    ★ a) Yes: Wi-Fi on core 0, BLE + processing on core 1 · b) Let the framework decide
11. **Show signal strength (RSSI) as a rough "how close" indicator?**
    ★ a) Yes, raw dBm · b) Yes, as bars/near-far · c) No

## C. Decoding and data model (12 to 15)

12. **Which message types must be shown?**
    ★ a) Basic ID, Location, System, Operator ID, Self-ID (all except Authentication) · b) Basic ID + Location only
13. **How to identify a drone across messages?**
    ★ a) Serial number, fall back to MAC until serial arrives · b) MAC only (simpler, breaks with random MACs)
14. **Drone expiry time after last message?**
    a) 10 s · ★ b) 30 s · c) 60 s
15. **Maximum drones tracked at once?**
    a) 16 · ★ b) 32 · c) 256 in PSRAM

## D. Output and user interface (16 to 22)

16. **Main output in the MVP?**
    ★ a) Serial JSON + readable summary · b) Readable text only · c) Web page
17. **JSON format?**
    ★ a) Own simple flat JSON per drone · b) Compatible with an existing tool (e.g. drone-mesh-mapper style)
18. **RGB LED behaviour?**
    ★ a) Dim blue breathing = scanning, green flash = new drone, solid green = drone(s) present, red = emergency status · b) Simple on/off · c) Off
19. **Add a small display?**
    a) Yes, 0.96" I2C OLED in MVP · ★ b) Phase 2 · c) No
20. **Add a buzzer?**
    a) Yes, beep on new drone · ★ b) Phase 2 · c) No
21. **Web UI hosted by the ESP32 (Wi-Fi access point + page with drone list)?**
    a) In MVP · ★ b) Phase 2 · c) No
22. **Map of drone and pilot positions?**
    a) On the ESP32 web page (needs offline tiles or internet on the phone) · ★ b) Later, on a PC/phone from the JSON · c) No map

## E. Storage and privacy (23 to 26)

23. **Keep any history?**
    ★ a) None, live only · b) RAM only, lost on reset · c) Log to flash (LittleFS)
24. **If logging is ever added, what is stored?**
    ★ a) Anonymised: count, time, drone type, hashed serial, no operator ID or pilot position · b) Everything, with a short retention limit
25. **Show operator ID and pilot position on screen?**
    ★ a) Yes, live only (intended use of Remote ID) · b) Mask them (e.g. `NLD****`) · c) Hide them
26. **Settings stored in NVS (e.g. channel, LED brightness, scan split)?**
    a) Yes · ★ b) Compile-time constants in MVP

## F. Power and enclosure (27 to 30)

27. **Power source?**
    ★ a) USB-C from laptop or power bank · b) Built-in LiPo + charger · c) Both
28. **Which USB port for daily use?**
    ★ a) COM (CH343P, reliable flashing and auto reset) · b) Native USB
29. **Enclosure?**
    a) 3D-printed case · ★ b) Bare board on breadboard for the training · c) Off-the-shelf project box
30. **Power saving / sleep?**
    ★ a) No, always scanning · b) Duty-cycle for battery life

## G. Connectivity (31 to 33)

31. **Send detections anywhere outside the device?**
    ★ a) No, local only · b) MQTT to a home server · c) Meshtastic / LoRa relay
32. **Over-the-air (OTA) firmware updates?**
    a) Yes · ★ b) No, USB flashing is fine
33. **Act as Wi-Fi client to a home network?**
    a) Yes · ★ b) No (it would fight the sniffer for the radio)

## H. Development process and training (34 to 37)

34. **Framework?**
    ★ a) Arduino on PlatformIO (current setup, NimBLE-Arduino) · b) Pure ESP-IDF
35. **Code reuse policy?**
    ★ a) Only Apache-2.0 / MIT code copied in; GPL projects (ArduRemoteID) for reading only · b) GPL allowed, firmware becomes GPL
36. **How should the training use AI?**
    ★ a) Each step: prompt, review the AI's code, flash, test, commit · b) AI writes everything, people only test · c) People write, AI reviews
37. **Repository and history?**
    ★ a) Public repo PiMo131/quick-drone-ID, one PR per build step so the training can replay history · b) Single branch, commits only

## I. Testing (38 to 40)

38. **Main test signal source?**
    ★ a) Real DJI drone (Mini/Air) on the ground, props off · b) Bench transmitter (low power, on the bench only) · c) Both
39. **Reference receiver to compare against?**
    ★ a) OpenDroneID Android app (or Drone Scanner) on a phone · b) None
40. **Automated tests?**
    ★ a) Native PlatformIO unit tests of parsing with captured byte samples, plus manual on-device checks · b) Manual only

---

After your answers, the next step is a design document (`docs/design.md`) with architecture, task split, data model, output format and build steps.
