import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, Circle
import os
CASE=os.path.dirname(os.path.abspath(__file__))

NET={"3V3":"#d32f2f","GND":"#000000","SCK":"#1565c0","MOSI":"#2e7d32",
     "MISO":"#ef6c00","CSN":"#6a1b9a","CE":"#8e24aa","SDCS":"#00838f","BAT":"#6d4c41"}

fig,ax=plt.subplots(figsize=(11,8)); ax.set_xlim(0,100); ax.set_ylim(0,78); ax.axis("off")
ax.set_title("GhostTracker — esquemático de conexiones (bus SPI compartido)",fontsize=14,weight="bold")

def box(x,y,w,h,title,color):
    ax.add_patch(FancyBboxPatch((x,y),w,h,boxstyle="round,pad=0.2,rounding_size=1.2",
                 fc=color,ec="#222",lw=1.5,alpha=.25))
    ax.text(x+w/2,y+h-2.2,title,ha="center",va="top",fontsize=11,weight="bold")

# Heltec (centro-izq) con pines a la derecha
hx,hy,hw,hh=6,10,30,58
box(hx,hy,hw,hh,"Heltec Wireless\nTracker (ESP32-S3)","#607d8b")
hel_pins=[("3V3","3V3",64),("GND","GND",59),("GPIO9  SCK","SCK",53),("GPIO10 MOSI","MOSI",48),
          ("GPIO11 MISO","MISO",43),("GPIO7","CSN",38),("GPIO6","CE",33),("GPIO4","SDCS",28),
          ("BAT +","BAT",20),("BAT -","GND",15)]
hpy={}
for lbl,net,y in hel_pins:
    ax.add_patch(Circle((hx+hw,y),0.7,fc=NET[net],ec="k",zorder=5))
    ax.text(hx+hw-1,y,lbl,ha="right",va="center",fontsize=8)
    hpy[(lbl)]=y

def mod(x,y,w,h,title,color,pins):
    box(x,y,w,h,title,color); py={}
    for lbl,net,yy in pins:
        ax.add_patch(Circle((x,yy),0.7,fc=NET[net],ec="k",zorder=5))
        ax.text(x+1.2,yy,lbl,ha="left",va="center",fontsize=8); py[lbl]=(x,yy,net)
    return py

# nRF24 (arriba der)
nrf=mod(66,44,30,30,"nRF24L01+ (chip antena)","#1565c0",
    [("VCC 3V3","3V3",69),("GND","GND",65),("CE","CE",61),("CSN","CSN",57),
     ("SCK","SCK",53),("MOSI","MOSI",49),("MISO","MISO",45.5)])
# microSD (abajo der)
sd=mod(66,13,30,24,"microSD SPI 3.3V\n(a futuro)","#f9a825",
    [("VCC 3V3","3V3",33),("GND","GND",29.5),("CS","SDCS",26),("SCK","SCK",22.5),
     ("MOSI/DI","MOSI",19),("MISO/DO","MISO",15.5)])
# 18650 (abajo izq)
bat=mod(6,-1,26,8,"Holder 18650 (3.7V)","#6d4c41",
    [("+","BAT",4.5),("-","GND",1.5)])

def wire(p1,p2,net):
    ax.annotate("",xy=p2,xytext=p1,arrowprops=dict(arrowstyle="-",color=NET[net],lw=2,alpha=.85,
                connectionstyle="arc3,rad=0.12"))

# conexiones Heltec -> nRF24
def hp(lbl): return (hx+hw,hpy[lbl])
wire(hp("3V3"),(66,69),"3V3"); wire(hp("GND"),(66,65),"GND")
wire(hp("GPIO6"),(66,61),"CE"); wire(hp("GPIO7"),(66,57),"CSN")
wire(hp("GPIO9  SCK"),(66,53),"SCK"); wire(hp("GPIO10 MOSI"),(66,49),"MOSI"); wire(hp("GPIO11 MISO"),(66,45.5),"MISO")
# Heltec -> microSD
wire(hp("3V3"),(66,33),"3V3"); wire(hp("GND"),(66,29.5),"GND"); wire(hp("GPIO4"),(66,26),"SDCS")
wire(hp("GPIO9  SCK"),(66,22.5),"SCK"); wire(hp("GPIO10 MOSI"),(66,19),"MOSI"); wire(hp("GPIO11 MISO"),(66,15.5),"MISO")
# Heltec BAT -> 18650
wire(hp("BAT +"),(32,4.5),"BAT"); wire(hp("BAT -"),(32,1.5),"GND")

# leyenda
ax.text(2,74,"Bus SPI compartido con el LoRa SX1262 (NSS=8). nRF24 CSN=7/CE=6, microSD CS=4.",fontsize=9,style="italic")
ax.text(2,71.5,"Cap 10uF entre VCC-GND del nRF24. Usar celda 18650 PROTEGIDA. microSD = firmware a futuro.",fontsize=9,style="italic",color="#b71c1c")
plt.tight_layout(); plt.savefig(f"{CASE}/wiring.png",dpi=130); plt.close()
print("OK wiring.png")
