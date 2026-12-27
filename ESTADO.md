# Estado de validación

Última actualización: 2026-12 — firmware integrado + menú standalone + app completa + carcasa v2.

## Método de verificación
- **Hardware en banco**: Heltec Wireless Tracker en `/dev/ttyACM0`.
- **Serial**: pyserial + DTR=True (venv). `cat`/`arduino-cli monitor` NO sirven con HWCDC.
- **Pantalla/LED**: validados por el usuario presencialmente; luego se ejercitan por serial/lógica.

## Subsistemas

| Subsistema | Estado | Evidencia |
|---|---|---|
| Chip / flash | ✅ | esptool: ESP32-S3 rev v0.2, 8MB, MAC aa:bb:cc:dd:ee:f0 |
| Toolchain (arduino-cli + core 4.0.0) | ✅ | compila y flashea |
| Serial USB (lectura) | ✅ | pyserial+DTR lee heartbeat y NMEA |
| LED / GPIO toggling | ✅ | LED18 parpadea (confirmado visual) |
| TFT ST7735 160×80 | ✅ | driver HT_st7735 aislado; usuario ve colores+texto |
| Power-cycle Vext (fix replug) | ✅ aplicado | pendiente confirmar que elimina el replug |
| GNSS UC6580 | ✅ | NMEA 115200 rx=33; 3 sats vistos, fix=0 bajo techo |
| WiFi scan | ✅ | 20+ APs; en firmware con BLE ~9.5s (coexistencia) |
| WiFi deauth (allowlist) | ✅ lógica | gating OK (rechaza no permitidos); efecto real a confirmar contra tu AP |
| WiFi beacon spam | ✅ lógica | start/stop OK |
| BLE scan | ✅ | detecta dispositivos por BLE y serial |
| LoRa SX1262 | ✅ | init, rssi, freq, sniff, tx (antena conectada) |
| Firmware MVP integrado | ✅ | compila 39%, cross-test BLE sin crashes |
| WiFi sniffer + probe harvest (Pineapple) | ✅ | mgmt/beacon/data contados por canal; probe/eapol listos |
| Evil portal / rogue AP | ✅ AP | SSID emitiendo verificado con nmcli; IP 192.168.4.1; captura form a probar con teléfono |
| Captura handshake (EAPOL) | ✅ detección | cuenta EAPOL en data frames |
| BLE spam (Apple/Google/Windows) | ✅ | 3 tipos verificados por scan; stop restaura advertising NUS + reconexión GATT OK |
| Station sniffer (cliente↔AP) | ✅ | `STA|...`; capturó pares cliente/BSSID reales; `sta=` en SNIFF |
| Karma / PineAP | ✅ | aprende probes y los beaconea (`KARMA+`); sin crash |
| Captura pcap por WiFi | ✅ AP+stream | AP GhostTracker-PCAP (nmcli OK) + TCP :4444 formato pcap; E2E Wireshark pendiente de prueba |
| LoRa espectro + ping | ✅ | `lora.scan` barre RSSI; `lora.ping` + auto-pong entre nodos |
| Beacon flood aleatorio | ✅ | ~38 SSID random vistos por nmcli |
| Detector trackers/AirTags | ✅ lógica | `TRACK|tipo|rssi|addr`; scan=0 si no hay nada cerca (antena interna) |
| Monitor batería | ✅ | `sys.batt` 4.17V ~96%; CTRL=GPIO2 HIGH habilita; factor 4.9 a calibrar |
| Decoder Meshtastic | ✅ lógica | AES-128-CTR propio (KAT ok en placa) + round-trip en Python; `mesh.start/stop`; falta paquete real del nodo |
| IR / NFC / sub-GHz | ⏸ stub | comandos deshabilitados (`FEATURE_*`=0) hasta montar circuito |
| Carcasa 3D STL | ✅ v2 | `case/` 3 columnas (módulos/placa/18650); guía `ASSEMBLY.md`+`.html`; esquemático `wiring.png`; `placements.json`; validar fit en mano |
| Control BLE (NUS) | ✅ | probado end-to-end con bleak desde PC; sniff+portal también por BLE sin cortar |
| Coexistencia WiFi+BLE | ✅ | `WiFi.setSleep(true)` (modem-sleep) |
| Menú TFT + botón USER | ✅ | menú jerárquico standalone (submenús WiFi/BLE/LoRa/GPS/Sys); picker de AP en pantalla p/ deauth/portal; confirmado por el usuario |
| App Android Kotlin | ✅ | instalada en teléfono Android de pruebas, end-to-end por BLE; pantallas Conexión/Consola/Rápidos/Ofensivo/Wardrive |
| BLE spam (Fast Pair) | ✅ | MAC random + model IDs reales + Fast Pair conectable; confirmado disparando popups en el teléfono |
| BLE jammer | ✅ lógica | barrido de advertising; auto-stop (tira la propia BLE) |
| nRF24L01+ jammer 2.4GHz | ✅ autodetect | acceso SPI directo (bus LoRa + CSN7/CE6); inerte hasta cablear; `rf24.test` |
| Portal plantillas | ✅ | Genérico/Google/Facebook/Microsoft + "Free WiFi" directo; auto-trigger 302 absoluto; charset UTF-8 |
| Karma + MAC | ✅ | guarda SSID+MAC del cliente (`KARMA+\|mac\|ssid`); flujo Karma→Portal en pantalla |
| Wardrive export (app) | ✅ | KML (Google Earth) + CSV WiGLE vía SAF; dedupe por BSSID; falta fix GPS real en campo |

## Cross-test BLE (sin crashes, uptime monótono)
Probados por BLE: sys.info/status/help, wifi.scan, ble.scan, lora.rssi/freq/sniff/tx,
gps.status/nmea, wifi.allow (válido/ inválido), deauth (gating), beacon, war.start/stop,
comando inexistente, línea vacía, argumentos faltantes, línea de 180 chars. **0 reboots.**

## Pendiente de confirmar con el usuario presente
- Que el power-cycle de Vext elimina la necesidad de desconectar/reconectar tras flash.
- Fix GPS a cielo abierto (lat/lon reales).
- APK instalado en el teléfono Android de pruebas hablando con la placa (end-to-end).
- Navegación del menú en pantalla con el botón USER (GPIO0).
