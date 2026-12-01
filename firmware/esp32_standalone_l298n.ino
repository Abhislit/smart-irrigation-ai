/*
 * Standalone irrigation node — no WiFi, no server, no relay.
 * Uses a capacitive soil sensor + L298N motor driver.
 *
 * Wiring
 *   Soil VCC  -> 3V3 (direct)
 *   Soil AOUT -> GPIO34 (ADC1)
 *   Soil GND  -> ESP32 GND
 *   L298N IN1 -> GPIO26
 *   L298N IN2 -> GND (tie it, do not leave floating)
 *   L298N ENA -> jumper FITTED (full speed)
 *   L298N +12V -> 7-12 V supply +
 *   L298N GND  -> supply - AND ESP32 GND (common ground)
 *   L298N OUT1/OUT2 -> pump
 *   L298N +5V output -> not connected (power ESP32 from USB)
 *
 * L298N logic used here:
 *   IN1 HIGH, IN2 LOW -> pump ON
 *   IN1 LOW,  IN2 LOW -> pump OFF (brake)
 */

const int PIN_SOIL = 34;   // ADC1
const int PIN_IN1  = 26;   // L298N IN1 (IN2 is wired to GND)

// Calibrate for your probe: raw ADC in dry air / in a cup of water.
const float ADC_DRY = 2900.0;
const float ADC_WET = 1200.0;

const unsigned long SAMPLE_MS    = 2000;
const unsigned long BURST_MS     = 40000;          // normal watering burst
const unsigned long MAX_BURST_MS = 60000;          // hard safety ceiling
const unsigned long MIN_GAP_MS   = 45UL * 60000UL; // 45 minutes between bursts

const float DRY_THRESHOLD = 30.0;  // water when moisture drops below this
const float MIN_SAFE_MOISTURE = 5.0;
const float MAX_SAFE_MOISTURE = 95.0;

bool pumpOn = false;
bool everIrrigated = false;
unsigned long burstStart = 0;
unsigned long burstEnd = 0;
unsigned long lastIrrigation = 0;

void setPump(bool on) {
  digitalWrite(PIN_IN1, on ? HIGH : LOW);  // IN2 is held LOW in hardware
  pumpOn = on;
}

bool gapElapsed() {
  return !everIrrigated || (millis() - lastIrrigation > MIN_GAP_MS);
}

void startBurst(unsigned long duration_ms) {
  if (pumpOn || !gapElapsed()) return;
  setPump(true);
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

  // Motor OFF at boot, set before pinMode to avoid a jolt.
  digitalWrite(PIN_IN1, LOW);
  pinMode(PIN_IN1, OUTPUT);

  Serial.println("standalone irrigation: sensor + L298N, no WiFi");
}

void loop() {
  // Safety runs every loop, independent of sampling.
  if (pumpOn &&
      (millis() - burstStart >= MAX_BURST_MS || millis() >= burstEnd)) {
    setPump(false);
    Serial.println("pump OFF");
  }

  // Serial override: 'o' = force ON, 'f' = force OFF.
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'o') startBurst(BURST_MS);
    if (c == 'f') setPump(false);
  }

  static unsigned long nextSample = 0;
  if (millis() < nextSample) return;
  nextSample = millis() + SAMPLE_MS;

  float sm = readMoisture();

  if (!pumpOn &&
      sm < DRY_THRESHOLD &&
      sm >= MIN_SAFE_MOISTURE && sm <= MAX_SAFE_MOISTURE &&
      gapElapsed()) {
    startBurst(BURST_MS);
  }

  Serial.printf("moisture=%.1f%% pump=%d gap=%s\n",
                sm, pumpOn ? 1 : 0, gapElapsed() ? "ok" : "wait");
}
