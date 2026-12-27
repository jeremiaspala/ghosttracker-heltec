// LoRa PING mínimo entre dos Heltec Wireless Tracker.
// Mismo sketch en las DOS placas. Apretás USER en una -> hace ping y muestra los ms.
// La otra responde PONG automáticamente. Ambas en 915 MHz.
//
// FQBN: esp32:esp32:heltec_wireless_tracker   (arduino-cli)
// Requiere: RadioLib + los HT_st7735.{h,cpp}/fonts en esta carpeta.

#include <RadioLib.h>
#include "HT_st7735.h"

// --- Pines Heltec Wireless Tracker ---
#define LORA_NSS   8
#define LORA_SCK   9
#define LORA_MOSI  10
#define LORA_MISO  11
#define LORA_RST   12
#define LORA_BUSY  13
#define LORA_DIO1  14
#define PIN_VEXT   3     // alimenta TFT (y GNSS)
#define PIN_TFT_BL 21    // backlight (HIGH=on)
#define USER_SW    0     // botón USER (activo en bajo)
#define LORA_FREQ  915.0 // MHz

SPIClass loraSPI(FSPI);
SX1262   radio = new Module(LORA_NSS, LORA_DIO1, LORA_RST, LORA_BUSY, loraSPI);
HT_st7735 tft;

volatile bool rxFlag = false;
void IRAM_ATTR onDio() { rxFlag = true; }

void show(const char* big, const char* small, uint16_t color) {
  tft.st7735_fill_rectangle(0, 0, 160, 80, ST7735_BLACK);
  tft.st7735_write_str(6, 6,  "LoRa PING", Font_11x18, ST7735_CYAN,  ST7735_BLACK);
  tft.st7735_write_str(6, 34, big,         Font_11x18, color,        ST7735_BLACK);
  if (small) tft.st7735_write_str(6, 60, small, Font_7x10, ST7735_WHITE, ST7735_BLACK);
}

void setup() {
  Serial.begin(115200);

  // Power-cycle de Vext: sin esto la TFT no prende tras el flash (USB nativo S3).
  pinMode(PIN_VEXT, OUTPUT);
  digitalWrite(PIN_VEXT, LOW);  delay(120);
  digitalWrite(PIN_VEXT, HIGH); delay(50);
  pinMode(PIN_TFT_BL, OUTPUT);  digitalWrite(PIN_TFT_BL, HIGH);
  pinMode(USER_SW, INPUT_PULLUP);

  tft.st7735_init();
  show("init...", "", ST7735_YELLOW);

  loraSPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
  ConfigLoRa_t cfg;                          // RadioLib de Heltec usa struct de config
  cfg.frequency       = (uint32_t)(LORA_FREQ * 1000000UL);
  cfg.bandwidth       = 125000;
  cfg.spreadingFactor = 9;
  cfg.codingRate      = 7;
  int st = radio.begin(cfg);
  if (st != RADIOLIB_ERR_NONE) {
    show("LoRa ERR", String(st).c_str(), ST7735_RED);
    while (true) delay(1000);
  }
  radio.setDio2AsRfSwitch(true);
  radio.setDio1Action(onDio);
  radio.startReceive();
  show("listo", "USER = ping", ST7735_GREEN);
  Serial.println("LoRa ping listo. USER = ping.");
}

void loop() {
  static uint32_t lastPress = 0;

  // --- Botón USER: mandar PING y medir RTT ---
  if (digitalRead(USER_SW) == LOW && millis() - lastPress > 400) {
    lastPress = millis();
    show("ping...", "", ST7735_YELLOW);

    uint32_t t0 = millis();
    radio.transmit("PING");                 // TX bloqueante
    rxFlag = false;
    radio.startReceive();                   // a escuchar el PONG

    bool  got  = false;
    float rssi = 0;
    while (millis() - t0 < 1500) {          // timeout 1.5 s
      if (rxFlag) {
        rxFlag = false;
        String in;
        if (radio.readData(in) == RADIOLIB_ERR_NONE && in.indexOf("PONG") >= 0) {
          got = true; rssi = radio.getRSSI(); break;
        }
        radio.startReceive();
      }
    }

    uint32_t rtt = millis() - t0;
    if (got) {
      char b[20], r[24];
      snprintf(b, sizeof b, "%lu ms", (unsigned long)rtt);
      snprintf(r, sizeof r, "RSSI %.0f dBm", rssi);
      show(b, r, ST7735_GREEN);
      Serial.printf("ping rtt=%lums rssi=%.1f\n", (unsigned long)rtt, rssi);
    } else {
      show("sin resp.", "no hay 2do nodo?", ST7735_RED);
      Serial.println("ping timeout");
    }
    radio.startReceive();
    return;
  }

  // --- Auto-pong: responder un PING entrante ---
  if (rxFlag) {
    rxFlag = false;
    String in;
    if (radio.readData(in) == RADIOLIB_ERR_NONE && in.indexOf("PING") >= 0) {
      radio.transmit("PONG");
      show("PONG ->", in.c_str(), ST7735_MAGENTA);
    }
    radio.startReceive();
  }
}
