// Prints hex-encoded Open Drone ID messages for a fixed test drone, one per line:
// basic_id, location, system, operator_id, self_id. Used by tools/ble_test_beacon.sh
// to make a short, low-power bench test signal. Build: see the script.
#include <stdio.h>
#include <string.h>
#include "opendroneid.h"

static void hex(const char *name, const void *p) {
  const unsigned char *b = p;
  printf("%s ", name);
  for (int i = 0; i < ODID_MESSAGE_SIZE; i++) printf("%02x", b[i]);
  printf("\n");
}

int main(void) {
  ODID_BasicID_data bid; odid_initBasicIDData(&bid);
  bid.IDType = ODID_IDTYPE_SERIAL_NUMBER; bid.UAType = ODID_UATYPE_HELICOPTER_OR_MULTIROTOR;
  strcpy(bid.UASID, "TEST0000000BENCH0001");
  ODID_Location_data loc; odid_initLocationData(&loc);
  loc.Status = ODID_STATUS_GROUND; loc.Latitude = 52.0907; loc.Longitude = 5.1214;
  loc.AltitudeGeo = 45.5f; loc.Height = 0; loc.HeightType = ODID_HEIGHT_REF_OVER_TAKEOFF;
  loc.SpeedHorizontal = 0; loc.SpeedVertical = 0; loc.Direction = 90;
  ODID_System_data sys; odid_initSystemData(&sys);
  sys.OperatorLatitude = 52.0905; sys.OperatorLongitude = 5.1210; sys.AreaCount = 1;
  sys.ClassificationType = ODID_CLASSIFICATION_TYPE_EU; sys.CategoryEU = ODID_CATEGORY_EU_OPEN; sys.ClassEU = ODID_CLASS_EU_CLASS_0;
  ODID_OperatorID_data op; odid_initOperatorIDData(&op);
  strcpy(op.OperatorId, "NLDTEST0BENCH001");
  ODID_SelfID_data self; odid_initSelfIDData(&self);
  strcpy(self.Desc, "Bench test signal");

  ODID_BasicID_encoded e1; encodeBasicIDMessage(&e1, &bid); hex("basic_id", &e1);
  ODID_Location_encoded e2; encodeLocationMessage(&e2, &loc); hex("location", &e2);
  ODID_System_encoded e3; encodeSystemMessage(&e3, &sys); hex("system", &e3);
  ODID_OperatorID_encoded e4; encodeOperatorIDMessage(&e4, &op); hex("operator_id", &e4);
  ODID_SelfID_encoded e5; encodeSelfIDMessage(&e5, &self); hex("self_id", &e5);
  return 0;
}
