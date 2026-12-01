/*
 * Standalone irrigation node — no WiFi, no server, no L298N.
 *
 * Reads a capacitive soil sensor and drives a 1-channel relay directly.
 * All decisions and safety limits run locally on the ESP32.
 *
 * Wiring
 *   Soil VCC  -> 3V3 (direct, no GPIO25)
 *   Soil AOUT -> GPIO34 (ADC1)
 *   Soil GND  -> ESP32 GND
 *   Relay IN  -> GPIO26
 *   Relay VCC -> 5V, Relay GND -> ESP32 GND
 *   Pump: DC supply + -> relay COM, relay NO -> pump +, pump - -> supply -
 *
 * Most relay modules are ACTIVE-LOW: IN LOW = relay ON.
 * Adjust RELAY_ACTIVE_LOW below if yours is active-high.
 */

const int PIN_SOIL  = 34;   // ADC1
const int PIN_RELAY = 26;   // relay IN

const bool RELAY_ACTIVE_LOW = true;  // false for active-high relay

// Calibrate these for your probe: raw ADC in dry air / in a cup of water.
const float ADC_DRY = 2900.0;
const float ADC_WET = 1200.0;

const unsigned long SAMPLE_MS    = 2000;
const unsigned long BURST_MS     = 40000;          // normal watering burst
const unsigned long MAX_BURST_MS = 60000;          // hard safety ceiling
const unsigned long MIN_GAP_MS   = 45UL * 60000UL; // 45 minutes between bursts

const float DRY_THRESHOLD = 30.0;  // water when moisture drops below this
const float MIN_SAFE_MOISTURE = 5.0;
const float MAX_SAFE_MOISTURE = 95.0;

bool relayOn = false;
bool everIrrigated = false;
unsigned long burstStart = 0;
unsigned long burstEnd = 0;
unsigned long lastIrrigation = 0;

void writeRelay(bool on) {
  bool level = RELAY_ACTIVE_LOW ? !on : on;
  digitalWrite(PIN_RELAY, level ? HIGH : LOW);
  relayOn = on;
}

bool gapElapsed() {
  return !everIrrigated || (millis() - lastIrrigation > MIN_GAP_MS);
}

void startBurst(unsigned long duration_ms) {
  if (relayOn || !gapElapsed()) return;
  writeRelay(true);
  burstStart = millis();
  burstEnd = millis() + duration_ms;
  lastIrrigation = millis();
  everIrrigated = true;
  Serial.printf("BURST %lu s\n", duration_ms / 1000UL);
}

float readMoisture() {
  delay(400);                       // let the probe settle
  long sum = 0;
  for (int i = 0; i < 16; i++) {
    sum += analogRead(PIN_SOIL);
    delay(10);
  }

  float raw = sum / 16.0;
  return constrain((ADC_DRY - raw) * 100.0 / (ADC_DRY - ADC_WET), 0.0, 100.0);
}

void setup() {
  Serial.begin(115200);

  // Set the safe (OFF) level before pinMode to avoid a click at boot.
  digitalWrite(PIN_RELAY, RELAY_ACTIVE_LOW ? HIGH : LOW);
  pinMode(PIN_RELAY, OUTPUT);

  Serial.println("standalone irrigation: sensor + relay, no WiFi");
}

void loop() {
  // Safety runs every loop, independent of the sampling interval.
  if (relayOn &&
      (millis() - burstStart >= MAX_BURST_MS || millis() >= burstEnd)) {
    writeRelay(false);
    Serial.println("burst OFF");
  }

  // Serial demo override: 'o' = force ON, 'f' = force OFF.
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'o') startBurst(BURST_MS);
    if (c == 'f') writeRelay(false);
  }

  static unsigned long nextSample = 0;
  if (millis() < nextSample) return;
  nextSample = millis() + SAMPLE_MS;

  float sm = readMoisture();

  if (!relayOn &&
      sm < DRY_THRESHOLD &&
      sm >= MIN_SAFE_MOISTURE && sm <= MAX_SAFE_MOISTURE &&
      gapElapsed()) {
    startBurst(BURST_MS);
  }

  Serial.printf("moisture=%.1f%% relay=%d gap=%s\n",
                sm, relayOn ? 1 : 0, gapElapsed() ? "ok" : "wait");
}
