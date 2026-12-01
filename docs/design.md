# Open Drone ID detector: design

Version 1, 1 December 2026. Input: `docs/design-questions.md` (answers from p., 1 Dec 2026), `docs/hardware.md`, `docs/open-drone-id-reference.md`.
Audience: whoever builds the firmware (the firmware build) and the training participants.

## As built (1 December 2026)

Where the firmware differs from this design, and why:

- **Toolchain:** pioarduino platform 55.03.311 = Arduino core 3.3 (ESP-IDF 5.5), not espressif32 6.9.0. So the LED uses `rgbLedWrite()`, and BLE uses the core's built-in `BLE` library (NimBLE underneath) instead of NimBLE-Arduino.
- **BT5 Long Range dropped (step 6):** the core's prebuilt NimBLE has extended advertising disabled, so Coded PHY adverts cannot be received without rebuilding the framework. The `bt5` counter stays in the API for later.
- **Wi-Fi parsing:** core-c's `wifi.c` is vendored (Apache-2.0) and used for beacon packs and NAN frames, with a short pre-filter in the sniffer. Unit tests check both against frames built by core-c's own encoder.
- **Threads:** decoding, the table, the web server and the LED all run in `loop()`, so the table needs no mutex. Callbacks only queue raw bytes, as designed.
- **SSID:** `ODID-Detector-XXXX` (last 4 hex digits of the MAC) so several boards in one training room do not clash. Password `dronedemo`.
- **BLE library bug found on the board:** with parsing on, the library appends every advert from the same address to the stored payload, so the parser kept reading the first, stale message. Fixed by turning parsing off (`setAdvertisedDeviceCallbacks(cb, true, false)`); the library then replaces the payload.
- **Native unit tests** (step 8) are done: `pio test -e native`, 7 tests.

## 1. What we build

A pocket detector on the HW678 ESP32-S3-N16R8 board that receives Open Drone ID (Remote ID) broadcasts over **Bluetooth and 2.4 GHz Wi-Fi**, and shows every drone nearby on a **web page served by the board itself** through its own Wi-Fi access point. A phone or laptop joins the AP, opens `http://192.168.4.1`, and sees a live list plus a simple position plot. The RGB LED shows status at a glance. Nothing is stored.

Context: a training on how to use AI for development. The audience is technical people with basic tech knowledge. Build time is **a few hours**, so the build is split into small steps that each give a visible result. A PowerPoint is made afterwards from the result.

## 2. Decisions

Answers from p. are marked **(p)**. Items p. left open use the recommended default **(d)**, sometimes adjusted to fit p.'s answers (noted).

| # | Topic | Decision |
|---|---|---|
| 1 | Goal | Training demo that really works (p) |
| 2 | Audience | Technical people, basic tech knowledge (p) |
| 3 | Scope | Full product in this stage: web UI included now, not phase 2 (p) |
| 4 | Time box | A few hours of building; PowerPoint later (p) |
| 5 | Regions | EU/NL; US decodes too, same format (p) |
| 6 | Transports | BLE + Wi-Fi (p). BLE 4 legacy, Wi-Fi beacon and Wi-Fi NAN are core. BLE 5 Long Range (Coded PHY) is the last build step, droppable if time runs out (d, adjusted for "full product") |
| 7 | Wi-Fi channel | Fixed on channel 6, no hopping (d). Required anyway: the AP must stay on the channel we sniff |
| 8 | Radio sharing | Fixed BLE/Wi-Fi split, tuned by hand later (d) |
| 9 | Antenna | Onboard PCB antenna (p) |
| 10 | Cores | Let the framework decide (p: b). No manual core pinning except where stated |
| 11 | RSSI | Yes, shown as raw dBm (p) |
| 12 | Messages | All data shown: Basic ID, Location, Self-ID, System, Operator ID, and Authentication shown as "present" only (p) |
| 13 | Identity | Serial / ID from Basic ID, falling back to MAC until Basic ID arrives (p) |
| 14 | Expiry | **120 s** after the last message (p) |
| 15 | Capacity | **16 drones** max; when full, evict the one seen longest ago (p) |
| 16 | Main output | Web page hosted on the device, reached through its own Wi-Fi AP (p). Serial JSON kept for debugging |
| 17 | Web content | Everything in the web page, self-contained: no CDN, no internet needed (p) |
| 18 | LED | Breathing blue = scanning, green = drone(s) present, red = a drone reports emergency (p) |
| 19 | Display | No OLED for now (d: phase 2) |
| 20 | Buzzer | No (d: phase 2) |
| 21 | Web UI | Yes, now (p via 16) |
| 22 | Map | No tile map (no internet on the AP). Instead a self-drawn plot of drones and pilots on a canvas, plus an "open in OpenStreetMap" link per drone (d, adjusted for 16/17) |
| 23 | History | None, live only (d) |
| 24 | Future logging | Anonymised only (d) |
| 25 | Operator ID, pilot position | Shown live on the page (d). AP is password protected so only participants see it |
| 26 | Settings | Compile-time constants in `src/config.h` (d) |
| 27 | Power | USB-C from laptop or power bank (d) |
| 28 | USB port | COM port (`env:com`) (d) |
| 29 | Enclosure | Bare board (d) |
| 30 | Sleep | Always scanning (d) |
| 31 | Off-device data | None besides the local AP (d) |
| 32 | OTA | No, USB flashing (d) |
| 33 | Home Wi-Fi | No station mode (d) |
| 34 | Framework | Arduino on PlatformIO, existing `platformio.ini` (d) |
| 35 | Code reuse | Only Apache-2.0 / MIT code copied in; GPL code read only (d) |
| 36 | AI use | Per step: prompt, review the AI's code, flash, test, commit (d) |
| 37 | Repo | Public repo `PiMo131/quick-drone-ID`, one PR per build step (d) |
| 38 | Test source | Real DJI drone on the ground, props off; bench transmitter only if no drone is available (d) |
| 39 | Reference | OpenDroneID Android app (or Drone Scanner) on a phone next to the detector (d) |
| 40 | Tests | Manual on-device checks per step; one native unit test of the frame parsers if time allows (d, trimmed for the time box) |

## 3. Architecture

```
 BLE scan callback ──┐                                   ┌── GET /            (HTML page, PROGMEM)
 (NimBLE, 1M+Coded)  │                                   │
                     ├─► rxQueue ─► decoder task ─► DroneTable ─┤── GET /api/drones (JSON, polled 1x/s)
 Wi-Fi promiscuous ──┘   (raw frames)   (core-c decode,  (16 slots,  │
 callback (ch 6)                         merge, expiry)  mutex)   ├── Serial JSON lines (debug)
                                                                   └── LED task (state from table)
 Wi-Fi softAP "ODID-Detector" on channel 6 ──► WebServer (port 80)
```

Rules:
- **Callbacks do no decoding.** BLE and Wi-Fi callbacks only copy the relevant bytes into a `RxFrame` and `xQueueSend` it with timeout 0 (drop when full). Wi-Fi promiscuous callbacks run in the Wi-Fi task and must return fast.
- **One owner of the table.** Only the decoder task writes to `DroneTable`. Readers (web, serial, LED) take the mutex, copy what they need, release.
- Web server: built-in Arduino `WebServer` (synchronous), `server.handleClient()` in `loop()`. No extra library.
- JSON: build with `snprintf` into a buffer (16 drones × ~700 bytes fits in ~12 KB; allocate in PSRAM). ArduinoJson is allowed if the builder prefers (MIT), add it to `lib_deps`.

```c
struct RxFrame {
  uint8_t  transport;   // 0 = BT4, 1 = BT5 LR, 2 = Wi-Fi beacon, 3 = Wi-Fi NAN
  uint8_t  mac[6];
  int8_t   rssi;
  uint16_t len;
  uint8_t  data[250];   // ODID payload starting at the message or message pack
};
// rxQueue: depth 32
```

## 4. Radio and parsing details

### 4.1 Bluetooth (NimBLE-Arduino 2.3.6)
- Observer role only (already set in `platformio.ini`). Passive scan, continuous (`start(0, ...)`), **duplicate filter off** (drones repeat the same advert; we need every one), do not keep results in the scan's result list.
- Scan timing start point: interval 100 ms, window 50 ms. Tune with the Wi-Fi sniffer running.
- For each advert: `getServiceData(NimBLEUUID((uint16_t)0xFFFA))`. The returned bytes are `[0x0D app code][counter][payload]`. Reject if byte 0 is not `0x0D`. Payload = bytes from index 2.
  - BT4 legacy: payload is one 25-byte message.
  - BT5 extended (Coded PHY): payload is a Message Pack.
- BT5 Long Range (build step 6): enable extended scanning on **both 1M and Coded PHY** (NimBLE-Arduino 2.x `NimBLEScan::setPhy(...)` with the "all" PHY option; check the exact name in 2.3.6). Mark frames from extended adverts on the Coded PHY as transport 1.
- MAC: BLE MACs are often random and change. Store it, but identity is the Basic ID (section 5).

### 4.2 Wi-Fi (softAP + promiscuous, channel 6)
- `WiFi.mode(WIFI_AP)`, `WiFi.softAP(AP_SSID, AP_PASS, 6 /*channel*/, 0 /*hidden*/, 4 /*max clients*/)`.
- Then `esp_wifi_set_promiscuous_filter()` with `WIFI_PROMIS_FILTER_MASK_MGMT`, set the callback, `esp_wifi_set_promiscuous(true)`. The AP and the sniffer share channel 6.
- In the callback, `wifi_promiscuous_pkt_t::payload` starts at the 802.11 header; usable length is `rx_ctrl.sig_len - 4` (FCS). Frame control byte 0 tells the subtype.
- **Beacon** (byte 0 == `0x80`): information elements start at offset 36 (24 header + 12 fixed fields). Walk IEs (`id`, `len`, data). Match vendor IE `id 0xDD` with data starting `FA 0B BC 0D`. After those 4 bytes: `[counter][Message Pack]`. Source MAC = header bytes 10..15. Skip our own AP's beacons (source MAC == our AP MAC).
- **NAN action frame** (byte 0 == `0xD0`, destination `51:6F:9A:01:00:00`): body at offset 24 is `04 09 50 6F 9A 13` (public action, vendor specific, Wi-Fi Alliance OUI, NAN). Then NAN attributes (`id`, 2-byte little-endian length, data). Find the Service Descriptor Attribute (`id 0x03`) whose 6-byte service ID is the ODID hash `88 69 19 9D 92 09`. After the service ID: instance ID (1), requestor ID (1), service control (1), service info length (1), then `[counter][Message Pack]`. Verify these offsets against `wifi.c` in opendroneid-core-c (Apache-2.0) or the Wireshark dissector before relying on them.

**Important library gap:** `lib/opendroneid/` contains only `opendroneid.c/.h`. The Wi-Fi helpers declared in the header (`odid_message_process_pack`, `odid_wifi_receive_message_pack_nan_action_frame`, ...) live in core-c's `wifi.c`, which is **not** copied, so calling them gives a link error. Decision: parse beacon and NAN framing ourselves as above (it is short and good training material) and call `decodeMessagePack()` on the pack. Copying `wifi.c` (Apache-2.0, keep headers) is an acceptable alternative if it compiles cleanly on Arduino.

### 4.3 Decoding (decoder task)
- Payload first byte >> 4 is the message type. `0xF` → Message Pack: check `len >= 3 + n*25` (byte 1 = message size 25, byte 2 = count n ≤ 9), then `decodeMessagePack(&uas, (ODID_MessagePack_encoded*)payload)`. Otherwise `decodeOpenDroneID(&uas, payload)`.
- Decode into a zeroed temporary `ODID_UAS_Data` (`odid_initUasData`), then merge into the table copying only the parts whose `...Valid` flags are set (BasicIDValid[], LocationValid, SelfIDValid, SystemValid, OperatorIDValid, AuthValid[]).

## 5. Drone table

```c
struct Drone {
  bool     used;
  char     key[ODID_ID_SIZE + 1]; // Basic ID string, or "mac:xx:xx:xx:xx:xx:xx" until known
  uint8_t  mac[6];
  uint8_t  transports;            // bitmask of transports seen
  int8_t   rssi;                  // last value
  uint32_t firstSeenMs, lastSeenMs, msgCount;
  ODID_UAS_Data uas;              // merged data
};
Drone drones[16];                 // in PSRAM is fine
```

Matching for an incoming frame, in order:
1. If the frame carries a Basic ID: match on that ID.
2. Else match on MAC.
3. When a MAC-keyed entry receives its Basic ID, re-key it. If another entry already has that ID, merge into that one and free the MAC entry.
4. No match: take a free slot, or evict the entry with the oldest `lastSeenMs`.

Expiry: every second, free entries with `now - lastSeenMs > 120000`.

## 6. Outputs

### 6.1 Wi-Fi access point and web page
- SSID `ODID-Detector`, WPA2 password from `config.h` (default `dronedemo`, a demo password: the repo is public). Channel 6, max 4 clients. IP `192.168.4.1`.
- `GET /` returns one self-contained HTML page (HTML, CSS and JS inline, stored in `src/web_page.h` as a raw string literal, no external URLs, works offline, readable on a phone).
- The page polls `GET /api/drones` every second and renders:
  - Header: detector uptime, number of drones, per-transport frame counters, connection lost banner if polls fail.
  - One card per drone, newest activity first: ID and ID type, UA type, status (emergency in red), transports (BT4 / BT5 LR / Wi-Fi B / NAN), RSSI dBm, last seen (s ago); position lat/lon, geodetic and pressure altitude, height and its reference, speed, vertical speed, direction; pilot (operator) position and the drone-to-pilot distance (haversine, computed in the browser); Operator ID; Self-ID text; EU category and class; area/ceiling/floor if present; "authentication present" yes/no; link "Open in OpenStreetMap" (`https://www.openstreetmap.org/?mlat=..&mlon=..#map=17/..`), which works once the phone has internet again.
  - A square canvas plot: all drones (dot + ID label + heading tick) and their pilots (square), connected by a line, auto-scaled to fit, north up, with a scale bar in metres. No background map.
  - Footer: "Live only. Nothing is stored. Operator data is personal data (GDPR)."
- Unknown values (e.g. `ODID_ALT_INVALID`, invalid lat/lon 0,0) are shown as "–", not as numbers.

### 6.2 `/api/drones` JSON

```json
{
  "uptime_s": 312,
  "counts": {"bt4": 120, "bt5": 0, "wifi_beacon": 45, "nan": 0},
  "drones": [{
    "id": "1581F5FKD223S00D07T6", "id_type": "serial", "ua_type": "helicopter_or_multirotor",
    "mac": "60:60:1f:aa:bb:cc", "transports": ["bt4","wifi_beacon"], "rssi": -71,
    "first_seen_s": 40, "last_seen_s": 1, "msgs": 233,
    "status": "airborne",
    "lat": 52.0907, "lon": 5.1214, "alt_geo_m": 45.5, "alt_baro_m": 44.0,
    "height_m": 30.0, "height_ref": "takeoff",
    "speed_ms": 3.25, "vspeed_ms": 0.5, "direction_deg": 270,
    "pilot_lat": 52.0901, "pilot_lon": 5.1208, "operator_location_type": "takeoff",
    "operator_id": "NLDxxxxxxxxxxxxx", "self_id": "Inspectie dak",
    "eu_category": "open", "eu_class": "C1",
    "area_count": 1, "area_radius_m": 0, "ceiling_m": null, "floor_m": null,
    "auth": false
  }]
}
```
Missing data = `null`. Enum values are lowercase strings mapped from the core-c enums.

### 6.3 Serial (115200 baud, COM port)
- Boot banner: firmware version, flash size, PSRAM size, AP SSID and IP.
- One JSON line per decoded frame (`{"t":"bt4","mac":...,"rssi":...,"type":"location",...}`) behind `#define SERIAL_FRAMES 1` in `config.h`.
- Every 10 s a one-line summary per drone.

### 6.4 RGB LED (GPIO48)
- `platformio.ini` pins espressif32 6.9.0 = Arduino core 2.x, so use **`neopixelWrite(48, r, g, b)`**, not `rgbLedWrite()`.
- Breathing dim blue: scanning, no drones. Solid green (brightness scaled by count, low): ≥1 drone. Short bright green flash: new drone appeared. Red blink: any drone with status emergency. Red solid at boot: radio init failed. Max brightness ~30/255 (it is bright).
- If the LED stays dark, see hardware.md: the RGB solder pad may need bridging.

## 7. Code layout

```
src/
  config.h          AP SSID/password, channel, expiry, max drones, scan timing, debug flags
  main.cpp          setup(): serial, LED, table, queue, Wi-Fi AP + sniffer, BLE scan, web; loop(): handleClient
  rx_frame.h        RxFrame struct, queue handle
  ble_scanner.*     NimBLE setup and advert callback -> rxQueue
  wifi_sniffer.*    softAP start, promiscuous callback, beacon + NAN framing -> rxQueue
  odid_decode.*     payload -> ODID_UAS_Data (single message or pack)
  drone_table.*     merge, re-key, evict, expire, mutex, snapshot for readers
  json_out.*        Drone -> JSON (used by web API and serial)
  web_ui.*          WebServer routes
  web_page.h        the HTML page
  status_led.*      LED task
lib/opendroneid/    unchanged (Apache-2.0, keep LICENSE)
test/               optional native parser test (step 8)
```

Add `-DODID_DISABLE_PRINTF` to `build_flags` unless the print helpers are wanted.

## 8. Build steps (one PR each)

Each step ends with something you can see. Rough times for the training in brackets.

| Step | What | Done when |
|---|---|---|
| 0 | Skeleton: serial banner, PSRAM/flash check, LED cycles red/green/blue (15 min) | Banner shows 16 MB flash and 8 MB PSRAM; LED colours work |
| 1 | BLE 4 scan → filter 0xFFFA → decode → serial JSON lines (45 min) | Real drone or test source appears in the serial monitor with correct position |
| 2 | Drone table with merge, re-key, 120 s expiry, 16 slots; 10 s serial summary (30 min) | One drone = one row, even though message types arrive separately; disappears ~2 min after power off |
| 3 | Wi-Fi AP + web page + `/api/drones` (60 min) | Phone on `ODID-Detector` sees the live list and plot at 192.168.4.1 |
| 4 | Wi-Fi sniffer: beacon + NAN on channel 6, while AP stays up (45 min) | `wifi_beacon` counter rises with a DJI drone; drone shows both transports in one card |
| 5 | LED states (15 min) | Blue breathing idle, green with drone, red on emergency (test with a bench source or by faking the status in code) |
| 6 | BT5 Long Range on Coded PHY (30 min, droppable) | `bt5` counter rises with a BT5 LR source, or documented as untested if none available |
| 7 | Tuning and README: BLE scan window vs Wi-Fi, check no frames dropped badly (queue-full counter), document how to use (20 min) | Both transports keep updating with the page open |
| 8 | Optional: native unit test of beacon/NAN/BLE framing with stored byte samples | `pio test -e native` passes |

## 9. Testing

- **Reference:** run the OpenDroneID Android app (or Drone Scanner) next to the detector. Same ID, position within a few metres, same operator ID.
- **Source:** a DJI drone (Mini 3/4, Air) powered on the ground, props off, with GPS lock (Location needs a fix). Note: some DJI models put Wi-Fi Remote ID on 5 GHz, which this board cannot receive; BLE will still work.
- **Bench transmitter** only if no drone is available: low power, indoors, never near an airfield or real flights.
- **Checks per step:** as in the table in section 8. Plus: leave it running 30 min with the page open, heap does not shrink (print `ESP.getFreeHeap()` in the 10 s summary).

## 10. Privacy and legal

- Receiving Remote ID is its intended use. No permit needed for a receive-only device.
- Operator ID and pilot position are personal data (GDPR/AVG): shown live only, never written to flash, never sent off the device. AP is password protected.
- Do not act on the data (no confronting pilots); never jam or spoof.
- Only Apache-2.0 / MIT code in the firmware. ArduRemoteID (GPL) is reading material only.

## 11. Known risks

| Risk | Mitigation |
|---|---|
| BLE and Wi-Fi share one radio; AP + sniffer + BLE scan could starve one transport | Fixed scan window, watch per-transport counters, tune in step 7 |
| DJI Wi-Fi Remote ID on 5 GHz | Accept; BLE covers it |
| NAN offsets wrong | Verify against core-c `wifi.c` / Wireshark dissector before step 4 is closed |
| Missing `wifi.c` in lib | Own framing parser (section 4.2) |
| `WebServer` blocks while sending a big page | Page is small (<30 KB); API JSON is small; radio work runs in other tasks |
| LED dark | Bridge RGB pad (hardware.md) |
