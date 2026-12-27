// ============================================================================
// 00 - Base + barrido de polaridad Vext/Backlight.
// Sin display driver. Objetivos:
//   - Confirmar MCU vivo: LED18 parpadea de fondo (toggle cada ~150ms).
//   - Encontrar la polaridad correcta: barre las 4 combinaciones Vext(3)/BL(21),
//     2s cada una, narrando por serial. El usuario mira CUÁNDO se enciende el
//     backlight de la TFT y lo reporta.
// ============================================================================

#define PIN_LED  18   // LED onboard (indicador MCU vivo)
#define PIN_BL   21   // backlight TFT
#define PIN_VEXT 3    // power riel periféricos

struct Combo { int vext; int bl; const char* name; };
Combo combos[] = {
  { HIGH, HIGH, "A: Vext=HIGH BL=HIGH" },
  { HIGH, LOW,  "B: Vext=HIGH BL=LOW " },
  { LOW,  HIGH, "C: Vext=LOW  BL=HIGH" },
  { LOW,  LOW,  "D: Vext=LOW  BL=LOW " },
};

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BL, OUTPUT);
  pinMode(PIN_VEXT, OUTPUT);
  delay(1500);  // enumeración CDC
  Serial.println("\n==== [00] BOOT OK - barrido polaridad Vext/BL ====");
  Serial.println("[00] LED18 parpadea = MCU vivo. Mira cuando prende el backlight.");
}

void loop() {
  for (int i = 0; i < 4; i++) {
    Serial.printf(">>> FASE %s  (2s) - mira el backlight ahora\n", combos[i].name);
    digitalWrite(PIN_VEXT, combos[i].vext);
    digitalWrite(PIN_BL,   combos[i].bl);
    uint32_t t0 = millis();
    bool led = false;
    while (millis() - t0 < 2000) {   // parpadeo LED de fondo
      led = !led;
      digitalWrite(PIN_LED, led);
      delay(150);
    }
  }
  Serial.println("--- ciclo completo, repite ---");
}
