// Compile-time settings for the Open Drone ID detector.
#pragma once

// Radio
#define CFG_WIFI_CHANNEL      6        // Remote ID Wi-Fi channel; the access point uses it too
#define CFG_BLE_SCAN_CHUNK_S  15       // BLE scan restarts every N s (frees the scan result cache)

// Drone table
#define CFG_MAX_DRONES        16
#define CFG_DRONE_TIMEOUT_MS  120000UL // forget a drone after 120 s of silence

// Access point and web page
#define CFG_AP_SSID_PREFIX    "ODID-Detector-" // + last 4 hex digits of the MAC, so every board in a room differs
#define CFG_AP_PASSWORD       "dronedemo" // WPA2, at least 8 characters. Demo password: the repo is public
#define CFG_AP_MAX_CLIENTS    4

// RGB LED (WS2812 on GPIO48 on the YD-ESP32-S3)
#ifndef CFG_LED_PIN
#define CFG_LED_PIN           48       // set per board in platformio.ini (C5: 27)
#endif
#define CFG_LED_BRIGHTNESS    40       // 0..255 cap for any colour channel

// Serial debug output (115200 baud, on both USB ports)
#define CFG_SERIAL_FRAMES     1        // one JSON line per decoded frame
#define CFG_SUMMARY_EVERY_MS  10000UL  // one line per drone + heap every 10 s
#define CFG_SERIAL_TABLE_MS   1000UL   // "@drones {json}" on native USB for tools/usb_viewer.py, 0 = off

#define FW_VERSION            "1.0.0"
