# Web Flash (ESP Web Tools)

Flashea el firmware GhostTracker en la Heltec Wireless Tracker desde el navegador, por WebSerial.
No requiere instalar nada; solo **Chrome/Edge de escritorio** sobre **HTTPS**.

## Publicar en GitHub Pages
1. Repo → **Settings → Pages**.
2. **Source**: `Deploy from a branch`. **Branch**: `main`, carpeta `/docs`. Guardar.
3. Queda publicado en `https://jeremiaspala.github.io/ghosttracker-heltec/webflash/`.

## Contenido
- `index.html` — página con el botón de flasheo (`esp-web-install-button`).
- `manifest.json` — define el chip (ESP32-S3) y las partes con sus offsets.
- `firmware/` — binarios: `bootloader.bin` (0x0), `partitions.bin` (0x8000),
  `boot_app0.bin` (0xe000), `app.bin` (0x10000).

## Actualizar el firmware servido
Recompilar y recopiar las 4 partes:

```bash
arduino-cli compile --fqbn esp32:esp32:heltec_wireless_tracker --output-dir /tmp/gtbuild firmware/GhostTracker
cp /tmp/gtbuild/GhostTracker.ino.bootloader.bin docs/webflash/firmware/bootloader.bin
cp /tmp/gtbuild/GhostTracker.ino.partitions.bin docs/webflash/firmware/partitions.bin
cp /tmp/gtbuild/GhostTracker.ino.bin            docs/webflash/firmware/app.bin
# boot_app0.bin solo cambia si cambia el core esp32
```

Subir la `version` en `manifest.json` y en `index.html`.
