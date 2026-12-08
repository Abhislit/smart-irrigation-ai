#!/bin/sh
# Check the local-first chain: Python server, ESP32 ingest and optional tunnel.
# Usage: scripts/check_live.sh [base-url]   (default http://127.0.0.1:8000)
set -u

BASE="${1:-http://127.0.0.1:8000}"
FAIL=0

printf 'server: '
if curl -fsS --max-time 5 "$BASE/api/health" >/dev/null; then
  echo 'ok'
else
  echo "DOWN ($BASE)"
  FAIL=1
fi

if [ "$FAIL" -eq 0 ]; then
  printf 'data:   '
  if ! curl -fsS --max-time 5 "$BASE/api/state" | python3 -c '
import json, sys
d = json.load(sys.stdin)
latest = d.get("latest") or {}
state = d.get("state") or {}
age = state.get("age_minutes")
print("source=%s moisture=%s age=%s min pump=%s warnings=%s" % (
    latest.get("source"), latest.get("moisture"), age,
    state.get("pump_state"), state.get("warnings")))
if latest.get("source") != "esp32":
    sys.exit("no ESP32 ingest yet")
if age is None or age > 5:
    sys.exit("ESP32 data is stale")
'; then
    FAIL=1
  fi
fi

TUNNEL="${TUNNEL_URL-$(sed -n 's/.*FALLBACK = "\([^"]*\)".*/\1/p' "$(dirname "$0")/../site/config.js" | head -1)}"
if [ -n "$TUNNEL" ]; then
  printf 'tunnel: '
  code=$(curl -s -o /dev/null -w '%{http_code}' --max-time 15 "$TUNNEL/api/health" || true)
  if [ "$code" = 200 ]; then
    echo 'ok'
  else
    echo "DOWN (HTTP ${code:-000}) - restart cloudflared and update site/config.js"
    FAIL=1
  fi
fi

exit "$FAIL"
