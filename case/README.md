# Carcasa GhostTracker (STL) — estética radio/militar

Carcasa paramétrica para la **Heltec Wireless Tracker** + **18650** + **nRF24L01+** + bahía
**microSD** (a futuro). Dos piezas: **`base.stl`** (cuerpo) y **`lid.stl`** (tapa).

> **Guía de armado completa (BOM, impresión, soportes, cableado, pasos): [`ASSEMBLY.md`](ASSEMBLY.md)**

![Plano interno](plan_annotated.png)

- Dimensiones exteriores: **86.8 × 95.2 × 27.2 mm**.
- Layout en 3 columnas: **módulos (nRF24 + microSD) -X · placa Heltec centro · holder 18650 +X**.
- Posiciones exactas de cada parte y recorte en **`placements.json`**.

## Archivos
| Archivo | Qué es |
|---|---|
| `base.stl` / `lid.stl` | piezas a imprimir |
| `gen_case.py` | generador paramétrico (editá y re-ejecutá para ajustar el fit) |
| `placements.json` | posiciones (mm) de componentes, recortes y tornillos |
| `render_case.py` | genera el plano anotado + vistas 3D |
| `plan_annotated.png` | plano interno con cada parte ubicada |
| `wiring.png` | esquemático de conexiones (soldadura) |
| `base_iso.png` / `lid_iso.png` | vistas 3D |
| `ASSEMBLY.md` | guía completa de armado |

## Regenerar
```bash
pip install trimesh manifold3d numpy matplotlib
python3 gen_case.py        # -> base.stl, lid.stl, placements.json
python3 render_case.py     # -> plan_annotated.png, base_iso.png, lid_iso.png
```
Parámetros clave en `gen_case.py`: `CLR` (holgura de encastre, 0.20 mm/cara), `WALL/FLOOR`,
`IX/IY/IZ` (cavidad), tamaños de componentes, `USB_*`/`ANT_*`/`WIN_*`/`SD_SLOT_*` (recortes).

> **v1 de ajuste:** imprimí primero para validar medidas reales (posición de USB-C, antena,
> TFT, largo del holder) antes de darlo por cerrado. Corregí en `gen_case.py` y regenerá.
