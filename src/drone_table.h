// Table of drones currently in range. Messages for the same drone are merged:
// by serial number once one is known, by sender MAC until then.
// Not thread safe: call it from one task only.
#pragma once
#include <stdint.h>
#include "odid_parse.h"

#ifndef CFG_MAX_DRONES
#include "config.h"
#endif

struct Drone {
  bool used;
  uint32_t uid;              // stable number for the web page
  char serial[ODID_ID_SIZE + 1];
  uint8_t mac[6];            // last sender address
  uint8_t sources;           // bit mask of OdidSource seen
  OdidSource lastSource;
  int8_t rssi;               // last RSSI, dBm
  uint32_t firstSeenMs, lastSeenMs;
  uint32_t lastLocationMs;
  uint32_t messages;
  uint8_t authPages;         // authentication pages seen (content not shown)
  ODID_UAS_Data uas;         // merged data, *Valid flags say what we have
};

class DroneTable {
 public:
  DroneTable();
  // Merge a decoded item. Returns the drone, or nullptr if nothing was decoded.
  // *isNew is set when the drone was not in the table before.
  Drone *update(const uint8_t mac[6], OdidSource src, int8_t rssi, const ODID_UAS_Data &in,
                uint32_t nowMs, bool *isNew);
  void expire(uint32_t nowMs, uint32_t timeoutMs);
  int count() const;
  bool anyEmergency() const;
  const Drone &at(int i) const { return drones_[i]; }
  int capacity() const { return CFG_MAX_DRONES; }

 private:
  Drone drones_[CFG_MAX_DRONES];
  uint32_t nextUid_ = 1;
  Drone *findBySerial(const char *serial);
  Drone *findByMac(const uint8_t mac[6]);
  Drone *allocate(uint32_t nowMs);
};

// Serial number from decoded data, or nullptr.
const char *odidSerialOf(const ODID_UAS_Data &d);
