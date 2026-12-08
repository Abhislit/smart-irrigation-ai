#!/bin/sh
# Open the ESP32 serial monitor at 115200 baud.
# Usage: scripts/serial.sh [/dev/ttyUSB0]
set -e

PORT="${1:-${PORT:-/dev/ttyUSB0}}"
BAUD="${BAUD:-115200}"

command -v arduino-cli >/dev/null 2>&1 || {
  echo "arduino-cli not found in PATH" >&2
  exit 1
}

if [ ! -e "$PORT" ]; then
  echo "serial port not found: $PORT (replug the ESP32 and check lsusb)" >&2
  exit 1
fi

# Free the port if another monitor or upload is holding it.
if command -v fuser >/dev/null 2>&1; then
  fuser -k "$PORT" >/dev/null 2>&1 || true
  sleep 1
fi

exec arduino-cli monitor -p "$PORT" --config baudrate="$BAUD"
