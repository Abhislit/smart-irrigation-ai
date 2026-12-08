/*
 * ESP32 realtime irrigation node.
 *
 * Every 2 s: read the moisture probe, POST it to /ingest, then poll /command.
 * Commands are one-shot: each id is executed once and acknowledged on the next
 * ingest. All pump safety is enforced here, never in Python.
 *
 * Wiring (L298N module)
 *   probe VCC -> 3V3 (direct, steady power — no GPIO switching)
 *   probe AOUT -> GPIO34 (ADC1, 3.3 V max — never use VIN/5 V here)
 *   probe GND -> ESP32 GND
 *   L298N IN1 -> GPIO26, IN2 -> GND, ENA jumper fitted
 *   L298N OUT1/OUT2 -> pump; +12V -> 7-12 V supply; GND common with ESP32
 */

#include <WiFi.h>
#include <HTTPClient.h>

const char *WIFI_SSID = "Tenda_F";
const char *WIFI_PASS = "12345678";
// Set this to the laptop's LAN IP and the port the server is actually running on.
// The server prints the exact value to paste at startup.
const char *API_BASE = "http://192.168.1.12:8000";

const int PIN_SM = 34;
const int PIN_PUMP = 26;

const float ADC_DRY = 2900;  // raw in dry air - calibrate for your probe
const float ADC_WET = 1200;  // raw in a cup of water - calibrate
// Air must turn the pump ON, even at the ADC ceiling, so this guard is off.
// Set to true if you want a floating/unplugged probe to stop the pump.
const bool  SENSOR_FAULT_GUARD = false;
const float SENSOR_FAULT_RAW = 4000;  // used only when the guard is true

const unsigned long SAMPLE_MS = 2000;
const unsigned long MAX_BURST_MS = 60000;   // applies to server-issued commands only

// --- Local auto-watering -------------------------------------------------
// Simple switch: dry soil turns the pump ON and leaves it on. When the probe
// reads wet, the pump turns OFF. No burst timer, no 45 minute lockout.
// Hysteresis (ON below 30 %, OFF at 40 %) stops it flicking on and off when
// the reading sits right at the threshold.
bool  LOCAL_AUTO       = true;   // false = server commands only ('a' on serial toggles)
const float PUMP_ON_BELOW    = 30.0;   // pump ON when moisture is BELOW this
const float PUMP_OFF_ABOVE   = 40.0;   // pump OFF when moisture reaches this

bool pumpOn = false;
bool everIrrigated = false;
unsigned long pumpStart = 0;
unsigned long pumpStopAt = 0;
unsigned long lastIrrigation = 0;
int fails = 0;
String lastCommandId = "";
float lastRaw = 0;   // average raw ADC, for wiring checks
float lastMoisture = 0;  // last computed moisture %, for serial status

float readMoisture() {
  // Probe VCC is wired straight to 3V3, so it is always powered. No pin to
  // switch, no warm-up needed beyond the settle delay below.
  delay(400);
  long sum = 0;
  for (int i = 0; i < 16; i++) {
    sum += analogRead(PIN_SM);
    delay(10);
  }
  lastRaw = sum / 16.0;
  return constrain((ADC_DRY - lastRaw) * 100.0 / (ADC_DRY - ADC_WET), 0.0, 100.0);
}

void setPump(bool on) {
  digitalWrite(PIN_PUMP, on ? HIGH : LOW);
  pumpOn = on;
  if (on) {
    pumpStart = millis();
    lastIrrigation = millis();
    everIrrigated = true;
  } else {
    pumpStopAt = 0;
  }
}

bool gapElapsed() {
  return true;  // no minimum gap: the pump runs until the soil is wet
}

bool postReading(float sm) {
  HTTPClient http;
  if (!http.begin(String(API_BASE) + "/ingest")) return false;
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(4000);
  char body[128];
  snprintf(body, sizeof(body),
           "{\"moisture\":%.1f,\"pump_state\":%d,\"last_command_id\":\"%s\"}",
           sm, pumpOn ? 1 : 0, lastCommandId.c_str());
  int code = http.POST(body);
  http.end();
  return code == 200;
}

int valueStart(const String &s, const char *key) {
  int i = s.indexOf(key);
  if (i < 0) return -1;
  i = s.indexOf(':', i + (int)strlen(key));
  if (i < 0) return -1;
  i++;
  while (i < (int)s.length() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) i++;
  return i;
}

String jsonString(const String &s, const char *key) {
  int i = valueStart(s, key);
  if (i < 0 || s[i] != '"') return "";
  int end = s.indexOf('"', i + 1);
  return end < 0 ? "" : s.substring(i + 1, end);
}

long jsonInt(const String &s, const char *key) {
  int i = valueStart(s, key);
  if (i < 0) return 0;
  int end = i;
  while (end < (int)s.length() && s[end] != ',' && s[end] != '}' && s[end] != ']' && s[end] != ' ') end++;
  return s.substring(i, end).toInt();
}

void pollCommand(float sm) {
  HTTPClient http;
  if (!http.begin(String(API_BASE) + "/command")) return;
  http.setTimeout(4000);
  int code = http.GET();
  String resp = code == 200 ? http.getString() : "";
  http.end();
  if (!resp.length()) return;

  String id = jsonString(resp, "\"id\"");
  if (id.length() == 0 || id == lastCommandId) return;

  int duration_s = (int)jsonInt(resp, "\"duration_s\"");
  if (duration_s > 60 || duration_s <= 0) return;  // never trust a long burst
  if (pumpOn || sm >= PUMP_OFF_ABOVE) return;  // already watering, or soil is wet

  lastCommandId = id;  // acknowledged by the next ingest
  setPump(true);
  pumpStopAt = millis() + (unsigned long)duration_s * 1000UL;
  Serial.printf("command %s -> %d s burst\n", id.c_str(), duration_s);
}

void printStatus() {
  String ip = WiFi.localIP().toString();
  Serial.printf("status: sm=%.1f%% raw=%.0f pump=%d auto=%d fails=%d wifi=%d ip=%s acks=%s\n",
                lastMoisture, lastRaw, pumpOn, LOCAL_AUTO, fails,
                WiFi.status(), ip.c_str(), lastCommandId.c_str());
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);  // full 0-3.3 V range on GPIO34
  pinMode(PIN_PUMP, OUTPUT);
  digitalWrite(PIN_PUMP, LOW);

  WiFi.mode(WIFI_STA);
  WiFi.setHostname("esp32-irrigation");
  WiFi.setSleep(false);  // keep the 2 s HTTP posts responsive
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 15000) delay(200);
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("wifi ok ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("wifi FAILED - local auto keeps running");
  }
}

void loop() {
  // safety runs every loop, outside the sampling branch
  // MAX_BURST_MS only limits server-issued commands (pumpStopAt != 0).
  // A locally started pump runs until the soil reads wet.
  if (pumpOn && pumpStopAt && millis() - pumpStart > MAX_BURST_MS) setPump(false);
  if (pumpOn && pumpStopAt && millis() >= pumpStopAt) setPump(false);

  // Keep retrying a dropped or initially missing WiFi network. Local auto
  // already runs offline, so this never blocks watering.
  static unsigned long nextWifiRetry = 0;
  if (WiFi.status() != WL_CONNECTED && millis() >= nextWifiRetry) {
    nextWifiRetry = millis() + 30000;
    WiFi.reconnect();
    Serial.printf("wifi retry (status=%d)\n", WiFi.status());
  }

  if (Serial.available()) {  // o=ON f=OFF a=auto s=status ?=help
    char c = Serial.read();
    if (c == 'o') setPump(true);
    if (c == 'f') setPump(false);
    if (c == 'a') {
      LOCAL_AUTO = !LOCAL_AUTO;
      Serial.printf("LOCAL_AUTO=%d\n", LOCAL_AUTO);
    }
    if (c == 's') printStatus();
    if (c == '?') Serial.println("keys: o=on f=off a=auto s=status");
  }

  static unsigned long nextSample = 0;
  if (millis() < nextSample) {
    delay(50);
    return;
  }
  nextSample = millis() + SAMPLE_MS;

  float sm = readMoisture();
  lastMoisture = sm;

  // Local rule: dry soil turns the pump ON and leaves it on. When the probe
  // reads wet again, the pump turns OFF. Runs before the network check, so it
  // works with no server and no WiFi.
  bool sensorOk = !SENSOR_FAULT_GUARD || lastRaw < SENSOR_FAULT_RAW;

  if (LOCAL_AUTO && !sensorOk && pumpOn) {
    setPump(false);
    Serial.println("sensor fault (AOUT floating) -> pump OFF");
  } else if (LOCAL_AUTO && sensorOk && !pumpOn && sm < PUMP_ON_BELOW) {
    setPump(true);
    Serial.printf("dry %.1f%% (raw %.0f) < %.0f%% -> pump ON\n",
                  sm, lastRaw, PUMP_ON_BELOW);
  } else if (LOCAL_AUTO && pumpOn && !pumpStopAt && sm >= PUMP_OFF_ABOVE) {
    setPump(false);
    Serial.printf("wet %.1f%% (raw %.0f) >= %.0f%% -> pump OFF\n",
                  sm, lastRaw, PUMP_OFF_ABOVE);
  }

  bool ok = WiFi.status() == WL_CONNECTED && postReading(sm);
  if (ok) {
    fails = 0;
    pollCommand(sm);
  } else {
    ++fails;   // offline: the local rule above keeps working on its own
  }
  Serial.printf("sm=%.1f%% raw=%.0f pump=%d auto=%d fails=%d acks=%s\n",
                sm, lastRaw, pumpOn, LOCAL_AUTO, fails, lastCommandId.c_str());
}
