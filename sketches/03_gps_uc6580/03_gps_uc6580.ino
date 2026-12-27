// ============================================================================
// 03 - GPS UC6580 + TFT. Valida GNSS y lo muestra en pantalla.
// MCU lee NMEA en GPIO33 (RX), TX=34, 115200 (confirmado por código Heltec).
// Vext(3) power-cycle al arranque (fix del replug). RST GNSS=35 pulso LOW.
// Sin fix (bajo techo) igual deben verse sentencias NMEA y nº de satélites.
// ============================================================================
#include "HT_st7735.h"
#include "Arduino.h"

#define PIN_LED       18
#define PIN_VEXT      3
#define PIN_GNSS_TX   33   // módulo TX -> MCU RX
#define PIN_GNSS_RX   34   // módulo RX <- MCU TX
#define PIN_GNSS_RST  35
#define GNSS_BAUD     115200

HT_st7735 tft;
HardwareSerial GPS(1);  // UART1

uint32_t nmeaLines = 0, lastGGA = 0;
int fixQual = 0, numSats = 0;
char latStr[16] = "---", lonStr[16] = "---", utcStr[12] = "--:--:--";
char lineBuf[120]; int lineLen = 0;

void powerCyclePeripherals() {
  pinMode(PIN_VEXT, OUTPUT);
  digitalWrite(PIN_VEXT, LOW);   delay(120);   // corta riel
  digitalWrite(PIN_VEXT, HIGH);  delay(80);    // reenergiza
}

void field(const char* s, int idx, char* out, int outsz) {
  int f = 0, j = 0; out[0] = 0;
  for (int i = 0; s[i]; i++) {
    if (s[i] == ',') { f++; if (f > idx) break; continue; }
    if (f == idx && j < outsz - 1) out[j++] = s[i];
  }
  out[j] = 0;
}

void parseNMEA(const char* s) {
  nmeaLines++;
  if (strstr(s, "GGA")) {
    char q[8], sat[8], t[16];
    field(s, 6, q, sizeof q);  fixQual = atoi(q);
    field(s, 7, sat, sizeof sat); numSats = atoi(sat);
    field(s, 1, t, sizeof t);
    if (strlen(t) >= 6) snprintf(utcStr, sizeof utcStr, "%c%c:%c%c:%c%c",
                                 t[0],t[1],t[2],t[3],t[4],t[5]);
    char la[16], laH[4], lo[16], loH[4];
    field(s, 2, la, sizeof la); field(s, 3, laH, sizeof laH);
    field(s, 4, lo, sizeof lo); field(s, 5, loH, sizeof loH);
    if (strlen(la) > 2) snprintf(latStr, sizeof latStr, "%.7s%s", la, laH);
    if (strlen(lo) > 2) snprintf(lonStr, sizeof lonStr, "%.8s%s", lo, loH);
    lastGGA = millis();
  }
}

void drawScreen() {
  tft.st7735_fill_screen(ST7735_BLACK);
  tft.st7735_write_str(2, 0,  "GPS UC6580", Font_11x18, ST7735_CYAN, ST7735_BLACK);
  char l[40];
  uint16_t fc = fixQual > 0 ? ST7735_GREEN : ST7735_RED;
  snprintf(l, sizeof l, "Fix:%d Sat:%d", fixQual, numSats);
  tft.st7735_write_str(2, 20, l, Font_7x10, fc, ST7735_BLACK);
  snprintf(l, sizeof l, "NMEA:%lu", (unsigned long)nmeaLines);
  tft.st7735_write_str(2, 32, l, Font_7x10,
                       nmeaLines ? ST7735_GREEN : ST7735_RED, ST7735_BLACK);
  tft.st7735_write_str(2, 44, utcStr, Font_7x10, ST7735_WHITE, ST7735_BLACK);
  tft.st7735_write_str(2, 56, latStr, Font_7x10, ST7735_YELLOW, ST7735_BLACK);
  tft.st7735_write_str(2, 68, lonStr, Font_7x10, ST7735_YELLOW, ST7735_BLACK);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  powerCyclePeripherals();
  pinMode(PIN_GNSS_RST, OUTPUT);
  digitalWrite(PIN_GNSS_RST, LOW);  delay(50);
  digitalWrite(PIN_GNSS_RST, HIGH); delay(50);
  tft.st7735_init();
  tft.st7735_fill_screen(ST7735_BLACK);
  tft.st7735_write_str(2, 0, "GPS init...", Font_11x18, ST7735_WHITE, ST7735_BLACK);
  GPS.begin(GNSS_BAUD, SERIAL_8N1, PIN_GNSS_TX, PIN_GNSS_RX);  // rx=33, tx=34
  Serial.println("\n[03] GPS UC6580 @115200 rx=33 tx=34");
}

uint32_t lastDraw = 0, lastBlink = 0;
void loop() {
  while (GPS.available()) {
    char c = GPS.read();
    if (c == '\n' || c == '\r') {
      if (lineLen > 5) { lineBuf[lineLen] = 0; Serial.println(lineBuf); parseNMEA(lineBuf); }
      lineLen = 0;
    } else if (lineLen < (int)sizeof(lineBuf) - 1) {
      lineBuf[lineLen++] = c;
    }
  }
  if (millis() - lastDraw > 1000) { lastDraw = millis(); drawScreen(); }
  if (millis() - lastBlink > 250) { lastBlink = millis(); digitalWrite(PIN_LED, !digitalRead(PIN_LED)); }
}
