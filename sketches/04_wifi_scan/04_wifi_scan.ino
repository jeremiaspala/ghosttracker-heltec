// 04 - WiFi scan (valida radio WiFi). Salida por serial.
#include <WiFi.h>
#define PIN_LED 18
void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  delay(1200);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);
  Serial.println("\n[04] WiFi scan start");
}
void loop() {
  digitalWrite(PIN_LED, HIGH);
  int n = WiFi.scanNetworks();
  digitalWrite(PIN_LED, LOW);
  Serial.printf("[04] APs encontrados: %d\n", n);
  for (int i = 0; i < n; i++) {
    Serial.printf("  %2d| %-28s ch%2d %4ddBm %s BSSID=%s\n",
      i, WiFi.SSID(i).c_str(), WiFi.channel(i), WiFi.RSSI(i),
      WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "OPEN" : "ENC ",
      WiFi.BSSIDstr(i).c_str());
  }
  WiFi.scanDelete();
  Serial.println("[04] --- fin scan, repite en 3s ---");
  delay(3000);
}
