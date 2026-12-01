/*
 * Serial motor control test — no WiFi, no sensor, no server.
 *
 * Type commands in the Serial Monitor (115200 baud) to switch the motor on/off.
 * Use this to prove the relay + pump wiring works by itself.
 *
 * Wiring
 *   Relay IN  -> GPIO26
 *   Relay VCC -> 5V
 *   Relay GND -> ESP32 GND
 *   Pump: supply + -> relay COM, relay NO -> pump +, pump - -> supply -
 *
 * Most relay modules are ACTIVE-LOW: IN LOW = relay ON.
 * Set ACTIVE_LOW = false if your module is active-high.
 *
 * Commands (type and press Enter)
 *   on   / o / 1     switch motor ON
 *   off  / f / 0     switch motor OFF
 *   t                toggle
 *   s                show status
 *   limit 10         auto-off after 10 s (0 = no limit)
 *   help / h         list commands
 */

const int PIN_MOTOR = 26;
const bool ACTIVE_LOW = true;   // false for an active-high relay

// Safety: cut the motor after this long, even if you forget to type "off".
// 0 disables the limit. Change with: limit 30
unsigned long limitMs = 20000;

bool motorOn = false;
unsigned long onSince = 0;

void setMotor(bool on) {
  digitalWrite(PIN_MOTOR, (ACTIVE_LOW ? !on : on) ? HIGH : LOW);
  if (on && !motorOn) onSince = millis();
  motorOn = on;
}

void printStatus() {
  unsigned long runS = motorOn ? (millis() - onSince) / 1000UL : 0;
  Serial.printf("motor=%s  pin=%d  run=%lus  limit=%lus\n",
                motorOn ? "ON" : "OFF", PIN_MOTOR, runS, limitMs / 1000UL);
}

void printHelp() {
  Serial.println();
  Serial.println("Commands:");
  Serial.println("  on | o | 1     motor ON");
  Serial.println("  off | f | 0    motor OFF");
  Serial.println("  t              toggle");
  Serial.println("  s              status");
  Serial.println("  limit 10       auto-off after 10 s (0 = no limit)");
  Serial.println("  help | h       this list");
  Serial.println();
}

void handleCommand(String cmd) {
  cmd.trim();
  cmd.toLowerCase();
  if (cmd.length() == 0) return;

  if (cmd == "on" || cmd == "o" || cmd == "1") {
    setMotor(true);
    Serial.println("-> motor ON");
    printStatus();
  } else if (cmd == "off" || cmd == "f" || cmd == "0") {
    setMotor(false);
    Serial.println("-> motor OFF");
    printStatus();
  } else if (cmd == "t" || cmd == "toggle") {
    setMotor(!motorOn);
    Serial.printf("-> toggle: motor %s\n", motorOn ? "ON" : "OFF");
    printStatus();
  } else if (cmd == "s" || cmd == "status") {
    printStatus();
  } else if (cmd == "help" || cmd == "h" || cmd == "?") {
    printHelp();
  } else if (cmd.startsWith("limit")) {
    long s = cmd.substring(5).toInt();
    if (s < 0) s = 0;
    limitMs = (unsigned long)s * 1000UL;
    Serial.printf("-> limit = %ld s%s\n", s, s == 0 ? " (no auto-off)" : "");
  } else {
    Serial.printf("? unknown command \"%s\" (type help)\n", cmd.c_str());
  }
}

void setup() {
  Serial.begin(115200);

  // Set the safe (OFF) level before pinMode so the relay does not click at boot.
  digitalWrite(PIN_MOTOR, (ACTIVE_LOW ? HIGH : LOW));
  pinMode(PIN_MOTOR, OUTPUT);
  motorOn = false;

  delay(300);
  Serial.println();
  Serial.println("=== serial motor test ===");
  Serial.printf("pin=%d  relay=%s  limit=%lus\n",
                PIN_MOTOR, ACTIVE_LOW ? "active-LOW" : "active-HIGH",
                limitMs / 1000UL);
  printHelp();
  printStatus();
}

void loop() {
  // Auto-off safety.
  if (motorOn && limitMs > 0 && millis() - onSince >= limitMs) {
    setMotor(false);
    Serial.println("-> auto-off (limit reached)");
    printStatus();
  }

  // Read a line, but also fire a bare single-letter command if nothing follows
  // within 120 ms (so it works with "No line ending" too).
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
      if (buf.length() > 32) buf = buf.substring(buf.length() - 32);
    }
  }

  if (buf.length() > 0 && millis() - lastChar > 120) {
    handleCommand(buf);
    buf = "";
  }
}
