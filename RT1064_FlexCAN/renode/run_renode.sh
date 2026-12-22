#!/bin/sh
# Start Renode with the firmware: ./run_renode.sh [firmware.elf]   (default: ../build/rt1064_flexcan.elf)
# Set RENODE=/path/to/renode if renode is not on PATH.
HERE=$(cd "$(dirname "$0")" && pwd)
ELF=${1:-$HERE/../build/rt1064_flexcan.elf}
if [ ! -f "$ELF" ]; then
  echo "Firmware '$ELF' not found - run 'make' first (or pass prebuilt/rt1064_flexcan.elf)" >&2
  exit 1
fi
exec "${RENODE:-renode}" -e "\$bin=@$(realpath "$ELF"); include @$HERE/rt1064_flexcan.resc"
