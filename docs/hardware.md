# Hardware reference: HW678 ESP32-S3-N16R8 dev board

Reference for the Open Drone ID detector. Every fact is tagged:

- **[C]** confirmed from a source (listed at the end)
- **[P]** read from the photos of our own board
- **[I]** inferred (reasoned from the above, not confirmed by a source or a test)

## 1. Identification

| Item | Value | Tag |
|---|---|---|
| Silkscreen | `HW678 V0.0.0` (underside) | [P] |
| Board family | Layout, header order, two USB-C ports, BOOT/RST, RGB LED and IN-OUT / USB-OTG pads all match the VCC-GND Studio **YD-ESP32-S3** (a DevKitC-1 style clone). HW678 is most likely a reseller's code for this design. | [I] from [P] + [C: G, M, E] |
| Module | `S3-N16R8`, brand "Sixspan", "WiFi+BT, ISM 2.4GHz 802.11b/g/n", FCC/CE/SRRC/RoHS marks. Not an Espressif WROOM module, so Espressif's module datasheet only applies by analogy. | [P] |
| SoC | ESP32-S3 (dual-core Xtensa LX7) | [C: DS] |
| USB-UART bridge | WCH **CH343P** (QFN chip marked CH343P next to the COM port) | [P] + [C: G, S, E] |
| Regulator | **AMS1117-3.3** (SOT-223) | [P] |

## 2. Size and mechanics

| Item | Value | Tag |
|---|---|---|
| PCB size | about **57.15 x 27.94 mm** (YD-ESP32-S3 figure) | [C: E] for YD board; [I] that HW678 is identical |
| Module antenna | Overhangs the PCB end by roughly 6 to 8 mm | [P] (estimate) |
| Headers | 2 x 22 pins, 2.54 mm pitch, 44 pins total | [C: G, E] + [P] |
| Row spacing | Wide (about 25 mm). It covers both rows of a single standard breadboard: use two breadboards side by side, or jumper wires | [I] |

## 3. Processor and memory

| Item | Value | Tag |
|---|---|---|
| CPU | 2 x Xtensa LX7, up to 240 MHz | [C: DS] |
| On-chip SRAM | 512 KB | [C: DS] |
| ROM | 384 KB | [C: DS] |
| RTC memory | 16 KB (8 KB fast + 8 KB slow), kept in deep sleep | [C: DS] |
| Flash | **16 MB**, quad SPI ("N16") | [C: naming convention, M] + [P] |
| PSRAM | **8 MB**, octal SPI ("R8") | [C: naming convention, M] + [P] |
| eFuse | 4096 bits, 1792 user bits | [C: DS] |

### Persistent storage

Everything persistent lives in the 16 MB flash. Our `platformio.ini` uses `default_16MB.csv`, which gives roughly [I, check the CSV in the installed core]:

| Partition | Purpose | Size (approx.) |
|---|---|---|
| nvs | Key/value store (settings, counters). Use `Preferences` in Arduino. | 20 KB |
| otadata | Which app slot boots | 8 KB |
| app0 / app1 | Two firmware slots (OTA) | 6.25 MB each |
| spiffs | File system (SPIFFS or LittleFS), e.g. for a detection log | about 3.4 MB |
| coredump | Crash dump | 64 KB |

Notes:
- NVS is for small values. A log of detections belongs in LittleFS on the `spiffs` partition [I].
- Flash wears out after about 100k erase cycles per sector. Batch writes instead of writing every packet [I, general flash fact].
- The 8 MB PSRAM is volatile. It is good for a large in-RAM table of seen drones, lost on reset [C: general].
- RTC memory (16 KB) survives deep sleep but not power loss [C: DS].

## 4. Power

| Input / output | Details | Tag |
|---|---|---|
| USB-C "COM" | 5 V in from the CH343P (UART) port | [C: G, S] + [P] |
| USB-C "USB" | 5 V in from the native USB port | [C: G, S] + [P] |
| 5V pin (3V3 row, at the USB end) | **Input** by default. Goes through a diode (D26 on the YD V1.4 schematic) to the 5 V rail, so it does **not** output USB 5 V unless IN-OUT is bridged | [C: E, M] |
| 3V3 pins (2x) | **Output** of the AMS1117, for sensors. You can also feed a clean 3.3 V in here instead of 5 V | [C: G, S] |
| Regulator | AMS1117-3.3, rated 1 A max. With ~1.7 V dropout and heat, plan on 500 mA or less for the whole 3.3 V rail | [P] + [C: G for 1 A]; [I] for the derating |
| ESP32-S3 peak draw | Wi-Fi TX peaks around 300 to 350 mA; budget at least 500 mA from USB | [I, typical figure] |
| GPIO levels | 3.3 V logic, **not 5 V tolerant** | [C: S, E] |

### Solder pads (jumpers)

| Pad | Location | Default | When bridged | Tag |
|---|---|---|---|---|
| IN-OUT | Top side, near GPIO9-11 | Open | Bypasses the 5V-pin diode, so USB 5 V also appears on the 5V pin (5 V out for e.g. a display). Do not then connect a second 5 V supply to that pin | [P] location; [C: E, M] function |
| USB-OTG | Underside, near the USB port | Open | Ties the VBUS of both USB-C ports together, so the native USB port can power a USB device (OTG host) | [P] location; [C: M] function |
| RGB | Near the RGB LED (on some versions) | Varies | Connects the WS2812 data line to GPIO48. If the LED stays dark, this pad may need bridging | [C: S, M]; [P] not checked on ours |

## 5. Pinout

Looking at the top side (module and buttons visible) with the USB-C ports at the top: the row with GPIO19/20 is on your **left**, the row with 3V3 is on your **right**. The table lists the 5V/3V3 row first.

| Right row (top to bottom) | Left row (top to bottom) |
|---|---|
| 5V (input) | GND |
| GND | GND |
| 14 | 19 (USB D-) |
| 13 | 20 (USB D+) |
| 12 | 21 |
| 11 | 47 |
| 10 | 48 (RGB LED) |
| 9 | 45 (strapping) |
| 46 (strapping) | 0 (strapping, BOOT button) |
| 3 (strapping) | 35 (reserved: PSRAM) |
| 8 | 36 (reserved: PSRAM) |
| 18 | 37 (reserved: PSRAM) |
| 17 | 38 |
| 16 | 39 |
| 15 | 40 |
| 7 | 41 |
| 6 | 42 |
| 5 | 2 |
| 4 | 1 |
| RST (EN) | RX (GPIO44) |
| 3V3 | TX (GPIO43) |
| 3V3 | GND |

Tags: order is [C: G, S] (listed there from the 3V3 end) and matches the silkscreen in the photos [P].

### Pins to avoid or treat with care

| GPIO | Why | Tag |
|---|---|---|
| 35, 36, 37 | Used by the **octal PSRAM** on N16R8. Do not use. | [C: DS, M, G, S, E] |
| 26 to 32 | Flash/PSRAM SPI bus inside the module. Not on the headers. | [C: DS] |
| 0 | Strapping: boot mode. Pulled up; the BOOT button pulls it low. Fine as an input button after boot. | [C: DS] |
| 3 | Strapping: JTAG source select. Floating at reset. Avoid driving it at boot. | [C: DS] |
| 45 | Strapping: flash/PSRAM voltage (VDD_SPI). Must be low at boot. Avoid. | [C: DS] |
| 46 | Strapping: ROM log / boot mode. Must be low at boot. Avoid as input with pull-up. | [C: DS] |
| 19, 20 | Native USB D-/D+. Only free if you never use the "USB" port. | [C: G, E] |
| 43, 44 | UART0 TX/RX to the CH343P; also drive the TX/RX LEDs. Leave for the serial monitor. | [C: G] |
| 48 | WS2812 RGB LED data. Use `rgbLedWrite()` (Arduino core 3.x) or `neopixelWrite()` (core 2.x), not `digitalWrite()`. | [C: G, S, M] |

**Safe general-purpose pins for add-ons** (display, buzzer, button, GPS): 1, 2, 4 to 18, 21, 38 to 42, 47 [I from the table above]. GPIO 1 to 10 also have ADC1, which works while Wi-Fi is on [C: general ESP32-S3 fact, verify in DS].

Suggested defaults for this project [I]:
- I2C OLED: SDA = GPIO8, SCL = GPIO9
- Buzzer: GPIO4
- Extra button: GPIO0 (BOOT) is already there and usable after boot

## 6. Buttons and LEDs

| Part | Function | Tag |
|---|---|---|
| BOOT | Pulls GPIO0 low. Hold BOOT, tap RST to enter download mode | [C: DS] + [P] |
| RST | Resets the chip (EN) | [P] |
| RGB LED | WS2812 on GPIO48 | [C: G, S, E] |
| PWR LED | Always on, not controllable | [C: G] |
| TX / RX LEDs | Blink with UART0 traffic | [C: G] |

## 7. USB ports

| Port label | Connected to | Use it for | Tag |
|---|---|---|---|
| COM | CH343P USB-UART -> UART0 (GPIO43/44) | Default flashing and serial monitor. Auto-reset works. `env:com` in platformio.ini | [C: G, S, E] + [P] |
| USB | ESP32-S3 native USB (GPIO19/20) | USB-CDC serial, JTAG debugging, or acting as a USB device. `env:usb` | [C: G, E] + [P] |

Windows may need the WCH CH343 driver for the COM port [I].

## 8. Radio capabilities for Open Drone ID

Open Drone ID (ASTM F3411 / EN 4709-002) is broadcast four ways. How this board handles each:

| ODID transport | Board support | Tag |
|---|---|---|
| **BLE 4 legacy advertising** | Yes. Passive scan, filter service data UUID 0xFFFA | [C: ESP-IDF] |
| **BLE 5 Long Range (Coded PHY) + Extended Advertising** | Yes. ESP32-S3 supports LE Coded PHY (S=2/S=8), 2M PHY and Advertising Extensions in both NimBLE and Bluedroid. Our platformio.ini already enables NimBLE extended advertising | [C: IDF-BLE] |
| **Wi-Fi Beacon** | Yes, via promiscuous (sniffer) mode: management frames are delivered by default. Need to hop channels or sit on a known channel | [C: IDF-WIFI] |
| **Wi-Fi NAN (Neighbor Awareness Networking)** | No official Wi-Fi Aware API is listed for the ESP32-S3. **But** ODID NAN messages are broadcast as public action frames (NAN Service Discovery) on channel 6, which promiscuous mode should capture, since action frames are a management subtype. This is how existing ESP32 ODID receivers work | [C: IDF-WIFI] for no NAN API; [I] for capture via sniffer |
| Wi-Fi 5 GHz | **Not supported** (2.4 GHz only). Some drones send Wi-Fi ODID on 5 GHz; this board will miss those | [C: DS] |

Key RF numbers [C: DS]:
- Wi-Fi TX up to +21 dBm (11b), +19.5 dBm (11n)
- BLE TX up to +20 dBm; BLE RX sensitivity up to -104.5 dBm at 125 kbps (Coded PHY)
- **One shared 2.4 GHz radio.** Wi-Fi sniffing and BLE scanning time-share it (coexistence). Expect to miss some packets when doing both; tune scan window/interval and channel dwell [I, standard ESP32 coexistence behaviour].

## 9. Antenna: PCB antenna vs IPEX

What the photos show [P]:
- The module has its own PCB trace antenna on the overhanging end.
- A **U.FL / IPEX socket sits on the module itself**, next to the shield, near the parts marked R6, R7 and C18/C19.
- On boards with both a PCB antenna and an IPEX socket, the RF path is normally chosen with a single **0 ohm resistor** that is soldered in one of two positions (towards the PCB antenna or towards the IPEX socket). R6/R7 next to the socket fit that pattern [I].
- The photo is not sharp enough to see which position is populated.

What sources say:
- No source found for the Sixspan S3-N16R8 module or the HW678 board that names the selector part or says which way it ships [C: searched G, M, S, E; none had it].
- One seller manual for a look-alike "ESP32-S3 N16R8 ... with IPEX" board says only "PCB antenna, plus an IPEX socket on the module", with no switching instructions [C: S].

**Conclusion**: Assume it ships set to the **PCB antenna** [I]. Before relying on an external antenna, look at R6/R7 with a loupe (or photograph it in macro):
1. Find the 0 ohm part (marked `0` or `000`) between the RF line and the two pads.
2. If it bridges to the trace leading to the long PCB antenna, the IPEX is not connected. Move it (hot air or two soldering irons) to the pad leading to the IPEX socket.
3. Never transmit (Wi-Fi TX / BLE advertise) with the resistor on the IPEX side and no antenna connected.

For a detector, an external 2.4 GHz antenna (2 to 5 dBi) can noticeably increase detection range; worth testing after the basic detector works [I].

## 10. Open questions (to check on the real board)

1. Which way the antenna selector (R6/R7 area) is populated. Needs a sharp close-up photo.
2. Whether the RGB LED works out of the box or needs the RGB pad bridged. Quick test: blink GPIO48 with `rgbLedWrite()`.
3. Exact PCB dimensions of HW678 vs the YD figure. Measure with calipers.
4. Flash/PSRAM size as seen by the chip: run `esptool.py flash_id` and check `ESP.getPsramSize()` at boot.

## Sources

- [DS] ESP32-S3 datasheet v2.2: https://documentation.espressif.com/esp32-s3_datasheet_en.pdf
- [IDF-BLE] ESP-IDF v5.5.3 BLE feature support (ESP32-S3): https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/api-guides/ble/ble-feature-support-status.html
- [IDF-WIFI] ESP-IDF ESP32-S3 Wi-Fi driver, modes/sniffer: https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/wifi-driver/wifi-modes.html and overview: https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/wifi-driver/overview.html
- [G] VCC-GND YD-ESP32-S3 repository: https://github.com/vcc-gnd/YD-ESP32-S3
- [M] Mischianti, YD-ESP32-S3 pinout and specs: https://mischianti.org/vcc-gnd-studio-yd-esp32-s3-devkitc-1-clone-high-resolution-pinout-and-specs/ (schematic V1.4: https://mischianti.org/wp-content/uploads/2023/08/YD-ESP32-S3-SCH-V1.4.pdf)
- [S] ShillehTek ESP32-S3 N16R8 (IPEX variant) manual: https://shillehtek.com/blogs/shillehtek-product-manuals/esp32-s3-n16r8-development-board-pre-soldered-headers-manual
- [E] espboards.dev YD-ESP32-S3: https://www.espboards.dev/esp32/yd-esp32-s3/
- [P] Photos of our board, uploaded to the project on 2026-12-01
