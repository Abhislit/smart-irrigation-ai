# Wiring and hardware checklist

Diagrams: `docs/full-wiring.png`, `docs/relay-wiring.png`,
`docs/l298n-wiring.png`, `docs/power-12v-5v.png`, and
`docs/connection-diagram.png`.

## Power and ground

- **All grounds must be common**: ESP32 GND, relay/L298N GND, 12 V supply
  negative, buck-converter negative, and probe GND. This is the most common
  cause of a relay that clicks but a pump that never switches or never stops.
- Power the pump from the **12 V supply**, never from the ESP32.
- Power the relay module from **5 V** (or its rated coil voltage), not 3.3 V,
  unless the module is explicitly a 3.3 V type.
- The moisture probe `VCC` goes directly to **3V3**. There is no GPIO-switched
  sensor power pin in the current firmware.
- If the relay board has no flyback diode, add one across the coil. A pump is
  an inductive load and can reset the ESP32 when it switches off.

## Signal pins

| Signal | ESP32 pin | Notes |
| --- | --- | --- |
| Probe `AOUT` | `GPIO34` | ADC1 input, **3.3 V max** |
| Relay `IN` / L298N `IN1` | `GPIO26` | Firmware drives it **active HIGH** |
| L298N `IN2` | GND | Direction fixed |
| L298N `ENA` | jumper fitted | Always enabled |

The main firmware treats `HIGH` as pump **ON**. The diagnostic sketches in
`irrigation-firmware/` use active-LOW relay logic, so do not assume the same
polarity when switching between sketches.

## Measurements before flashing

The firmware uses 12-bit ADC resolution and 11 dB attenuation, so the probe
range maps to roughly `0–4095` over `0–3.3 V`.

1. Probe `VCC` to probe `GND`: about **3.3 V**.
2. Probe `AOUT` to `GND`: between **0 V and 3.3 V**, changing when the probe is
   in air versus water.
3. ESP32 `GND` to relay `GND`: **0 V** (continuity).
4. Relay `COM` + `NO`: open when the pump is off, closed when on. If it stays
   closed with the relay unpowered, the contact is welded.
5. Pump supply voltage at the pump terminals while the relay is on.

## Symptom checks

| Symptom | Check first |
| --- | --- |
| `raw = 0` or `raw = 4095` | Probe `VCC`/`GND`, `AOUT` on GPIO34, common ground |
| Relay clicks but pump always runs | Welded `COM`/`NO` contact, relay polarity, shared ground |
| Pump never runs | Relay `COM`/`NO` wiring, 12 V at pump, GPIO26 toggling |
| `wifi FAILED` | 2.4 GHz network only, exact SSID/password, laptop on same LAN |
| Dashboard data stale | `scripts/check_live.sh`, server port, `API_BASE` LAN IP |
| ESP32 resets when pump stops | Missing flyback diode, weak 5 V supply, ground bounce |

## Serial debug keys

At `115200` baud:

- `o` forces pump ON,
- `f` forces pump OFF,
- `a` toggles local auto,
- `s` prints status (moisture, raw ADC, pump, auto, failures, WiFi, IP, last ack),
- `?` prints the key list.

The normal log line reports `sm`, `raw`, `pump`, `auto`, `fails`, and the last
acknowledged command id. The board advertises itself as `esp32-irrigation` on
the router and logs its assigned IP after joining WiFi.
