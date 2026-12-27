#include "gt.h"
#include "HT_st7735.h"

static HT_st7735 tft;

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
  { "< Volver", nullptr,            nullptr, 0 },
  { "Status",   "gps.status",       nullptr, 0 },
  { "NMEA",     "gps.nmea.toggle",  nullptr, 0 },
  { "Wardrive", "war.toggle",       nullptr, 0 },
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
  { "GPS >",     nullptr, GPSM, 4 },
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

enum Screen { SCR_MENU, SCR_LOG, SCR_SCANNING, SCR_APPICK, SCR_KARMA, SCR_KARMAPICK, SCR_ABOUT };
static Screen screen = SCR_MENU;
static int pendingAction = 0;    // 1=deauth, 2=portal (tras el scan)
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
  if (force) tft.st7735_fill_rectangle(0, 0, 160, 12, ST7735_BLUE);
  if (force || (int)g_bleConnected != lastBle) {
    lastBle = g_bleConnected;
    snprintf(buf, sizeof buf, "GT %s", g_bleConnected ? "BLE" : "---");
    tft.st7735_write_str(2, 1, buf, Font_7x10, ST7735_WHITE, ST7735_BLUE);
  }
  static uint32_t lastBattMs = 0; static int lastPct = -1;
  if (force || lastPct < 0 || millis() - lastBattMs > 30000) {
    lastBattMs = millis(); lastPct = readBattPct();
    snprintf(buf, sizeof buf, "%3d%%", lastPct);
    uint16_t c = lastPct > 50 ? ST7735_GREEN : (lastPct > 20 ? ST7735_YELLOW : ST7735_RED);
    tft.st7735_write_str(58, 1, buf, Font_7x10, c, ST7735_BLUE);
  }
  if (force || g_gpsFix != lastFix || g_gpsSats != lastSats) {
    lastFix = g_gpsFix; lastSats = g_gpsSats;
    snprintf(buf, sizeof buf, "fix%d s%d ", g_gpsFix, g_gpsSats);
    tft.st7735_write_str(96, 1, buf, Font_7x10,
                         g_gpsFix > 0 ? ST7735_GREEN : ST7735_YELLOW, ST7735_BLUE);
  }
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
  tft.st7735_fill_rectangle(0, 12, 160, 68, ST7735_BLACK);
  int top = CURTOP;
  for (int k = 0; k < VIS; k++) {
    int idx = top + k;
    if (idx >= CURN) break;
    int y = 14 + k * 9;
    bool sel = (idx == CURSEL);
    uint16_t fg = sel ? ST7735_BLACK : ST7735_WHITE;
    uint16_t bg = sel ? ST7735_CYAN  : ST7735_BLACK;
    tft.st7735_fill_rectangle(0, y - 1, 160, 9, bg);
    tft.st7735_write_str(3, y, CURMENU[idx].label, Font_7x10, fg, bg);
  }
}

static void drawScanning() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, ST7735_BLACK);
  tft.st7735_write_str(6, 34, "Escaneando WiFi...", Font_7x10, ST7735_YELLOW, ST7735_BLACK);
}

#define AP_WIN 11                            // chars visibles del SSID en el picker de APs
static void drawApRow(int idx, int k) {
  int y = 24 + k * 9;
  bool sel = (idx == apSel);
  uint16_t fg = sel ? ST7735_BLACK : ST7735_WHITE;
  uint16_t bg = sel ? ST7735_CYAN  : ST7735_BLACK;
  String name = g_uiAp[idx].ssid;
  String nm = sel ? marquee(name, AP_WIN) : fixedField(name, AP_WIN);
  char buf[32];
  snprintf(buf, sizeof buf, "%s c%d %d", nm.c_str(), g_uiAp[idx].ch, g_uiAp[idx].rssi);
  tft.st7735_fill_rectangle(0, y - 1, 160, 9, bg);
  tft.st7735_write_str(3, y, buf, Font_7x10, fg, bg);
}
static void drawApPicker() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, ST7735_BLACK);
  const char* hdr = (pendingAction == 1) ? "Deauth: elegi AP" : "Portal: elegi AP";
  tft.st7735_write_str(2, 13, hdr, Font_7x10, ST7735_MAGENTA, ST7735_BLACK);
  int n = g_uiApCount;
  if (n == 0) {
    tft.st7735_write_str(6, 34, "Sin redes. Reintenta.", Font_7x10, ST7735_RED, ST7735_BLACK);
    return;
  }
  for (int k = 0; k < VIS - 1; k++) {        // 6 filas (una la ocupa el header)
    int idx = apTop + k;
    if (idx >= n) break;
    drawApRow(idx, k);
  }
}

static void drawKarma() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, ST7735_BLACK);
  tft.st7735_write_str(2, 14, "Karma: cosechando", Font_7x10, ST7735_MAGENTA, ST7735_BLACK);
  char b[24]; snprintf(b, sizeof b, "SSIDs: %d", ui_karma_count());
  tft.st7735_write_str(2, 30, b, Font_7x10, ST7735_GREEN, ST7735_BLACK);
  kLastCount = ui_karma_count();
  tft.st7735_write_str(2, 52, "corto=cancelar", Font_7x10, ST7735_WHITE, ST7735_BLACK);
  tft.st7735_write_str(2, 63, "largo=elegir SSID", Font_7x10, ST7735_WHITE, ST7735_BLACK);
}
#define KARMA_WIN 21                         // chars visibles del SSID cosechado
static void drawKarmaRow(int idx, int k) {
  int y = 24 + k * 9;
  bool sel = (idx == kSel);
  uint16_t fg = sel ? ST7735_BLACK : ST7735_WHITE;
  uint16_t bg = sel ? ST7735_CYAN  : ST7735_BLACK;
  String name = ui_karma_ssid(idx);
  String nm = sel ? marquee(name, KARMA_WIN) : fixedField(name, KARMA_WIN);
  tft.st7735_fill_rectangle(0, y - 1, 160, 9, bg);
  tft.st7735_write_str(3, y, nm.c_str(), Font_7x10, fg, bg);
}
static void drawKarmaPicker() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, ST7735_BLACK);
  tft.st7735_write_str(2, 13, "Karma: elegi SSID", Font_7x10, ST7735_MAGENTA, ST7735_BLACK);
  int n = ui_karma_count();
  if (n == 0) { tft.st7735_write_str(6, 34, "Nada cosechado aun.", Font_7x10, ST7735_RED, ST7735_BLACK); return; }
  for (int k = 0; k < VIS - 1; k++) {
    int idx = kTop + k; if (idx >= n) break;
    drawKarmaRow(idx, k);
  }
}

static void drawLogFull() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, ST7735_BLACK);
  tft.st7735_write_str(2, 13, pad22(g_mode).c_str(), Font_7x10, ST7735_MAGENTA, ST7735_BLACK);
  for (int i = 0; i < 4; i++)
    tft.st7735_write_str(2, 25 + i * 11, pad22(logLines[i]).c_str(),
                         Font_7x10, ST7735_GREEN, ST7735_BLACK);
}
static void drawLogUpdate() {
  tft.st7735_write_str(2, 13, pad22(g_mode).c_str(), Font_7x10, ST7735_MAGENTA, ST7735_BLACK);
  for (int i = 0; i < 4; i++)
    tft.st7735_write_str(2, 25 + i * 11, pad22(logLines[i]).c_str(),
                         Font_7x10, ST7735_GREEN, ST7735_BLACK);
}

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

static void drawAboutStatic() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, ST7735_BLACK);
  tft.st7735_write_str(44, 13, "Acerca de", Font_7x10, ST7735_MAGENTA, ST7735_BLACK);
  tft.st7735_write_str(60, 30, "GhostTracker", Font_7x10, ST7735_WHITE, ST7735_BLACK);
  tft.st7735_write_str(60, 44, FW_VERSION,    Font_7x10, ST7735_YELLOW, ST7735_BLACK);
}
static void drawGhost() {
  static const int bobT[8] = {0, 1, 2, 3, 4, 3, 2, 1};
  static const int pdxT[8] = {0, 0, 1, 1, 0, 0, -1, -1};
  int bob = bobT[aboutFrame & 7];
  int pdx = pdxT[aboutFrame & 7];
  // limpiar la franja del fantasma (cubre el rango del bob)
  tft.st7735_fill_rectangle(GX - 2, GY - 2, 8 * GBS + 4, 8 * GBS + 8, ST7735_BLACK);
  int oy = GY + bob;
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 8; c++)
      if (GHOST[r] & (0x80 >> c))
        tft.st7735_fill_rectangle(GX + c * GBS, oy + r * GBS, GBS, GBS, ST7735_WHITE);
  // ojos (cian) en filas 2, columnas 2 y 5; pupila negra desplazada
  for (int e = 0; e < 2; e++) {
    int ex = GX + (e == 0 ? 2 : 5) * GBS;
    int ey = oy + 2 * GBS;
    tft.st7735_fill_rectangle(ex, ey, GBS, GBS, ST7735_CYAN);
    tft.st7735_fill_rectangle(ex + 1 + (pdx > 0 ? 2 : (pdx < 0 ? 0 : 1)), ey + 1, 2, 3, ST7735_BLACK);
  }
}
static void drawAboutFooter() {
  static const uint16_t cyc[4] = {ST7735_CYAN, ST7735_MAGENTA, ST7735_YELLOW, ST7735_GREEN};
  tft.st7735_write_str(44, 66, "nerdadas.com", Font_7x10, cyc[(aboutFrame / 3) & 3], ST7735_BLACK);
}
static void drawAbout() {
  aboutFrame = 0;
  drawAboutStatic();
  drawGhost();
  drawAboutFooter();
}

void disp_init() {
  tft.st7735_init();
  tft.st7735_fill_screen(ST7735_BLACK);
  depth = 0; stk[0] = { ROOT, 6, 0, 0 };
  drawStatusBar(true);
  drawMenuReal();
}

void disp_tick() {
  uint32_t now = millis();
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
    apSel = 0; apTop = 0;
    screen = SCR_APPICK;
    marqReset(strlen(g_uiAp[0].ssid), AP_WIN);
    drawApPicker();
  }
  if (screen == SCR_KARMA && ui_karma_count() != kLastCount) {   // refrescar contador en vivo
    char b[24]; kLastCount = ui_karma_count();
    snprintf(b, sizeof b, "SSIDs: %-6d", kLastCount);
    tft.st7735_write_str(2, 30, b, Font_7x10, ST7735_GREEN, ST7735_BLACK);
  }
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
  if (screen == SCR_ABOUT) { screen = SCR_MENU; drawMenuReal(); return; }
  if (screen == SCR_APPICK) {
    int n = g_uiApCount; if (n == 0) { screen = SCR_MENU; drawMenuReal(); return; }
    apSel = (apSel + 1) % n;
    ensureVisible(apSel, apTop, n, VIS - 1);
    marqReset(strlen(g_uiAp[apSel].ssid), AP_WIN);
    drawApPicker(); return;
  }
  if (screen == SCR_KARMA) {               // corto = cancelar cosecha
    cmd_dispatch("wifi.karma.stop");
    screen = SCR_MENU; drawMenuReal(); return;
  }
  if (screen == SCR_KARMAPICK) {
    int n = ui_karma_count(); if (n == 0) { screen = SCR_MENU; drawMenuReal(); return; }
    kSel = (kSel + 1) % n;
    ensureVisible(kSel, kTop, n, VIS - 1);
    marqReset(strlen(ui_karma_ssid(kSel)), KARMA_WIN);
    drawKarmaPicker(); return;
  }
  CURSEL = (CURSEL + 1) % CURN;
  int top = CURTOP; ensureVisible(CURSEL, top, CURN, VIS); CURTOP = top;
  drawMenuReal();
}

// botón USER largo
void disp_menu_select() {
  if (screen == SCR_LOG || screen == SCR_SCANNING || screen == SCR_ABOUT) {
    screen = SCR_MENU; drawMenuReal(); return;
  }

  if (screen == SCR_APPICK) {                 // ejecutar acción sobre el AP elegido
    int idx = apSel;
    screen = SCR_LOG; logCount = 0; for (int i = 0; i < 4; i++) logLines[i] = "";
    drawLogFull();
    if (pendingAction == 1) ui_deauth(idx);
    else if (pendingAction == 2) ui_portal(idx);
    pendingAction = 0;
    return;
  }
  if (screen == SCR_KARMA) {                   // largo = pasar a elegir SSID cosechado
    kSel = 0; kTop = 0; screen = SCR_KARMAPICK;
    if (ui_karma_count() > 0) marqReset(strlen(ui_karma_ssid(0)), KARMA_WIN);
    drawKarmaPicker(); return;
  }
  if (screen == SCR_KARMAPICK) {               // elegir SSID
    int idx = kSel;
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
    if (depth < 3) { stk[depth + 1] = { it.kids, it.nkids, 0, 0 }; depth++; drawMenuReal(); }
    return;
  }
  if (!it.cmd) { if (depth > 0) depth--; drawMenuReal(); return; }   // < Volver

  if (it.cmd[0] == '@') {                      // acción especial en pantalla
    if (it.cmd[1] == 'a') {                     // @about: pantalla animada
      screen = SCR_ABOUT; drawAbout();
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
  tft.st7735_fill_screen(ST7735_BLACK);
  tft.st7735_write_str(40, 22, "GhostTracker", Font_7x10, ST7735_MAGENTA, ST7735_BLACK);
  tft.st7735_write_str(52, 36, "APAGADO", Font_11x18, ST7735_RED, ST7735_BLACK);
  tft.st7735_write_str(14, 60, "RESET o USER = ON", Font_7x10, ST7735_WHITE, ST7735_BLACK);
}
