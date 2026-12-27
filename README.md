# GhostTracker — sobre Heltec Wireless Tracker

Firmware de ciberseguridad/mesh + app Android propia para la **Heltec Wireless Tracker V1.1/V1.2**
(ESP32-S3 + SX1262 LoRa + GNSS UC6580 + TFT ST7735 160×80).

> Proyecto para laboratorios de seguridad y mesh **sobre equipo y red propios, aislados**.
> Deauth / evil portal / captura de handshakes contra terceros es ilegal. Ver `docs/LEGAL.md`.

⚡ **[Flashear desde el navegador](https://jeremiaspala.github.io/ghosttracker-heltec/webflash/)** (Chrome/Edge, sin instalar nada) · 📱 **[APK de la app](https://github.com/jeremiaspala/ghosttracker-heltec/releases/latest)**

## Hardware (confirmado en banco)

| Parte | Detalle |
|---|---|
| SoC | ESP32-S3FN8, rev v0.2, **8 MB flash, sin PSRAM**, WiFi + BT5 LE |
| LoRa | Semtech SX1262 (antena externa conectada → TX seguro) |
| GNSS | UniCore UC6580 (GPS/GLONASS/BDS/Galileo), UART 115200 |
| Display | TFT ST7735 160×80 |
| USB | nativo (HWCDC, sin puente USB-UART) |

### Pines reales (validados)
Ver tabla completa y notas en [`docs/HARDWARE.md`](docs/HARDWARE.md).
- **TFT**: CS38 / RST39 / DC40 / SCLK41 / MOSI42, backlight LED_K=21, Vext=3 (bus SPI propio).
- **LoRa**: NSS8 / SCK9 / MOSI10 / MISO11 / RST12 / BUSY13 / DIO1 14 (bus SPI propio).
- **GNSS**: MCU lee NMEA en **GPIO33** (RX), TX=34, RST=35, 115200.
- **Vext=3** alimenta GNSS + TFT. **Power-cycle al arranque** (LOW→HIGH) o el display no prende tras flash.

## Alcance de funcionalidades

Objetivo: cubrir lo máximo de **GhostESP + Marauder + Flipper Zero** que el hardware permita.

| Función | Estado | Nota |
|---|---|---|
| WiFi scan | **✅ validado** | async; con BLE ~8-10s (coexistencia) |
| WiFi deauth (solo AP propio) | **✅ lógica** | gating por allowlist; efecto real a confirmar con tu AP |
| WiFi beacon spam | **✅ lógica** | start/stop |
| WiFi sniffer + probe harvesting (Pineapple recon) | **✅ validado** | `SNIFF`/`PROBE`; capta mgmt/beacon/data por canal |
| Evil portal / rogue AP (evil twin) | **✅ AP validado** | SSID emitiendo (verificado por nmcli); captura de form a probar con teléfono |
| Captura handshake/EAPOL | **✅ detección** | cuenta EAPOL; .pcap completo requiere SD/PSRAM |
| BLE spam (Apple/Fast Pair/SwiftPair) | **✅ validado** | 3 tipos emitiendo (verificado por scan); restaura control al parar |
| Station sniffer (cliente↔AP, estilo Marauder) | **✅ validado** | stream `STA|...`; capturó clientes reales |
| Karma / PineAP (evil twin automático) | **✅ validado** | aprende probes → beaconea; `KARMA+\|<mac>\|<ssid>`; lista de SSIDs cosechados en app y visor en el dispositivo (WiFi > "Karma: ver SSIDs") |
| Captura → pcap por WiFi (Wireshark) | **✅ AP+stream validado** | AP+TCP :4444; E2E con teléfono/Wireshark a probar |
| LoRa espectro + ping | **✅ validado** | `LSPEC|...`; ping entre 2 nodos (auto-pong) |
| Beacon flood (SSIDs aleatorios) | **✅ validado** | ~38 redes extra vistas por nmcli |
| Detector trackers/AirTags BLE | **✅ lógica** | `TRACK|...`; depende de dispositivos cerca (antena interna) |
| Monitor batería (VBAT) | **✅ validado** | `sys.batt` 4.17V ~96% (calibrar factor) |
| Decoder Meshtastic (canal por defecto) | **✅ lógica validada** | `mesh.start`; AES KAT en placa + round-trip Python; falta paquete real |
| IR / NFC / sub-GHz 433 | ⏸ **stubs** | comandos presentes, deshabilitados hasta montar circuito (`FEATURE_*`) |
| Carcasa 3D (STL) | **✅ v1** | `case/` base+lid, estética radio/militar, tolerancias Bambu |
| Wardriving WiFi + GPS | **✅ validado** | stream `WARDRIVE|...` |
| BLE scan | **✅ validado** | por BLE y serial; antena PCB interna → acercar dispositivo |
| LoRa SX1262 rssi / sniff / TX / freq | **✅ validado** | antena conectada |
| GNSS (NMEA, fix, wardriving) | **✅ validado** | |
| TFT 160×80 + menú + botón | **✅ display validado** | navegación por botón a confirmar en mano |
| Control BLE (Nordic UART) | **✅ validado** | cross-test end-to-end + stress sin crashes |
| **Sub-GHz 433 OOK (CC1101)** | ❌ imposible | no hay hardware (SX1262≠CC1101) |
| **Infrarrojo (IR)** | ❌ imposible | no hay LED IR |
| **NFC / RFID 125kHz / iButton** | ❌ imposible | no hay PN532/RC522 |

Lo que de Flipper **no** se puede hacer en esta placa está en [`docs/MANUAL.md`](docs/MANUAL.md).

## Estructura

```
firmware/      Firmware MVP propio (control WiFi/BLE/LoRa/GPS + UI en TFT)
sketches/      Sketches de validación de hardware (00–03…)
app-android/   App nativa Kotlin (control por BLE/WiFi)
docs/          Manual, labs, hardware, legal
hardware/      Pinmaps y PDFs de referencia
ESTADO.md      Estado de validación: qué está probado y qué falta
```

## Build (toolchain)

```bash
# Flashear (atajo): compila + sube a la placa conectada, autodetecta el puerto
tools/flash.sh                 # o: tools/flash.sh /dev/ttyACM0

# Manual (arduino-cli, core esp32 4.0.0)
arduino-cli compile --fqbn esp32:esp32:heltec_wireless_tracker firmware/GhostTracker
arduino-cli upload -p /dev/ttyACM0 --fqbn esp32:esp32:heltec_wireless_tracker firmware/GhostTracker

# Leer serial (HWCDC → requiere pyserial con DTR, NO cat/monitor)
python -c "import serial,sys; s=serial.Serial('/dev/ttyACM0',115200); s.dtr=True; [print(s.readline().decode('utf-8','replace'),end='') for _ in iter(int,1)]"
```

**Flashear desde el navegador** (sin instalar nada, Chrome/Edge de escritorio):
→ **https://jeremiaspala.github.io/ghosttracker-heltec/webflash/** (fuente en [`docs/webflash/`](docs/webflash/)).

App Android: ver [`app-android/README.md`](app-android/README.md). APK en [Releases](https://github.com/jeremiaspala/ghosttracker-heltec/releases).

## Objetivo de la app (teléfono Android de pruebas)
Control + telemetría por **BLE**; captura masiva (pcap/wardriving) por **WiFi**. App nativa Kotlin.

## Tutorial interactivo
Manual visual (recreación gráfica de la placa + narración por voz + guión de video): [`docs/tutorial.html`](docs/tutorial.html) — abrir en el navegador.
