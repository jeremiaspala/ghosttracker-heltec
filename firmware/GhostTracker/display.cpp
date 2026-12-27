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
};

#define VIS 7                    // filas visibles (y = 14 + k*9, k=0..6)
struct Frame { const MNode* menu; uint8_t n; uint8_t sel; uint8_t top; };
static Frame stk[4];
static int depth = 0;
#define CURMENU (stk[depth].menu)
#define CURN    (stk[depth].n)
#define CURSEL  (stk[depth].sel)
#define CURTOP  (stk[depth].top)

enum Screen { SCR_MENU, SCR_LOG, SCR_SCANNING, SCR_APPICK, SCR_KARMA, SCR_KARMAPICK };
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

// --- render del menú con scroll (ventana de VIS filas) ---
static void ensureVisible(int sel, int& top, int n) {
  if (sel < top) top = sel;
  else if (sel >= top + VIS) top = sel - VIS + 1;
  if (top > n - VIS) top = (n > VIS) ? n - VIS : 0;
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

static void drawApPicker() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, ST7735_BLACK);
  const char* hdr = (pendingAction == 1) ? "Deauth: elegi AP" : "Portal: elegi AP";
  tft.st7735_write_str(2, 13, hdr, Font_7x10, ST7735_MAGENTA, ST7735_BLACK);
  int n = g_uiApCount;
  if (n == 0) {
    tft.st7735_write_str(6, 34, "Sin redes. Reintenta.", Font_7x10, ST7735_RED, ST7735_BLACK);
    return;
  }
  char buf[28];
  for (int k = 0; k < VIS - 1; k++) {        // 6 filas (una la ocupa el header)
    int idx = apTop + k;
    if (idx >= n) break;
    int y = 24 + k * 9;
    bool sel = (idx == apSel);
    uint16_t fg = sel ? ST7735_BLACK : ST7735_WHITE;
    uint16_t bg = sel ? ST7735_CYAN  : ST7735_BLACK;
    char ss[12]; snprintf(ss, sizeof ss, "%s", g_uiAp[idx].ssid);
    snprintf(buf, sizeof buf, "%-11s c%d %d", ss, g_uiAp[idx].ch, g_uiAp[idx].rssi);
    tft.st7735_fill_rectangle(0, y - 1, 160, 9, bg);
    tft.st7735_write_str(3, y, buf, Font_7x10, fg, bg);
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
static void drawKarmaPicker() {
  tft.st7735_fill_rectangle(0, 12, 160, 68, ST7735_BLACK);
  tft.st7735_write_str(2, 13, "Karma: elegi SSID", Font_7x10, ST7735_MAGENTA, ST7735_BLACK);
  int n = ui_karma_count();
  if (n == 0) { tft.st7735_write_str(6, 34, "Nada cosechado aun.", Font_7x10, ST7735_RED, ST7735_BLACK); return; }
  char buf[28];
  for (int k = 0; k < VIS - 1; k++) {
    int idx = kTop + k; if (idx >= n) break;
    int y = 24 + k * 9;
    bool sel = (idx == kSel);
    uint16_t fg = sel ? ST7735_BLACK : ST7735_WHITE;
    uint16_t bg = sel ? ST7735_CYAN  : ST7735_BLACK;
    snprintf(buf, sizeof buf, "%-21s", ui_karma_ssid(idx));
    tft.st7735_fill_rectangle(0, y - 1, 160, 9, bg);
    tft.st7735_write_str(3, y, buf, Font_7x10, fg, bg);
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

void disp_init() {
  tft.st7735_init();
  tft.st7735_fill_screen(ST7735_BLACK);
  depth = 0; stk[0] = { ROOT, 5, 0, 0 };
  drawStatusBar(true);
  drawMenuReal();
}

void disp_tick() {
  static uint32_t last = 0;
  if (millis() - last < 300) return;
  last = millis();
  drawStatusBar(false);
  if (screen == SCR_SCANNING && g_uiScanDone) {   // el scan terminó -> mostrar picker
    g_uiScanDone = false;
    apSel = 0; apTop = 0;
    screen = SCR_APPICK;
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
  if (screen == SCR_APPICK) {
    int n = g_uiApCount; if (n == 0) { screen = SCR_MENU; drawMenuReal(); return; }
    apSel = (apSel + 1) % n;
    ensureVisible(apSel, apTop, n);
    drawApPicker(); return;
  }
  if (screen == SCR_KARMA) {               // corto = cancelar cosecha
    cmd_dispatch("wifi.karma.stop");
    screen = SCR_MENU; drawMenuReal(); return;
  }
  if (screen == SCR_KARMAPICK) {
    int n = ui_karma_count(); if (n == 0) { screen = SCR_MENU; drawMenuReal(); return; }
    kSel = (kSel + 1) % n;
    ensureVisible(kSel, kTop, n);
    drawKarmaPicker(); return;
  }
  CURSEL = (CURSEL + 1) % CURN;
  int top = CURTOP; ensureVisible(CURSEL, top, CURN); CURTOP = top;
  drawMenuReal();
}

// botón USER largo
void disp_menu_select() {
  if (screen == SCR_LOG || screen == SCR_SCANNING) { screen = SCR_MENU; drawMenuReal(); return; }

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
    kSel = 0; kTop = 0; screen = SCR_KARMAPICK; drawKarmaPicker(); return;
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
