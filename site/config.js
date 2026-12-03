// API location for the hosted copy of the dashboard.
//
// The dashboard UI is hosted on Vercel; the data and pump control live on the
// laptop running src/server.py. By default use the same origin (works when the
// page is served by the Python server itself). To point a hosted page at a
// laptop, add ?api=https://<your-tunnel-url> once; it is saved in localStorage
// and reused on later visits. Set ?api= (empty) to stay on same-origin.
(function () {
  var params = new URLSearchParams(window.location.search);
  var fromUrl = params.get("api");

  var KEY = "irrigation_api";
  var MODE_KEY = "irrigation_api_mode"; // "custom" | "same" | unset
  // Fallback kept in sync with the active quick tunnel. Used only until the
  // visitor makes an explicit choice with ?api=.
  var FALLBACK = "https://fun-arabia-truly-last.trycloudflare.com";

  var mode = null;
  var saved = "";
  try {
    mode = window.localStorage.getItem(MODE_KEY);
    saved = window.localStorage.getItem(KEY) || "";
  } catch (e) {}

  if (fromUrl !== null) {
    mode = fromUrl === "" ? "same" : "custom";
    saved = fromUrl;
    try {
      window.localStorage.setItem(MODE_KEY, mode);
      window.localStorage.setItem(KEY, saved);
    } catch (e) {}
  }

  var base;
  if (mode === "same") base = "";
  else if (mode === "custom") base = saved;
  else base = FALLBACK;

  window.API_BASE = String(base).replace(/\/$/, "");
})();
