# Encuadre legal y ético

GhostTracker incluye funciones **ofensivas** (deauth, beacon spam, sniffing, TX LoRa). Su uso está sujeto a la ley.

## Reglas
1. **Solo sobre equipos y redes de tu propiedad**, o con **autorización explícita y por escrito** del dueño (pentest).
2. Hacelo en una **red aislada / banco de pruebas**, sin afectar a terceros ni servicios en producción.
3. **Prohibido** y potencialmente delito: deauth, evil portal, captura de handshakes, jamming o interferencia contra redes/dispositivos ajenos.
4. **LoRa / radio**: respetá las bandas y potencias permitidas en tu país (en Argentina, ISM 915MHz). Transmitir sin antena puede dañar el SX1262; acá la antena LoRa está conectada.
5. El espectro BLE/WiFi 2.4GHz es compartido: evitá molestar a vecinos aunque sea "tu" espacio.

## Protecciones del firmware
- **Deauth con allowlist**: `wifi.deauth.start` solo funciona si el BSSID fue habilitado antes con `wifi.allow`. La allowlist arranca vacía → por defecto no se puede deauthear nada.
- Pensado para que el "accidente" sea difícil: tenés que elegir conscientemente tu propio BSSID.

## Descargo
Este proyecto es con fines **educativos y de investigación de seguridad** sobre material propio. El autor/usuario es el único responsable del uso que le dé. Los desarrolladores de las herramientas base (GhostESP, Marauder, RadioLib, etc.) y de este firmware no se responsabilizan por usos indebidos.
