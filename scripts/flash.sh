#!/bin/sh
# Compile and upload the main irrigation firmware.
# Usage: scripts/flash.sh [/dev/ttyUSB0] [sketch-dir]
set -e

PORT="${1:-${PORT:-/dev/ttyUSB0}}"
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
SKETCH="${2:-${SKETCH:-$ROOT/irrigation-firmware/esp32_realtime}}"
FQBN="${FQBN:-esp32:esp32:esp32}"

command -v arduino-cli >/dev/null 2>&1 || {
  echo "arduino-cli not found in PATH" >&2
  exit 1
}

if [ ! -e "$PORT" ]; then
  echo "serial port not found: $PORT (replug the ESP32 and check lsusb)" >&2
  exit 1
fi

# Arduino IDE's Serial Monitor keeps the port open during upload.
if command -v fuser >/dev/null 2>&1; then
  fuser -k "$PORT" >/dev/null 2>&1 || true
  sleep 1
fi

echo "compile: $SKETCH"
arduino-cli compile --fqbn "$FQBN" "$SKETCH"

echo "upload:  $PORT"
arduino-cli upload -p "$PORT" --fqbn "$FQBN" "$SKETCH"

echo "done. Open Serial Monitor at 115200 baud to see 'wifi ok' or retry logs."
