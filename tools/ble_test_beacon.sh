#!/bin/bash
# Short Bluetooth bench test signal for the detector, sent from a Linux PC (BlueZ, hcitool).
# Sends a fixed TEST drone (Basic ID, Location, System, Operator ID, Self-ID) as
# Bluetooth 4 legacy Remote ID adverts from one address, like a real drone. Bench use only.
# Usage: sudo tools/ble_test_beacon.sh [seconds]   (default 60)
set -e
cd "$(dirname "$0")/.."
SECS=${1:-60}
L=lib/opendroneid-core-c/libopendroneid
BIN=$(mktemp)
gcc -DODID_DISABLE_PRINTF -I$L tools/odid_test_messages.c $L/opendroneid.c -lm -o "$BIN"
mapfile -t MSGS < <("$BIN" | awk '{print $2}')
rm -f "$BIN"
sp() { echo "$1" | sed 's/../& /g'; }
H="hcitool -i hci0 cmd"
# BlueZ drives the controller with LE extended advertising commands, so use those too:
# advertising set 0x0a, legacy non-connectable PDU, 100 ms, all 3 channels, public address.
SET=0a
$H 0x08 0x0039 00 01 $SET 00 00 00 >/dev/null || true          # set off
$H 0x08 0x0036 $SET 10 00 a0 00 00 a0 00 00 07 00 00 00 00 00 00 00 00 00 7f 01 00 01 00 00 >/dev/null
n=0
first=1
end=$((SECONDS + SECS))
while [ $SECONDS -lt $end ]; do
  for m in "${MSGS[@]}"; do
    n=$(( (n + 1) % 256 ))
    # 31 bytes: length 0x1e, service data 0x16, UUID 0xFFFA, app code 0x0D, counter, 25-byte message
    $H 0x08 0x0037 $SET 03 01 1f 1e 16 fa ff 0d $(printf '%02x' $n) $(sp "$m") >/dev/null
    if [ $first = 1 ]; then $H 0x08 0x0039 01 01 $SET 00 00 00 >/dev/null; first=0; fi
    sleep 0.3
  done
done
$H 0x08 0x0039 00 01 $SET 00 00 00 >/dev/null
$H 0x08 0x003c $SET >/dev/null                                 # remove the set
echo "done"
