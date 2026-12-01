# Smart Irrigation — firmware

Two sketches live here. The **main project code** is `esp32_realtime/` — it is the
one that talks to the Python server in the source repo
(`https://github.com/Abhislit/smart-irrigation-ai.git`).

| Sketch | Use |
|---|---|
| `esp32_realtime/esp32_realtime.ino` | **Main project** — WiFi, `POST /ingest` every 2 s, `GET /command`, local safety |
| `esp32_standalone_relay/esp32_standalone_relay.ino` | Offline fallback — probe + relay only, no WiFi, no server |

## Main sketch configuration

`esp32_realtime/esp32_realtime.ino` is already set for this network:

```cpp
const char *WIFI_SSID = "Tenda_F";
const char *WIFI_PASS = "12345678";
const char *API_BASE  = "http://192.168.1.12:8000";
```

`API_BASE` must be the laptop's LAN IP and the port the server is running on.
Re-check it with:

```bash
ip -4 addr show scope global | grep inet
```

If the laptop joins a different network the address changes and every post goes
to a dead IP — reflash with the new address.

## Run the server

```bash
cd /path/to/smart-irrigation-ai
PORT=8000 ./run.sh src/server.py
```

Then open <http://192.168.1.12:8000/>. Confirm the board is live:

```bash
curl -s localhost:8000/api/state | python3 -c "import json,sys; d=json.load(sys.stdin); print(d['latest']['source'], d['latest']['ts'], d['state']['age_minutes'])"
```

`source` must read `esp32`. If it reads `simulated`, no ingest arrived.

## Local auto-watering (added)

Simple on/off control — no burst timer and no 45-minute lockout:

```cpp
const bool  LOCAL_AUTO       = true;   // false = server commands only
const float PUMP_ON_BELOW    = 30.0;   // pump ON when moisture is BELOW this
const float PUMP_OFF_ABOVE   = 40.0;   // pump OFF when moisture reaches this
```

- Dry (`0–29 %`): pump turns **ON** and stays on.
- Wet (`40 %` and above): pump turns **OFF**.
- Between 30 % and 40 % it keeps whatever state it is in (hysteresis), so it
  does not flick on and off at the threshold.
- `0 %` counts as dry — the old `5 %` sanity floor is gone.

`MAX_BURST_MS` (60 s) now only limits commands sent from the server. A locally
started pump has no time limit: it runs until the probe reads wet.

**Warning:** if the probe is unplugged it reads `0 %`, which now means "dry
forever". The pump would run without stopping. Keep the probe connected, or
set `LOCAL_AUTO` to `false` when you are not testing.

## Wiring (matches `esp32_realtime.ino`)

Diagram: [`connection-diagram.png`](../connection-diagram.png) (vector: `connection-diagram.svg`).


| ESP32 | Device |
|---|---|
| `3V3` | probe `VCC` |
| `GND` | probe `GND`, L298N `IN2`, L298N `GND`, supply `−` |
| `GPIO34` | probe `AOUT` (3.3 V max) |
| `GPIO26` | L298N `IN1` |

L298N: `ENA` jumper fitted, `OUT1`/`OUT2` → pump, `+12V` → 7–12 V supply,
ground common with the ESP32.

If you use a **5 V relay module instead of the L298N**, wire relay `IN → GPIO26`,
relay `VCC → 5 V`, relay `GND → GND`, and pump through `COM`/`NO`. The sketch is
active-high (`HIGH` = pump on), so a relay module needs an inverter or
`RELAY_ACTIVE_LOW` handling — see the standalone sketch for the active-low case.

Note: the sketch pulses `GPIO25` as probe power (`PIN_SM_PWR`). If probe `VCC`
is wired straight to `3V3`, that pulse simply drives an unconnected pin and is
harmless.

## Upload

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 irrigation-firmware/esp32_realtime
arduino-cli upload  -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32 irrigation-firmware/esp32_realtime
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=115200
```

Expected serial output:

```
wifi ok
sm=42.3% pump=0 acks=
```

`wifi FAILED - fallback active` means the SSID/password or the 2.4 GHz band is
wrong — the ESP32 cannot join 5 GHz networks.

## Motor test sketch (serial control)

`esp32_standalone_relay/` still reads the sensor. For a pure relay/pump check,
use `motor_serial_test/` — no sensor, no WiFi, just serial commands:

```bash
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32 irrigation-firmware/motor_serial_test
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=115200
```

Commands (type + Enter, `help` lists them):

| Command | Action |
|---|---|
| `on` / `o` / `1` | motor ON |
| `off` / `f` / `0` | motor OFF |
| `t` | toggle |
| `s` | status |
| `limit 10` | auto-off after 10 s, `limit 0` = no limit |
| `help` / `h` | command list |

Relay pin is `GPIO26`; set `ACTIVE_LOW = false` in the sketch for an active-high
module. Default auto-off is 20 s so a forgotten `on` cannot run forever.

## Pump always-ON test

`pump_on_test/` is the smallest possible relay check: the pump turns ON at boot
and stays ON, with a serial override.

```bash
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32 irrigation-firmware/pump_on_test
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=115200
```

```
=== pump ALWAYS-ON test ===
-> pump ON (stays on until you type 'f')
pump=ON  pin=26  relay=active-LOW
```

| Command | Action |
|---|---|
| `o` / `on` | pump ON |
| `f` / `off` | pump OFF |
| `t` | toggle |
| `s` | status |

Use it to prove the coil clicks and the COM/NO contact closes. If the pump runs
while the serial output says `pump=OFF`, the pump is on the **NC** contact, not
**NO**. Power the pump from its own supply — a shared rail can brown out the
ESP32 and drop the USB connection.

## Safety, on the device

- local rule: ON below 30 %, OFF at 40 % (no run-time limit),
- server commands are capped at 60 s and each id runs once,
- server commands are ignored when the soil already reads wet or the pump is on,
- 5–95 % sanity cutoff no longer applies to the local rule,
- ingest keeps working in parallel, so the dashboard still shows live data.
