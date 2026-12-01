#include "odid_parse.h"
#include <string.h>

extern "C" {
#include "odid_wifi.h"
}

static const uint8_t ODID_OUI[3] = {0xFA, 0x0B, 0xBC};
static const uint8_t ODID_OUI_TYPE = 0x0D;

bool odidFindInBeacon(const uint8_t *frame, size_t len, const uint8_t **pack, size_t *packLen) {
  if (len < 36 || frame[0] != 0x80) return false;  // management / beacon
  size_t off = 24 + 12;                            // MAC header + fixed beacon fields
  while (off + 2 <= len) {
    uint8_t id = frame[off], ielen = frame[off + 1];
    if (off + 2 + ielen > len) break;
    const uint8_t *ie = frame + off + 2;
    if (id == 0xDD && ielen > 5 && memcmp(ie, ODID_OUI, 3) == 0 && ie[3] == ODID_OUI_TYPE) {
      *pack = ie + 5;  // OUI(3) + type(1) + message counter(1)
      *packLen = ielen - 5;
      return true;
    }
    off += 2 + ielen;
  }
  return false;
}

bool odidFindInBleAdv(const uint8_t *adv, size_t len, const uint8_t **msg) {
  size_t off = 0;
  while (off + 1 < len) {
    uint8_t l = adv[off];
    if (l == 0 || off + 1 + l > len) break;
    const uint8_t *ad = adv + off + 1;  // ad[0] = AD type
    if (ad[0] == 0x16 && l >= 1 + 2 + 1 + 1 + ODID_MESSAGE_SIZE && ad[1] == 0xFA && ad[2] == 0xFF &&
        ad[3] == ODID_OUI_TYPE) {
      *msg = ad + 5;  // type, UUID(2), app code, counter
      return true;
    }
    off += 1 + l;
  }
  return false;
}

bool odidLooksLikeNan(const uint8_t *frame, size_t len) {
  // Action frame, public action category 4, vendor specific 9, Wi-Fi Alliance OUI 50:6F:9A, NAN type 0x13
  return len > 30 && frame[0] == 0xD0 && frame[24] == 0x04 && frame[25] == 0x09 && frame[26] == 0x50 &&
         frame[27] == 0x6F && frame[28] == 0x9A && frame[29] == 0x13;
}

bool odidDecode(OdidSource src, const uint8_t *data, size_t len, ODID_UAS_Data *out) {
  odid_initUasData(out);
  switch (src) {
    case SRC_WIFI_BEACON: {
      const uint8_t *pack;
      size_t packLen;
      if (!odidFindInBeacon(data, len, &pack, &packLen)) return false;
      return odid_message_process_pack(out, pack, packLen) >= 0;
    }
    case SRC_WIFI_NAN: {
      char mac[6];
      return odid_wifi_receive_message_pack_nan_action_frame(out, mac, data, len) >= 0;
    }
    case SRC_BLE:
    case SRC_BT5: {
      if (len < ODID_MESSAGE_SIZE) return false;
      if ((data[0] >> 4) == ODID_MESSAGETYPE_PACKED) return odid_message_process_pack(out, data, len) >= 0;
      return decodeOpenDroneID(out, data) != ODID_MESSAGETYPE_INVALID;
    }
  }
  return false;
}
