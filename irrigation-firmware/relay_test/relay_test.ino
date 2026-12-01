/*
 * Relay TEST — proves whether GPIO26 can actually switch the relay.
 *
 * On boot it runs 5 clicks: 1 s ON / 1 s OFF, then it parks the relay OFF and
 * waits for your serial commands. Watch the relay module while it runs:
 *
 *   red LED ON  + click  -> coil energised
 *   red LED OFF         -> coil released
 *
 * Serial output tells you the voltage the IN pin MUST have at that moment, so
 * you can compare it with a multimeter (IN vs GND).
 *
 * Wiring
 *   Relay IN  -> GPIO26
 *   Relay VCC -> 5V (or 3V3 if the module is 3.3 V compatible)
 *   Relay GND -> ESP32 GND    <-- must be the same ground
 *
 * Commands (115200, type + Enter)
 *   o / on       relay ON
 *   f / off      relay OFF
 *   t            toggle
 *   s            status
 *   p            flip polarity (active-LOW <-> active-HIGH)
 *   a            run the 5-click test again
 *   h / help     this list
 */

const int PIN_RELAY = 26;
bool activeLow = true;        // set false (or press 'p') for an active-high module

const unsigned long STEP_MS  = 1000;   // 1 s on, 1 s off
const int  TEST_CLICKS       = 5;      // 5 on/off pairs

bool relayOn = false;

// --- test state machine -----------------------------------------------------
bool testing = false;
int  stepIndex = 0;              // counts half-steps: on, off, on, off ...
unsigned long stepStart = 0;

void drive(bool on) {
  digitalWrite(PIN_RELAY, (activeLow ? !on : on) ? HIGH : LOW);
  relayOn = on;
}

float expectedVolts(bool on) {
  return ((activeLow ? !on : on) ? 3.3f : 0.0f);
}

void printStatus() {
  Serial.printf("relay=%s  pin=%d  mode=%s  IN=%.1fV  test=%s\n",
                relayOn ? "ON" : "OFF", PIN_RELAY,
                activeLow ? "active-LOW" : "active-HIGH",
                (double)expectedVolts(relayOn),
                testing ? "running" : "idle");
}

void printHelp() {
  Serial.println("commands: o=ON  f=OFF  t=toggle  s=status  p=polarity  a=run test  h=help");
}

void startTest() {
  testing = true;
  stepIndex = 0;
  drive(true);
  stepStart = millis();
  Serial.printf("test %d/%d: relay ON   (red LED should light, IN = %.1fV)\n",
                1, TEST_CLICKS, (double)expectedVolts(true));
}

// --- serial -----------------------------------------------------------------
void handleCommand(String cmd) {
  cmd.trim();
  cmd.toLowerCase();
  if (cmd.length() == 0) return;

  if (cmd == "o" || cmd == "on" || cmd == "1") {
    testing = false; drive(true);  Serial.println("-> relay ON");
  } else if (cmd == "f" || cmd == "off" || cmd == "0") {
    testing = false; drive(false); Serial.println("-> relay OFF");
  } else if (cmd == "t" || cmd == "toggle") {
    testing = false; drive(!relayOn);
    Serial.printf("-> toggled %s\n", relayOn ? "ON" : "OFF");
  } else if (cmd == "p" || cmd == "polarity") {
    activeLow = !activeLow;
    drive(relayOn);   // re-apply the same logical state with the new level
    Serial.printf("-> polarity now %s\n", activeLow ? "active-LOW" : "active-HIGH");
  } else if (cmd == "a" || cmd == "test") {
    startTest();
  } else if (cmd == "h" || cmd == "help" || cmd == "?") {
    printHelp();
  } else if (cmd != "s" && cmd != "status") {
    Serial.printf("? unknown \"%s\"\n", cmd.c_str());
  }
  printStatus();
}

void setup() {
  Serial.begin(115200);

  digitalWrite(PIN_RELAY, activeLow ? HIGH : LOW);   // safe OFF level first
  pinMode(PIN_RELAY, OUTPUT);

  delay(300);
  Serial.println();
  Serial.println("=== relay test ===");
  Serial.println("watch the red LED: ON 1s / OFF 1s, five times");
  printHelp();
  printStatus();

  startTest();
}

void loop() {
  // Advance the 5-click test.
  if (testing) {
    if (millis() - stepStart >= STEP_MS) {
      stepStart = millis();
      if (relayOn) {
        drive(false);
        Serial.printf("test %d/%d: relay OFF  (red LED should go out, IN = %.1fV)\n",
                      (stepIndex / 2) + 1, TEST_CLICKS, (double)expectedVolts(false));
      } else {
        stepIndex++;
        if (stepIndex / 2 >= TEST_CLICKS) {
          testing = false;
          Serial.println("test done - relay parked OFF");
          printStatus();
        } else {
          drive(true);
          Serial.printf("test %d/%d: relay ON   (red LED should light, IN = %.1fV)\n",
                        (stepIndex / 2) + 1, TEST_CLICKS, (double)expectedVolts(true));
        }
      }
    }
  }

  // Serial input, line based, with a bare-single-letter fallback.
  static String buf = "";
  static unsigned long lastChar = 0;

  while (Serial.available()) {
    char c = Serial.read();
    lastChar = millis();
    if (c == '\r') continue;
    if (c == '\n') {
      handleCommand(buf);
      buf = "";
    } else if (c >= 32) {
      buf += c;
      if (buf.length() > 24) buf = buf.substring(buf.length() - 24);
    }
  }

  if (buf.length() == 1 && millis() - lastChar > 150) {
    handleCommand(buf);
    buf = "";
  }
}
