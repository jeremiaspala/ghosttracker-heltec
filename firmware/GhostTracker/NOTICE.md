# Atribuciones

Este firmware incluye y/o depende de componentes de terceros:

- **HT_st7735.{h,cpp}, HT_st7735_fonts.{h,cpp}** — driver del display ST7735 de la
  librería oficial **Heltec ESP32 Dev-Boards** (HelTecAutomation/Heltec_ESP32).
  Incluidos de forma aislada porque la librería completa no compila con el core
  esp32 4.0.0 (árbol LoRaMAC). Copyright Heltec Automation, su licencia original.
- **RadioLib** (jgromes) — driver SX1262. Instalado vía Library Manager (MIT).
- **Core esp32 / Arduino-ESP32** (Espressif) — WiFi, BLE (Nordic UART), esp_wifi.
- Mapa de pines validado con referencia de **jbjardine/HTIT-Tracker-v1.2-forIDF** y
  la variante oficial Espressif `heltec_wireless_tracker`.

El resto del código de GhostTracker es propio del proyecto.
