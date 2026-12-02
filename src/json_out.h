// Drone table -> JSON for the web API. Pure C++, no Arduino dependencies.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "drone_table.h"

struct RadioCounters {
  uint32_t bt4, bt5, wifiBeacon, nan, dropped;
  uint32_t wifiMgmtSeen, bleAdvSeen;  // all frames/adverts heard, Remote ID or not
};

// Writes {"uptime_s":..,"counts":{..},"drones":[..]} into buf. Returns bytes written
// (excluding the terminating 0), or 0 if buf was too small.
size_t droneTableToJson(const DroneTable &t, const RadioCounters &c, uint32_t nowMs, char *buf, size_t size);
