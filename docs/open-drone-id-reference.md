# Open Drone ID (Remote ID): reference for the ESP32-S3 detector

Written 1 December 2026 for the "Quick Odid detector" training project. Hardware (the ESP32-S3 N16R8 board) is covered in a separate note; this one covers the protocol, the rules and the open source software.

Confidence markers used below:
- **[verified]** read on a primary source during this research (links at the end).
- **[known]** standard, widely documented fact about the protocol, not re-checked against the paid standard text.
- **[approx]** typical field value; varies a lot with antennas, height and surroundings.

---

## 1. What Open Drone ID is

Open Drone ID (ODID) is the open, interoperable format for **Direct (broadcast) Remote ID**: a drone continuously broadcasts who it is, where it is, and where its pilot is, over ordinary Bluetooth and Wi-Fi, so anyone nearby can read it with a phone or a small receiver. No network, pairing or login is involved. It is the "electronic licence plate" for drones. [verified, MAVLink docs]

There is also *Network* Remote ID (data sent to a USSP/U-space server over the internet). This project only deals with the **broadcast** part.

### The standards

| Document | Who | What it is |
|---|---|---|
| **ASTM F3411** (‑19, ‑22a) | ASTM International | "Standard Specification for Remote ID and Tracking". Defines the message formats and the Bluetooth / Wi-Fi transports. The base everyone builds on. Paid standard. |
| **ASD-STAN EN 4709-002** | ASD-STAN / CEN | European "Direct Remote Identification" standard. Uses the same wire format as ASTM F3411 v1.1, plus EU-specific fields (e.g. operator registration number). Harmonised in the EU by Commission Implementing Decision **(EU) 2024/2103** (30 July 2024, in force 1 August 2024). [verified, EUR-Lex] |
| **ASTM F3586-22** | ASTM | FAA-accepted "Means of Compliance" for the US rule, which points to F3411-22a. [known] |
| **ANSI/CTA-2063-A** | CTA | Format of the drone serial number used in Basic ID. [verified, core-c README] |

Because the formats are shared, **one receiver decodes US, EU and most other drones.** Exception: China's GB 46750-2025 (in force 1 May 2026) is *not* wire-compatible with ASTM F3411. [verified, core-c README]

### The rules

**European Union / Netherlands** [verified unless marked]
- Since **1 January 2024**, all drones flown in the *specific* category and all *class-marked* drones (C1, C2, C3, plus C5/C6) in the *open* category must fly with an active, up-to-date Remote ID system. (EASA) C0 and private-built drones under 250 g without camera are exempt. [known]
- Legal basis: Delegated Regulation (EU) 2019/945 (product requirements, class marks) and Implementing Regulation (EU) 2019/947 (operations). [verified, core-c README]
- Mandatory EU broadcast content: UA serial number (CTA-2063-A), **operator registration number**, position and altitude (above take-off or ground), track direction and ground speed, timestamp, and **remote pilot position** (or take-off position for add-on modules), plus emergency status. [verified, core-c README table]
- In the Netherlands the operator registration number comes from the **RDW** (format `NLD…`). Dutch government info on Remote ID now lives at veiligdronevliegen.nl. [verified redirect; page content not read]

**United States** [known]
- FAA 14 CFR Part 89. Compliance date 16 September 2023, with enforcement discretion until 16 March 2024. Three ways to comply: a Standard Remote ID drone, a Remote ID broadcast module, or flying inside a FAA-recognised identification area (FRIA).
- US broadcast includes a session ID option and the control-station position, but no operator registration number.

**Japan** requires message authentication (a signature); the EU and US do not. [verified, MAVLink docs]

---

## 2. How it works

### 2.1 Messages

Every message is exactly **25 bytes**: 1 header byte (`message type << 4 | protocol version`) followed by 24 bytes of payload. [known; `ODID_MESSAGE_SIZE 25` in our `lib/opendroneid/opendroneid.h`]

| Type | Name | Content | Rate (min) |
|---|---|---|---|
| 0x0 | **Basic ID** | ID type (serial / CAA registration / UTM UUID / session ID) + the 20-char ID, UA type (multirotor, aeroplane...) | 3 s (1 s in some rules) |
| 0x1 | **Location/Vector** | lat/lon, pressure & geodetic altitude, height above take-off/ground, speed, direction, vertical speed, accuracies, status (ground, airborne, emergency, RID failure), timestamp | **1 s**, data not older than 1 s |
| 0x2 | **Authentication** | Signature pages (up to 16 pages, optional; Japan) | optional |
| 0x3 | **Self-ID** | Free text, e.g. flight purpose or an emergency description | 3 s |
| 0x4 | **System** | Operator/pilot position, area count/radius, ceiling/floor, EU category & class, timestamp | 3 s (1 s in some rules) |
| 0x5 | **Operator ID** | Operator registration number (EU: `NLD…`) | 3 s |
| 0xF | **Message Pack** | Container holding up to 9 of the above (BT5, Wi-Fi) | 1 s |

Rates are from the MAVLink ODID page: Location at least once per second, the rest at least once per 3 seconds; BT4 must advertise at least every 333 ms. [verified]

In our C library: `decodeOpenDroneID()` decodes one 25-byte message, `decodeMessagePack()` / `odid_message_process_pack()` decode a pack, and the results land in `ODID_UAS_Data`. [verified in project files]

### 2.2 Broadcast transports

ASD-STAN EN 4709-002 requires a drone to use **at least one** of the mandatory methods (BT5 LR, Wi-Fi NAN, Wi-Fi Beacon); BT4 legacy is optional but very common (many drones send it in parallel because iPhones can only read BT4). [verified, core-c README footnote 5]

| Transport | How the data is carried | Receiver needs | Typical range [approx] | On ESP32-S3? |
|---|---|---|---|---|
| **BT4 Legacy advertising** | One 25-byte message per advert, in AD type 0x16 (Service Data), 16-bit UUID **0xFFFA** (ASTM), followed by app code **0x0D** and a 1-byte message counter, then the message. Messages rotate through the types. [known] | Any BLE scanner (1M PHY) | 100–300 m | Yes, standard NimBLE scan |
| **BT5 Long Range** | Extended advertising on **LE Coded PHY** (S8); one advert carries a full **Message Pack**. [known] | BLE 5 scanner with Coded PHY + extended adv | ~1 km+ | Yes: ESP32-S3 supports BLE 5 Coded PHY and advertising extensions (Espressif datasheet). Our `platformio.ini` already enables `CONFIG_BT_NIMBLE_EXT_ADV`. The scan must be configured for the Coded PHY explicitly. |
| **Wi-Fi Beacon** | 802.11 beacon frame with a vendor-specific IE, OUI **FA:0B:BC**, OUI type **0x0D**, then counter + Message Pack. Default channel 6 (2.4 GHz) or 149 (5 GHz); other channels need 5 Hz. [OUI known; channels verified] | Wi-Fi in promiscuous / monitor mode | ~0.5–1 km+ | Yes on 2.4 GHz (promiscuous mode). **No 5 GHz** on ESP32-S3, so channel-149 beacons are not receivable. |
| **Wi-Fi NAN** (Neighbor Awareness Networking) | Public action frames (Service Discovery Frames) to `51:6F:9A:01:00:00`, service ID = hash of `org.opendroneid.remoteid`, on channel 6, carrying a Message Pack. [known] | Wi-Fi promiscuous mode, filter action frames | similar to beacon | Yes; `odid_wifi_receive_message_pack_nan_action_frame()` in our C library parses these. |

Practical consequences for the detector:
1. **BLE legacy first**: easiest, and most consumer drones (DJI included) send it. Note the BLE MAC address is often randomised; key drones on the Basic ID serial, not the MAC.
2. **Wi-Fi beacon + NAN on channel 6** in promiscuous mode is the second win. DJI drones broadcast Remote ID on Wi-Fi beacon too.
3. **BLE 5 Coded PHY** for range. Alternating 1M and Coded scanning (or using the dual-PHY scan in NimBLE) costs duty cycle; tune later.
4. The ESP32-S3 has one 2.4 GHz radio shared by Wi-Fi and BLE (coexistence/time-slicing). Running all transports at once works (other projects do it) but each gets less airtime.
5. Message types arrive separately on BT4, so the receiver must **merge** messages per drone (by MAC + Basic ID) into one record and expire it after ~10–30 s of silence.

---

## 3. Open source projects we can use

| Project | License | What it is | Use for our ESP32-S3 receiver |
|---|---|---|---|
| [opendroneid/opendroneid-core-c](https://github.com/opendroneid/opendroneid-core-c) | **Apache-2.0** | Reference C library: encode/decode all message types, Message Pack, Wi-Fi beacon/NAN helpers. No radio code. Actively maintained (updated Oct 2026). | **Core dependency. Already copied into `lib/opendroneid/`.** Keep the LICENSE file and copyright headers. |
| [opendroneid/receiver-android](https://github.com/opendroneid/receiver-android) | Apache-2.0 | Reference Android receiver (BT4, BT5 LR, Wi-Fi NAN, Beacon). | Read its BLE/Wi-Fi parsing for byte offsets; use the app (Google Play "OpenDroneID OSM") to cross-check our detector. |
| [opendroneid/wireshark-dissector](https://github.com/opendroneid/wireshark-dissector) | Apache-2.0 | Lua dissector for ODID over BLE and Wi-Fi. | Best readable spec of the frame layout; decode captures on a PC. |
| [opendroneid/transmitter-linux](https://github.com/opendroneid/transmitter-linux) | Apache-2.0 | Linux test transmitter (BT + Wi-Fi). | Test source on the bench (see legal notes). |
| [ArduPilot/ArduRemoteID](https://github.com/ArduPilot/ArduRemoteID) | **GPL-2.0-or-later** | Remote ID *transmitter* firmware for ESP32-S3 / ESP32-C3, all four transports. | Excellent reference for ESP32-S3 BLE5 Coded PHY and Wi-Fi NAN/beacon handling. **Copying code makes our firmware GPL**; reading for ideas is fine. |
| [sxjack/uav_electronic_ids](https://github.com/sxjack/uav_electronic_ids) | not checked | ESP32/ESP8266 transmitter + receiver code by Steve Jack; many projects derive from it. | Reference only until license is checked. |
| [PeterJBurke/RID](https://github.com/PeterJBurke/RID) | **MIT** | Small ESP32 receiver (PlatformIO) with LCD, fork of sxjack, uses core-c. | Closest simple example of what we are building. MIT is easy to reuse. |
| [colonelpanichacks/drone-mesh-mapper](https://github.com/colonelpanichacks/drone-mesh-mapper) / Sky-Spy / OUI-SPY | **not stated** on pages read | XIAO ESP32-S3 receiver: Wi-Fi promiscuous (beacon + NAN) on one core, BLE scan on the other; JSON over serial to a Python/Flask map; optional Meshtastic relay. | Best match to our architecture. **Check the repo LICENSE before copying anything.** |
| [flyandi/SquidRID](https://github.com/flyandi/SquidRID) | **no license** | ESP32 Remote ID test/simulation transmitter. | Read only; no license means no reuse rights. |
| [cyber-defence-campus/RemoteIDReceiver](https://github.com/cyber-defence-campus/RemoteIDReceiver) | MIT | PC + monitor-mode Wi-Fi receiver with web map (beacon only). | Idea source for a map/web UI. |
| [bobberdolle1/SkySweep32](https://github.com/bobberdolle1/SkySweep32) | GPL-3.0 | ESP32-S3 multi-radio detector, untested. | Low relevance. |

Other names worth knowing: `sxjack/unix_rid_capture` (Linux scanner), `tuupola/nrf_rid_scanner` (nRF scanner), `dronetag/drone-scanner` (Flutter phone app), WarDragon (CC1352 + Sniffle, BT5 LR receiver feeding TAK), and the MAVLink OPEN_DRONE_ID_* messages if we ever want to output to a ground station. [verified, core-c README / rtl-sdr.com]

**License guidance for the training:** stick to Apache-2.0 and MIT code for anything we copy into the firmware. Apache-2.0 needs the LICENSE and NOTICE/headers kept; MIT needs the copyright notice kept. GPL code (ArduRemoteID) can be studied, but copying it pulls the whole firmware under GPL.

---

## 4. Legal notes on receiving (NL/EU) — not legal advice

- **Receiving is the intended use.** Direct Remote ID is designed to be read by the public on ordinary phones; passively listening to it is what the standard is for. MAVLink: the standards impose no requirements on receivers. [verified]
- **The data is personal data under the GDPR (AVG).** The operator registration number and the pilot's location identify a person. Showing it live on a detector is fine; **logging, storing, sharing or publishing** it (maps online, CSV logs kept for long) needs a lawful basis, minimisation and a retention limit. For the training: show live, don't keep logs, or anonymise them.
- **Do not act on the data yourself.** Confronting pilots, or jamming / spoofing drones, is illegal. Enforcement is for police and the ILT.
- **Transmitting is different from receiving.** Test transmitters (transmitter-linux, ArduRemoteID, SquidRID) put out fake drone IDs. Keep them at low power on the bench and never near airfields or real flights; broadcasting false Remote ID data in the field can mislead authorities and may break aviation and radio rules.
- Both receiver radios (BLE and 2.4 GHz Wi-Fi) are licence-free; a receive-only device needs no permit.

---

## 5. Suggested build order for the training

1. BLE legacy scan (NimBLE) → filter Service Data UUID 0xFFFA → strip app code + counter → `decodeOpenDroneID()` → print JSON on serial.
2. Per-drone table (merge by MAC + serial, expire after 30 s).
3. Wi-Fi promiscuous mode on channel 6 → parse beacon vendor IE (OUI FA:0B:BC) and NAN action frames → `odid_message_process_pack()`.
4. BLE 5 Coded PHY extended scan → Message Pack.
5. Optional: web page served by the ESP32 (it has 8 MB PSRAM) or a phone/PC map.

Test against: the OpenDroneID Android app (it can also show what our detector should see), a real DJI Mini/Air (BT4 + Wi-Fi beacon), or a bench transmitter.

---

## Sources

- MAVLink Open Drone ID service: https://mavlink.io/en/services/opendroneid.html
- opendroneid-core-c README (standards comparison table, transports, phone support): https://raw.githubusercontent.com/opendroneid/opendroneid-core-c/master/README.md
- opendroneid GitHub organisation (repos and licenses): https://github.com/opendroneid
- EASA, "Remote identification will become mandatory for drones across Europe": https://www.easa.europa.eu/en/document-library/general-publications/remote-identification-will-become-mandatory-drones-across
- Commission Implementing Decision (EU) 2024/2103: https://eur-lex.europa.eu/eli/dec_impl/2024/2103/oj/eng
- Rijksoverheid Remote ID (redirects to veiligdronevliegen.nl): https://www.rijksoverheid.nl/onderwerpen/drone/remote-id
- RDW operator number: https://www.rdw.nl/en/drone/applying-for-an-operator-number
- FAA Remote ID final rule: https://www.federalregister.gov/documents/2021/01/15/2020-28948/remote-identification-of-unmanned-aircraft
- ArduRemoteID: https://github.com/ArduPilot/ArduRemoteID
- PeterJBurke/RID: https://github.com/PeterJBurke/RID
- Mesh Mapper write-ups: https://www.jaredwatkins.com/research/drone-detection/open-source/mesh-mapper/ and https://www.cnx-software.com/2025/06/05/map-remote-id-enabled-drones-with-esp32-c3-s3-and-meshtastic-lora-modules/
- rtl-sdr.com Remote ID tag (WarDragon etc.): https://www.rtl-sdr.com/tag/remote-id/

Gaps: the Dutch government page content and the operative EU decision text were not readable from here; licenses for drone-mesh-mapper/Sky-Spy and sxjack were not confirmed.
