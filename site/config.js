// API location for the hosted copy of the dashboard.
//
// The dashboard UI is hosted on Vercel; the data and pump control live on the
// laptop running src/server.py. By default use the same origin (works when the
// page is served by the Python server itself). To point a hosted page at a
// laptop, add ?api=https://<your-tunnel-url> once; it is saved in localStorage
// and reused on later visits. Set ?api= (empty) to reset to same-origin.
(function () {
  var params = new URLSearchParams(window.location.search);
  var fromUrl = params.get("api");
  var saved = null;
  try { saved = window.localStorage.getItem("irrigation_api"); } catch (e) {}

  // Fallback kept in sync with the active quick tunnel. Override with ?api=.
  var fallback = "https://fun-arabia-truly-last.trycloudflare.com";
  var base = fromUrl !== null ? fromUrl : (saved || fallback);
  window.API_BASE = String(base).replace(/\/$/, "");

  try { window.localStorage.setItem("irrigation_api", window.API_BASE); } catch (e) {}
})();
