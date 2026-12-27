# GhostTracker — carcasa y armado

Carcasa paramétrica FDM (estética radio/militar) para la **Heltec Wireless Tracker**
con **holder 18650**, **nRF24L01+** y bahía **microSD** (a futuro). Impresa en Bambu A1/A2.

> Dimensiones exteriores: **86.8 × 95.2 × 27.2 mm**. Dos piezas: `base.stl` + `lid.stl`.
> Generadas con `gen_case.py` (parámetrico). Posiciones exactas en `placements.json`.

![Plano interno](plan_annotated.png)

## 1. Propósito

GhostTracker es un "Flipper" propio sobre la Heltec Wireless Tracker: firmware de
ciberseguridad/mesh (WiFi, BLE, LoRa, GPS) controlable por **botón + pantalla** (standalone),
por **USB serial** y por **app Android (BLE)**. La carcasa aloja la placa + batería 18650 +
el módulo nRF24 (jammer 2.4 GHz) y deja lugar para una microSD futura.

## 2. Lista de materiales (BOM)

| Cant | Ítem | Notas |
|---|---|---|
| 1 | Heltec Wireless Tracker | ESP32-S3, LoRa SX1262, GPS UC6580, TFT ST7735 |
| 1 | Holder 18650 | el que ya tenés (~77 × 20.5 × 19 mm) |
| 1 | Celda 18650 **protegida** | 3.7 V. Protegida (o confiar en la protección de la placa) |
| 1 | nRF24L01+ (chip antena) | variante normal (no +PA+LNA) |
| 1 | Cap 10 µF | electrolítico/cerámico, entre VCC-GND del nRF24 |
| 1 | Antena LoRa SMA/u.FL | la del kit Heltec (sale por el collar +Y) |
| — | Cable AWG28-30 | para el cableado de módulos |
| 4 | **Tornillos M3 × 10 mm self-tapping, cabeza avellanada** | unión tapa-base |
| 1 | (futuro) breakout microSD SPI **3.3 V** | "for ESP32 / 3.3V" (evitar los 5V con AMS1117) |

Filamento sugerido: **PETG** (mejor temp/UV para uso de campo) o PLA. Color olivo/negro/tan.

## 3. Impresión (Bambu A1/A2, boquilla 0.4)

| Parámetro | Base | Tapa |
|---|---|---|
| Orientación | cavidad **hacia arriba** (piso sobre la cama) | cara interna **hacia arriba** (el techo sobre la cama) |
| Soportes | **no** (paredes verticales; postes y tabiques salen sin soporte) | **sí, solo** bajo el **collar/bisel de la ventana TFT** y el **avellanado** de los tornillos; "support on build plate only" |
| Capa | 0.2 mm | 0.2 mm |
| Perímetros | 3 | 3 |
| Relleno | 15–20 % | 15–20 % |
| Brim | opcional (5 mm) si warpea PETG | opcional |

- El **collar de la antena** (semicilindro en +Y) imprime sin soporte (es un puente corto).
- La **ranura de la microSD** (pared -X) y el **recorte USB-C** (pared -Y) son aberturas
  laterales: no requieren soporte.
- Tolerancia de encastre tapa-base ya incluida: **CLR = 0.20 mm/cara**. Si queda flojo/apretado,
  ajustá `CLR` en `gen_case.py` y regenerá.

## 4. Dónde va cada parte (ver plano arriba)

Columnas (vista de planta, -X izquierda → +X derecha):

- **Columna -X (módulos):**
  - **nRF24** arriba (+Y, lado antena): bandeja con marco de retención. Header **hacia la placa (+X)**
    para cables cortos; **chip antena hacia +Y** (lejos de la batería).
  - **microSD** abajo (-Y): bandeja; el **slot de la tarjeta mira a la pared -X** (hay ranura
    para meter/sacar la SD sin abrir).
- **Columna centro (placa Heltec):** sobre **4 postes** (self-tap M3). **TFT hacia +Y**, alineada
  a la **ventana de la tapa**. USB-C sale por la pared -Y.
- **Columna +X (batería):** **holder 18650** sujeto por tabiques; celda con el **+ hacia -Y**
  (lado USB) para acercarlo a los pads de batería.

**Recortes:** USB-C (pared -Y) · antena LoRa SMA + collar (pared +Y) · ranura microSD (pared -X)
· ventana TFT (en la tapa). Tornillos M3 en las 4 esquinas.

## 5. Cableado (soldadura)

![Esquemático](wiring.png)

Bus SPI **compartido** con el LoRa SX1262 (el LoRa usa NSS=8; cada módulo tiene su propio CS):

| Señal | Heltec (GPIO) | nRF24 | microSD (futuro) |
|---|---|---|---|
| 3V3 | 3V3 | VCC | VCC |
| GND | GND | GND | GND |
| SCK | **GPIO9** | SCK | SCK |
| MOSI | **GPIO10** | MOSI | MOSI/DI |
| MISO | **GPIO11** | MISO | MISO/DO |
| CS/CSN | nRF24 → **GPIO7** · SD → **GPIO4** | CSN | CS |
| CE | **GPIO6** | CE | — |

**Batería:** holder **+ → BAT+** de la placa, holder **- → BAT-/GND**. La Heltec carga la celda
por USB (cargador onboard). Usá **celda protegida**.

Notas importantes:
- **Cap 10 µF** entre VCC y GND del nRF24 (pegado al módulo): sin eso el nRF24 resetea bajo carga RF.
- nRF24 y microSD comparten SCK/MOSI/MISO; solo cambian el CS → se pueden montar ambos.
- GPIO6/7 chocan con pines candidatos de NFC/subghz: montá **un set de módulos por vez** o reasigná.
- El firmware **autodetecta** el nRF24 por SPI (`rf24.test` → `rf24=1`). La microSD es firmware a futuro.

## 6. Pasos de armado

1. Imprimí `base.stl` y `lid.stl`. Limpiá soportes del bisel TFT y avellanados.
2. Soldá los módulos a la placa según la tabla (cables cortos; dejá el cap del nRF24).
3. Pegá/encajá el nRF24 y (si lo tenés) la microSD en sus bandejas -X. Verificá que el slot SD
   quede frente a la ranura.
4. Atornillá la placa a los 4 postes (TFT hacia la ventana).
5. Colocá el holder 18650 en la columna +X; soldá +/- a los pads de batería. Meté la celda.
6. Enroscá la antena LoRa por el collar +Y. Pasá el USB-C por su recorte.
7. Cerrá con la tapa (el labio entra con holgura) y poné los **4 tornillos M3 × 10**.

## 7. Regenerar / ajustar

```bash
python3 gen_case.py          # -> base.stl, lid.stl, placements.json
python3 render_case.py       # -> plan_annotated.png, base_iso.png, lid_iso.png (requiere matplotlib)
```
Parámetros clave en `gen_case.py`: `CLR` (holgura), `WALL/FLOOR`, tamaños de componentes,
`IX/IY/IZ` (cavidad). Todo en mm.

## 8. Encuadre

Equipo propio, uso sobre red/equipos propios y aislados. El nRF24 (jammer de RF) es
indiscriminado y su operación suele ser ilegal: **solo banco aislado**. Ver `docs/LABS.md` y `docs/LEGAL.md`.
