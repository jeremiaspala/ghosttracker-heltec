# Hardware — Heltec Wireless Tracker (referencia de pines validada)

Chip leído con esptool: **ESP32-S3 rev v0.2, 8 MB flash embebida (GD), sin PSRAM**, WiFi + BT5 LE.
MAC base `AA:BB:CC:DD:EE:F0` (la de BLE es +1: `...F1`). USB nativo HWCDC en `/dev/ttyACM0`.

Fuentes: variante oficial Espressif `heltec_wireless_tracker`, librería Heltec `HT_st7735`,
repo `jbjardine/HTIT-Tracker-v1.2-forIDF`, y **validación en banco** de esta placa.

## Mapa de pines

| Subsistema | Señal | GPIO |
|---|---|---|
| **Vext** (power periféricos) | enable (HIGH) | 3 |
| **TFT ST7735** (bus SPI propio, write-only) | CS | 38 |
| | RST | 39 |
| | DC | 40 |
| | SCLK | 41 |
| | MOSI | 42 |
| | Backlight (LED_K, HIGH=on) | 21 |
| **LoRa SX1262** (bus SPI propio) | NSS | 8 |
| | SCK | 9 |
| | MOSI | 10 |
| | MISO | 11 |
| | RST | 12 |
| | BUSY | 13 |
| | DIO1 | 14 |
| **GNSS UC6580** (UART1, 115200) | NMEA → MCU (RX) | 33 |
| | MCU → módulo (TX) | 34 |
| | RST | 35 |
| | PPS | 36 |
| | D_SEL / BOOT | 48 / 47 (no se tocan: UART por defecto) |
| **Otros** | LED onboard | 18 |
| | Botón USER | 0 |
| | VBAT (ADC lectura / ctrl) | 1 / 2 |

## Notas críticas (aprendidas en banco)
1. **TFT y LoRa están en buses SPI SEPARADOS.** No comparten SCK/MOSI. El TFT es write-only (sin MISO) en 41/42; el LoRa en 9/10/11.
2. **Display**: el driver Adafruit_ST7735 (INITR_MINI160x80) **no** enciende esta pantalla. Funciona el **driver oficial `HT_st7735` de Heltec** (geometría por defecto 160×80, XSTART=1, YSTART=26, rotación MY|MV|BGR). La lib completa de Heltec no compila con core esp32 4.0.0 (árbol LoRaMAC) → se usa el driver **aislado** (4 archivos `HT_st7735*`).
3. **Encendido**: Vext=3 HIGH y backlight=21 HIGH. Tras flashear, hacer **power-cycle de Vext (LOW→HIGH)** al arranque o la pantalla no prende (reset por RTS no re-energiza el riel en USB nativo).
4. **GNSS TX/RX**: el MCU **lee** NMEA en GPIO33. (La orientación opuesta no recibe nada.)
5. **Serial USB (HWCDC)**: leer con **pyserial + DTR=True**; `cat`/`screen`/`arduino-cli monitor` no muestran salida.
6. **Coexistencia WiFi+BLE**: una sola radio 2.4GHz. Sin `WiFi.setSleep(true)` (modem-sleep), `WiFi.scanNetworks()` **no completa** con BLE activo. Con modem-sleep convive, pero el scan tarda ~8-10s.
7. **Sin PSRAM**: cuidar buffers en captura de paquetes.
8. **SD**: no viene de fábrica. A futuro compartiría el bus del LoRa (9/10/11) + un CS libre.

## Módulos a agregar (compras planeadas)

GPIO libres candidatos (confirmar en esquemático de la revisión real): **4, 5, 6, 7, 15, 16, 17**. Evitar 19/20 (USB nativo), 43/44 (UART0), 0/45/46/47/48 (strapping/boot).

### microSD (ya en la lista de compras)
- Breakout **microSD por SPI, nativo 3.3V** (que diga "3.3V / for ESP32"). Evitar los genéricos 5V con AMS1117 + level shifter.
- Wiring: **comparte el bus SPI del LoRa** (SCK=9, MOSI=10, MISO=11) + **CS dedicado** en un GPIO libre.
- Habilita: guardar `.pcap`/CSV de wardriving directo en la tarjeta (además del stream al celular).

### Sub-GHz 433 MHz (tipo Flipper)
- **Módulo CC1101 3.3V** (`CC1101 433MHz module 3.3V` o **E07-M1101D**). Es el chip correcto para sniff/replay/análisis OOK-ASK. Evitar pares TX/RX genéricos de 433 (sólo replay tonto).
- Wiring: **comparte SPI del LoRa** (9/10/11) + **CS propio** + **GDO0/GDO2** (IRQ) en GPIO libres (ej. CS=4, GDO0=5, GDO2=6).
- Alcance real: códigos **fijos** (portones viejos, timbres, sensores). **Rolling codes (KeeLoq) NO se clonan por replay** por diseño; sólo se analizan.

### Infrarrojo (controles TV/aire)
- **Receptor IR 38kHz** VS1838B/TSOP4838 (1 GPIO) + **LED IR con transistor** (1 GPIO, usa periférico RMT). O combo KY-022 (RX) + KY-005 (TX).
- Para buen alcance: LED IR potente + transistor (los KY-005 tienen poco alcance).
- Wiring sugerido: RX=15, TX=16 (GPIO libres).

### NFC / RFID (opcional, más adelante)
- NFC 13.56MHz: **PN532** (SPI/I2C). RFID 125kHz: RC522/EM4100. Cada uno es un módulo aparte; no planeado por ahora.

### nRF24L01+ — jammer 2.4 GHz de portadora (MONTADO / soportado en firmware)
- **Módulo nRF24L01+** (3.3V). El "+PA+LNA" con antena SMA pega más fuerte (y necesita buen desacople: cap 10µF en VCC).
- **Qué hace / qué NO:** pone el nRF24 en *onda continua* (CONT_WAVE) y barre canales 2–80 (2402–2480 MHz) para tapar el salto de frecuencia de **BT Classic/BLE/WiFi**. Es lo único del proyecto que puede molestar **audio Bluetooth Classic** (el ESP32-S3 no tiene Classic; el nRF24 ataca por RF, no por protocolo).
- **Límites/encuadre:** es **indiscriminado** (tira todo 2.4 GHz cerca, incluida la propia BLE de la placa → por eso el firmware lo **auto-detiene a los 15s** y el stop también va por USB/botón). Operar un jammer de portadora **suele ser ilegal** aunque sea sobre equipo propio (la RF no se contiene). Solo banco aislado / jaula.
- **Wiring:** comparte el **bus SPI del LoRa** (SCK=9, MOSI=10, MISO=11) + **CSN=7** + **CE=6** (defines en `gt.h`; confirmar que 6/7 quedan libres — chocan con candidatos de NFC/subghz, montar un módulo por vez). VCC=3.3V, GND común.
- **Autodetección:** el firmware prueba el registro `RF_CH` por SPI al arrancar. Si no responde, `rf24.jam` queda deshabilitado (`ERR|rf24: no detectado`). Verificar con `rf24.test` o el campo `rf24=1` de `sys.info`.
- **Comandos:** `rf24.jam.start [seg]` (default 15, máx 120), `rf24.jam.stop`, `rf24.test`.
