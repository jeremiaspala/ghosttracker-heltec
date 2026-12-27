# Bitácora de desarrollo — GhostTracker

Registro cronológico de las sesiones de trabajo. La más reciente arriba.

---

## Sesión 2026-12-27 — Visor de Karma, release del APK, limpieza de docs, flashers

### Firmware
- **Visor de SSIDs cosechados en el dispositivo**: nueva entrada de menú `WiFi > "Karma: ver SSIDs"`
  (`@karmav`). Cosecha probe requests, muestra el contador en vivo y, con USER largo, navega la
  lista de SSIDs **sin levantar portal** (a diferencia de `Karma+Portal`). Flasheado en la placa
  `AA:BB:CC:DD:EE:F0`.

### App Android (Kotlin/Compose)
- **Lista de SSIDs cosechados por Karma** en la pestaña Ofensivo: parseo de `KARMA+|mac|ssid`
  (vivo) y `KARMA|mac|ssid` (de `wifi.karma.list`) a `karmaList` deduplicado por SSID, con botones
  **Refrescar lista** / **Limpiar**. Se aclara en la UI que son probe requests (no APs reales) y
  que la autenticación/cifrado NO viaja en el probe → solo se ve en `wifi.scan`.
- APK debug recompilado e **instalado por adb** en el teléfono Android de pruebas.

### Repo / docs
- **Eliminado `CLAUDE.md`** del repo (y referencias en README: tabla de pines ahora solo en
  `docs/HARDWARE.md`, fila de estructura quitada).
- **Quitada la mención al artifact de claude.ai** en el tutorial: ahora enlaza `docs/tutorial.html`
  local; reemplazado el meta `claude:search` por `meta description` estándar.
- **Primer release en GitHub**: `v0.1.0` con `GhostTracker-v0.1.0-debug.apk`.
- **Flashers**: `tools/flash.sh` (compila+flashea por arduino-cli a la placa conectada) y
  `docs/webflash/` (ESP Web Tools vía WebSerial, publicable en GitHub Pages).

---

## Sesión 2026-12-26 — Ofensiva WiFi/BLE, app completa, carcasa, 2ª placa

### Firmware
- **BLE spam funcional** (Fast Pair / Apple / Windows SwiftPair): MAC random por tick,
  model IDs reales, advertising *ConnectableScannable*. Confirmado disparando popups en teléfono Android de pruebas.
- **nRF24L01+ jammer 2.4 GHz** con autodetección por SPI (bus LoRa + CSN=7/CE=6). Inerte hasta cablear.
- **BLE jammer** (barrido de advertising, auto-stop).
- **Menú jerárquico standalone** en la TFT (submenús WiFi/BLE/LoRa/GPS/Sistema) + **picker de AP**
  en pantalla para deauth/portal **sin teléfono**.
- **Karma guarda SSID + MAC** del cliente (`KARMA+|mac|ssid`, `wifi.karma.list`) + flujo
  **Karma→Portal** en pantalla.
- **Portal cautivo**: fix de auto-trigger (302 a URL absoluta + `no-cache`), charset UTF-8, y
  **plantillas seleccionables** (Genérico/Google/Facebook/Microsoft) + **"Free WiFi" directo**.
- **Ataque handshake**: captura **solo EAPOL** (firma SNAP `88 8E`) + beacons para el ESSID →
  pcap chico para crackeo. Comandos `wifi.handshake.start/stop/stat`.
- **Apagado (deep sleep)**: `sys.off`/menú Sistema>Apagar; wake por RESET o botón USER (GPIO0).
- **Batería siempre en la barra de estado** (verde/amarillo/rojo), medida cada 30 s activando el
  divisor solo ~20 ms (consumo despreciable).

### App Android (Kotlin/Compose)
- **Wardrive**: pestaña con export **KML** (Google Earth) + **CSV WiGLE** vía SAF, dedupe por BSSID.
- **PCAP en vivo**: se une al AP `GhostTracker-PCAP`, parsea el stream 802.11, stats en vivo,
  guarda `.pcap` por SAF.
- **Modo Handshake** en PCAP: toggle [Captura total | Handshakes], contador EAPOL, lista de APs
  con material de handshake + comando `hcxpcapngtool`/`hashcat`.
- **Rediseño UI/UX completo**: tema M3 "ghost" oscuro, splash con halo, TopAppBar con chip de
  estado, NavigationBar con indicador pill, secciones con headers.
- **Botón apagar dispositivo** (con confirmación) en la pantalla Conexión.

### Carcasa
- **v2 en 3 columnas** (módulos nRF24+microSD / placa / holder 18650). `gen_case.py` paramétrico,
  `placements.json`, esquemático de soldadura (`wiring.png`), guía `ASSEMBLY.md` + `ASSEMBLY.html`.

### Hardware / bring-up
- **2ª placa Heltec** (MAC `AA:BB:CC:DD:EE:E8`) flasheada con GhostTracker. La original es
  `AA:BB:CC:DD:EE:F0`. Ambas con `lora=1`.
- **`lora.ping` validado entre las dos placas** (RTT + RSSI; responder en modo sniff auto-pong).
- Sketch mínimo **`sketches/05_lora_ping`**: ping standalone que muestra RTT en ms en la TFT.

### Repo
- **LICENSE** (MIT + disclaimer de uso) agregado. `ESTADO.md` actualizado. Todo pusheado a
  `github.com/jeremiaspala/ghosttracker-heltec`.

### Continuación (misma sesión) — pruebas con 2 placas + spam
- **BLE spam verificado por RF** desde la PC con bleak: en 8 s se detectaron FastPair (FE2C),
  Apple (0x004C) y MS SwiftPair (0x0006) con MAC random del ESP → firmware 100% OK.
- Aclarado que "no funciona" en el teléfono = **rate-limit de Android a Fast Pair** (saturado de tanto
  probar) + **Apple solo afecta a iOS** y el **Amazfit (Zepp OS) ignora todo**. Matriz de targets
  documentada: Google→Android, Apple→iPhone/iPad, SwiftPair→Windows.
- **Menú BLE spam cambiado a "All"** (rota Apple+Google+Win) para que el spam standalone desde la
  placa dispare también el popup de iOS. Label `BLE > Spam (All)`.
- **`lora.ping` validado** entre las dos placas (RTT+RSSI, responder en sniff=auto-pong).
- **Ambas placas (3C:0F y 10:51) flasheadas con el firmware al día.** Confirmada la batería en barra
  en ambas. Prueba de spam Apple contra un iPhone (pendiente de confirmar el popup).

### Para retomar mañana
- Confirmar popup **Apple en el iPhone** con la placa standalone (BLE > Spam All, cerca, iPhone
  desbloqueado/BT ON).
- Confirmar **Fast Pair en el teléfono** tras reiniciar el teléfono (limpia el rate-limit).
- Retomar pendientes de abajo.

### Pendientes
- Validar en campo: portal auto-trigger + plantillas, Karma→Portal standalone, wardrive con fix GPS,
  deauth real, flujo handshake completo (deauth → EAPOL → crackeo).
- Cablear nRF24 y microSD (SD = firmware a futuro, persistencia de karma/pcap/wardrive).
- Imprimir y validar el fit de la carcasa.
- App: pantalla de captura pcap ya existe; falta probar E2E con Wireshark.
- IR/NFC/sub-GHz: stubs hasta montar circuito.
- Fotos del hardware para el repo.
