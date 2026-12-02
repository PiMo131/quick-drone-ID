#include "web_ui.h"
#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include "json_out.h"
#include "radio.h"
#include "web_page.h"

static WebServer server(80);
static DNSServer dns;
static const DroneTable *tbl;
static char *jsonBuf;
static size_t JSON_BUF_SIZE = 48 * 1024;  // 16 KB on boards without PSRAM, see webBegin

static void sendPage() {
  server.sendHeader("Cache-Control", "no-cache");
  server.send_P(200, "text/html; charset=utf-8", WEB_PAGE, sizeof(WEB_PAGE) - 1);
}

static void sendDrones() {
  size_t n = droneTableToJson(*tbl, radioCounters, millis(), jsonBuf, JSON_BUF_SIZE);
  server.sendHeader("Cache-Control", "no-store");
  if (n == 0) { server.send(500, "application/json", "{\"error\":\"json buffer too small\"}"); return; }
  server.send(200, "application/json", jsonBuf);
}

void webBegin(const DroneTable *table) {
  tbl = table;
  jsonBuf = psramFound() ? (char *)ps_malloc(JSON_BUF_SIZE) : nullptr;
  if (!jsonBuf) {
    JSON_BUF_SIZE = 16 * 1024;
    jsonBuf = (char *)malloc(JSON_BUF_SIZE);
  }
  server.on("/", sendPage);
  server.on("/api/drones", sendDrones);
  // Captive portal: phones that probe for internet get the page
  server.onNotFound([] {
    server.sendHeader("Location", "http://192.168.4.1/", true);
    server.send(302, "text/plain", "");
  });
  server.begin();
  dns.start(53, "*", WiFi.softAPIP());
}

void webLoop() {
  dns.processNextRequest();
  server.handleClient();
}
