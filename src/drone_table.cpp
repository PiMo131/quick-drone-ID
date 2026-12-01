#include "drone_table.h"
#include <string.h>

const char *odidSerialOf(const ODID_UAS_Data &d) {
  for (int i = 0; i < ODID_BASIC_ID_MAX_MESSAGES; i++)
    if (d.BasicIDValid[i] && d.BasicID[i].IDType == ODID_IDTYPE_SERIAL_NUMBER && d.BasicID[i].UASID[0])
      return d.BasicID[i].UASID;
  return nullptr;
}

static bool hasAnything(const ODID_UAS_Data &d) {
  if (d.LocationValid || d.SelfIDValid || d.SystemValid || d.OperatorIDValid) return true;
  for (int i = 0; i < ODID_BASIC_ID_MAX_MESSAGES; i++)
    if (d.BasicIDValid[i]) return true;
  for (int i = 0; i < ODID_AUTH_MAX_PAGES; i++)
    if (d.AuthValid[i]) return true;
  return false;
}

// Copy every valid section of src over dst.
static void mergeUas(ODID_UAS_Data &dst, const ODID_UAS_Data &src) {
  for (int i = 0; i < ODID_BASIC_ID_MAX_MESSAGES; i++) {
    if (!src.BasicIDValid[i]) continue;
    // Keep one slot per ID type: replace the slot with the same type, else use a free one
    int slot = -1;
    for (int j = 0; j < ODID_BASIC_ID_MAX_MESSAGES; j++)
      if (dst.BasicIDValid[j] && dst.BasicID[j].IDType == src.BasicID[i].IDType) slot = j;
    for (int j = 0; slot < 0 && j < ODID_BASIC_ID_MAX_MESSAGES; j++)
      if (!dst.BasicIDValid[j]) slot = j;
    if (slot < 0) slot = ODID_BASIC_ID_MAX_MESSAGES - 1;
    dst.BasicID[slot] = src.BasicID[i];
    dst.BasicIDValid[slot] = 1;
  }
  if (src.LocationValid) { dst.Location = src.Location; dst.LocationValid = 1; }
  if (src.SelfIDValid) { dst.SelfID = src.SelfID; dst.SelfIDValid = 1; }
  if (src.SystemValid) { dst.System = src.System; dst.SystemValid = 1; }
  if (src.OperatorIDValid) { dst.OperatorID = src.OperatorID; dst.OperatorIDValid = 1; }
  for (int i = 0; i < ODID_AUTH_MAX_PAGES; i++)
    if (src.AuthValid[i]) { dst.Auth[i] = src.Auth[i]; dst.AuthValid[i] = 1; }
}

DroneTable::DroneTable() { memset(drones_, 0, sizeof(drones_)); }

Drone *DroneTable::findBySerial(const char *serial) {
  for (auto &d : drones_)
    if (d.used && d.serial[0] && strcmp(d.serial, serial) == 0) return &d;
  return nullptr;
}

Drone *DroneTable::findByMac(const uint8_t mac[6]) {
  for (auto &d : drones_)
    if (d.used && memcmp(d.mac, mac, 6) == 0) return &d;
  return nullptr;
}

Drone *DroneTable::allocate(uint32_t nowMs) {
  Drone *slot = nullptr;
  for (auto &d : drones_)
    if (!d.used) { slot = &d; break; }
  if (!slot) {  // full: drop the drone heard least recently
    slot = &drones_[0];
    for (auto &d : drones_)
      if (nowMs - d.lastSeenMs > nowMs - slot->lastSeenMs) slot = &d;
  }
  memset(slot, 0, sizeof(*slot));
  slot->used = true;
  slot->uid = nextUid_++;
  slot->firstSeenMs = nowMs;
  odid_initUasData(&slot->uas);
  return slot;
}

Drone *DroneTable::update(const uint8_t mac[6], OdidSource src, int8_t rssi, const ODID_UAS_Data &in,
                          uint32_t nowMs, bool *isNew) {
  *isNew = false;
  if (!hasAnything(in)) return nullptr;

  const char *serial = odidSerialOf(in);
  Drone *bySerial = serial ? findBySerial(serial) : nullptr;
  Drone *byMac = findByMac(mac);
  // A MAC entry that already belongs to another serial is a different drone
  if (byMac && serial && byMac->serial[0] && strcmp(byMac->serial, serial) != 0) byMac = nullptr;

  Drone *d = bySerial ? bySerial : byMac;
  if (bySerial && byMac && bySerial != byMac) {
    // The MAC entry turned out to be this serial: fold it in and free it
    mergeUas(d->uas, byMac->uas);
    d->messages += byMac->messages;
    d->sources |= byMac->sources;
    if (nowMs - byMac->firstSeenMs > nowMs - d->firstSeenMs) d->firstSeenMs = byMac->firstSeenMs;
    byMac->used = false;
  }
  if (!d) {
    d = allocate(nowMs);
    *isNew = true;
  }
  if (serial && !d->serial[0]) {
    strncpy(d->serial, serial, ODID_ID_SIZE);
    d->serial[ODID_ID_SIZE] = 0;
  }

  mergeUas(d->uas, in);
  memcpy(d->mac, mac, 6);
  d->sources |= 1 << src;
  d->lastSource = src;
  d->rssi = rssi;
  d->lastSeenMs = nowMs;
  if (in.LocationValid) d->lastLocationMs = nowMs;
  d->messages++;
  uint8_t pages = 0;
  for (int i = 0; i < ODID_AUTH_MAX_PAGES; i++) pages += d->uas.AuthValid[i] ? 1 : 0;
  d->authPages = pages;
  return d;
}

void DroneTable::expire(uint32_t nowMs, uint32_t timeoutMs) {
  for (auto &d : drones_)
    if (d.used && nowMs - d.lastSeenMs > timeoutMs) d.used = false;
}

int DroneTable::count() const {
  int n = 0;
  for (auto &d : drones_) n += d.used ? 1 : 0;
  return n;
}

bool DroneTable::anyEmergency() const {
  for (auto &d : drones_)
    if (d.used && d.uas.LocationValid &&
        (d.uas.Location.Status == ODID_STATUS_EMERGENCY ||
         d.uas.Location.Status == ODID_STATUS_REMOTE_ID_SYSTEM_FAILURE))
      return true;
  return false;
}
