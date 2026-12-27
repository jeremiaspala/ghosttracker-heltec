// ============================================================================
// 02 - TFT con la librería OFICIAL de Heltec (HT_st7735), init probado.
// Pines por defecto de la lib = CS38/REST39/DC40/SCLK41/MOSI42, LED_K=21, VTFT=3.
// Si ESTO no enciende, el problema es hardware/revisión, no el driver.
// LED18 parpadea de fondo = MCU vivo.
// ============================================================================
#include "HT_st7735.h"
#include "Arduino.h"

#define PIN_LED 18
HT_st7735 st7735;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  delay(1200);
  Serial.println("\n[02] init HT_st7735 (driver oficial Heltec)...");
  st7735.st7735_init();
  Serial.println("[02] init done. Pintando ROJO.");
  st7735.st7735_fill_screen(ST7735_RED);
}

void loop() {
  static int i = 0;
  const uint16_t cols[] = {ST7735_RED, ST7735_GREEN, ST7735_BLUE, ST7735_WHITE};
  const char*    nom[]  = {"ROJO","VERDE","AZUL","BLANCO"};
  st7735.st7735_fill_screen(cols[i % 4]);
  st7735.st7735_write_str(2, 2, nom[i % 4], Font_11x18, ST7735_BLACK, cols[i % 4]);
  Serial.printf("[02] pantalla=%s\n", nom[i % 4]);
  i++;
  // parpadeo LED como señal MCU-vivo durante el segundo de espera
  for (int k = 0; k < 4; k++) { digitalWrite(PIN_LED, k & 1); delay(250); }
}
