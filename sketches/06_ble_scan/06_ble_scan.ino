// 06 - BLE scan (valida radio BLE). API nueva del core esp32 4.0.0 (BLE.h).
#include <Arduino.h>
#include <BLE.h>
#define PIN_LED 18
void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  delay(1200);
  Serial.print("\n[06] BLE init... ");
  BTStatus st = BLE.begin("GhostTracker");
  Serial.println(st ? "OK" : "FALLO");
}
void loop() {
  digitalWrite(PIN_LED, HIGH);
  BLEScan scan = BLE.getScan();
  scan.setActiveScan(true);
  scan.setInterval(100);
  scan.setWindow(99);
  scan.setFilterDuplicates(true);
  BLEScan::Results res = scan.startBlocking(5000);
  digitalWrite(PIN_LED, LOW);
  Serial.printf("[06] dispositivos BLE: %d\n", res.size());
  int i = 0;
  for (const BLEAdvertisedDevice &d : res) {
    Serial.printf("  %2d| %-20s %4ddBm %s\n", i++,
      d.haveName() ? d.getName().c_str() : "(sin nombre)",
      d.getRSSI(), d.getAddress().toString().c_str());
  }
  Serial.println("[06] --- fin, repite ---");
  delay(1500);
}
