/*
 * Pump ALWAYS-ON test — no WiFi, no sensor, no server.
 *
 * The pump switches ON at boot and stays ON, so you can confirm the relay
 * coil, the COM/NO contact and the pump supply all work independently of
 * any sensor logic.
 *
 * Wiring
 *   Relay IN  -> GPIO26
 *   Relay VCC -> 5V
 *   Relay GND -> ESP32 GND   (must share GND with the ESP32!)
 *   Pump: supply + -> relay COM, relay NO -> pump +, pump - -> supply -
 *
 * Most relay modules are ACTIVE-LOW: IN LOW = relay ON.
 * Set ACTIVE_LOW = false if your module is active-high.
 *
 * Serial override (115200, type + Enter)
 *   o  / on      pump ON
 *   f  / off     pump OFF
 *   t            toggle
 *   s            status
 *
 * NOTE: if the pump runs off the same 5V/12V supply as the ESP32, a sagging
 * rail can drop the USB connection. Power the pump from its own supply.
 */

const int PIN_PUMP = 26;
const bool ACTIVE_LOW = true;   // false for an active-high relay

bool pumpOn = false;

void setPump(bool on) {
  digitalWrite(PIN_PUMP, (ACTIVE_LOW ? !on : on) ? HIGH : LOW);
  pumpOn = on;
}

void printStatus() {
  Serial.printf("pump=%s  pin=%d  relay=%s\n",
                pumpOn ? "ON" : "OFF", PIN_PUMP,
                ACTIVE_LOW ? "active-LOW" : "active-HIGH");
}

void setup() {
  Serial.begin(115200);

  // Drive the OFF level first, set the pin, then switch ON — avoids a
  // glitch on the relay contact during pinMode.
  digitalWrite(PIN_PUMP, (ACTIVE_LOW ? HIGH : LOW));
  pinMode(PIN_PUMP, OUTPUT);

  delay(300);
  Serial.println();
  Serial.println("=== pump ALWAYS-ON test ===");

  setPump(true);
  Serial.println("-> pump ON (stays on until you type 'f')");
  printStatus();
}

void loop() {
  static String buf = "";
  static unsigned long lastChar = 0;

  while (Serial.available()) {
    char c = Serial.read();
    lastChar = millis();
    if (c == '\r') continue;
    if (c == '\n') {
      buf.trim();
      buf.toLowerCase();
      if (buf == "o" || buf == "on" || buf == "1") {
        setPump(true);
        Serial.println("-> pump ON");
      } else if (buf == "f" || buf == "off" || buf == "0") {
        setPump(false);
        Serial.println("-> pump OFF");
      } else if (buf == "t" || buf == "toggle") {
        setPump(!pumpOn);
        Serial.println(pumpOn ? "-> toggled ON" : "-> toggled OFF");
      } else if (buf == "s" || buf == "status") {
        printStatus();
      } else if (buf.length() > 0) {
        Serial.println("? use: o | f | t | s");
      }
      printStatus();
      buf = "";
    } else if (c >= 32) {
      buf += c;
      if (buf.length() > 16) buf = buf.substring(buf.length() - 16);
    }
  }

  // Bare single letter with no Enter (for "No line ending" monitors).
  if (buf.length() == 1 && millis() - lastChar > 150) {
    char c = buf[0];
    if (c == 'o') setPump(true);
    if (c == 'f') setPump(false);
    if (c == 't') setPump(!pumpOn);
    if (c == 's') { printStatus(); buf = ""; return; }
    if (c == 'o' || c == 'f' || c == 't') { printStatus(); buf = ""; }
  }
}
