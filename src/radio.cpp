#include "radio.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include "config.h"

QueueHandle_t rxQueue;
RadioCounters radioCounters;
static uint8_t apMac[6];

static void enqueue(const RxFrame &f) {
  if (xQueueSend(rxQueue, &f, 0) != pdTRUE) radioCounters.dropped++;
}

// ---------- Wi-Fi ----------
// Runs in the Wi-Fi driver task: keep it short.
static void wifiSniffer(void *buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT) return;
  radioCounters.wifiMgmtSeen++;
  auto *pkt = (wifi_promiscuous_pkt_t *)buf;
  const uint8_t *p = pkt->payload;
  int len = (int)pkt->rx_ctrl.sig_len - 4;  // without FCS
  if (len < 24 || len > (int)sizeof(RxFrame::data)) return;
  if (memcmp(p + 10, apMac, 6) == 0) return;  // our own beacons

  static RxFrame f;  // only this task writes it
  if (p[0] == 0x80) {
    const uint8_t *pack;
    size_t packLen;
    if (!odidFindInBeacon(p, len, &pack, &packLen)) return;
    f.src = SRC_WIFI_BEACON;
    radioCounters.wifiBeacon++;
  } else if (odidLooksLikeNan(p, len)) {
    f.src = SRC_WIFI_NAN;
    radioCounters.nan++;
  } else {
    return;
  }
  memcpy(f.data, p, len);
  f.len = len;
  memcpy(f.mac, p + 10, 6);
  f.rssi = pkt->rx_ctrl.rssi;
  enqueue(f);
}

bool radioStartWifi(const char *ssid, const char *password) {
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(ssid, password, CFG_WIFI_CHANNEL, 0, CFG_AP_MAX_CLIENTS)) return false;
  esp_wifi_get_mac(WIFI_IF_AP, apMac);
  wifi_promiscuous_filter_t filt = {.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT};
  esp_wifi_set_promiscuous_filter(&filt);
  esp_wifi_set_promiscuous_rx_cb(&wifiSniffer);
  return esp_wifi_set_promiscuous(true) == ESP_OK;
}

// ---------- Bluetooth ----------
class OdidAdvCallback : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice dev) override {
    radioCounters.bleAdvSeen++;
    const uint8_t *msg;
    if (!odidFindInBleAdv(dev.getPayload(), dev.getPayloadLength(), &msg)) return;
    RxFrame f;
    f.src = SRC_BLE;
    f.rssi = dev.getRSSI();
    memcpy(f.mac, dev.getAddress().getNative(), 6);
    f.len = ODID_MESSAGE_SIZE;
    memcpy(f.data, msg, ODID_MESSAGE_SIZE);
    radioCounters.bt4++;
    enqueue(f);
  }
};

// The library keeps every advertiser it has seen until the scan ends, so scan in
// chunks and clear the list in between.
static void bleTask(void *) {
  BLEScan *scan = BLEDevice::getScan();
  for (;;) {
    scan->start(CFG_BLE_SCAN_CHUNK_S, false);
    scan->clearResults();
  }
}

bool radioStartBle() {
  BLEDevice::init("");
  BLEScan *scan = BLEDevice::getScan();
  // wantDuplicates: report every advert, drones repeat theirs with new content.
  // shouldParse = false: the library then replaces the stored payload with each new advert;
  // when parsing it appends every advert to the old one and we would keep reading the first.
  scan->setAdvertisedDeviceCallbacks(new OdidAdvCallback(), true, false);
  scan->setActiveScan(false);
  scan->setInterval(100);
  scan->setWindow(60);  // leaves radio time for the Wi-Fi AP and sniffer
  return xTaskCreate(bleTask, "ble_scan", 4096, nullptr, 2, nullptr) == pdPASS;
}
