# HTTP API

The server listens on `PORT` (default `8000`) and serves the dashboard plus the
JSON endpoints below. All responses are JSON except static files. CORS is open
(`Access-Control-Allow-Origin: *`) and `OPTIONS` preflight is supported.

## Device endpoints

| Method | Path | Body / query | Notes |
| --- | --- | --- | --- |
| `POST` | `/ingest` | `moisture` 0–100 (required), `pump_state` 0/1, `last_command_id`, `ts` | Stores one row per minute; invalid moisture returns `400` |
| `GET` | `/command` | — | Returns the pending command once, then clears it |
| `POST` | `/command` | `duration_s` 1–60 | Queues a burst; invalid duration returns `400` |

Example ingest:

```sh
curl -X POST localhost:8000/ingest \
  -H 'Content-Type: application/json' \
  -d '{"moisture": 23.5, "pump_state": 0, "last_command_id": "abc123"}'
```

The firmware polls `/command` after every successful ingest and acknowledges a
command by sending its `id` back as `last_command_id`.

## Dashboard endpoints

| Method | Path | Notes |
| --- | --- | --- |
| `GET` | `/api/state` | Current reading, forecast, pipeline state, warnings and pump state |
| `GET` | `/api/history` | Last 240 rows for the active source |
| `GET` | `/api/analytics` | Aggregate moisture/pump statistics |
| `GET` | `/api/metrics` | Model MAE, R² and feature importances |
| `GET` | `/api/health` | `{"status": "ok"}` |
| `POST` | `/api/mode` | `{"mode": "AUTO"}` or `{"mode": "MANUAL"}` |
| `POST` | `/api/train` | Retrains from the current database (needs ≥ 200 rows) |

Examples:

```sh
curl -s localhost:8000/api/state | python3 -m json.tool
curl -X POST localhost:8000/api/mode -H 'Content-Type: application/json' -d '{"mode":"MANUAL"}'
curl -X POST localhost:8000/command -H 'Content-Type: application/json' -d '{"duration_s":40}'
```

`POST /command` returns `409` when the model is not ready, the sensor data is
stale, or the pump is already on. The firmware still enforces its own 60 s
limit and local moisture rule, so a server command cannot run the pump
unattended.

## Static pages

| Path | Page |
| --- | --- |
| `/` or `/dashboard` | Live dashboard |
| `/site/` | Project/landing site |
| `/site/demo.html` | Standalone site variant |
