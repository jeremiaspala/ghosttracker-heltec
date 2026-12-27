#!/usr/bin/env python3
"""Consola serial interactiva para GhostTracker (Heltec, USB-CDC nativo).
Abre el puerto con DTR=True (obligatorio en HWCDC) y hace de REPL:
escribís un comando -> lo manda -> imprime las respuestas en vivo.

Uso:
  python3 gtconsole.py              # autodetecta /dev/ttyACM0
  python3 gtconsole.py /dev/ttyACM1

Comandos útiles del firmware: help, sys.info, sys.batt, wifi.scan, ble.scan,
lora.rssi, gps.status, mesh.start, ...   (escribí 'help' y Enter)
Salir: Ctrl-C o 'quit'.
"""
import sys, time, threading
try:
    import serial
except ImportError:
    sys.exit("Falta pyserial. Instalá: pip install --user pyserial")

port = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyACM0"
try:
    s = serial.Serial(port, 115200, timeout=0.1)
    s.dtr = True; s.rts = False
except Exception as e:
    sys.exit(f"No pude abrir {port}: {e}")

time.sleep(2.0)                      # esperar el reset/enumeración
s.reset_input_buffer()
print(f"[conectado a {port} @115200, DTR=on]  (escribí 'help', salir con Ctrl-C)\n")

running = True
def reader():
    buf = b""
    while running:
        data = s.read(256)
        if data:
            buf += data
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                print(line.decode("utf-8", "replace").rstrip())
        else:
            time.sleep(0.01)

t = threading.Thread(target=reader, daemon=True)
t.start()
try:
    for raw in sys.stdin:
        cmd = raw.strip()
        if cmd in ("quit", "exit"):
            break
        s.write((cmd + "\n").encode()); s.flush()
except KeyboardInterrupt:
    pass
finally:
    running = False
    time.sleep(0.2)
    s.close()
    print("\n[cerrado]")
