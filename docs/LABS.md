# Laboratorios GhostTracker (pruebas cerradas)

Prácticas para aprender a usar el equipo **sobre tu propio material y red aislada**.
Equipo de referencia del usuario: **teléfono Android de pruebas** (como AP/hotspot y como blanco), app **Meshtastic**, y la Heltec Wireless Tracker.

> Regla de oro: **todo contra equipos/redes propios**. No apuntes a redes/dispositivos de terceros. Ver `LEGAL.md`.

Formato de cada lab: Objetivo · Montaje · Pasos · Resultado esperado · Verificación · **Cómo funciona** (el principio técnico, explicado para cualquiera).

---

## Conceptos base (leé esto primero)

Si nunca tocaste radio ni redes, estas ideas alcanzan para entender TODOS los labs:

- **Todo esto es radio.** WiFi, Bluetooth (BLE) y LoRa son ondas de radio; cambian la frecuencia y la "forma" de hablar, pero son lo mismo: un transmisor manda, cualquiera en rango puede escuchar. La placa tiene chips para las tres.
- **Las tres radios de la placa:**
  - **WiFi / BLE** usan la banda **2.4 GHz** (la misma que tu router y tus auriculares). Mucho alcance de datos, poco alcance de distancia.
  - **LoRa** usa bandas bajas (**433/868/915 MHz**) pensadas para **larga distancia y poquitos datos** (kilómetros, pero lento). Por eso sirve para mensajería de emergencia (Meshtastic).
- **MAC address:** el "DNI" de cada aparato en WiFi/BLE, seis números tipo `AA:BB:CC:DD:EE:F0`. Los primeros 3 identifican al fabricante. Sirve para distinguir a quién le hablás o a quién escuchás.
- **BSSID vs SSID:** el **SSID** es el *nombre* de una red WiFi (ej. `LAB-TEST`); el **BSSID** es la *MAC* del router/AP que emite esa red. Dos redes pueden llamarse igual, pero el BSSID es único.
- **AP y cliente:** el **AP** (Access Point) es el que crea la red (tu router o el hotspot del celular); el **cliente** es el que se conecta (notebook, teléfono). El celular en modo "zona WiFi" actúa de AP.
- **RSSI:** la "fuerza de señal" en dBm. Es **negativo**: `-30` es muy cerca/fuerte, `-90` es lejos/débil. Acercás el aparato y el número sube (se acerca a cero).
- **Canal:** la banda de 2.4 GHz está dividida en "carriles" (canales 1 a 13). Dos aparatos sólo se escuchan si están en el mismo canal. Por eso para espiar hay que **saltar de canal** (channel hopping) o fijarse en el del objetivo.
- **Tipos de paquete WiFi (802.11):** hay tres familias. **Management** (gestión: beacons que anuncian la red, probe requests que buscan redes, deauth que desconecta), **Control** (coordinación), y **Data** (los datos reales). Muchos ataques usan los de *management* porque **van sin cifrar y sin pedir permiso**.
- **Modo promiscuo / monitor:** normalmente una radio WiFi sólo escucha lo que le mandan a ella. En modo **promiscuo** escucha *todo* lo que pasa por el aire en ese canal, aunque no sea para ella. Es la base de todo "sniffing".
- **Advertising (BLE):** los dispositivos Bluetooth gritan cada tanto un paquetito ("acá estoy, me llamo X") para que otros los vean antes de conectarse. Eso es *advertising*. Muchos trucos BLE consisten en **gritar paquetes falsos**.

---

## Lab 0 — Primer contacto
**Objetivo:** controlar el equipo y ver que responde.
**Montaje:** placa por USB, o app GhostTracker / nRF Connect por BLE.
**Pasos:**
1. Conectá (BLE: buscá "GhostTracker"; serial: pyserial 115200 con DTR).
2. Enviá `sys.info`, `sys.status`, `help`.
3. Probá el botón: pulsación corta = navegar, larga = ejecutar. Entrá a "Info".
**Resultado esperado:** `OK|model=GhostTracker ...`, uptime creciente, menú navegable.
**Verificación:** uptime sube entre lecturas = no se reinicia.
**Cómo funciona:** la placa corre un programa (firmware) que escucha texto por dos "caños": el cable USB y una conexión Bluetooth. Vos le mandás palabras (`sys.info`) y te contesta con texto. El mismo mensaje viaja por los dos caños a la vez, así podés controlarla con cable o con el celular. El "uptime" es cuántos segundos lleva prendida sin reiniciarse; si sube, el programa no se colgó.

---

## Lab 1 — Reconocimiento WiFi (encontrar tu propio AP)
**Objetivo:** leer el entorno WiFi e identificar TU red.
**Montaje:** prendé el **hotspot del teléfono Android de pruebas** (Config → Zona WiFi) con un SSID reconocible, ej. `LAB-TEST`.
**Pasos:**
1. `wifi.scan` (con BLE tarda ~10s; por serial ~2s).
2. Buscá `LAB-TEST` en la lista `AP|...`. Anotá su **BSSID**, canal y RSSI.
3. Alejá/acercá el teléfono y repetí: mirá cómo cambia el RSSI.
**Resultado esperado:** tu SSID aparece con su BSSID/canal; RSSI varía con la distancia.
**Verificación:** el BSSID coincide con el MAC del hotspot del teléfono (Config → Acerca de / estado del hotspot).
**Cómo funciona:** todo router/hotspot grita varias veces por segundo un paquete llamado **beacon** que dice "existo, me llamo LAB-TEST, estoy en el canal 6". No hace falta estar conectado ni saber la clave: ese anuncio es público. El scan de la placa recorre los canales, anota cada beacon que escucha y te arma la lista. El RSSI cambia con la distancia porque la señal se debilita con el espacio, como una voz que se escucha más fuerte de cerca.

---

## Lab 2 — Wardriving geoetiquetado
**Objetivo:** mapear APs con coordenadas GPS.
**Montaje:** a cielo abierto (patio/terraza) para tener fix. Hotspot `LAB-TEST` encendido.
**Pasos:**
1. `gps.status` hasta ver `fix>=1` y `sats` > 4 (puede tardar 1-5 min la primera vez).
2. `war.start`. Caminá unos metros. Observá líneas `WARDRIVE|ssid|bssid|ch|rssi|lat|lon|utc`.
3. `war.stop`.
**Resultado esperado:** filas WARDRIVE con lat/lon reales (no `---`).
**Verificación:** pegá un par de lat/lon en un mapa; deben caer donde estás.
**Nota:** bajo techo el fix no llega → lat/lon quedan `---` pero igual lista los APs.
**Cómo funciona:** "wardriving" = pasear registrando qué redes WiFi hay y **en qué lugar físico** estaban. La placa combina dos cosas: el scan WiFi (qué APs escucha) y el GPS (dónde está parada). Por cada red que ve, le pega la coordenada del momento. El GPS funciona escuchando satélites: midiendo cuánto tarda la señal de varios satélites en llegar, calcula tu posición. Necesita ver el cielo porque el techo bloquea esas señales débiles.

---

## Lab 3 — Deauth controlado (SOLO tu hotspot)
**Objetivo:** entender deauth 802.11 viéndolo en tu propia red.
**Montaje:** hotspot `LAB-TEST` en el teléfono Android de pruebas + **un segundo equipo propio** (notebook/otro cel) conectado a ese hotspot. Nada más debe usar esa red.
**Pasos:**
1. `wifi.scan` → anotá el BSSID y canal de `LAB-TEST`.
2. `wifi.allow <BSSID_de_LAB-TEST>` → debe responder `OK|allow+ ...`.
3. `wifi.deauth.start <BSSID_de_LAB-TEST> <canal>`.
4. Observá el segundo equipo: debería **perder la conexión** / reconectar en loop.
5. `wifi.deauth.stop`. El equipo vuelve a conectarse.
**Resultado esperado:** mientras corre el deauth, el cliente propio se desconecta.
**Verificación:** sin `wifi.allow`, el `deauth.start` devuelve `ERR|deauth: bssid no permitido` (la protección funciona).
**Encuadre:** es tu hotspot y tu cliente. Hacerlo contra terceros es delito.
**Cómo funciona:** existe un paquete de "gestión" llamado **deauth** (de-autenticación) que sirve para que un router eche educadamente a un cliente. El problema histórico del WiFi viejo: ese paquete **no está firmado ni cifrado**, así que cualquiera puede *falsificarlo* y mandarlo haciéndose pasar por el router. El cliente lo recibe, cree que el router lo echó, y se desconecta. La placa fabrica ese paquete falso y lo repite. Por eso pusimos la **allowlist**: obliga a habilitar primero el BSSID, para que no puedas apuntarle sin querer a una red ajena.

---

## Lab 4 — Beacon spam (SSIDs falsos)
**Objetivo:** generar redes "fantasma" y verlas en un scanner.
**Montaje:** el teléfono Android de pruebas con la lista de WiFi abierta (o una app tipo WiFi Analyzer).
**Pasos:**
1. `wifi.beacon.start Lab-Ghost,Lab-Test,Lab-ESP`.
2. En el teléfono, actualizá la lista de redes WiFi.
3. `wifi.beacon.stop`.
**Resultado esperado:** aparecen `Lab-Ghost`, `Lab-Test`, `Lab-ESP` en el listado del teléfono; desaparecen al parar.
**Verificación:** los SSID coinciden con los que mandaste.
**Cómo funciona:** es el truco inverso del Lab 1. Si los routers anuncian su red con beacons, nosotros **fabricamos beacons falsos** con nombres inventados. El teléfono no distingue un beacon real de uno fabricado: ve el anuncio y lista la red como si existiera. Como mandamos varios nombres rotando muy rápido, el celular cree que hay muchas redes. No hay ninguna red de verdad detrás; es puro anuncio.

---

## Lab 5 — Reconocimiento BLE
**Objetivo:** descubrir dispositivos BLE propios.
**Montaje:** tené cerca tus dispositivos BLE (el reloj Amazfit, el teléfono con Bluetooth visible, auriculares, etc.).
**Pasos:**
1. `ble.scan` (dura ~5s). Mirá las líneas `BLE|idx|name|rssi|addr`.
2. Identificá tu reloj/teléfono por nombre o por RSSI (acercalo y repetí).
**Resultado esperado:** lista de dispositivos; los tuyos con RSSI alto (cercano).
**Verificación:** el MAC/nombre coincide con tus equipos.
**Cómo funciona:** casi todo lo Bluetooth (relojes, auriculares, parlantes, el celular) emite *advertising*: un paquetito periódico que dice "estoy acá, me llamo X". Sirve para que tu teléfono te muestre la lista de dispositivos antes de aparear. La placa simplemente escucha esos anuncios y te los lista. No te conectás a nada: sólo oís lo que ya está gritando cada aparato.

---

## Lab 6 — LoRa (RSSI, sniff y Meshtastic)
**Objetivo:** usar el SX1262 (antena conectada).
### 6a — RSSI / espectro
1. `lora.rssi` varias veces en 915MHz. `lora.freq 868` y volvé a medir. Comparás ruido de fondo por banda.
### 6b — Sniff + TX entre dos radios
Si tenés **otro nodo LoRa/Meshtastic propio**:
1. `lora.freq` a la frecuencia de tu nodo, `lora.sniff.start`.
2. Generá tráfico en el otro nodo. Deberías ver `LORAPKT|len|rssi|snr|hex`.
3. `lora.tx hola-lab` para transmitir; `lora.sniff.stop`.
### 6c — Malla cerrada con la app Meshtastic
Tenés la app **Meshtastic** en el teléfono Android de pruebas. Opción didáctica:
1. Flasheá **Meshtastic** en un segundo nodo propio (o usá uno que ya tengas) en una región/canal privado.
2. Con GhostTracker en `lora.sniff.start` a esa frecuencia, observá los paquetes mientras la app Meshtastic manda mensajes en tu malla.
**Resultado esperado:** ves actividad LoRa (`LORAPKT`) correlacionada con tu tráfico Meshtastic.
**Verificación:** sin tráfico no hay paquetes; al mandar un mensaje aparecen.
> Nota: GhostTracker **no** decodifica Meshtastic (va cifrado); ves el paquete LoRa crudo. Decodificar/participar en la malla sería un paso futuro (portar el stack Meshtastic).

**Cómo funciona:** LoRa es una radio de **larga distancia y baja velocidad** (banda 433/868/915 MHz según región). En vez de WiFi que llega a metros con muchos datos, LoRa llega a kilómetros pero manda poquito. `lora.rssi` sólo mide cuánto "ruido"/señal hay en esa frecuencia. El **sniff** escucha paquetes crudos que pasan por el aire. Meshtastic es una app que arma una **malla**: los nodos se repiten los mensajes unos a otros para cubrir más zona, y los cifra. Por eso ves que *pasó* un paquete (`LORAPKT`) pero no su contenido: es como ver pasar un sobre cerrado.

---

## Lab 7 — GPS fix completo
**Objetivo:** obtener posición real.
**Montaje:** exterior, cielo despejado.
**Pasos:**
1. `gps.nmea.start`, observá sentencias `$GNGGA/$GNRMC`.
2. Esperá a `fix>=1`. `gps.status` debe dar lat/lon.
3. `gps.nmea.stop`.
**Resultado esperado:** coordenadas reales; primer fix en frío puede tardar minutos.
**Verificación:** las coordenadas caen en tu ubicación en un mapa.
**Cómo funciona:** el chip GPS escucha a varios satélites que dan vueltas a la Tierra. Cada satélite dice la hora exactísima en que mandó su señal; midiendo cuánto tardó en llegar a vos, el chip calcula a qué distancia estás de cada uno, y cruzando varios (como triangular) deduce tu posición. El "primer fix en frío" tarda porque tiene que encontrar los satélites y bajar sus datos de órbita desde cero. Las sentencias `$GNGGA/$GNRMC` son el idioma estándar (**NMEA**) en que el chip reporta hora, posición y cuántos satélites ve.

---

## Lab 8 — Probe request harvesting (recon estilo Pineapple)
**Objetivo:** ver qué redes "recuerdan" y buscan los dispositivos alrededor.
**Montaje:** tené a mano un dispositivo propio y **apagá/prendé su WiFi** o ponelo a buscar redes (así emite probe requests).
**Pasos:**
1. `wifi.sniff.start hop` (salta canales 1/6/11).
2. Observá `SNIFF|...` cada 1s (contadores subiendo) y las líneas `PROBE|mac|ssid|rssi`.
3. Prendé el WiFi de tu teléfono propio desconectado → debería aparecer sondeando SSIDs conocidos.
4. `wifi.sniff.stop`.
**Resultado esperado:** `SNIFF` con `mgmt/beacon` altos; `PROBE` con los SSID que busca tu equipo.
**Verificación:** el MAC del `PROBE` coincide con tu dispositivo (ojo: los celulares usan MAC aleatoria al sondear).
**Cómo funciona:** tu teléfono no espera callado a encontrar WiFi: va **preguntando** en voz alta "¿está la red CasaDeJuan? ¿está OficinaX?" por cada red que alguna vez usó. Eso es un **probe request** y lo manda sin cifrar. Poniendo la placa en modo promiscuo (escucha todo) capturamos esas preguntas: revelan los nombres de redes a las que ese aparato se conectó antes, o sea rastros de dónde estuvo. Es "recon" (reconocimiento): información que los aparatos regalan sin que nadie se los pida. Esto es justo lo que hace un WiFi Pineapple para después ofrecer una red con ese nombre.

## Lab 9 — Evil portal / Rogue AP (evil twin)
**Objetivo:** levantar un AP abierto con captive portal y ver la captura.
> **Solo con tu propio teléfono como "víctima".** Montar un portal para engañar a terceros es ilegal.
**Montaje:** el teléfono Android de pruebas como cliente de prueba.
**Pasos:**
1. `wifi.portal.start LAB-Free-WiFi` → responde `OK|portal.start ... ip=192.168.4.1`.
2. Desde el teléfono, conectate a la red abierta `LAB-Free-WiFi`. Debería saltar el **captive portal** (login).
3. Ingresá datos de prueba (no reales) y enviá. En la consola de GhostTracker verás `PORTAL|user=...|pass=...`.
4. `wifi.portal.stop` → informa `clientes` y `capturas`.
**Resultado esperado:** el portal aparece en el teléfono y lo enviado llega como `PORTAL|...`.
**Verificación (sin teléfono):** desde otra PC/cel, el SSID `LAB-Free-WiFi` aparece en la lista de redes (ya verificado en banco con `nmcli`).
**Cómo funciona:** acá la placa deja de espiar y **se convierte en un router** (AP). Crea una red WiFi abierta (sin clave) con el nombre que elijas. Cuando un teléfono se conecta, cualquier página que intente abrir la placa la **intercepta** y le muestra siempre la misma pantalla de login (eso es un *captive portal*, como el "aceptar términos" del WiFi de un café). El truco del DNS "catch-all" es responder a *cualquier* dirección que pida el teléfono con la IP de la placa, para que no pueda ir a ningún lado salvo a nuestra pantalla. Lo que la persona escriba en ese formulario nos llega como `PORTAL|...`. "Evil twin" = si lo llamás igual que una red conocida, el teléfono puede conectarse solo creyendo que es la de confianza.

## Lab 10 — Captura de handshake (deauth + sniff)
**Objetivo:** forzar un handshake y verlo como EAPOL.
> Solo tu AP (hotspot `LAB-TEST`) y un cliente propio. 
**Montaje:** hotspot propio + cliente propio conectado.
**Pasos:**
1. `wifi.sniff.start <canal_del_hotspot>` (canal fijo = el de tu AP).
2. En paralelo: `wifi.allow <BSSID>` y `wifi.deauth.start <BSSID> <canal>` unos segundos, luego `wifi.deauth.stop`.
3. Al reconectarse el cliente, mirá el contador `eapol` en las líneas `SNIFF|...` → debería incrementarse.
4. `wifi.sniff.stop`.
**Resultado esperado:** `eapol>0` tras el re-handshake.
**Cómo funciona:** cuando un dispositivo se conecta a un WiFi con clave, antes de pasar datos hacen un "apretón de manos" (**handshake**): 4 mensajes (los paquetes **EAPOL**) donde prueban que ambos conocen la clave, sin mandarla en claro. Esos 4 mensajes contienen lo suficiente para que, *offline y con mucho cómputo*, alguien intente adivinar la clave por fuerza bruta. El ataque clásico: mandás un deauth (Lab 3) para que tu cliente se caiga, y cuando **se reconecta** repite el handshake; vos con el sniffer encendido lo capturás. Hoy la placa **detecta y cuenta** esos EAPOL (`eapol>0`), que es la prueba de que los agarró.
**¿Dónde se guardan los .pcap?** Un `.pcap` es el formato de archivo estándar para guardar paquetes capturados (lo abrís después con Wireshark). **Hoy NO se guarda ningún archivo**: la placa sólo los cuenta en vivo, porque este modelo **no tiene PSRAM ni lector de tarjeta SD de fábrica** y la memoria interna es chica para volcar capturas grandes. El plan acordado para guardarlos es uno de dos caminos: (1) **stream al celular** — la placa manda los paquetes por WiFi a la app, y el `.pcap` se arma y guarda en el teléfono (sin hardware extra); o (2) **módulo microSD** — cuando se agregue el lector, se escribe el `.pcap` directo en la tarjeta. Por ahora es "detecta y cuenta"; el guardado es el próximo escalón.

## Lab 11 — BLE spam (popups de emparejamiento)
**Objetivo:** ver los popups estilo "AirPods/SwiftPair/Fast Pair" en tu propio teléfono.
> Solo molestia sobre tus equipos. No lo uses en lugares públicos.
**Pasos:**
1. `ble.spam.start apple` → en un iPhone/iPad propio salta el popup de emparejamiento.
2. `ble.spam.start win` → en una PC Windows propia aparece "Nuevo dispositivo".
3. `ble.spam.start google` / `all` (rota los tres).
4. `ble.spam.stop` → **restaura el advertising de control** (la app puede reconectar).
**Resultado esperado:** popups en los equipos cercanos (verificado en banco: los 3 tipos emitiendo).
**Nota:** la MAC no se randomiza (limitación del wrapper) → algunos Android modernos deduplican el popup.
**Cómo funciona:** Apple, Google y Microsoft inventaron atajos de emparejamiento rápido: cuando tu AirPods/accesorio está cerca, tu teléfono muestra solo un popup lindo para aparearlo. Eso se dispara con un paquete de *advertising* con un formato especial (un "sello" de Apple/Google/Microsoft adentro). La placa **fabrica esos paquetes** con datos de accesorios inventados y los grita rotándolos muy rápido, así los equipos cercanos muestran popups sin parar. Es molestia, no hackeo: no entra a nada, sólo abusa de esa comodidad. Al terminar, la placa tiene que **volver a su advertising normal** (el de control), porque mientras spamea "pisa" ese anuncio y la app no la encontraría.

**¿Se puede apuntarle a UN solo equipo?** Técnicamente **no** en sentido estricto: el advertising BLE es un *broadcast* — el paquete no lleva dirección de destino, lo recibe cualquier aparato en rango. No existe "mandarle el popup solo a tu teléfono". Lo que sí se puede es **limitar el alcance bajando la potencia de transmisión**: en la app, el switch **"Solo mi teléfono (baja potencia)"** pone la radio a ~−21 dBm, con lo que el popup solo aparece en un equipo pegado a la placa (~10–20 cm) y no molestás a los dispositivos legítimos de alrededor. El modo "Amplio" usa máxima potencia (+9 dBm). O sea: no es *direccionar*, es *acercar*.

## Lab 12 — Station sniffer (quién habla con quién)
**Objetivo:** ver qué clientes están conectados a cada AP.
**Montaje:** tu hotspot `LAB-TEST` con un cliente propio conectado y navegando (genera tráfico de datos).
**Pasos:**
1. `wifi.sniff.start <canal_del_hotspot>` (canal fijo).
2. Mirá las líneas `STA|cliente|AP|rssi` y el `sta=<n>` del resumen `SNIFF|...`.
3. `wifi.sniff.stop`.
**Resultado esperado:** aparece tu cliente emparejado con el BSSID de tu AP.
**Verificación:** el MAC del AP coincide con tu hotspot (ya validado en banco: capturó clientes↔AP reales).
**Cómo funciona:** cada paquete de **datos** WiFi lleva adentro las direcciones de quién lo manda y hacia qué AP va (campos "ToDS/FromDS" dicen la dirección del tráfico). Escuchando en promiscuo y leyendo esas direcciones, armás el mapa "este teléfono está usando este router". Es lo que hace Marauder con su lista de *stations*: no te metés en la red, sólo mirás los sobres que pasan y anotás remitente y destinatario.

## Lab 13 — Karma / PineAP (evil twin automático)
**Objetivo:** que la placa aprenda sola qué redes buscan los equipos y las ofrezca.
> Solo con tus equipos. 
**Pasos:**
1. `wifi.karma.start`. La placa escucha probe requests y por cada SSID nuevo emite `KARMA+|<ssid>` y empieza a **beaconearlo**.
2. Poné un equipo propio a buscar WiFi → su probe se "aprende" y aparece la red falsa con ese nombre.
3. `wifi.karma.stop`.
**Resultado esperado:** las redes que busca tu equipo aparecen "mágicamente" como disponibles.
**Cómo funciona:** combina el Lab 8 (cosechar probe requests) con el Lab 4 (beacon falso). Cuando tu teléfono pregunta "¿está CasaDeJuan?", la placa escucha ese nombre y al toque crea una red llamada CasaDeJuan. Es la esencia del **WiFi Pineapple**: en vez de adivinar qué red ofrecer, **le hace caso a lo que el propio dispositivo pide**, así cae más fácil. (La MAC aleatoria de los celulares modernos y WPA3 mitigan bastante esto hoy.)

## Lab 14 — Captura a pcap en el celular (Wireshark)
**Objetivo:** guardar los paquetes capturados como archivo `.pcap` y abrirlo en Wireshark.
**Montaje:** el teléfono Android de pruebas (o una PC) para conectarse al AP de captura y una app/herramienta que reciba TCP.
**Pasos:**
1. `wifi.pcap.start <canal>` → levanta el AP **GhostTracker-PCAP** (clave `ghostcap1234`) y un servidor TCP en `192.168.4.1:4444`.
2. Conectá el teléfono/PC a ese AP. Abrí un cliente TCP a `192.168.4.1:4444` y guardá el stream a un archivo `captura.pcap` (en PC: `nc 192.168.4.1 4444 > captura.pcap`; la app GhostTracker lo hará sola).
3. Generá tráfico en el canal; `wifi.pcap.stat` muestra `pkts`/`bytes` subiendo.
4. `wifi.pcap.stop`. Abrí `captura.pcap` en **Wireshark**.
**Resultado esperado:** Wireshark abre el archivo y muestra frames 802.11 reales.
**Verificación (banco):** el AP `GhostTracker-PCAP` aparece en la lista de redes (validado con nmcli) y `pkts` sube mientras hay un cliente drenando.
**Cómo funciona:** capturar en promiscuo te da los paquetes en RAM, pero esta placa **no tiene SD ni PSRAM** para acumularlos. La solución: la placa se vuelve un AP, tu teléfono se conecta, y por una conexión TCP le **va pasando los paquetes a medida que los captura**, con el encabezado estándar **pcap** adelante. Así el archivo se arma y se guarda en el teléfono, que sí tiene espacio. `.pcap` es el formato universal (lo entiende Wireshark, tcpdump, etc.). Como somos el AP, capturamos el canal de ese AP (captura de un canal fijo).
> Nota: sin cliente conectado la placa descarta (`drop`) porque el buffer se llena; es normal. Cuando SD esté, se podrá además escribir el `.pcap` a la tarjeta.

## Lab 15 — LoRa: espectro y ping entre nodos
**Objetivo:** ver actividad por frecuencia y medir enlace entre dos radios.
### 15a — Espectro
1. `lora.scan 902 928 2` → líneas `LSPEC|freq|rssi`. Las frecuencias con algo cerca dan RSSI más alto (menos negativo).
### 15b — Ping (necesita 2º nodo)
1. En el **nodo B** (otro GhostTracker): `lora.sniff.start` a la misma frecuencia (responde PONG solo).
2. En el **nodo A**: `lora.ping` → `OK|lora.ping rtt=<ms>`.
**Resultado esperado:** 15a siempre anda (barrido de ruido de fondo, validado en banco); 15b da RTT si tenés el segundo nodo.
**Cómo funciona:** el "espectro" es simplemente medir cuánta señal hay en cada frecuencia, una por una, como girar el dial de una radio escuchando dónde hay ruido. El "ping" manda un mensajito y cronometra cuánto tarda en volver la respuesta del otro nodo (RTT = round-trip time): te dice si el enlace existe y qué tan rápido/fuerte es. Es la base para medir alcance LoRa en el campo.

## Lab 16 — Detector de trackers / AirTags (defensivo)
**Objetivo:** detectar si hay un rastreador BLE cerca tuyo.
**Montaje:** si tenés un AirTag/Tile/SmartTag propio, ponelo cerca. ⚠ la placa usa **antena PCB interna**: acercá el dispositivo.
**Pasos:**
1. `ble.track` (escanea ~6s).
2. Mirá las líneas `TRACK|tipo|rssi|addr` (ej. `AirTag/FindMy(separado)`).
**Resultado esperado:** aparecen los trackers cercanos clasificados por tipo.
**Cómo funciona:** los rastreadores (AirTag, etc.) para funcionar **tienen que gritar advertising BLE** así los teléfonos ajenos los reenvían a la nube del fabricante (red "Find My"). Esa misma necesidad los delata: cada marca pone un sello reconocible en su paquete (Apple usa el identificador 0x004C con un tipo 0x12 cuando el AirTag está "separado" de su dueño; Tile usa un UUID de servicio propio). La placa escanea y, si ve esos sellos, te avisa. Es la base de las apps "anti-stalking".

## Lab 17 — Beacon flood (estrés de scanner)
**Objetivo:** inundar el aire de redes falsas aleatorias.
> Molestia sobre tu propio entorno. 
**Pasos:**
1. `wifi.beacon.flood`. En el teléfono, abrí la lista de WiFi → se llena de redes con nombres random.
2. `wifi.beacon.flood.stop`.
**Resultado esperado:** decenas de SSID basura aparecen y desaparecen (validado en banco: ~38 redes extra vistas).
**Cómo funciona:** igual que el beacon spam (Lab 4) pero generando **nombres al azar sin parar**. Satura la lista de redes de cualquier scanner cercano. Es una prueba de estrés/ruido; algunos scanners viejos se trababan con esto.

## Lab 18 — Batería
**Objetivo:** leer el estado de la batería (para uso portátil).
**Pasos:** `sys.batt` → `OK|batt=4.17V (~96%) adc=851mV`.
**Cómo funciona:** la batería se conecta a un **divisor de tensión** (dos resistencias) que baja el voltaje a un rango que el ADC del ESP puede medir sin dañarse. Un pin de control (GPIO2) enciende ese divisor sólo cuando vas a medir (para no gastar batería). El firmware lee el ADC, multiplica por el factor del divisor (~4.9) y estima el porcentaje entre 3.3V (vacío) y 4.2V (lleno). El factor hay que **calibrarlo** comparando con un multímetro.

## Lab 19 — Decodificar Meshtastic (canal por defecto)
**Objetivo:** leer el tráfico de tu propia malla Meshtastic.
**Montaje:** tu nodo/app Meshtastic en **canal por defecto "LongFast"** (clave por defecto), en tu región.
**Pasos:**
1. `mesh.start <freq_de_tu_region>` (US ~906.875, EU ~869.525). Verás `mesh.aes.selftest=ok`.
2. Mandá un mensaje de texto desde la app Meshtastic.
3. Mirá las líneas `MESH|from->to|id|hop|ch|TEXT|rssi/snr|<tu mensaje>`.
4. `mesh.stop`.
**Resultado esperado:** aparece tu mensaje descifrado; otros paquetes muestran `port=N` (posición/telemetría) o `cifrado(otra-clave)` si cambiaste la PSK.
**Verificación:** el texto coincide con lo que mandaste. (AES validado en placa + round-trip en Python.)
**Cómo funciona:** ver la sección "Qué es el decoder Meshtastic" — resumen: el header de 16 bytes (quién→quién, id, saltos) va **en claro**, así que siempre podés mapear la malla; el contenido va en **AES-CTR** pero el canal por defecto usa una **clave pública conocida**, con nonce armado desde `id+from` (que viajan en claro). Con eso se descifra y se saca el texto del protobuf. Si cambian la clave del canal, solo ves metadatos.

## Lab 20 — IR / NFC / sub-GHz 433 (cuando montes el hardware)
**Estado:** los comandos existen pero responden `deshabilitado` hasta conectar el circuito y activar el flag (`FEATURE_IR/NFC/SUBGHZ` en `gt.h`). Ver `HARDWARE.md` para qué comprar y el wiring.
**Cómo funciona (futuro):**
- **Sub-GHz 433 (CC1101):** otra radio, en banda 433MHz, para capturar/reproducir mandos de portón, timbres, sensores (códigos **fijos**; los *rolling* no se clonan por diseño).
- **IR:** un LED infrarrojo + receptor para clonar controles de TV/aire (modula pulsos a 38kHz).
- **NFC (PN532):** lee/emula tarjetas 13.56MHz (como las de acceso).

## Lab 21 — BLE Jammer / disruptor de advertising (SOLO equipo propio)
**Objetivo:** entender y probar la degradación de BLE por saturación del canal, con tu teléfono y tus auriculares.
**Montaje:** tu teléfono intentando escanear/aparear un dispositivo BLE propio; opcional auriculares.
**Pasos:**
1. Desde la app (Rápidos u Ofensivo) → **BLE Jammer** → Iniciar.
2. En el teléfono, poné a buscar dispositivos BLE o a reconectar tus auriculares.
3. Observá que el scan tarda/falla o el pairing se cae. Detené el jammer y verificá que se normaliza.
**Resultado esperado:** mientras el jammer corre, el descubrimiento/pairing BLE cercano se degrada.
**Cómo funciona (base técnica honesta):** el BLE anuncia y descubre dispositivos en **3 canales de advertising** (37/38/39). La placa **inunda esos canales** emitiendo advertisements con datos aleatorios a la máxima tasa posible y a máxima potencia. Un scanner cercano recibe tantísimos anuncios basura que le cuesta "ver" o completar el intercambio con el dispositivo real, y los intentos de conexión/pairing que usan esos canales se entorpecen.
**Límites importantes (no te engañes):**
- **NO es un jammer de RF real.** Un jammer real emite ruido continuo en la banda para tapar *cualquier* señal; eso requiere hardware dedicado (p. ej. HackRF/nRF24 barriendo 2.4 GHz) y **es ilegal** usarlo contra terceros. El ESP32-S3 no puede hacer eso: solo puede *hablar mucho* en los canales de advertising.
- **Es BLE-only.** El ESP32-S3 **no tiene Bluetooth Classic**. El audio de la mayoría de los auriculares va por **A2DP (Classic)**, con su propio salto de frecuencia: **este jammer NO corta el audio ya conectado**. Sí puede entorpecer el *descubrimiento/reconexión* de auriculares que usan BLE para eso.
- Afecta a **todo** el BLE cercano mientras corre (es broadcast): usalo en entorno propio y aislado.

## Lab 22 — nRF24: jammer 2.4 GHz de portadora (banco aislado) ⚠
**Objetivo:** probar un jammer de RF *real* (el único que puede molestar audio Bluetooth Classic) y entender por qué es distinto del "BLE jammer".
**Requisito:** módulo **nRF24L01+** cableado (SPI del LoRa + CSN=7/CE=6). Sin él, `rf24.jam` da `ERR|rf24: no detectado`.
**Montaje:** tu teléfono + auriculares BT propios reproduciendo audio, en un espacio aislado (idealmente jaula/alejado de vecinos). Controlá por **USB** (el jammer te corta la propia BLE).
**Pasos:**
1. `rf24.test` → confirmá `rf24=1`.
2. Poné música por los auriculares BT.
3. `rf24.jam.start 15` (por USB, no por la app: la app se desconecta sola).
4. Observá el corte/los saltos del audio. A los 15s se auto-detiene (o `rf24.jam.stop`).
**Resultado esperado:** mientras barre, el audio BT Classic se entrecorta/cae y el WiFi/BLE cercano también.
**Cómo funciona:** el nRF24 emite **onda continua (CONT_WAVE)** y el firmware le cambia el canal (`RF_CH`) cada ~2ms barriendo 2402–2480 MHz. Como BT Classic salta por 79 canales con AFH (y esquiva interferencia fija), hay que **barrer más rápido de lo que esquiva**: por eso un emisor de un solo canal (o la radio del ESP) no alcanza, y el nRF24 sí.
**Diferencia con el BLE jammer (Lab 21):** aquél inunda *advertising BLE* por protocolo (no toca audio Classic, es legal-ish sobre equipo propio). Éste es **ruido de RF puro**: indiscriminado, tira todo 2.4 GHz, y **operar un jammer suele ser ilegal** aunque sea tu equipo (la RF se escapa a los vecinos). Por eso: banco aislado, auto-stop corto, y criterio.

## Ideas de progresión (siguientes pasos del proyecto)
- Evil portal / captive portal en el AP propio (con la base WiFi ya hecha).
- Captura de handshake/PMKID (ajustar buffers por falta de PSRAM).
- Spam BLE (iOS/Android) como lab de molestia en tus equipos.
- Decodificar/participar en Meshtastic (portar stack).
- Guardado en microSD (cuando se agregue el lector).
