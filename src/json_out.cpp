#include "json_out.h"
#include <initializer_list>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace {

struct Out {
  char *buf;
  size_t size, len;
  bool overflow;
  void add(const char *fmt, ...) {
    if (overflow) return;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf + len, size - len, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= size - len) overflow = true;
    else len += n;
  }
  // JSON string with escaping; ODID strings are short ASCII but may contain anything
  void str(const char *key, const char *s) {
    add("\"%s\":\"", key);
    for (; *s && !overflow; s++) {
      unsigned char ch = *s;
      if (ch == '"' || ch == '\\') add("\\%c", ch);
      else if (ch < 0x20 || ch > 0x7E) add("\\u%04x", ch);
      else add("%c", ch);
    }
    add("\",");
  }
  void num(const char *key, double v, const char *fmt = "%.1f") {
    add("\"%s\":", key);
    add(fmt, v);
    add(",");
  }
  void null(const char *key) { add("\"%s\":null,", key); }
  void numOrNull(const char *key, double v, bool valid, const char *fmt = "%.1f") {
    if (valid) num(key, v, fmt);
    else null(key);
  }
  void endObject() {  // replace trailing comma
    if (!overflow && len && buf[len - 1] == ',') len--;
    add("}");
  }
};

const char *pick(const char *const *names, size_t n, int v) { return (v >= 0 && (size_t)v < n) ? names[v] : "unknown"; }
#define PICK(arr, v) pick(arr, sizeof(arr) / sizeof(arr[0]), (int)(v))

const char *const ID_TYPES[] = {"none", "serial", "caa_registration", "utm_uuid", "session_id"};
const char *const UA_TYPES[] = {"none", "aeroplane", "helicopter_or_multirotor", "gyroplane", "hybrid_lift",
                                "ornithopter", "glider", "kite", "free_balloon", "captive_balloon", "airship",
                                "free_fall_parachute", "rocket", "tethered_powered_aircraft", "ground_obstacle",
                                "other"};
const char *const STATUSES[] = {"undeclared", "ground", "airborne", "emergency", "remote_id_system_failure"};
const char *const HEIGHT_REFS[] = {"takeoff", "ground"};
const char *const OP_LOC_TYPES[] = {"takeoff", "live_gnss", "fixed"};
const char *const EU_CATS[] = {"undeclared", "open", "specific", "certified"};
const char *const EU_CLASSES[] = {"undeclared", "C0", "C1", "C2", "C3", "C4", "C5", "C6"};
const char *const SELF_ID_TYPES[] = {"text", "emergency", "extended_status"};
const char *const SOURCES[] = {"wifi_beacon", "nan", "bt4", "bt5"};

bool altValid(float a) { return a > INV_ALT + 0.5f; }
bool latLonValid(double lat, double lon) {
  return !(lat == 0 && lon == 0) && fabs(lat) <= 90 && fabs(lon) <= 180;
}

void droneToJson(Out &o, const Drone &d, uint32_t nowMs) {
  const ODID_UAS_Data &u = d.uas;
  o.add("{");
  o.num("uid", d.uid, "%.0f");

  // Primary ID: serial first, else the first Basic ID we have
  int bi = -1;
  for (int i = 0; i < ODID_BASIC_ID_MAX_MESSAGES; i++)
    if (u.BasicIDValid[i] && (bi < 0 || u.BasicID[i].IDType == ODID_IDTYPE_SERIAL_NUMBER)) bi = i;
  if (bi >= 0) {
    o.str("id", u.BasicID[bi].UASID);
    o.str("id_type", PICK(ID_TYPES, u.BasicID[bi].IDType));
    o.str("ua_type", PICK(UA_TYPES, u.BasicID[bi].UAType));
  } else {
    o.null("id"); o.null("id_type"); o.null("ua_type");
  }
  // All Basic IDs (a drone may send a serial and a CAA registration)
  o.add("\"ids\":[");
  for (int i = 0; i < ODID_BASIC_ID_MAX_MESSAGES; i++) {
    if (!u.BasicIDValid[i]) continue;
    o.add("{");
    o.str("id", u.BasicID[i].UASID);
    o.str("type", PICK(ID_TYPES, u.BasicID[i].IDType));
    o.endObject();
    o.add(",");
  }
  if (o.buf[o.len - 1] == ',') o.len--;
  o.add("],");

  char mac[18];
  snprintf(mac, sizeof(mac), "%02x:%02x:%02x:%02x:%02x:%02x", d.mac[0], d.mac[1], d.mac[2], d.mac[3], d.mac[4], d.mac[5]);
  o.str("mac", mac);
  o.add("\"transports\":[");
  bool first = true;
  for (int s = 0; s < 4; s++)
    if (d.sources & (1 << s)) { o.add("%s\"%s\"", first ? "" : ",", SOURCES[s]); first = false; }
  o.add("],");
  o.str("last_transport", PICK(SOURCES, d.lastSource));
  o.num("rssi", d.rssi, "%.0f");
  o.num("first_seen_s", (nowMs - d.firstSeenMs) / 1000.0, "%.0f");
  o.num("last_seen_s", (nowMs - d.lastSeenMs) / 1000.0, "%.0f");
  o.num("msgs", d.messages, "%.0f");

  if (u.LocationValid) {
    const ODID_Location_data &l = u.Location;
    o.str("status", PICK(STATUSES, l.Status));
    bool pos = latLonValid(l.Latitude, l.Longitude);
    o.numOrNull("lat", l.Latitude, pos, "%.7f");
    o.numOrNull("lon", l.Longitude, pos, "%.7f");
    o.numOrNull("alt_geo_m", l.AltitudeGeo, altValid(l.AltitudeGeo));
    o.numOrNull("alt_baro_m", l.AltitudeBaro, altValid(l.AltitudeBaro));
    o.numOrNull("height_m", l.Height, altValid(l.Height));
    o.str("height_ref", PICK(HEIGHT_REFS, l.HeightType));
    o.numOrNull("speed_ms", l.SpeedHorizontal, l.SpeedHorizontal < INV_SPEED_H - 0.1f, "%.2f");
    o.numOrNull("vspeed_ms", l.SpeedVertical, l.SpeedVertical < INV_SPEED_V - 0.1f, "%.1f");
    o.numOrNull("direction_deg", l.Direction, l.Direction < INV_DIR - 0.5f, "%.0f");
    o.numOrNull("loc_age_s", (nowMs - d.lastLocationMs) / 1000.0, true, "%.0f");
    o.numOrNull("timestamp_s", l.TimeStamp, l.TimeStamp < INV_TIMESTAMP - 1, "%.1f");
  } else {
    for (const char *k : {"status", "lat", "lon", "alt_geo_m", "alt_baro_m", "height_m", "height_ref", "speed_ms",
                          "vspeed_ms", "direction_deg", "loc_age_s", "timestamp_s"})
      o.null(k);
  }

  if (u.SystemValid) {
    const ODID_System_data &s = u.System;
    bool pos = latLonValid(s.OperatorLatitude, s.OperatorLongitude);
    o.numOrNull("pilot_lat", s.OperatorLatitude, pos, "%.7f");
    o.numOrNull("pilot_lon", s.OperatorLongitude, pos, "%.7f");
    o.numOrNull("pilot_alt_m", s.OperatorAltitudeGeo, altValid(s.OperatorAltitudeGeo));
    o.str("operator_location_type", PICK(OP_LOC_TYPES, s.OperatorLocationType));
    bool eu = s.ClassificationType == ODID_CLASSIFICATION_TYPE_EU;
    if (eu) {
      o.str("eu_category", PICK(EU_CATS, s.CategoryEU));
      o.str("eu_class", PICK(EU_CLASSES, s.ClassEU));
    } else {
      o.null("eu_category"); o.null("eu_class");
    }
    o.num("area_count", s.AreaCount, "%.0f");
    o.num("area_radius_m", s.AreaRadius, "%.0f");
    o.numOrNull("ceiling_m", s.AreaCeiling, altValid(s.AreaCeiling));
    o.numOrNull("floor_m", s.AreaFloor, altValid(s.AreaFloor));
  } else {
    for (const char *k : {"pilot_lat", "pilot_lon", "pilot_alt_m", "operator_location_type", "eu_category",
                          "eu_class", "area_count", "area_radius_m", "ceiling_m", "floor_m"})
      o.null(k);
  }

  if (u.OperatorIDValid) o.str("operator_id", u.OperatorID.OperatorId);
  else o.null("operator_id");
  if (u.SelfIDValid) {
    o.str("self_id", u.SelfID.Desc);
    o.str("self_id_type", PICK(SELF_ID_TYPES, u.SelfID.DescType));
  } else {
    o.null("self_id"); o.null("self_id_type");
  }
  o.add("\"auth\":%s,", d.authPages ? "true" : "false");
  o.num("auth_pages", d.authPages, "%.0f");
  o.endObject();
}

}  // namespace

size_t droneTableToJson(const DroneTable &t, const RadioCounters &c, uint32_t nowMs, char *buf, size_t size) {
  Out o{buf, size, 0, false};
  o.add("{\"uptime_s\":%lu,", (unsigned long)(nowMs / 1000));
  o.add("\"counts\":{\"bt4\":%lu,\"bt5\":%lu,\"wifi_beacon\":%lu,\"nan\":%lu,\"dropped\":%lu,\"wifi_frames\":%lu,\"ble_adverts\":%lu},",
        (unsigned long)c.bt4, (unsigned long)c.bt5, (unsigned long)c.wifiBeacon, (unsigned long)c.nan,
        (unsigned long)c.dropped, (unsigned long)c.wifiMgmtSeen, (unsigned long)c.bleAdvSeen);
  o.add("\"max_drones\":%d,\"drones\":[", t.capacity());
  bool first = true;
  for (int i = 0; i < t.capacity(); i++) {
    if (!t.at(i).used) continue;
    if (!first) o.add(",");
    first = false;
    droneToJson(o, t.at(i), nowMs);
  }
  o.add("]}");
  return o.overflow ? 0 : o.len;
}
