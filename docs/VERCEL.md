# Hosting: local first, cloud second

The dashboard UI is static, but **all data and pump control come from the Python
server on the laptop**. Nothing on Vercel stores readings or talks to the ESP32.

```
ESP32 --WiFi/LAN--> laptop :8000 <--tunnel-- Vercel dashboard
```

For live readings you need all of these running:

1. `PORT=8000 ./run.sh src/server.py` on the laptop.
2. The ESP32 joined to the same network, posting to `http://192.168.1.12:8000`.
3. A tunnel to `localhost:8000`, e.g.
   `cloudflared tunnel --url http://localhost:8000 --no-autoupdate`.

If you only need the dashboard at home, skip Vercel and open
`http://192.168.1.12:8000/` — that is served directly by the Python server.

## Pointing the hosted dashboard at your laptop

`site/config.js` reads `window.API_BASE`. Open the deployed page once with the
tunnel URL:

```
https://<your-vercel-app>.vercel.app/?api=https://<tunnel>.trycloudflare.com
```

The value is stored in `localStorage` and reused on later visits. Use `?api=`
(empty) to choose same-origin; that choice is also remembered until a new
`?api=<url>` is supplied. A quick Cloudflare tunnel URL changes when the tunnel
restarts, so visit with `?api=` again after restarting it. The fallback URL in
`site/config.js` is only used for first-time visitors who have not chosen an
API explicitly, so updating it on deploy does not override a saved choice. For
a stable URL, set up a named Cloudflare tunnel instead.

The Python server sends permissive CORS headers and answers `OPTIONS`, so
cross-origin requests from Vercel work.

## Firmware notes

- The ESP32 keeps `API_BASE = "http://192.168.1.12:8000"` (the LAN address).
  It does **not** need to know the Vercel or tunnel URL.
- WiFi must be a **2.4 GHz** network. The ESP32 cannot join 5 GHz-only SSIDs.
- Current firmware SSID is `Tenda_F` / `12345678`; change `WIFI_SSID` in
  `irrigation-firmware/esp32_realtime/esp32_realtime.ino` for another network.
