// ============================================================================
// 01 - Validación TFT ST7735 160x80 - Heltec Wireless Tracker V1.1/V1.2
// ESP32-S3FN8 (USB nativo). Objetivo: confirmar pines reales del display.
//
// Pines (fuente: variante oficial Espressif + repo jbjardine HTIT-Tracker-v1.2).
// El TFT usa un bus SPI PROPIO (SCLK=41, MOSI=42), separado del LoRa.
// Vext (GPIO3) alimenta el riel de periféricos (GNSS + TFT).
//
// Si la pantalla queda NEGRA o con basura, probar en este orden:
//   1) VEXT_ON_LEVEL  -> cambiar HIGH<->LOW (polaridad del MOSFET de Vext).
//   2) BL_ON_LEVEL    -> cambiar HIGH<->LOW (backlight).
//   3) INITR tag      -> INITR_MINI160x80 / _GREENTAB / _MINI160x80_PLUGIN.
//   4) tft.invertDisplay(true/false) y COLOR ORDER (BGR vs RGB).
//   5) offsets colstart/rowstart (setColRowStart abajo).
// ============================================================================

#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>

// ---- Pines TFT ----
#define PIN_VEXT   3    // power periféricos (GNSS + TFT)
#define PIN_TFT_CS   38
#define PIN_TFT_RST  39
#define PIN_TFT_DC   40
#define PIN_TFT_SCLK 41
#define PIN_TFT_MOSI 42
#define PIN_TFT_BL   21 // backlight (LED_K)

// ---- Polaridades a validar ----
#define VEXT_ON_LEVEL HIGH   // probar LOW si queda negra
#define BL_ON_LEVEL   HIGH   // probar LOW si queda negra

// Software-SPI en pines no estándar (bring-up robusto): cs, dc, mosi, sclk, rst
Adafruit_ST7735 tft = Adafruit_ST7735(PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_MOSI, PIN_TFT_SCLK, PIN_TFT_RST);

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n[TFT] Heltec Wireless Tracker - test ST7735 160x80");

  pinMode(PIN_VEXT, OUTPUT);
  digitalWrite(PIN_VEXT, VEXT_ON_LEVEL);
  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, BL_ON_LEVEL);
  delay(120);

  tft.initR(INITR_MINI160x80);   // 0.96" 160x80
  tft.invertDisplay(true);       // estos paneles suelen requerir invert
  tft.setRotation(1);            // 1 = landscape 160x80
  Serial.print("[TFT] w="); Serial.print(tft.width());
  Serial.print(" h="); Serial.println(tft.height());

  // Patrón de prueba: barras RGB + texto
  tft.fillScreen(ST77XX_BLACK);
  tft.fillRect(0,   0, 53, 80, ST77XX_RED);
  tft.fillRect(53,  0, 53, 80, ST77XX_GREEN);
  tft.fillRect(106, 0, 54, 80, ST77XX_BLUE);
  delay(900);

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextWrap(false);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(4, 6);   tft.setTextSize(2); tft.println("TRACKER");
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(4, 30);  tft.setTextSize(1); tft.println("ST7735 160x80 OK");
  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(4, 44);  tft.println("Vext=3 BL=21");
  tft.setCursor(4, 56);  tft.println("CS38 DC40 RST39");
  tft.setCursor(4, 68);  tft.println("SCLK41 MOSI42");
  // Marco para ver bordes/offset
  tft.drawRect(0, 0, 160, 80, ST77XX_WHITE);
}

void loop() {
  static uint32_t t = 0;
  if (millis() - t > 1000) {
    t = millis();
    Serial.println("[TFT] vivo");
  }
}
