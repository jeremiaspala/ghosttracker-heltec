// 05 - LoRa SX1262 (valida radio LoRa). Bus SPI propio 9/10/11. Antena conectada.
// Init + lectura de RSSI ambiente. NO transmite (solo valida chip/SPI).
#include <RadioLib.h>
#include <SPI.h>
#define PIN_LED 18
#define LORA_NSS 8
#define LORA_SCK 9
#define LORA_MOSI 10
#define LORA_MISO 11
#define LORA_RST 12
#define LORA_BUSY 13
#define LORA_DIO1 14

SPIClass loraSPI(FSPI);
SX1262 radio = new Module(LORA_NSS, LORA_DIO1, LORA_RST, LORA_BUSY, loraSPI);

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  delay(1200);
  Serial.println("\n[05] LoRa SX1262 init...");
  loraSPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
  ConfigLoRa_t cfg;            // RadioLib 8.x: config por struct
  cfg.frequency = RADIOLIB_UNIT_MEGA(915);
  cfg.bandwidth = RADIOLIB_UNIT_KILO(125);
  cfg.spreadingFactor = 9;
  cfg.codingRate = 7;
  int st = radio.begin(cfg);
  Serial.printf("[05] begin(915MHz) = %d (%s)\n", st, st == RADIOLIB_ERR_NONE ? "OK" : "ERROR");
  if (st != RADIOLIB_ERR_NONE) {
    Serial.println("[05] FALLO init (revisar SPI/pines). Detengo.");
    return;
  }
  radio.setDio2AsRfSwitch(true);
  Serial.println("[05] SX1262 OK. Entrando a RX continuo para medir RSSI/espectro.");
  radio.startReceive();
}

void loop() {
  static uint32_t t = 0;
  if (millis() - t > 800) {
    t = millis();
    digitalWrite(PIN_LED, !digitalRead(PIN_LED));
    float rssi = radio.getRSSI();   // RSSI del canal (ruido/actividad)
    Serial.printf("[05] RSSI canal 915MHz: %.1f dBm\n", rssi);
  }
}
