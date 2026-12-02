// Open Drone ID detector for the YD-ESP32-S3 (ESP32-S3-N16R8).
// Receives Remote ID over Bluetooth 4 and Wi-Fi (beacon + NAN, channel 6) and shows every
// drone on a web page served from the board's own Wi-Fi access point.
#include <Arduino.h>
#include <WiFi.h>
#include <esp_mac.h>
#include "config.h"
#include "drone_table.h"
#include "radio.h"
#include "status_led.h"
#include "web_ui.h"

static DroneTable table;
static char ssid[32];
static char *tableJson;
static const size_t TABLE_JSON_SIZE = 48 * 1024;

// Log to the native USB port (Serial) and the COM port (Serial0) at the same time,
// so the serial monitor works whichever USB-C port is plugged in.
static void logf(const char *fmt, ...) {
  char line[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(line, sizeof(line), fmt, ap);
  va_end(ap);
  Serial.print(line);
  Serial0.print(line);
}

static const char *srcName(OdidSource s) {
  switch (s) {
    case SRC_WIFI_BEACON: return "wifi_beacon";
    case SRC_WIFI_NAN: return "nan";
    case SRC_BLE: return "bt4";
    case SRC_BT5: return "bt5";
  }
  return "?";
}

static void logFrame(const RxFrame &f, const ODID_UAS_Data &u, const Drone *d) {
#if CFG_SERIAL_FRAMES
  logf("{\"t\":\"%s\",\"mac\":\"%02x:%02x:%02x:%02x:%02x:%02x\",\"rssi\":%d,\"drone\":%lu,\"id\":\"%s\",\"msgs\":\"%s%s%s%s%s\"",
       srcName(f.src), f.mac[0], f.mac[1], f.mac[2], f.mac[3], f.mac[4], f.mac[5], f.rssi, (unsigned long)d->uid,
       d->serial, (u.BasicIDValid[0] || u.BasicIDValid[1]) ? "B" : "", u.LocationValid ? "L" : "",
       u.SystemValid ? "S" : "", u.OperatorIDValid ? "O" : "", u.SelfIDValid ? "I" : "");
  if (u.LocationValid) logf(",\"lat\":%.6f,\"lon\":%.6f,\"h\":%.1f", u.Location.Latitude, u.Location.Longitude, u.Location.Height);
  logf("}\n");
#endif
}

static void logSummary(uint32_t now) {
  logf("--- %lu s up, %d drone(s), wifi_mgmt_seen=%lu ble_adv_seen=%lu, odid: bt4=%lu wifi_beacon=%lu nan=%lu dropped=%lu, AP clients=%d, heap=%lu psram=%lu\n",
       (unsigned long)(now / 1000), table.count(), (unsigned long)radioCounters.wifiMgmtSeen, (unsigned long)radioCounters.bleAdvSeen, (unsigned long)radioCounters.bt4,
       (unsigned long)radioCounters.wifiBeacon, (unsigned long)radioCounters.nan,
       (unsigned long)radioCounters.dropped, WiFi.softAPgetStationNum(), (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getFreePsram());
  for (int i = 0; i < table.capacity(); i++) {
    const Drone &d = table.at(i);
    if (!d.used) continue;
    logf("  #%lu %s rssi=%d seen=%lus ago msgs=%lu", (unsigned long)d.uid, d.serial[0] ? d.serial : "(no id yet)",
         d.rssi, (unsigned long)((now - d.lastSeenMs) / 1000), (unsigned long)d.messages);
    if (d.uas.LocationValid)
      logf(" pos=%.6f,%.6f h=%.0fm", d.uas.Location.Latitude, d.uas.Location.Longitude, d.uas.Location.Height);
    logf("\n");
  }
}

void setup() {
  Serial.begin(115200);
  Serial0.begin(115200);
  delay(500);
  ledBegin();

  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
  snprintf(ssid, sizeof(ssid), "%s%02X%02X", CFG_AP_SSID_PREFIX, mac[4], mac[5]);

  logf("\nOpen Drone ID detector %s\n", FW_VERSION);
  logf("Chip %s rev %d, flash %lu MB, PSRAM %lu MB\n", ESP.getChipModel(), ESP.getChipRevision(),
       (unsigned long)(ESP.getFlashChipSize() >> 20), (unsigned long)(ESP.getPsramSize() >> 20));

  rxQueue = xQueueCreate(32, sizeof(RxFrame));
  bool ok = rxQueue != nullptr;
  ok = ok && radioStartWifi(ssid, CFG_AP_PASSWORD);
  ok = ok && radioStartBle();
  if (!ok) {
    logf("Radio start FAILED\n");
    ledBootError();
    for (;;) delay(1000);
  }
  webBegin(&table);
  tableJson = (char *)ps_malloc(TABLE_JSON_SIZE);
  logf("Wi-Fi AP \"%s\" password \"%s\" on channel %d, open http://%s/\n", ssid, CFG_AP_PASSWORD,
       CFG_WIFI_CHANNEL, WiFi.softAPIP().toString().c_str());
  logf("Listening for Remote ID on Bluetooth and Wi-Fi channel %d\n", CFG_WIFI_CHANNEL);
}

void loop() {
  static RxFrame f;
  static ODID_UAS_Data uas;
  static uint32_t lastExpire = 0, lastSummary = 0;

  // Decode everything waiting, but give the web server a turn at least every 20 frames
  for (int i = 0; i < 20 && xQueueReceive(rxQueue, &f, i == 0 ? pdMS_TO_TICKS(10) : 0) == pdTRUE; i++) {
    if (!odidDecode(f.src, f.data, f.len, &uas)) continue;
    bool isNew;
    uint32_t now = millis();
    Drone *d = table.update(f.mac, f.src, f.rssi, uas, now, &isNew);
    if (!d) continue;
    if (isNew) {
      ledFlashNewDrone(now);
      logf("New drone #%lu via %s\n", (unsigned long)d->uid, srcName(f.src));
    }
    logFrame(f, uas, d);
  }

  uint32_t now = millis();
  if (now - lastExpire >= 1000) {
    lastExpire = now;
    table.expire(now, CFG_DRONE_TIMEOUT_MS);
  }
  if (now - lastSummary >= CFG_SUMMARY_EVERY_MS) {
    lastSummary = now;
    logSummary(now);
  }
#if CFG_SERIAL_TABLE_MS
  // Same JSON as /api/drones, so tools/usb_viewer.py can show the web page over USB.
  // Native USB only: at 115200 baud the COM port would stall the loop with a full table.
  static uint32_t lastTable = 0;
  if (tableJson && now - lastTable >= CFG_SERIAL_TABLE_MS) {
    lastTable = now;
    size_t n = droneTableToJson(table, radioCounters, now, tableJson, TABLE_JSON_SIZE);
    if (n && Serial) {
      Serial.print("@drones ");
      Serial.write((const uint8_t *)tableJson, n);
      Serial.print('\n');
    }
  }
#endif
  ledUpdate(now, table.count(), table.anyEmergency());
  webLoop();
}
