#!/usr/bin/env python3
"""
Carcasa paramétrica GhostTracker (Heltec Wireless Tracker) — estética radio/militar.
Produce base.stl + lid.stl + placements.json. Pensada para FDM (Bambu A1/A2, boquilla 0.4).

Layout en 3 columnas (vista de planta, -X a la izquierda):
  [ MÓDULOS -X ]  [ PLACA HELTEC (centro) ]  [ HOLDER 18650 +X ]
    - nRF24 (chip-antena) arriba (+Y, lado antena)   -> bus SPI del LoRa, cerca de la placa
    - microSD SPI 3.3V abajo (-Y), con ranura de tarjeta en la pared -X
Recortes: USB-C (-Y), antena LoRa SMA (+Y, collar), ventana TFT (tapa), ranura microSD (-X).

Convención: coordenadas EXTERIORES (0..EX, 0..EY, 0 piso). La cavidad va de WALL a WALL+IX/IY.
Requiere: trimesh + manifold3d + numpy.  Uso: python gen_case.py
"""
import os, json
import numpy as np
import trimesh
from trimesh.transformations import rotation_matrix as rot

# ------------------------------------------------- parámetros base (mm)
WALL   = 2.6
FLOOR  = 2.6
CLR    = 0.20      # holgura de impresión por cara (encastre tapa-base)
CORNER = 5.0       # radio de esquina vertical

# ------------------------------------------------- componentes (con holgura)
BOARD_L, BOARD_W = 65.48, 28.06          # Heltec Wireless Tracker (PCB real)
HOLDER_L, HOLDER_W, HOLDER_H = 77.0, 20.5, 19.0   # holder 18650
NRF_L, NRF_W = 29.0, 15.5                # nRF24L01+ normal (chip antena)
SD_L, SD_W   = 25.0, 24.0                # breakout microSD SPI 3.3V típico
GAP = 2.0                                # separación entre columnas

# ------------------------------------------------- layout en X (columnas)
MOD_W = max(NRF_W, SD_W) + 2.0           # ancho columna de módulos
MOD_X0  = WALL + 1.5
BOARD_X0 = MOD_X0 + MOD_W + GAP
HOLDER_X0 = BOARD_X0 + BOARD_W + GAP
IX = (HOLDER_X0 - WALL) + HOLDER_W + 1.5
IY = 90.0
IZ = 22.0
EX = IX + 2*WALL
EY = IY + 2*WALL
EZ = IZ + 2*FLOOR

BASE_H = FLOOR + 16.0                     # la base aloja casi todo; la tapa cierra
LID_H  = EZ - BASE_H
LIP, LIP_T = 5.0, 1.6

POST_D, POST_HOLE, POST_H = 5.5, 1.7, 7.0
MScrew = 3.0                             # tornillos de esquina base-tapa (self-tap M3)

# posiciones Y
BOARD_Y0 = WALL + 3.0
BOARD_CX = BOARD_X0 + BOARD_W/2.0
BOARD_CY = BOARD_Y0 + BOARD_L/2.0
HOLDER_CX = HOLDER_X0 + HOLDER_W/2.0
# módulos: nRF arriba (+Y, lado antena), microSD abajo (-Y, ranura en pared -X)
MOD_CX = MOD_X0 + MOD_W/2.0
NRF_CY = WALL + IY - 1.5 - NRF_L/2.0
SD_CY  = WALL + 3.0 + SD_L/2.0

# recortes
USB_W, USB_H, USB_Z = 11.0, 5.5, FLOOR + 6.0
USB_X = BOARD_CX                          # USB-C centrado a la placa, pared -Y
ANT_D, ANT_Z = 7.0, FLOOR + 12.0
ANT_X = BOARD_CX                          # antena LoRa (SMA) pared +Y, centrada a la placa
WIN_W, WIN_H = 23.0, 12.0                 # ventana TFT (activo ~21.7x10.8, 2:1)
WIN_X = BOARD_CX
WIN_Y = (BOARD_Y0 + BOARD_L - 9.0)        # ~9mm del borde superior de la placa
SD_SLOT_W, SD_SLOT_H, SD_SLOT_Z = 15.0, 3.0, FLOOR + 5.0   # ranura microSD en pared -X

def box(sx, sy, sz, cx, cy, cz):
    b = trimesh.creation.box(extents=[sx, sy, sz]); b.apply_translation([cx, cy, cz]); return b

def cyl(d, h, cx, cy, cz, axis='z'):
    c = trimesh.creation.cylinder(radius=d/2.0, height=h, sections=64)
    if axis == 'x': c.apply_transform(rot(np.pi/2, [0, 1, 0]))
    elif axis == 'y': c.apply_transform(rot(np.pi/2, [1, 0, 0]))
    c.apply_translation([cx, cy, cz]); return c

def rounded_box(sx, sy, sz, r, cx, cy, cz):
    parts = [box(sx - 2*r, sy, sz, cx, cy, cz), box(sx, sy - 2*r, sz, cx, cy, cz)]
    for ox in (-(sx/2 - r), (sx/2 - r)):
        for oy in (-(sy/2 - r), (sy/2 - r)):
            parts.append(cyl(2*r, sz, cx + ox, cy + oy, cz))
    return trimesh.boolean.union(parts)

def tray(cx, cy, w, l, h, wall=1.6):
    """bandeja: marco de retención hueco (ribs) donde cae el módulo."""
    outer = box(w + 2*wall, l + 2*wall, h, cx, cy, FLOOR + h/2)
    inner = box(w, l, h*2, cx, cy, FLOOR + h)
    return outer.difference(inner)

def corners_xy():
    m = WALL + 3.4
    return [(m, m), (EX - m, m), (m, EY - m), (EX - m, EY - m)]

# ------------------------------------------------- BASE
def build_base():
    base = rounded_box(EX, EY, BASE_H, CORNER, EX/2, EY/2, BASE_H/2)
    base = base.difference(box(IX, IY, BASE_H, EX/2, EY/2, FLOOR + BASE_H/2))

    # postes placa Heltec (centro)
    posts, holes = [], []
    for dx in (3.0, BOARD_W - 3.0):
        for dy in (3.0, BOARD_L - 3.0):
            px, py = BOARD_X0 + dx, BOARD_Y0 + dy
            posts.append(cyl(POST_D, POST_H, px, py, FLOOR + POST_H/2))
            holes.append(cyl(POST_HOLE, POST_H*2.2, px, py, FLOOR + POST_H))
    base = trimesh.boolean.union([base] + posts)
    base = base.difference(holes)

    # bandejas de módulos (columna -X)
    base = base.union(tray(MOD_CX, NRF_CY, NRF_W, NRF_L, 5.0))     # nRF24
    base = base.union(tray(MOD_CX, SD_CY,  SD_W,  SD_L,  4.0))     # microSD
    # separador entre la columna de módulos y la placa (guía de cables)
    base = base.union(box(1.6, IY - 4, 10.0, BOARD_X0 - GAP/2, EY/2, FLOOR + 5.0))

    # compartimento del HOLDER 18650 (+X): tabiques de retención
    base = base.union(box(2.2, HOLDER_L, 12.0, HOLDER_X0 - GAP/2, EY/2, FLOOR + 6.0))
    base = base.union(box(HOLDER_W, 2.2, 12.0, HOLDER_CX, WALL + 2.0, FLOOR + 6.0))
    base = base.union(box(HOLDER_W, 2.2, 12.0, HOLDER_CX, WALL + HOLDER_L + 2.0, FLOOR + 6.0))

    # bosses de tornillo en esquinas (self-tap M3)
    for cx, cy in corners_xy():
        base = base.union(cyl(8.0, BASE_H - FLOOR, cx, cy, FLOOR + (BASE_H - FLOOR)/2))
        base = base.difference(cyl(MScrew - 0.3, BASE_H*2, cx, cy, BASE_H))

    # recorte USB-C (pared -Y)
    base = base.difference(box(USB_W, WALL*4, USB_H, USB_X, 0, USB_Z))
    # collar + recorte antena LoRa SMA (pared +Y)
    base = base.union(cyl(ANT_D + 7.0, 6.0, ANT_X, EY - WALL, ANT_Z, axis='y'))
    base = base.difference(cyl(ANT_D, WALL*6 + 14, ANT_X, EY, ANT_Z, axis='y'))
    # ranura microSD (pared -X, a la altura del slot del breakout)
    base = base.difference(box(WALL*4, SD_SLOT_W, SD_SLOT_H, 0, SD_CY, SD_SLOT_Z))

    # costillas de agarre (caras largas en X) look militar
    for side_x in (0.6, EX - 0.6):
        for k in range(7):
            yy = WALL + 8 + k * ((IY - 16) / 6.0)
            base = base.union(cyl(3.0, BASE_H*0.55, side_x, yy, BASE_H*0.42, axis='z'))
    return base

# ------------------------------------------------- TAPA
def build_lid():
    lid = rounded_box(EX, EY, LID_H, CORNER, EX/2, EY/2, LID_H/2)
    lid = lid.difference(box(IX, IY, LID_H, EX/2, EY/2, LID_H/2 - FLOOR/2))

    # labio de alineación hacia abajo (con holgura)
    lo = IX - 2*CLR
    lip = box(lo, IY - 2*CLR, LIP, EX/2, EY/2, -LIP/2 + 0.01)
    lip = lip.difference(box(lo - 2*LIP_T, IY - 2*CLR - 2*LIP_T, LIP*2, EX/2, EY/2, -LIP/2))
    for cx, cy in corners_xy():
        lip = lip.difference(cyl(10.0, LIP*3, cx, cy, 0))
    lid = lid.union(lip)

    # ventana TFT + bisel elevado (look panel de radio)
    lid = lid.union(box(WIN_W + 6, WIN_H + 6, 1.6, WIN_X, WIN_Y, LID_H + 0.8))
    lid = lid.difference(box(WIN_W, WIN_H, FLOOR*6, WIN_X, WIN_Y, LID_H))

    # tornillos pasantes + avellanado
    for cx, cy in corners_xy():
        lid = lid.difference(cyl(MScrew + 0.5, LID_H*4, cx, cy, LID_H/2))
        lid = lid.difference(cyl(6.4, 2.2, cx, cy, LID_H - 1.0))

    # chaflanes superiores (45°) look militar
    c = 2.2
    ch = box(EX*1.4, c*2.0, c*2.0, EX/2, 0, LID_H)
    ch.apply_transform(rot(np.pi/4, [1, 0, 0], point=[EX/2, 0, LID_H])); lid = lid.difference(ch)
    ch = box(EX*1.4, c*2.0, c*2.0, EX/2, EY, LID_H)
    ch.apply_transform(rot(-np.pi/4, [1, 0, 0], point=[EX/2, EY, LID_H])); lid = lid.difference(ch)
    ch = box(c*2.0, EY*1.4, c*2.0, 0, EY/2, LID_H)
    ch.apply_transform(rot(-np.pi/4, [0, 1, 0], point=[0, EY/2, LID_H])); lid = lid.difference(ch)
    ch = box(c*2.0, EY*1.4, c*2.0, EX, EY/2, LID_H)
    ch.apply_transform(rot(np.pi/4, [0, 1, 0], point=[EX, EY/2, LID_H])); lid = lid.difference(ch)
    return lid

def placements():
    """posiciones exactas (mm, exterior) para la guía de armado."""
    return {
        "case_outer": {"x": round(EX,2), "y": round(EY,2), "z": round(EZ,2)},
        "wall": WALL, "floor": FLOOR, "clearance": CLR,
        "base_height": round(BASE_H,2), "lid_height": round(LID_H,2),
        "screws": {"type": "M3 self-tapping x 10mm (cabeza avellanada)", "count": 4,
                   "positions_xy": [[round(x,1), round(y,1)] for x,y in corners_xy()]},
        "components": {
            "heltec_board": {"cx": round(BOARD_CX,1), "cy": round(BOARD_CY,1),
                             "w": BOARD_W, "l": BOARD_L, "mount": "4 postes self-tap M3, TFT hacia +Y (ventana)"},
            "holder_18650": {"cx": round(HOLDER_CX,1), "cy": round(EY/2,1),
                             "w": HOLDER_W, "l": HOLDER_L, "mount": "compartimento con tabiques, celda +X"},
            "nrf24":        {"cx": round(MOD_CX,1), "cy": round(NRF_CY,1),
                             "w": NRF_W, "l": NRF_L, "mount": "bandeja -X superior, header hacia la placa (+X), antena hacia +Y"},
            "microsd":      {"cx": round(MOD_CX,1), "cy": round(SD_CY,1),
                             "w": SD_W, "l": SD_L, "mount": "bandeja -X inferior, ranura de tarjeta a la pared -X"},
        },
        "cutouts": {
            "usb_c":   {"wall": "-Y", "cx": round(USB_X,1), "z": round(USB_Z,1), "w": USB_W, "h": USB_H},
            "lora_sma":{"wall": "+Y", "cx": round(ANT_X,1), "z": round(ANT_Z,1), "d": ANT_D},
            "tft_win": {"lid": True, "cx": round(WIN_X,1), "cy": round(WIN_Y,1), "w": WIN_W, "h": WIN_H},
            "sd_slot": {"wall": "-X", "cy": round(SD_CY,1), "z": round(SD_SLOT_Z,1), "w": SD_SLOT_W, "h": SD_SLOT_H},
        },
    }

def main():
    here = os.path.dirname(os.path.abspath(__file__))
    base, lid = build_base(), build_lid()
    base.export(os.path.join(here, "base.stl"))
    lid.export(os.path.join(here, "lid.stl"))
    with open(os.path.join(here, "placements.json"), "w") as f:
        json.dump(placements(), f, indent=2, ensure_ascii=False)
    for name, m in (("base", base), ("lid", lid)):
        print(f"{name}.stl  watertight={m.is_watertight}  bbox={np.round(m.extents,1)}  vol~{m.volume/1000:.1f}cm3")
    print("EX,EY,EZ =", round(EX,1), round(EY,1), round(EZ,1))

if __name__ == "__main__":
    main()
