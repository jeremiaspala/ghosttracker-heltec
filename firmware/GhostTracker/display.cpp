#include "gt.h"
#include "HT_st7735.h"
#include <math.h>

static HT_st7735 tft;

// ===================== Tema "hacker" (verde matrix) =====================
#define COL_BG     ST7735_BLACK
#define COL_ACC    ST7735_GREEN                      // verde brillante
#define COL_DIM    ST7735_COLOR565(0, 170, 40)       // verde apagado (items)
#define COL_HDR    ST7735_COLOR565(0, 80, 20)        // verde oscuro (track/bordes)
#define COL_SELBG  ST7735_GREEN                       // fondo del seleccionado
#define COL_SELFG  ST7735_BLACK                       // texto del seleccionado
#define COL_WARN   ST7735_YELLOW
#define COL_ALERT  ST7735_RED

// --- Menú jerárquico (categorías -> funciones) ---
// Nodo: cmd!=null => acción. kids!=null => submenú. ambos null => "< Volver".
// cmd que empieza con '@' => acción especial manejada acá (picker de AP), no se dispatcha.
struct MNode { const char* label; const char* cmd; const MNode* kids; uint8_t nkids; };

static const MNode PTPL[] = {
  { "< Volver",   nullptr,               nullptr, 0 },
  { "Generico",   "wifi.portal.tpl 0",   nullptr, 0 },
  { "Google",     "wifi.portal.tpl 1",   nullptr, 0 },
  { "Facebook",   "wifi.portal.tpl 2",   nullptr, 0 },
  { "Microsoft",  "wifi.portal.tpl 3",   nullptr, 0 },
};
static const MNode WIFI[] = {
  { "< Volver",        nullptr,                     nullptr, 0 },
  { "Scan",            "wifi.scan",                 nullptr, 0 },
  { "Deauth (elegir)", "@deauth",                   nullptr, 0 },
  { "Deauth STOP",     "wifi.deauth.stop",          nullptr, 0 },
  { "Portal tpl >",    nullptr,                     PTPL,    5 },
  { "Portal Free WiFi","wifi.portal.start Free WiFi",nullptr, 0 },
  { "Evil portal",     "@portal",                   nullptr, 0 },
  { "Karma+Portal",    "@karmap",                   nullptr, 0 },
  { "Portal STOP",     "wifi.portal.stop",          nullptr, 0 },
  { "Sniffer",         "wifi.sniff.toggle",         nullptr, 0 },
  { "Handshake cap",   "wifi.handshake.start 1",    nullptr, 0 },
  { "Captura STOP",    "wifi.handshake.stop",       nullptr, 0 },
  { "Karma/PineAP",    "wifi.karma.toggle",         nullptr, 0 },
  { "Karma: ver SSIDs","@karmav",                   nullptr, 0 },
  { "Beacon flood",    "wifi.beacon.flood.toggle",  nullptr, 0 },
  { "Wardrive",        "war.toggle",                nullptr, 0 },
};
static const MNode BLE_M[] = {
  { "< Volver",      nullptr,            nullptr, 0 },
  { "Trackers",      "ble.track",        nullptr, 0 },
  { "Scan BLE",      "ble.scan",         nullptr, 0 },
  { "Spam (All)",    "ble.spam.toggle",  nullptr, 0 },
  { "BLE Jammer",    "ble.jam.toggle",   nullptr, 0 },
  { "nRF24 Jam 15s", "rf24.jam.start",   nullptr, 0 },
};
static const MNode LORA[] = {
  { "< Volver",   nullptr,              nullptr, 0 },
  { "RSSI",       "lora.rssi",          nullptr, 0 },
  { "Sniff",      "lora.sniff.toggle",  nullptr, 0 },
  { "Espectro",   "lora.scan",          nullptr, 0 },
  { "Ping",       "lora.ping",          nullptr, 0 },
  { "Meshtastic", "mesh.toggle",        nullptr, 0 },
};
static const MNode GPSM[] = {
  { "< Volver",     nullptr,            nullptr, 0 },
  { "Mi ubicacion", "@geo",             nullptr, 0 },
  { "Status",       "gps.status",       nullptr, 0 },
  { "NMEA",         "gps.nmea.toggle",  nullptr, 0 },
  { "Wardrive",     "war.toggle",       nullptr, 0 },
};
static const MNode SYS[] = {
  { "< Volver", nullptr,      nullptr, 0 },
  { "Bateria",  "sys.batt",   nullptr, 0 },
  { "Info",     "sys.info",   nullptr, 0 },
  { "Estado",   "sys.status", nullptr, 0 },
  { "Apagar",   "sys.off",    nullptr, 0 },
};
static const MNode ROOT[] = {
  { "WiFi >",    nullptr, WIFI, 16 },
  { "BLE >",     nullptr, BLE_M, 6 },
  { "LoRa >",    nullptr, LORA, 6 },
  { "GPS >",     nullptr, GPSM, 5 },
  { "Sistema >", nullptr, SYS, 5 },
  { "Acerca de", "@about", nullptr, 0 },
};

#define VIS 7                    // filas visibles (y = 14 + k*9, k=0..6)
struct Frame { const MNode* menu; uint8_t n; uint8_t sel; uint8_t top; };
static Frame stk[4];
static int depth = 0;
#define CURMENU (stk[depth].menu)
#define CURN    (stk[depth].n)
#define CURSEL  (stk[depth].sel)
#define CURTOP  (stk[depth].top)

enum Screen { SCR_SPLASH, SCR_MENU, SCR_LOG, SCR_SCANNING, SCR_APPICK, SCR_KARMA,
              SCR_KARMAPICK, SCR_ABOUT, SCR_INTRO, SCR_GEO };
static Screen screen = SCR_MENU;
static int pendingAction = 0;    // 1=deauth, 2=portal (tras el scan)
static int introKind = 0;        // categoría de la intro animada (0..4)
static uint32_t introStart = 0;
static int apSel = 0, apTop = 0;
static int kSel = 0, kTop = 0, kLastCount = -1;
static bool karmaViewOnly = false;   // true = solo ver SSIDs cosechados, sin levantar portal

static String logLines[4];
static int logCount = 0;
static int lastBle = -1, lastFix = -1, lastSats = -1;

static int readBattPct() {
  pinMode(PIN_VBAT_CTRL, OUTPUT); digitalWrite(PIN_VBAT_CTRL, HIGH); delay(20);
  int mv = 0; for (int k = 0; k < 8; k++) mv += analogReadMilliVolts(PIN_VBAT_ADC);
  mv /= 8; digitalWrite(PIN_VBAT_CTRL, LOW);
  float v = mv * 4.9f / 1000.0f;                       // divisor ~4.9 (a calibrar)
  return (int)constrain((v - 3.3f) / (4.2f - 3.3f) * 100.0f, 0.0f, 100.0f);
}

static void drawStatusBar(bool force) {
  char buf[48];
  if (force) {
    tft.st7735_fill_rectangle(0, 0, 160, 11, COL_BG);
    tft.st7735_fill_rectangle(0, 11, 160, 1, COL_ACC);    // línea separadora
  }
  if (force || (int)g_bleConnected != lastBle) {
    lastBle = g_bleConnected;
    snprintf(buf, sizeof buf, "gt@%s", g_bleConnected ? "ble" : "usb");
    tft.st7735_write_str(2, 1, buf, Font_7x10, COL_ACC, COL_BG);
  }
  static uint32_t lastBattMs = 0; static int lastPct = -1;
  if (force || lastPct < 0 || millis() - lastBattMs > 30000) {
    lastBattMs = millis(); lastPct = readBattPct();
    snprintf(buf, sizeof buf, "%3d%%", lastPct);
    uint16_t c = lastPct > 50 ? COL_ACC : (lastPct > 20 ? COL_WARN : COL_ALERT);
    tft.st7735_write_str(58, 1, buf, Font_7x10, c, COL_BG);
  }
  if (force || g_gpsFix != lastFix || g_gpsSats != lastSats) {
    lastFix = g_gpsFix; lastSats = g_gpsSats;
    snprintf(buf, sizeof buf, "fix%d s%d ", g_gpsFix, g_gpsSats);
    tft.st7735_write_str(96, 1, buf, Font_7x10,
                         g_gpsFix > 0 ? COL_ACC : COL_WARN, COL_BG);
  }
}

// barra de scroll vertical a la derecha (si hay más items que filas visibles)
static void drawScrollbar(int top, int vis, int n, int y0, int h) {
  if (n <= vis) return;
  int x = 157;
  tft.st7735_fill_rectangle(x, y0, 3, h, COL_HDR);
  int th = h * vis / n; if (th < 5) th = 5;
  int ty = y0 + (int)((long)(h - th) * top / (n - vis));
  tft.st7735_fill_rectangle(x, ty, 3, th, COL_ACC);
}

static String pad22(const String& s) {
  String o = s.substring(0, 22);
  while (o.length() < 22) o += ' ';
  return o;
}

// --- texto de ancho fijo + marquee (desliza el nombre largo del seleccionado) ---
static uint32_t marqLast = 0;
static int marqOff = 0;          // desplazamiento actual del marquee (en chars)
static int marqLen = 0;          // largo del texto seleccionado (0 = no desliza)

static String fixedField(const String& s, int win) {
  String o = s.substring(0, win);
  while ((int)o.length() < win) o += ' ';
  return o;
}
// Devuelve SIEMPRE 'win' chars. Si el texto entra, lo paddea; si no, lo desliza.
static String marquee(const String& full, int win) {
  if ((int)full.length() <= win) return fixedField(full, win);
  String s = full + "   ";                 // separador al dar la vuelta
  int period = s.length();
  String out;
  for (int i = 0; i < win; i++) out += s[(marqOff + i) % period];
  return out;
}
static void marqReset(int len, int win) {  // al cambiar de selección
  marqOff = 0; marqLast = millis();
  marqLen = (len > win) ? len : 0;          // solo desliza si no entra
}

// --- render del menú con scroll (ventana de 'vis' filas) ---
static void ensureVisible(int sel, int& top, int n, int vis) {
  if (sel < top) top = sel;
  else if (sel >= top + vis) top = sel - vis + 1;
  if (top > n - vis) top = (n > vis) ? n - vis : 0;
  if (top < 0) top = 0;
}
static void drawMenuReal() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, COL_BG);
  int top = CURTOP;
  char buf[26];
  for (int k = 0; k < VIS; k++) {
    int idx = top + k;
    if (idx >= CURN) break;
    int y = 14 + k * 9;
    bool sel = (idx == CURSEL);
    uint16_t fg = sel ? COL_SELFG : COL_DIM;
    uint16_t bg = sel ? COL_SELBG : COL_BG;
    tft.st7735_fill_rectangle(0, y - 1, 160, 9, bg);
    snprintf(buf, sizeof buf, "%c %s", sel ? '>' : ' ', CURMENU[idx].label);
    tft.st7735_write_str(2, y, buf, Font_7x10, fg, bg);
  }
  drawScrollbar(top, VIS, CURN, 13, 66);
}

static void drawScanning() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, COL_BG);
  tft.st7735_write_str(6, 30, "[*] escaneando wifi", Font_7x10, COL_ACC, COL_BG);
  tft.st7735_write_str(6, 44, "    aguarda...",      Font_7x10, COL_DIM, COL_BG);
}

#define AP_WIN 11                            // chars visibles del SSID en el picker de APs
// idx lógico: 0 = "< volver"; 1..n = AP g_uiAp[idx-1]
static void drawApRow(int idx, int k) {
  int y = 24 + k * 9;
  bool sel = (idx == apSel);
  uint16_t fg = sel ? COL_SELFG : COL_DIM;
  uint16_t bg = sel ? COL_SELBG : COL_BG;
  tft.st7735_fill_rectangle(0, y - 1, 157, 9, bg);
  if (idx == 0) {
    char buf[16]; snprintf(buf, sizeof buf, "%c< volver", sel ? '>' : ' ');
    tft.st7735_write_str(2, y, buf, Font_7x10, fg, bg);
    return;
  }
  const UiAp& ap = g_uiAp[idx - 1];
  String name = ap.ssid[0] ? String(ap.ssid) : String("<oculto>");
  String nm = sel ? marquee(name, AP_WIN) : fixedField(name, AP_WIN);
  char buf[36];
  snprintf(buf, sizeof buf, "%c%s c%d %d", sel ? '>' : ' ', nm.c_str(), ap.ch, ap.rssi);
  tft.st7735_write_str(2, y, buf, Font_7x10, fg, bg);
}
static void drawApPicker() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, COL_BG);
  const char* hdr = (pendingAction == 1) ? "// deauth: target?" : "// portal: target?";
  tft.st7735_write_str(2, 13, hdr, Font_7x10, COL_ACC, COL_BG);
  int nTot = g_uiApCount + 1;                 // +1 por "< volver"
  for (int k = 0; k < VIS - 1; k++) {         // 6 filas (una la ocupa el header)
    int idx = apTop + k;
    if (idx >= nTot) break;
    drawApRow(idx, k);
  }
  drawScrollbar(apTop, VIS - 1, nTot, 23, 55);
}

static void drawKarma() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, COL_BG);
  tft.st7735_write_str(2, 14, "// karma: cosechando", Font_7x10, COL_ACC, COL_BG);
  char b[24]; snprintf(b, sizeof b, "ssids capturados: %d", ui_karma_count());
  tft.st7735_write_str(2, 30, b, Font_7x10, COL_DIM, COL_BG);
  kLastCount = ui_karma_count();
  tft.st7735_write_str(2, 52, "[corto] cancelar",   Font_7x10, COL_DIM, COL_BG);
  tft.st7735_write_str(2, 63, "[largo] elegir ssid", Font_7x10, COL_DIM, COL_BG);
}
#define KARMA_WIN 21                         // chars visibles del SSID cosechado
// idx lógico: 0 = "< volver"; 1..n = SSID cosechado (idx-1)
static void drawKarmaRow(int idx, int k) {
  int y = 24 + k * 9;
  bool sel = (idx == kSel);
  uint16_t fg = sel ? COL_SELFG : COL_DIM;
  uint16_t bg = sel ? COL_SELBG : COL_BG;
  tft.st7735_fill_rectangle(0, y - 1, 157, 9, bg);
  if (idx == 0) {
    char buf[16]; snprintf(buf, sizeof buf, "%c< volver", sel ? '>' : ' ');
    tft.st7735_write_str(2, y, buf, Font_7x10, fg, bg);
    return;
  }
  String name = ui_karma_ssid(idx - 1);
  String nm = sel ? marquee(name, KARMA_WIN - 1) : fixedField(name, KARMA_WIN - 1);
  char buf[26];
  snprintf(buf, sizeof buf, "%c%s", sel ? '>' : ' ', nm.c_str());
  tft.st7735_write_str(2, y, buf, Font_7x10, fg, bg);
}
static void drawKarmaPicker() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, COL_BG);
  tft.st7735_write_str(2, 13, "// karma: clonar?", Font_7x10, COL_ACC, COL_BG);
  int nTot = ui_karma_count() + 1;            // +1 por "< volver"
  for (int k = 0; k < VIS - 1; k++) {
    int idx = kTop + k; if (idx >= nTot) break;
    drawKarmaRow(idx, k);
  }
  drawScrollbar(kTop, VIS - 1, nTot, 23, 55);
}

static void drawLogBody() {
  String mode = "> " + g_mode;
  tft.st7735_write_str(2, 13, pad22(mode).c_str(), Font_7x10, COL_ACC, COL_BG);
  for (int i = 0; i < 4; i++)
    tft.st7735_write_str(2, 25 + i * 11, pad22(logLines[i]).c_str(),
                         Font_7x10, COL_DIM, COL_BG);
}
static void drawLogFull() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, COL_BG);
  drawLogBody();
}
static void drawLogUpdate() { drawLogBody(); }

// ===================== Acerca de (fantasmita animado) =====================
// Fantasma pixel-art 8x8 bloques. El bit mas significativo = columna izquierda.
static const uint8_t GHOST[8] = {
  0b00111100,
  0b01111110,
  0b11111111,
  0b11111111,
  0b11111111,
  0b11111111,
  0b11111111,
  0b11011011,   // "patitas"
};
#define GBS 4                // tamaño de bloque (px)
#define GX  14               // x del fantasma
#define GY  26               // y base (sin bob)
static int aboutFrame = 0;

// Dibuja el fantasma (flotando + pupilas) en la posición dada.
static void drawGhostAt(int gx, int gy) {
  static const int bobT[8] = {0, 1, 2, 3, 4, 3, 2, 1};
  static const int pdxT[8] = {0, 0, 1, 1, 0, 0, -1, -1};
  int bob = bobT[aboutFrame & 7];
  int pdx = pdxT[aboutFrame & 7];
  tft.st7735_fill_rectangle(gx - 2, gy - 2, 8 * GBS + 4, 8 * GBS + 8, COL_BG);  // limpiar franja
  int oy = gy + bob;
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 8; c++)
      if (GHOST[r] & (0x80 >> c))
        tft.st7735_fill_rectangle(gx + c * GBS, oy + r * GBS, GBS, GBS, COL_ACC);
  for (int e = 0; e < 2; e++) {                 // ojos + pupila negra que mira
    int ex = gx + (e == 0 ? 2 : 5) * GBS;
    int ey = oy + 2 * GBS;
    tft.st7735_fill_rectangle(ex, ey, GBS, GBS, COL_BG);
    tft.st7735_fill_rectangle(ex + 1 + (pdx > 0 ? 2 : (pdx < 0 ? 0 : 1)), ey + 1, 2, 3, COL_ACC);
  }
}
static void drawGhost() { drawGhostAt(GX, GY); }

static void drawAboutStatic() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, COL_BG);
  tft.st7735_write_str(44, 13, "// acerca de", Font_7x10, COL_ACC, COL_BG);
  tft.st7735_write_str(60, 30, "GhostTracker", Font_7x10, COL_ACC, COL_BG);
  tft.st7735_write_str(60, 44, FW_VERSION,    Font_7x10, COL_DIM, COL_BG);
}
static void drawAboutFooter() {
  static const uint16_t cyc[4] = {ST7735_CYAN, ST7735_GREEN, ST7735_YELLOW, ST7735_WHITE};
  tft.st7735_write_str(44, 66, "nerdadas.com", Font_7x10, cyc[(aboutFrame / 3) & 3], COL_BG);
}
static void drawAbout() {
  aboutFrame = 0;
  drawAboutStatic();
  drawGhost();
  drawAboutFooter();
}

// ===================== Splash de arranque (matrix rain + fantasma) =====================
#define RN_COLS 20
static int rnHead[RN_COLS];
static uint32_t splashStart = 0;

static char rainGlyph() {
  static const char* G = "01<>[]{}=+*#%&/|$ABCDEF";
  return G[random((int)strlen(G))];
}
static void drawRain() {
  for (int c = 0; c < RN_COLS; c++) {
    int x = c * 8;
    int y  = rnHead[c] * 10;
    int ty = (rnHead[c] - 5) * 10;             // borrar la cola
    if (ty >= 12 && ty < 80) tft.st7735_fill_rectangle(x, ty, 7, 10, COL_BG);
    if (y >= 12 && y < 80) {
      char ch = rainGlyph();
      tft.st7735_write_char(x, y, ch, Font_7x10, (rnHead[c] & 1) ? COL_ACC : COL_DIM, COL_BG);
    }
    if (++rnHead[c] * 10 > 80 + (int)random(40)) rnHead[c] = -(int)random(8);
  }
}
static void drawSplashFrame() {
  drawRain();
  // título
  tft.st7735_fill_rectangle(0, 2, 160, 20, COL_BG);
  tft.st7735_write_str(14, 3, "GhostTracker", Font_11x18, COL_ACC, COL_BG);
  // fantasma centrado
  drawGhostAt(64, 26);
  // footer con color cíclico
  static const uint16_t cyc[4] = {ST7735_CYAN, ST7735_GREEN, ST7735_YELLOW, ST7735_WHITE};
  tft.st7735_fill_rectangle(0, 66, 160, 12, COL_BG);
  tft.st7735_write_str(44, 68, "nerdadas.com", Font_7x10, cyc[(aboutFrame / 3) & 3], COL_BG);
}

// ===================== Primitivas gráficas (sobre draw_pixel) =====================
static inline void px(int x, int y, uint16_t c) {
  if (x >= 0 && x < 160 && y >= 12 && y < 80) tft.st7735_draw_pixel(x, y, c);
}
static void gfxLine(int x0, int y0, int x1, int y1, uint16_t c) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    px(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}
static void gfxRing(int cx, int cy, int r, uint16_t c) {
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    px(cx + x, cy + y, c); px(cx + y, cy + x, c); px(cx - y, cy + x, c); px(cx - x, cy + y, c);
    px(cx - x, cy - y, c); px(cx - y, cy - x, c); px(cx + y, cy - x, c); px(cx + x, cy - y, c);
    y++; if (err < 0) err += 2 * y + 1; else { x--; err += 2 * (y - x) + 1; }
  }
}
static int isqrti(int v) { int r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }

// ===================== Intros animadas por categoría =====================
// 3 = GPS: planeta rayado que rota + satélite en órbita
static void animPlanet(int f) {
  int cx = 80, cy = 44, R = 20;
  for (int dy = -R; dy <= R; dy++) {
    int hw = isqrti(R * R - dy * dy);
    int y = cy + dy;
    for (int x = cx - hw; x <= cx + hw; x++)
      px(x, y, (((x + f * 2) / 5) & 1) ? COL_ACC : COL_HDR);
  }
  gfxRing(cx, cy, R, COL_ACC);
  float a = f * 0.45f;
  int ox = cx + (int)((R + 9) * cosf(a));
  int oy = cy + (int)((R + 9) * 0.45f * sinf(a));
  tft.st7735_fill_rectangle(ox - 1, oy - 1, 3, 3, ST7735_WHITE);
}
// 0 = WiFi: nodo + anillos que se expanden
static void animWifi(int f) {
  int cx = 80, cy = 48;
  tft.st7735_fill_rectangle(cx - 2, cy - 2, 4, 4, COL_ACC);
  for (int i = 0; i < 3; i++) {
    int r = 6 + ((f + i * 5) % 15) * 2;
    gfxRing(cx, cy, r, (i == (f / 5) % 3) ? COL_ACC : COL_HDR);
  }
}
// 1 = BLE: runa bluetooth pulsante
static void animBle(int f) {
  int cx = 80, cy = 44;
  int h = 15 + (f & 3), w = 9;
  uint16_t c = (f & 1) ? COL_ACC : COL_DIM;
  int top = cy - h, bot = cy + h;
  int ru = cy - h / 2, rd = cy + h / 2;
  gfxLine(cx, top, cx, bot, c);                 // columna
  gfxLine(cx, top, cx + w, ru, c); gfxLine(cx + w, ru, cx - w, rd, c);  // brazo sup
  gfxLine(cx, bot, cx + w, rd, c); gfxLine(cx + w, rd, cx - w, ru, c);  // brazo inf
  gfxRing(cx, cy, h + 6, COL_HDR);
}
// 2 = LoRa: torre + ondas que salen de la punta
static void animLora(int f) {
  int cx = 80, apex = 26, baseY = 70;
  gfxLine(cx, apex, cx - 14, baseY, COL_ACC);
  gfxLine(cx, apex, cx + 14, baseY, COL_ACC);
  gfxLine(cx - 9, baseY - 18, cx + 9, baseY - 18, COL_ACC);
  for (int i = 0; i < 3; i++) {
    int r = 4 + ((f + i * 4) % 12) * 2;
    gfxRing(cx, apex, r, (i == (f / 4) % 3) ? COL_ACC : COL_HDR);
  }
}
// 4 = Sistema: engranaje girando
static void animSys(int f) {
  int cx = 80, cy = 44, R = 15;
  gfxRing(cx, cy, R - 5, COL_ACC);
  tft.st7735_fill_rectangle(cx - 2, cy - 2, 4, 4, COL_ACC);
  float base = f * 0.3f;
  for (int i = 0; i < 8; i++) {
    float a = base + i * (6.2832f / 8);
    gfxLine(cx + (int)((R - 5) * cosf(a)), cy + (int)((R - 5) * sinf(a)),
            cx + (int)((R + 3) * cosf(a)), cy + (int)((R + 3) * sinf(a)), COL_ACC);
  }
}
static void drawIntroFrame(int f) {
  tft.st7735_fill_rectangle(0, 12, 160, 68, COL_BG);
  const char* name = "";
  switch (introKind) {
    case 0: animWifi(f);   name = "WIFI";    break;
    case 1: animBle(f);    name = "BLUETOOTH"; break;
    case 2: animLora(f);   name = "LoRa";    break;
    case 3: animPlanet(f); name = "GPS";     break;
    case 4: animSys(f);    name = "SISTEMA"; break;
  }
  int x = 80 - (int)strlen(name) * 7 / 2;       // centrar
  tft.st7735_write_str(x, 68, name, Font_7x10, COL_ACC, COL_BG);
}

// ===================== Mi ubicación (GPS en vivo) =====================
// Convierte "ddmm.mmmmH" (NMEA) a grados decimales con signo.
static String geoDecimal(const String& nmea, bool isLon) {
  if (nmea.length() < 5) return "--";
  char hemi = nmea.charAt(nmea.length() - 1);
  String num = nmea.substring(0, nmea.length() - 1);
  int dd = isLon ? 3 : 2;
  if ((int)num.length() < dd + 2) return "--";
  double deg = num.substring(0, dd).toDouble();
  double mins = num.substring(dd).toDouble();
  double dec = deg + mins / 60.0;
  if (hemi == 'S' || hemi == 'W') dec = -dec;
  return String(dec, 5);
}
static void drawGeo() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, COL_BG);
  tft.st7735_write_str(2, 13, "// mi ubicacion", Font_7x10, COL_ACC, COL_BG);
  char b[28];
  if (g_gpsFix <= 0 || g_latStr == "---") {
    tft.st7735_write_str(4, 34, "buscando senal GPS..", Font_7x10, COL_WARN, COL_BG);
    snprintf(b, sizeof b, "sats a la vista: %d", g_gpsSats);
    tft.st7735_write_str(4, 50, b, Font_7x10, COL_DIM, COL_BG);
    return;
  }
  snprintf(b, sizeof b, "LAT %s", geoDecimal(g_latStr, false).c_str());
  tft.st7735_write_str(4, 30, b, Font_7x10, COL_ACC, COL_BG);
  snprintf(b, sizeof b, "LON %s", geoDecimal(g_lonStr, true).c_str());
  tft.st7735_write_str(4, 42, b, Font_7x10, COL_ACC, COL_BG);
  snprintf(b, sizeof b, "fix %d   sats %d", g_gpsFix, g_gpsSats);
  tft.st7735_write_str(4, 56, b, Font_7x10, COL_DIM, COL_BG);
  snprintf(b, sizeof b, "utc %s", g_utcStr.c_str());
  tft.st7735_write_str(4, 68, b, Font_7x10, COL_DIM, COL_BG);
}

static void gotoMenu() {
  screen = SCR_MENU;
  tft.st7735_fill_screen(COL_BG);
  drawStatusBar(true);
  drawMenuReal();
}

void disp_init() {
  tft.st7735_init();
  tft.st7735_fill_screen(COL_BG);
  depth = 0; stk[0] = { ROOT, 6, 0, 0 };
  for (int c = 0; c < RN_COLS; c++) rnHead[c] = -(int)random(10);
  screen = SCR_SPLASH; splashStart = millis(); aboutFrame = 0;
  drawSplashFrame();
}

void disp_tick() {
  uint32_t now = millis();
  // --- splash de arranque ---
  if (screen == SCR_SPLASH) {
    static uint32_t sLast = 0;
    if (now - sLast >= 110) { sLast = now; aboutFrame++; drawSplashFrame(); }
    if (now - splashStart > 2800) gotoMenu();
    return;
  }
  // --- intro animada al entrar a una categoría ---
  if (screen == SCR_INTRO) {
    static uint32_t iLast = 0;
    if (now - iLast >= 90) { iLast = now; drawIntroFrame((now - introStart) / 90); }
    if (now - introStart > 1300) { screen = SCR_MENU; drawMenuReal(); }
    return;
  }
  // --- animaciones (más rápidas que el refresco general) ---
  if (screen == SCR_ABOUT) {
    static uint32_t aLast = 0;
    if (now - aLast >= 150) { aLast = now; aboutFrame++; drawGhost(); drawAboutFooter(); }
  }
  if ((screen == SCR_APPICK || screen == SCR_KARMAPICK) && marqLen) {
    if (now - marqLast >= 250) {
      marqLast = now; marqOff++;
      if (screen == SCR_APPICK) drawApRow(apSel, apSel - apTop);
      else                      drawKarmaRow(kSel, kSel - kTop);
    }
  }
  static uint32_t last = 0;
  if (now - last < 300) return;
  last = now;
  drawStatusBar(false);
  if (screen == SCR_SCANNING && g_uiScanDone) {   // el scan terminó -> mostrar picker
    g_uiScanDone = false;
    apSel = (g_uiApCount > 0) ? 1 : 0; apTop = 0;   // idx 0 = "< volver"
    screen = SCR_APPICK;
    marqReset(apSel > 0 ? strlen(g_uiAp[apSel - 1].ssid) : 0, AP_WIN);
    drawApPicker();
  }
  if (screen == SCR_KARMA && ui_karma_count() != kLastCount) {   // refrescar contador en vivo
    char b[24]; kLastCount = ui_karma_count();
    snprintf(b, sizeof b, "ssids capturados: %-4d", kLastCount);
    tft.st7735_write_str(2, 30, b, Font_7x10, COL_DIM, COL_BG);
  }
  static uint32_t geoLast = 0;
  if (screen == SCR_GEO && now - geoLast > 500) { geoLast = now; drawGeo(); }
}

void disp_log(const String& s) {
  String line = s.substring(0, 25);
  if (logCount < 4) logLines[logCount++] = line;
  else { for (int i = 0; i < 3; i++) logLines[i] = logLines[i + 1]; logLines[3] = line; }
  if (screen == SCR_LOG) drawLogUpdate();
}

// botón USER corto
void disp_menu_next() {
  if (screen == SCR_LOG || screen == SCR_SCANNING) {   // volver al menú
    screen = SCR_MENU; drawMenuReal(); return;
  }
  if (screen == SCR_SPLASH) { gotoMenu(); return; }
  if (screen == SCR_INTRO) { screen = SCR_MENU; drawMenuReal(); return; }
  if (screen == SCR_GEO)   { screen = SCR_MENU; drawMenuReal(); return; }
  if (screen == SCR_ABOUT) { screen = SCR_MENU; drawMenuReal(); return; }
  if (screen == SCR_APPICK) {
    int nTot = g_uiApCount + 1;             // +1 por "< volver"
    apSel = (apSel + 1) % nTot;
    ensureVisible(apSel, apTop, nTot, VIS - 1);
    marqReset(apSel > 0 ? strlen(g_uiAp[apSel - 1].ssid) : 0, AP_WIN);
    drawApPicker(); return;
  }
  if (screen == SCR_KARMA) {               // corto = cancelar cosecha
    cmd_dispatch("wifi.karma.stop");
    screen = SCR_MENU; drawMenuReal(); return;
  }
  if (screen == SCR_KARMAPICK) {
    int nTot = ui_karma_count() + 1;
    kSel = (kSel + 1) % nTot;
    ensureVisible(kSel, kTop, nTot, VIS - 1);
    marqReset(kSel > 0 ? strlen(ui_karma_ssid(kSel - 1)) : 0, KARMA_WIN);
    drawKarmaPicker(); return;
  }
  CURSEL = (CURSEL + 1) % CURN;
  int top = CURTOP; ensureVisible(CURSEL, top, CURN, VIS); CURTOP = top;
  drawMenuReal();
}

// botón USER largo
void disp_menu_select() {
  if (screen == SCR_SPLASH) { gotoMenu(); return; }
  if (screen == SCR_INTRO || screen == SCR_GEO ||
      screen == SCR_LOG || screen == SCR_SCANNING || screen == SCR_ABOUT) {
    screen = SCR_MENU; drawMenuReal(); return;
  }

  if (screen == SCR_APPICK) {                 // idx 0 = volver; 1..n = AP elegido
    if (apSel == 0) { screen = SCR_MENU; drawMenuReal(); return; }
    int idx = apSel - 1;
    screen = SCR_LOG; logCount = 0; for (int i = 0; i < 4; i++) logLines[i] = "";
    drawLogFull();
    if (pendingAction == 1) ui_deauth(idx);
    else if (pendingAction == 2) ui_portal(idx);
    pendingAction = 0;
    return;
  }
  if (screen == SCR_KARMA) {                   // largo = pasar a elegir SSID cosechado
    kSel = (ui_karma_count() > 0) ? 1 : 0; kTop = 0; screen = SCR_KARMAPICK;
    marqReset(kSel > 0 ? strlen(ui_karma_ssid(kSel - 1)) : 0, KARMA_WIN);
    drawKarmaPicker(); return;
  }
  if (screen == SCR_KARMAPICK) {               // idx 0 = volver; 1..n = SSID elegido
    if (kSel == 0) { screen = SCR_MENU; drawMenuReal(); return; }
    int idx = kSel - 1;
    if (karmaViewOnly) {                        // modo visor: no levanta portal, vuelve a cosechar
      screen = SCR_KARMA; kLastCount = -1; drawKarma();
      return;
    }
    screen = SCR_LOG; logCount = 0; for (int i = 0; i < 4; i++) logLines[i] = "";
    drawLogFull();
    ui_karma_to_portal(idx);
    return;
  }

  const MNode& it = CURMENU[CURSEL];
  if (it.kids) {                              // submenú
    if (depth < 3) {
      bool fromRoot = (depth == 0);
      int rootIdx = CURSEL;                   // índice de la categoría en ROOT
      stk[depth + 1] = { it.kids, it.nkids, 0, 0 }; depth++;
      if (fromRoot && rootIdx <= 4) {         // intro animada al entrar a una categoría
        introKind = rootIdx; introStart = millis(); screen = SCR_INTRO;
        drawIntroFrame(0);
      } else drawMenuReal();
    }
    return;
  }
  if (!it.cmd) { if (depth > 0) depth--; drawMenuReal(); return; }   // < Volver

  if (it.cmd[0] == '@') {                      // acción especial en pantalla
    if (it.cmd[1] == 'a') {                     // @about: pantalla animada
      screen = SCR_ABOUT; drawAbout();
      return;
    }
    if (it.cmd[1] == 'g') {                     // @geo: ubicación en vivo
      screen = SCR_GEO; drawGeo();
      return;
    }
    if (it.cmd[1] == 'k') {                     // @karmap: cosechar y luego clonar SSID
      karmaViewOnly = false;
      kLastCount = -1; screen = SCR_KARMA; drawKarma();
      ui_karma_start();
      return;
    }
    if (it.cmd[1] == 'v') {                     // @karmav: solo ver SSIDs cosechados
      karmaViewOnly = true;
      kLastCount = -1; screen = SCR_KARMA; drawKarma();
      ui_karma_start();
      return;
    }
    pendingAction = (it.cmd[1] == 'd') ? 1 : 2;   // @deauth / @portal (scan + picker)
    screen = SCR_SCANNING; drawScanning();
    ui_start_scan();
    return;
  }

  screen = SCR_LOG;                            // acción normal -> log
  logCount = 0; for (int i = 0; i < 4; i++) logLines[i] = "";
  drawLogFull();
  cmd_dispatch(String(it.cmd));
}

void disp_shutdown() {
  tft.st7735_fill_screen(COL_BG);
  tft.st7735_write_str(40, 20, "GhostTracker", Font_7x10, COL_ACC, COL_BG);
  tft.st7735_write_str(46, 36, "// OFF", Font_11x18, COL_ALERT, COL_BG);
  tft.st7735_write_str(14, 62, "reset o USER = ON", Font_7x10, COL_DIM, COL_BG);
}
