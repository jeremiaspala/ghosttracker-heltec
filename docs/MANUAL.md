# Manual GhostTracker

Firmware propio tipo "Flipper" para **Heltec Wireless Tracker** (ESP32-S3 + SX1262 + UC6580 + ST7735).
Control por **BLE (app Android / nRF)**, **USB Serial** y **botón + pantalla**.

---

## 1. Qué es y qué NO puede ser

GhostTracker junta en una sola placa lo máximo posible de **GhostESP + Marauder + la parte RF de Flipper Zero**.
Pero el hardware manda. Esta placa comparte **una sola radio 2.4GHz** (WiFi+BLE) y tiene **LoRa (SX1262)**, **GPS** y **pantalla**. No tiene otros radios.

### Sí se puede (implementado o posible en esta placa)
- **WiFi**: scan de APs, wardriving con GPS, deauth (contra AP propio), beacon spam. Base para evil portal / sniffing / captura PMKID.
- **BLE**: scan de dispositivos. Base para spam de advertising (iOS/Android/Windows), tipo "BLE jammer" lógico.
- **LoRa SX1262** (antena conectada → TX seguro): RSSI/espectro, sniff de paquetes, TX raw, cambio de frecuencia (433/868/915), base para sniff/inyección Meshtastic/MeshCore.
- **GPS UC6580**: posición multiconstelación, geoetiquetado de wardriving.

### NO se puede en esta placa (lo que Flipper hace y acá falta hardware)
| Función Flipper | Por qué no |
|---|---|
| **Sub-GHz 433/868 OOK** (abrepuertas, timbres, etc.) | El 433 de Flipper usa un **CC1101** con modulación OOK/2-FSK para esos protocolos. Acá hay SX1262 (LoRa), que **sí** llega a 433/868/915 en LoRa/FSK pero **no** replica los stacks OOK de Flipper (RcSwitch, Princeton, etc.) sin mucho trabajo y con limitaciones. No es un reemplazo directo del sub-GHz de Flipper. |
| **Infrarrojo (TV-B-Gone, clonar remotos)** | No hay LED IR ni receptor IR. |
| **NFC (13.56MHz, Mifare, lectura/emulación)** | No hay PN532/ST25. |
| **RFID 125kHz (EM4100, HID)** | No hay antena/chip LF. |
| **iButton / 1-Wire** | No hay contacto 1-Wire. |
| **GPIO/BadUSB como Flipper** | El S3 tiene USB nativo (se podría hacer BadUSB HID aparte), pero no es parte de este MVP. |

> Resumen honesto: GhostTracker es un **excelente equipo WiFi/BLE/LoRa/GPS** (cubre casi todo GhostESP + Marauder), pero **no** es un Flipper completo porque le faltan sub-GHz OOK, IR, NFC y RFID por hardware.

---

## 2. Compilar y flashear

Toolchain: `arduino-cli` + core `esp32:esp32` (4.0.0). FQBN: `esp32:esp32:heltec_wireless_tracker`.

```bash
cd "Heltec ESP32"
arduino-cli compile --fqbn esp32:esp32:heltec_wireless_tracker firmware/GhostTracker
arduino-cli upload -p /dev/ttyACM0 --fqbn esp32:esp32:heltec_wireless_tracker firmware/GhostTracker
```

Librerías necesarias (una vez): `arduino-cli lib install "Adafruit GFX Library" RadioLib`.
El driver del display (`HT_st7735*`) ya está incluido en `firmware/GhostTracker/`.

### Entrar a modo descarga (si el flasheo falla)
USB nativo S3: **mantener USER → apretar RESET → soltar RESET → soltar USER**. En la práctica `esptool`/`arduino-cli` resetean solos y no suele hacer falta.

### El replug después de flashear
Tras flashear, el reset por RTS no re-energiza limpio el riel Vext (USB nativo). El firmware hace un **power-cycle de Vext al arranque** para evitarlo. Si aún así la pantalla no prende, desconectá y reconectá el USB una vez.

---

## 3. Formas de control

### a) Botón USER + pantalla (standalone)
- **Pulsación corta**: mover selección en el menú (o volver al menú desde una vista de log).
- **Pulsación larga (≥0.6s)**: ejecutar la opción seleccionada.
- Menú: WiFi Scan, BLE Scan, LoRa RSSI, LoRa Sniff, GPS Status, Wardrive, Info.
- Barra superior: estado BLE, fix y satélites GPS.

### b) USB Serial (115200)
**Importante**: el USB es HWCDC. `cat`/`screen`/`arduino-cli monitor` pueden no mostrar nada. Usar **pyserial con DTR**:
```python
import serial; s=serial.Serial('/dev/ttyACM0',115200); s.dtr=True
print(s.readline())            # leer
s.write(b"wifi.scan\n")        # comandos
```
Escribís comandos (ver §4), y leés las respuestas por líneas.

### c) BLE (app Android o nRF Connect)
El dispositivo anuncia **"GhostTracker"** con el **Nordic UART Service**. Desde la app GhostTracker (ver `app-android/`) o nRF Connect/nRF Toolbox: conectá, suscribite a la característica TX (notify) y escribí comandos en RX. Mismo set de comandos que por serial.

---

## 4. Comandos (referencia rápida)

Contrato completo en [`PROTOCOL.md`](PROTOCOL.md). Todos terminan en `\n`.

```
sys.info                 info del equipo
sys.status               uptime, BLE, fix GPS, modo
help                     lista de comandos
wifi.scan                lista APs (AP|... ; cierra OK|wifi.scan.done=N)
wifi.allow <bssid>       habilita un BSSID para deauth (allowlist de sesión)
wifi.allow.list          ver allowlist
wifi.deauth.start <bssid> [ch]   deauth SOLO si está en allowlist
wifi.deauth.stop
wifi.beacon.start <ssid1,ssid2>  beacon spam
wifi.beacon.stop
ble.scan                 lista dispositivos BLE
lora.rssi                RSSI del canal LoRa
lora.freq <MHz>          433 / 868 / 915 (rango 150-960)
lora.sniff.start / stop  RX continuo (LORAPKT|len|rssi|snr|hex)
lora.tx <texto>          transmite un paquete (antena conectada)
gps.status               fix, sats, lat, lon, utc
gps.nmea.start / stop    stream NMEA crudo
war.start / war.stop     wardriving WiFi+GPS (WARDRIVE|...)
```

### Nota de coexistencia WiFi/BLE
Hay una sola radio 2.4GHz. El firmware usa **modem-sleep** (`WiFi.setSleep(true)`) para que WiFi y BLE convivan. Costo: un `wifi.scan` con BLE conectado tarda **~8-10s** (vs ~2s sin BLE). Es normal. Si querés scans más rápidos, usá la placa por serial sin BLE conectado.

---

## 5. Troubleshooting

| Síntoma | Causa / fix |
|---|---|
| Pantalla negra tras flashear | Power-cycle de Vext ya aplicado; si persiste, replug USB. |
| No leo nada por serial | HWCDC: usar pyserial con `s.dtr=True`, no `cat`. |
| `wifi.scan` no devuelve nada con BLE | Esperá ~10s (coexistencia). Si cuelga, verificá `WiFi.setSleep(true)`. |
| Errores `NIMBLE_NVS` al boot | Datos de bonding viejos; inofensivos. Limpiar: `esptool --port /dev/ttyACM0 erase_region 0x9000 0x6000`. |
| GPS fix=0 siempre | Necesita cielo abierto; bajo techo solo ves satélites y hora UTC. |
| Deauth "no permitido" | Agregá el BSSID con `wifi.allow <bssid>` (solo tu AP). |

---

## 6. Encuadre legal
Ver [`LEGAL.md`](LEGAL.md). Todo sobre equipo y red **propios y aislados**. Deauth/evil portal/captura contra terceros es ilegal.
