// Radio front end: Wi-Fi access point + promiscuous sniffer on one channel, and BLE scan.
// Callbacks only copy bytes into a queue; decoding happens in the main loop.
#pragma once
#include <Arduino.h>
#include "odid_parse.h"
#include "json_out.h"

struct RxFrame {
  OdidSource src;
  int8_t rssi;
  uint8_t mac[6];
  uint16_t len;
  uint8_t data[512];  // beacon: whole frame, NAN: whole frame, BLE: the ODID message or pack
};

extern QueueHandle_t rxQueue;
extern RadioCounters radioCounters;

bool radioStartWifi(const char *ssid, const char *password);  // AP + sniffer
bool radioStartBle();
