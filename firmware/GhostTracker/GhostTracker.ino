// ============================================================================
// GhostTracker MVP - Heltec Wireless Tracker (ESP32-S3 + SX1262 + UC6580 + ST7735)
// Control por BLE (Nordic UART) + USB Serial. UI en TFT + botón USER.
// Ver docs/PROTOCOL.md. Uso sobre equipo/red propios. Ver docs/LEGAL.md.
// ============================================================================
#include "gt.h"
#include <BLE.h>

static BLEStream bleSerial;
static String bleLine, serLine;

// ---- salida unificada ----
void emit(const String& s) {
  Serial.println(s);
  if (g_bleConnected) { bleSerial.print(s); bleSerial.print("\n"); }
  disp_log(s);
}
void emitf(const char* fmt, ...) {
  char buf[320]; va_list ap; va_start(ap, fmt);
  vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
  emit(String(buf));
}

static void powerCyclePeripherals() {
  pinMode(PIN_VEXT, OUTPUT);
  digitalWrite(PIN_VEXT, LOW);  delay(120);
  digitalWrite(PIN_VEXT, HIGH); delay(80);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_USER_SW, INPUT_PULLUP);
  powerCyclePeripherals();
  pinMode(PIN_GNSS_RST, OUTPUT);
  digitalWrite(PIN_GNSS_RST, LOW);  delay(50);
  digitalWrite(PIN_GNSS_RST, HIGH); delay(50);

  disp_init();

  modules_init();      // WiFi PRIMERO (coexistencia WiFi/BLE: orden importa)

  // OJO: no escribir BLE ni hacer trabajo pesado dentro de estos callbacks
  // (corren en el contexto de la pila BLE). Solo setear flags; el log va por el loop.
  bleSerial.onConnect([](const BLEConnInfo&) { g_bleConnected = true; });
  bleSerial.onDisconnect([](const BLEConnInfo&, uint8_t) { g_bleConnected = false; });
  bleSerial.begin("GhostTracker");

  Serial.println("\n[GhostTracker] listo. BLE=GhostTracker (NUS). 'help' por serial/BLE.");
}

static void handleLine(String& buf, int c) {
  if (c == '\n' || c == '\r') { if (buf.length()) { cmd_dispatch(buf); buf = ""; } }
  else if (c >= 0 && buf.length() < 200) buf += (char)c;
}

static void handleButton() {
  static bool prev = HIGH; static uint32_t tDown = 0;
  bool now = digitalRead(PIN_USER_SW);
  if (prev == HIGH && now == LOW) { tDown = millis(); }          // press
  if (prev == LOW && now == HIGH) {                               // release
    uint32_t dur = millis() - tDown;
    if (dur > 40) { if (dur >= 600) disp_menu_select(); else disp_menu_next(); }
  }
  prev = now;
}

void loop() {
  // detectar transicion de conexion BLE desde contexto seguro (no en el callback)
  static bool bleWas = false;
  if (g_bleConnected != bleWas) {
    bleWas = g_bleConnected;
    if (g_bleConnected) { delay(60); emit("EVT|ble.connected"); }  // tras suscripcion del cliente
    else                  Serial.println("EVT|ble.disconnected");
  }
  while (bleSerial.available()) handleLine(bleLine, bleSerial.read());
  while (Serial.available())   handleLine(serLine, Serial.read());
  handleButton();
  modules_tick();
  disp_tick();
  // heartbeat LED tenue
  static uint32_t t = 0; if (millis() - t > 1000) { t = millis(); digitalWrite(PIN_LED, !digitalRead(PIN_LED)); }
  delay(2);
}
