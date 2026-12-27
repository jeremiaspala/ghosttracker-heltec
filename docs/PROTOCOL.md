# Protocolo de control GhostTracker

Canal: **Nordic UART Service (NUS)** por BLE + espejo por USB Serial (115200).
UUIDs NUS estándar: servicio `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`,
RX (write) `...0002`, TX (notify) `...0003`.

Todo es **texto, líneas terminadas en `\n`**. Comandos de la app → placa; respuestas y eventos placa → app con prefijo.

## Prefijos de salida
- `OK|...`    resultado de un comando
- `ERR|...`   error / comando no permitido
- `EVT|...`   evento asíncrono (conexión, cambio de modo)
- `AP|...`, `BLE|...`, `LORAPKT|...`, `GPS|...`, `WARDRIVE|...` filas de datos en streaming

## Comandos

### Sistema
| Comando | Respuesta |
|---|---|
| `sys.info` | `OK|model=GhostTracker fw=<v> chip=ESP32-S3 mac=<mac>` |
| `sys.status` | `OK|up=<s> ble=<0/1> gpsfix=<0..> sats=<n> mode=<idle/...>` |
| `sys.batt` | `OK|batt=<V> (~<pct>%) adc=<mV>` (divisor ~4.9 a calibrar) |
| `help` | lista de comandos |

### WiFi
| Comando | Efecto |
|---|---|
| `wifi.scan` | escanea; emite `AP|<i>|<ssid>|<ch>|<rssi>|<enc>|<bssid>` por AP; cierra `OK|wifi.scan.done=<N>` |
| `wifi.allow <bssid>` | agrega BSSID a allowlist de sesión (necesario para deauth) |
| `wifi.allow.list` | lista allowlist |
| `wifi.deauth.start <bssid> [ch]` | deauth SOLO si `<bssid>` está en allowlist; si no → `ERR|deauth: bssid no permitido` |
| `wifi.deauth.stop` | detiene |
| `wifi.beacon.start <ssid1,ssid2,...>` | beacon spam con esos SSIDs |
| `wifi.beacon.stop` | detiene |
| `wifi.sniff.start [ch\|hop]` | sniffer promiscuo (Pineapple recon). `hop`=1/6/11. Emite `SNIFF\|mgmt=..data=..ctrl=..beacon=..probe=..eapol=..` cada 1s y `PROBE\|<mac>\|<ssid>\|<rssi>` por cada probe request cosechado (qué redes buscan los equipos). `eapol` cuenta frames de handshake. |
| `wifi.sniff.stop` | detiene |
| `wifi.portal.start <ssid>` | rogue AP abierto + captive portal (evil twin). Captura lo enviado en el form → `PORTAL\|user=..\|pass=..`. `OK\|portal.start ssid=.. ip=192.168.4.1` |
| `wifi.portal.stop` | baja el AP; `OK\|portal.stop clientes=.. capturas=..` |
| `wifi.karma.start` | Karma/PineAP: cosecha probe requests y emite esos SSID como beacons. Emite `KARMA+\|<ssid>` por cada SSID aprendido. |
| `wifi.karma.stop` | detiene; `OK\|karma.stop ssids=<n>` |
| `wifi.pcap.start [ch]` | levanta AP `GhostTracker-PCAP` (pass `ghostcap1234`) y servidor TCP `192.168.4.1:4444`; captura el canal `ch` y stremea en formato **pcap** (abrible con Wireshark). |
| `wifi.pcap.stop` | baja todo; `OK\|pcap.stop pkts=.. bytes=.. drop=..` |
| `wifi.pcap.stat` | `OK\|pcap pkts=.. bytes=.. drop=.. cli=<0/1>` |
| `wifi.beacon.flood` | beacon flood con SSIDs **aleatorios** (estilo Marauder) |
| `wifi.beacon.flood.stop` | detiene |

Streaming extra del sniffer: `STA\|<cliente_mac>\|<ap_bssid>\|<rssi>` (qué cliente habla con qué AP). El resumen `SNIFF\|...` ahora incluye `sta=<n>`.

### BLE
| Comando | Efecto |
|---|---|
| `ble.scan` | escanea 5s; emite `BLE|<i>|<name>|<rssi>|<addr>`; cierra `OK|ble.scan.done=<N>`. ⚠ usa **antena PCB interna**: acercá el dispositivo para que aparezca. |
| `ble.track` | detector de trackers/AirTags: emite `TRACK|<tipo>|<rssi>|<addr>` (Apple FindMy/AirTag, Tile, SmartTag); cierra `OK|ble.track.done scan=<n> trackers=<t>` |
| `ble.spam.start [apple\|google\|win\|all]` | spam de advertisements de emparejamiento (popups). `apple`=proximity-pair, `google`=Fast Pair, `win`=SwiftPair, `all`=rota los tres. Al parar restaura el advertising NUS. |
| `ble.spam.stop` | detiene y restaura el advertising de control |

### LoRa (SX1262, antena conectada)
| Comando | Efecto |
|---|---|
| `lora.rssi` | `OK|lora.rssi=<dBm> freq=<MHz>` |
| `lora.freq <MHz>` | cambia frecuencia (868/915…) |
| `lora.scan [ini fin paso]` | barrido de espectro; emite `LSPEC\|<MHz>\|<dBm>` por paso; default 902-928 paso 2 |
| `lora.ping` | TX "PING", espera "PONG" 2s; `OK\|lora.ping rtt=<ms> rssi=..` o error si no hay 2º nodo. Un GhostTracker en `lora.sniff.start` responde PONG automáticamente. |
| `mesh.start [freq]` | **decoder Meshtastic**: configura LongFast (SF11/BW250/CR5, sync 0x2b) y descifra el canal por defecto. Emite `MESH\|<from>-><to>\|id=..\|hop=..\|ch=..\|TEXT\|rssi/snr\|<mensaje>` (o `port=N` / `cifrado(otra-clave)`). `freq` según región (US ~906.875, EU ~869.525). |
| `mesh.stop` | detiene y restaura la config LoRa normal |

### IR / NFC / sub-GHz (DESHABILITADOS — falta hardware)
| Comando | Efecto |
|---|---|
| `ir.rx` / `ir.send` | `ERR\|ir: deshabilitado` hasta montar el circuito IR (flag `FEATURE_IR`) |
| `nfc.scan` / `nfc.read` | `ERR\|nfc: deshabilitado` hasta montar el PN532 (flag `FEATURE_NFC`) |
| `subghz.rx` / `subghz.scan` / `subghz.tx` | `ERR\|subghz: deshabilitado` hasta montar el CC1101 433 (flag `FEATURE_SUBGHZ`) |
| `lora.sniff.start` / `lora.sniff.stop` | RX continuo; emite `LORAPKT|<len>|<rssi>|<snr>|<hex>` |
| `lora.tx <texto>` | transmite un paquete (TX seguro: antena conectada) |

### GPS (UC6580)
| Comando | Efecto |
|---|---|
| `gps.status` | `OK|gps fix=<q> sats=<n> lat=<..> lon=<..> utc=<..>` |
| `gps.nmea.start` / `gps.nmea.stop` | stream de NMEA crudo |

### Wardriving (WiFi + GPS)
| Comando | Efecto |
|---|---|
| `war.start` | scans periódicos geoetiquetados; emite `WARDRIVE|<ssid>|<bssid>|<ch>|<rssi>|<lat>|<lon>|<utc>` |
| `war.stop` | detiene |

## Seguridad / encuadre legal
- `deauth` y `beacon` son ofensivos. `deauth` exige allowlist explícita (vacía por defecto) → solo contra **tu propio AP**.
- Uso exclusivo sobre equipo/red propios y aislados. Ver `docs/LEGAL.md`.
