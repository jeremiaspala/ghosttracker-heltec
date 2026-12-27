import json, os, numpy as np, trimesh
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, FancyBboxPatch, Circle
from mpl_toolkits.mplot3d.art3d import Poly3DCollection

CASE=os.path.dirname(os.path.abspath(__file__))
P=json.load(open(f"{CASE}/placements.json"))
EX,EY,EZ=P["case_outer"]["x"],P["case_outer"]["y"],P["case_outer"]["z"]

# ---------- 1) PLANO ANOTADO (top-down del interior de la BASE) ----------
fig,ax=plt.subplots(figsize=(7,7.6))
ax.add_patch(FancyBboxPatch((0,0),EX,EY,boxstyle="round,pad=0,rounding_size=5",
             fill=False,ec="#333",lw=2))
w=P["wall"]
ax.add_patch(Rectangle((w,w),EX-2*w,EY-2*w,fill=False,ec="#888",ls="--",lw=1))
cols={"heltec_board":"#2e7d32","holder_18650":"#c62828","nrf24":"#1565c0","microsd":"#f9a825"}
names={"heltec_board":"Heltec\nTracker","holder_18650":"Holder\n18650","nrf24":"nRF24","microsd":"microSD"}
for k,c in P["components"].items():
    x0,y0=c["cx"]-c["w"]/2,c["cy"]-c["l"]/2
    ax.add_patch(Rectangle((x0,y0),c["w"],c["l"],fc=cols[k],ec="k",alpha=.45,lw=1.2))
    ax.text(c["cx"],c["cy"],names[k],ha="center",va="center",fontsize=9,weight="bold")
# tornillos
for x,y in P["screws"]["positions_xy"]:
    ax.add_patch(Circle((x,y),2.0,fc="#444",ec="k")); 
ax.plot([],[],marker='o',ls='',color='#444',label="Tornillo M3 (x4)")
# cutouts
cu=P["cutouts"]
ax.add_patch(Rectangle((cu["usb_c"]["cx"]-cu["usb_c"]["w"]/2,-1.5),cu["usb_c"]["w"],2.5,fc="k"))
ax.text(cu["usb_c"]["cx"],-4,"USB-C",ha="center",fontsize=8)
ax.add_patch(Circle((cu["lora_sma"]["cx"],EY+0.5),3.5,fc="none",ec="k",lw=1.5))
ax.text(cu["lora_sma"]["cx"],EY+5,"Antena LoRa (SMA)",ha="center",fontsize=8)
ax.add_patch(Rectangle((-1.5,cu["sd_slot"]["cy"]-cu["sd_slot"]["w"]/2),2.5,cu["sd_slot"]["w"],fc="#f9a825",ec="k"))
ax.text(-3,cu["sd_slot"]["cy"],"ranura\nmicroSD",ha="right",va="center",fontsize=7)
ax.add_patch(Rectangle((cu["tft_win"]["cx"]-cu["tft_win"]["w"]/2,cu["tft_win"]["cy"]-cu["tft_win"]["h"]/2),
             cu["tft_win"]["w"],cu["tft_win"]["h"],fc="none",ec="#2e7d32",ls=":",lw=1.5))
ax.text(cu["tft_win"]["cx"],cu["tft_win"]["cy"],"TFT\n(en tapa)",ha="center",va="center",fontsize=7,color="#2e7d32")
ax.set_xlim(-14,EX+6); ax.set_ylim(-8,EY+10); ax.set_aspect("equal"); ax.invert_yaxis()
ax.set_title(f"GhostTracker — plano interno BASE  ({EX:.0f}x{EY:.0f}x{EZ:.0f} mm)")
ax.legend(loc="lower left",fontsize=8); ax.axis("off")
plt.tight_layout(); plt.savefig(f"{CASE}/plan_annotated.png",dpi=130); plt.close()

# ---------- 2) VISTAS 3D de base y tapa ----------
def iso(stl,out,elev,azim,title):
    m=trimesh.load(stl)
    fig=plt.figure(figsize=(6,6)); ax=fig.add_subplot(111,projection="3d")
    pc=Poly3DCollection(m.vertices[m.faces],alpha=1.0)
    pc.set_facecolor("#4a6b4a"); pc.set_edgecolor("none"); pc.set_alpha(0.9); ax.add_collection3d(pc)
    b=m.bounds; ax.set_xlim(b[0][0],b[1][0]); ax.set_ylim(b[0][1],b[1][1]); ax.set_zlim(b[0][2],b[1][2])
    try: ax.set_box_aspect(m.extents)
    except Exception: pass
    ax.view_init(elev=elev,azim=azim); ax.set_title(title); ax.axis("off")
    plt.tight_layout(); plt.savefig(out,dpi=130); plt.close()
iso(f"{CASE}/base.stl",f"{CASE}/base_iso.png",28,-60,"BASE (iso)")
iso(f"{CASE}/lid.stl", f"{CASE}/lid_iso.png", 32,-60,"TAPA (iso, cara interna arriba)")
print("OK renders")
