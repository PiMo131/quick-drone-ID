// Native unit tests: build real Remote ID frames with opendroneid-core-c's encoder,
// then check that our parser, decoder and drone table read them back correctly.
#include <unity.h>
#include <stdio.h>
#include <string.h>
#include "odid_parse.h"
#include "drone_table.h"
#include "json_out.h"

extern "C" {
#include "odid_wifi.h"
}

static const char *SERIAL_NO = "1581F5FKD229400D2M5A";
static const uint8_t MAC_A[6] = {0x60, 0x60, 0x1F, 0x11, 0x22, 0x33};
static const uint8_t MAC_B[6] = {0x02, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE};

static void makeUas(ODID_UAS_Data *u) {
  odid_initUasData(u);
  u->BasicID[0].UAType = ODID_UATYPE_HELICOPTER_OR_MULTIROTOR;
  u->BasicID[0].IDType = ODID_IDTYPE_SERIAL_NUMBER;
  strcpy(u->BasicID[0].UASID, SERIAL_NO);
  u->BasicIDValid[0] = 1;
  u->Location.Status = ODID_STATUS_AIRBORNE;
  u->Location.Latitude = 52.0907;
  u->Location.Longitude = 5.1214;
  u->Location.AltitudeGeo = 85.5f;
  u->Location.Height = 42.0f;
  u->Location.SpeedHorizontal = 7.25f;
  u->Location.Direction = 90;
  u->LocationValid = 1;
  u->System.OperatorLatitude = 52.0900;
  u->System.OperatorLongitude = 5.1200;
  u->System.ClassificationType = ODID_CLASSIFICATION_TYPE_EU;
  u->System.CategoryEU = ODID_CATEGORY_EU_OPEN;
  u->System.ClassEU = ODID_CLASS_EU_CLASS_1;
  u->System.AreaCount = 1;
  u->SystemValid = 1;
  u->OperatorID.OperatorIdType = ODID_OPERATOR_ID;
  strcpy(u->OperatorID.OperatorId, "NLDabc123xyz456");
  u->OperatorIDValid = 1;
  u->SelfID.DescType = ODID_DESC_TYPE_TEXT;
  strcpy(u->SelfID.Desc, "Training flight");
  u->SelfIDValid = 1;
}

void test_beacon_roundtrip() {
  ODID_UAS_Data tx, rx;
  makeUas(&tx);
  uint8_t frame[512];
  int len = odid_wifi_build_message_pack_beacon_frame(&tx, "\x60\x60\x1F\x11\x22\x33", "DJI-TEST", 8, 100, 1, frame, sizeof(frame));
  TEST_ASSERT_GREATER_THAN(0, len);
  TEST_ASSERT_TRUE(odidDecode(SRC_WIFI_BEACON, frame, len, &rx));
  TEST_ASSERT_EQUAL_STRING(SERIAL_NO, rx.BasicID[0].UASID);
  TEST_ASSERT_TRUE(rx.LocationValid);
  TEST_ASSERT_FLOAT_WITHIN(1e-5, 52.0907, rx.Location.Latitude);
  TEST_ASSERT_FLOAT_WITHIN(0.5, 42.0, rx.Location.Height);
  TEST_ASSERT_TRUE(rx.SystemValid);
  TEST_ASSERT_EQUAL(ODID_CLASS_EU_CLASS_1, rx.System.ClassEU);
  TEST_ASSERT_EQUAL_STRING("NLDabc123xyz456", rx.OperatorID.OperatorId);
  TEST_ASSERT_EQUAL_STRING("Training flight", rx.SelfID.Desc);
}

void test_nan_roundtrip() {
  ODID_UAS_Data tx, rx;
  makeUas(&tx);
  uint8_t frame[512];
  int len = odid_wifi_build_message_pack_nan_action_frame(&tx, "\x60\x60\x1F\x11\x22\x33", 7, frame, sizeof(frame));
  TEST_ASSERT_GREATER_THAN(0, len);
  TEST_ASSERT_TRUE(odidLooksLikeNan(frame, len));
  TEST_ASSERT_TRUE(odidDecode(SRC_WIFI_NAN, frame, len, &rx));
  TEST_ASSERT_EQUAL_STRING(SERIAL_NO, rx.BasicID[0].UASID);
  TEST_ASSERT_FLOAT_WITHIN(1e-5, 5.1214, rx.Location.Longitude);
}

// Build a BLE 4 legacy advert payload around one encoded message
static size_t makeBleAdv(uint8_t *adv, const uint8_t *msg) {
  size_t n = 0;
  adv[n++] = 2; adv[n++] = 0x01; adv[n++] = 0x06;            // flags
  adv[n++] = 1 + 2 + 1 + 1 + ODID_MESSAGE_SIZE;              // length
  adv[n++] = 0x16; adv[n++] = 0xFA; adv[n++] = 0xFF;         // service data, UUID 0xFFFA
  adv[n++] = 0x0D; adv[n++] = 0x42;                          // app code, counter
  memcpy(adv + n, msg, ODID_MESSAGE_SIZE);
  return n + ODID_MESSAGE_SIZE;
}

void test_ble_and_merge() {
  ODID_UAS_Data tx;
  makeUas(&tx);
  ODID_BasicID_encoded bid;
  ODID_Location_encoded loc;
  TEST_ASSERT_EQUAL(ODID_SUCCESS, encodeBasicIDMessage(&bid, &tx.BasicID[0]));
  TEST_ASSERT_EQUAL(ODID_SUCCESS, encodeLocationMessage(&loc, &tx.Location));

  DroneTable table;
  uint8_t adv[64];
  const uint8_t *msg;
  ODID_UAS_Data rx;
  bool isNew;

  // 1. Location first over BLE: drone known by MAC only
  size_t n = makeBleAdv(adv, (const uint8_t *)&loc);
  TEST_ASSERT_TRUE(odidFindInBleAdv(adv, n, &msg));
  TEST_ASSERT_TRUE(odidDecode(SRC_BLE, msg, ODID_MESSAGE_SIZE, &rx));
  Drone *d = table.update(MAC_B, SRC_BLE, -60, rx, 1000, &isNew);
  TEST_ASSERT_NOT_NULL(d);
  TEST_ASSERT_TRUE(isNew);
  TEST_ASSERT_EQUAL_STRING("", d->serial);

  // 2. Basic ID from the same MAC: entry gets its serial
  n = makeBleAdv(adv, (const uint8_t *)&bid);
  TEST_ASSERT_TRUE(odidFindInBleAdv(adv, n, &msg));
  TEST_ASSERT_TRUE(odidDecode(SRC_BLE, msg, ODID_MESSAGE_SIZE, &rx));
  d = table.update(MAC_B, SRC_BLE, -58, rx, 1500, &isNew);
  TEST_ASSERT_FALSE(isNew);
  TEST_ASSERT_EQUAL_STRING(SERIAL_NO, d->serial);
  TEST_ASSERT_TRUE(d->uas.LocationValid);

  // 3. Wi-Fi beacon with same serial from a different MAC: same drone
  uint8_t frame[512];
  int len = odid_wifi_build_message_pack_beacon_frame(&tx, "\x60\x60\x1F\x11\x22\x33", "X", 1, 100, 2, frame, sizeof(frame));
  TEST_ASSERT_TRUE(odidDecode(SRC_WIFI_BEACON, frame, len, &rx));
  d = table.update(MAC_A, SRC_WIFI_BEACON, -70, rx, 2000, &isNew);
  TEST_ASSERT_FALSE(isNew);
  TEST_ASSERT_EQUAL(1, table.count());
  TEST_ASSERT_EQUAL((1 << SRC_BLE) | (1 << SRC_WIFI_BEACON), d->sources);
  TEST_ASSERT_TRUE(d->uas.OperatorIDValid);

  // 4. Expiry after 120 s
  table.expire(2000 + 119000, 120000);
  TEST_ASSERT_EQUAL(1, table.count());
  table.expire(2000 + 121000, 120000);
  TEST_ASSERT_EQUAL(0, table.count());
}

void test_mac_entry_folds_into_serial_entry() {
  ODID_UAS_Data tx, rx;
  makeUas(&tx);
  DroneTable table;
  bool isNew;
  // Known by serial via Wi-Fi first
  uint8_t frame[512];
  int len = odid_wifi_build_message_pack_beacon_frame(&tx, "\x60\x60\x1F\x11\x22\x33", "X", 1, 100, 2, frame, sizeof(frame));
  odidDecode(SRC_WIFI_BEACON, frame, len, &rx);
  table.update(MAC_A, SRC_WIFI_BEACON, -70, rx, 1000, &isNew);
  // BLE location only from another MAC: separate entry for now
  ODID_Location_encoded loc;
  encodeLocationMessage(&loc, &tx.Location);
  odidDecode(SRC_BLE, (const uint8_t *)&loc, ODID_MESSAGE_SIZE, &rx);
  table.update(MAC_B, SRC_BLE, -60, rx, 1100, &isNew);
  TEST_ASSERT_EQUAL(2, table.count());
  // BLE Basic ID arrives: the two entries become one
  ODID_BasicID_encoded bid;
  encodeBasicIDMessage(&bid, &tx.BasicID[0]);
  odidDecode(SRC_BLE, (const uint8_t *)&bid, ODID_MESSAGE_SIZE, &rx);
  table.update(MAC_B, SRC_BLE, -60, rx, 1200, &isNew);
  TEST_ASSERT_EQUAL(1, table.count());
}

void test_table_full_evicts_oldest() {
  DroneTable table;
  ODID_UAS_Data u;
  makeUas(&u);
  u.BasicIDValid[0] = 0;  // MAC keyed
  bool isNew;
  for (int i = 0; i < CFG_MAX_DRONES + 3; i++) {
    uint8_t mac[6] = {2, 0, 0, 0, 0, (uint8_t)i};
    table.update(mac, SRC_BLE, -80, u, 1000 + i, &isNew);
  }
  TEST_ASSERT_EQUAL(CFG_MAX_DRONES, table.count());
}

void test_rejects_noise() {
  const uint8_t junk[40] = {0x80};
  const uint8_t *p;
  size_t n;
  TEST_ASSERT_FALSE(odidFindInBeacon(junk, sizeof(junk), &p, &n));
  TEST_ASSERT_FALSE(odidFindInBleAdv(junk, sizeof(junk), &p));
  TEST_ASSERT_FALSE(odidLooksLikeNan(junk, sizeof(junk)));
}

void test_json() {
  ODID_UAS_Data u;
  makeUas(&u);
  strcpy(u.SelfID.Desc, "say \"hi\"");
  DroneTable table;
  bool isNew;
  table.update(MAC_A, SRC_WIFI_BEACON, -70, u, 1000, &isNew);
  RadioCounters c = {1, 0, 2, 3, 0, 10, 20};
  static char buf[8192];
  size_t n = droneTableToJson(table, c, 6000, buf, sizeof(buf));
  TEST_ASSERT_GREATER_THAN(0, n);
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"id\":\"1581F5FKD229400D2M5A\""));
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"eu_class\":\"C1\""));
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"status\":\"airborne\""));
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"last_seen_s\":5"));
  TEST_ASSERT_NOT_NULL(strstr(buf, "say \\\"hi\\\""));
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"alt_baro_m\":null"));
  TEST_ASSERT_EQUAL(0, droneTableToJson(table, c, 6000, buf, 100));  // too small -> 0
  printf("%s\n", buf);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_beacon_roundtrip);
  RUN_TEST(test_nan_roundtrip);
  RUN_TEST(test_ble_and_merge);
  RUN_TEST(test_mac_entry_folds_into_serial_entry);
  RUN_TEST(test_table_full_evicts_oldest);
  RUN_TEST(test_rejects_noise);
  RUN_TEST(test_json);
  return UNITY_END();
}
