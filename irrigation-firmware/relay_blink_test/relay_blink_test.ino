/*
 * Relay / pump BLINK diagnostic.
 *
 * A relay that is wired correctly will click and the pump will pulse:
 *   ON 3 s -> OFF 3 s -> repeat
 *
 * Watch the pump for a few cycles and read the serial output:
 *   - pump pulses with the messages  -> relay and contact are fine
 *   - pump runs non-stop             -> pump is on NC, or IN is not in GPIO26,
 *                                       or the relay is stuck / not powered
 *   - pump is non-stop ON and stops on the "OFF" line -> polarity inverted
 *
 * Serial commands (115200)
 *   x   stop blinking, hold current state
 *   o   pump ON manually
 *   f   pump OFF manually
 *   b   restart blinking
 *   p   flip polarity (active-LOW <-> active-HIGH), saved only in RAM
 *   s   status
 */

const int PIN_PUMP = 26;
bool activeLow = true;         // set false, or press 'p', for an active-high relay

const unsigned long ON_MS  = 3000;
const unsigned long OFF_MS = 3000;

bool pumpOn = false;
bool blinking = true;
unsigned long phaseStart = 0;

void drive(bool on) {
  digitalWrite(PIN_PUMP, (activeLow ? !on : on) ? HIGH : LOW);
  pumpOn = on;
}

void printStatus() {
  Serial.printf("pump=%s  pin=%d  relay=%s  blinking=%s\n",
                pumpOn ? "ON" : "OFF", PIN_PUMP,
                activeLow ? "active-LOW" : "active-HIGH",
                blinking ? "yes" : "no");
}

void startPhase(bool on) {
  drive(on);
  phaseStart = millis();
  // The level the IN pin must show right now (measure IN vs GND):
  float inLevel = (activeLow ? !on : on) ? 3.3f : 0.0f;
  Serial.printf("-> pump %s for %lus   [IN pin = %.1fV]\n", on ? "ON" : "OFF",
                (on ? ON_MS : OFF_MS) / 1000UL, (double)inLevel);
}

void setup() {
  Serial.begin(115200);

  digitalWrite(PIN_PUMP, activeLow ? HIGH : LOW);   // OFF level first
  pinMode(PIN_PUMP, OUTPUT);

  delay(300);
  Serial.println();
  Serial.println("=== relay blink diagnostic ===");
  Serial.println("watch the pump: it should pulse ON 3 s, OFF 3 s");
  printStatus();

  blinking = true;
  startPhase(true);
}

void loop() {
  // Blink state machine.
  if (blinking) {
    unsigned long span = pumpOn ? ON_MS : OFF_MS;
    if (millis() - phaseStart >= span) {
      startPhase(!pumpOn);
    }
  }

  // Serial commands.
  static String buf = "";
  static unsigned long lastChar = 0;

  while (Serial.available()) {
    char c = Serial.read();
    lastChar = millis();
    if (c == '\r') continue;
    if (c == '\n') {
      buf.trim();
      buf.toLowerCase();
      if (buf == "x" || buf == "stop") {
        blinking = false;
        Serial.println("-> blinking stopped");
      } else if (buf == "b" || buf == "blink") {
        blinking = true;
        startPhase(true);
      } else if (buf == "o" || buf == "on" || buf == "1") {
        blinking = false; drive(true);  Serial.println("-> pump ON");
      } else if (buf == "f" || buf == "off" || buf == "0") {
        blinking = false; drive(false); Serial.println("-> pump OFF");
      } else if (buf == "p" || buf == "polarity") {
        activeLow = !activeLow;
        Serial.printf("-> polarity now %s\n", activeLow ? "active-LOW" : "active-HIGH");
        drive(pumpOn);   // re-apply with the new polarity
      } else if (buf == "s" || buf == "status") {
        // just print status
      } else if (buf.length() > 0) {
        Serial.println("? use: b | x | o | f | p | s");
      }
      printStatus();
      buf = "";
    } else if (c >= 32) {
      buf += c;
      if (buf.length() > 16) buf = buf.substring(buf.length() - 16);
    }
  }

  // Bare single letter, no Enter.
  if (buf.length() == 1 && millis() - lastChar > 150) {
    char c = buf[0];
    if (c == 'x') { blinking = false; Serial.println("-> blinking stopped"); }
    if (c == 'b') { blinking = true; startPhase(true); }
    if (c == 'o') { blinking = false; drive(true);  Serial.println("-> pump ON"); }
    if (c == 'f') { blinking = false; drive(false); Serial.println("-> pump OFF"); }
    if (c == 'p') { activeLow = !activeLow; drive(pumpOn);
                    Serial.printf("-> polarity now %s\n", activeLow ? "active-LOW" : "active-HIGH"); }
    if (c == 's') { printStatus(); buf = ""; return; }
    if (c == 'x' || c == 'b' || c == 'o' || c == 'f' || c == 'p') { printStatus(); buf = ""; }
  }
}
