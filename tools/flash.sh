#!/usr/bin/env bash
# Compila y flashea el firmware GhostTracker en la Heltec Wireless Tracker conectada.
#
# Uso:
#   tools/flash.sh [puerto]        # ej: tools/flash.sh /dev/ttyACM0
#   PORT=/dev/ttyACM1 tools/flash.sh
#   tools/flash.sh --no-build      # solo sube el último binario compilado
#
# Requiere: arduino-cli con el core esp32:esp32 instalado.

set -euo pipefail

FQBN="esp32:esp32:heltec_wireless_tracker"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SKETCH="$ROOT/firmware/GhostTracker"

BUILD=1
PORT="${PORT:-}"
for arg in "$@"; do
  case "$arg" in
    --no-build) BUILD=0 ;;
    /dev/*)     PORT="$arg" ;;
    *) echo "Argumento desconocido: $arg" >&2; exit 2 ;;
  esac
done

# Autodetección del puerto si no se indicó.
if [[ -z "$PORT" ]]; then
  for p in /dev/ttyACM0 /dev/ttyACM1 /dev/ttyUSB0; do
    [[ -e "$p" ]] && { PORT="$p"; break; }
  done
fi
if [[ -z "$PORT" || ! -e "$PORT" ]]; then
  echo "No encontré la placa. Conectala y pasá el puerto: tools/flash.sh /dev/ttyACM0" >&2
  echo "Puertos serie presentes:" >&2
  ls /dev/ttyACM* /dev/ttyUSB* 2>/dev/null >&2 || echo "  (ninguno)" >&2
  exit 1
fi

command -v arduino-cli >/dev/null || { echo "Falta arduino-cli en el PATH." >&2; exit 1; }

echo ">> Placa:  $FQBN"
echo ">> Puerto: $PORT"
echo ">> Sketch: $SKETCH"

if [[ "$BUILD" == "1" ]]; then
  echo ">> Compilando..."
  # --allow-multiple-definition: nuestra override de ieee80211_raw_frame_sanity_check
  # (commands.cpp) debe ganarle a la del libnet80211.a para permitir inyección de deauth.
  arduino-cli compile --fqbn "$FQBN" \
    --build-property "compiler.c.elf.extra_flags=-Wl,--allow-multiple-definition" \
    "$SKETCH"
fi

echo ">> Flasheando..."
arduino-cli upload -p "$PORT" --fqbn "$FQBN" "$SKETCH"

echo ">> Listo. Si la pantalla quedó negra tras el flash (USB nativo S3),"
echo "   desconectá y reconectá el USB una vez."
