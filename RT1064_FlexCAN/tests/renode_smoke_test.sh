#!/usr/bin/env bash
# Headless Renode smoke test: runs the firmware, injects frames and checks the UART console.
#   tests/renode_smoke_test.sh [firmware.elf]     (default: build/, else prebuilt/)
#   RENODE=/path/to/renode tests/renode_smoke_test.sh
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
ELF=${1:-$ROOT/build/rt1064_flexcan.elf}
[ -f "$ELF" ] || ELF=$ROOT/prebuilt/rt1064_flexcan.elf
ELF=$(realpath "$ELF")
RENODE=${RENODE:-renode}
OUT=$(mktemp -d)

echo "Firmware: $ELF"
timeout 300 "$RENODE" --disable-gui --console -e \
  "\$bin=@$ELF; include @$ROOT/renode/rt1064_flexcan.resc; \
   sysbus.lpuart1 CreateFileBackend @$OUT/uart.txt true; \
   sleep 8; pause; can_send sysbus.flexcan2 0x1ABCDEF0 9 8 7; start; sleep 3; quit" \
  > "$OUT/renode.log" 2>&1 || true

echo "----- UART (first 12 lines) -----"; head -12 "$OUT/uart.txt" || true
fail=0
check() { if grep -q "$1" "$2"; then echo "PASS: $3"; else echo "FAIL: $3"; fail=1; fi; }
check "TX  STD ID=0x123"             "$OUT/uart.txt"   "firmware transmits std frame 0x123"
check "TX  EXT ID=0x18FF1234"        "$OUT/uart.txt"   "firmware transmits ext frame 0x18FF1234"
check "RX  STD ID=0x321"             "$OUT/uart.txt"   "firmware receives periodic std frame 0x321"
check "RX  EXT ID=0x1ABCDEF0"        "$OUT/uart.txt"   "firmware receives injected ext frame"
check "CAN TX  STD ID=0x123"         "$OUT/renode.log" "Renode logs frames on the bus"
if grep -q "dropped" "$OUT/uart.txt"; then echo "FAIL: RX frames dropped"; fail=1; else echo "PASS: no RX drops"; fi
if grep -qiE "error executing|Could not" "$OUT/renode.log"; then echo "FAIL: Renode script error"; grep -iE "error|Could not" "$OUT/renode.log" | head; fail=1; fi
exit $fail
