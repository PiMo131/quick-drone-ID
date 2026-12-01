// Pure parsing helpers: find Open Drone ID data in raw Wi-Fi frames and BLE adverts
// and decode it with opendroneid-core-c. No Arduino dependencies, so it is unit tested.
#pragma once
#include <stddef.h>
#include <stdint.h>

extern "C" {
#include "opendroneid.h"
}

// SRC_BLE = Bluetooth 4 legacy advert, SRC_BT5 = Bluetooth 5 extended advert (message pack)
enum OdidSource : uint8_t { SRC_WIFI_BEACON = 0, SRC_WIFI_NAN = 1, SRC_BLE = 2, SRC_BT5 = 3 };

// Wi-Fi beacon: returns true and points *pack at the ODID message pack inside the
// vendor IE (OUI FA:0B:BC, type 0x0D), after the message counter byte.
bool odidFindInBeacon(const uint8_t *frame, size_t len, const uint8_t **pack, size_t *packLen);

// BLE legacy advert payload: returns true and points *msg at the 25-byte ODID message
// in Service Data (AD type 0x16, UUID 0xFFFA, app code 0x0D, counter).
bool odidFindInBleAdv(const uint8_t *adv, size_t len, const uint8_t **msg);

// Quick pre-filter for 802.11 action frames that could be NAN Remote ID.
bool odidLooksLikeNan(const uint8_t *frame, size_t len);

// Decode one captured item into out (which is reset first). Returns true when at least
// one message was decoded.
bool odidDecode(OdidSource src, const uint8_t *data, size_t len, ODID_UAS_Data *out);
