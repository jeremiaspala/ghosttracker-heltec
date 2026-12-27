#pragma once
#include <Arduino.h>

// ---- Pines (validados en HW) ----
#define PIN_LED       18
#define PIN_USER_SW   0
#define PIN_VEXT      3
#define PIN_VBAT_ADC  1
#define PIN_VBAT_CTRL 2

// ---- Módulos a agregar (DESACTIVADOS hasta montar el circuito correcto) ----
// Poner en 1 recién cuando el hardware esté conectado y los pines confirmados.
#define FEATURE_IR    0          // receptor/emisor IR 38kHz
#define FEATURE_NFC   0          // PN532 (NFC 13.56MHz)
#define FEATURE_SUBGHZ 0         // CC1101 sub-GHz 433 (comparte SPI del LoRa)
// Pines candidatos (GPIO libres; CONFIRMAR en esquemático antes de activar):
#define PIN_IR_RX     15
#define PIN_IR_TX     16
#define PIN_NFC_CS    7          // PN532 por SPI, compartiendo SCK/MOSI/MISO del LoRa (9/10/11)
#define PIN_SUBGHZ_CS   4        // CC1101 CS, bus SPI del LoRa
#define PIN_SUBGHZ_GDO0 5
#define PIN_SUBGHZ_GDO2 6
// nRF24L01+ (jammer 2.4GHz de portadora). Comparte SCK/MOSI/MISO del LoRa (9/10/11).
// AUTODETECCION por SPI en runtime: si no responde, rf24.jam queda deshabilitado.
// CONFIRMAR que estos 2 GPIO quedan libres en el esquematico (chocan con candidatos
// de NFC/subghz: montar un modulo por vez, o reasignar a GPIO libres distintos).
#define PIN_RF24_CSN    7
#define PIN_RF24_CE     6
// TFT
#define PIN_TFT_CS    38
#define PIN_TFT_RST   39
#define PIN_TFT_DC    40
#define PIN_TFT_SCLK  41
#define PIN_TFT_MOSI  42
#define PIN_TFT_BL    21
// GNSS
#define PIN_GNSS_TX   33   // modulo TX -> MCU RX
#define PIN_GNSS_RX   34
#define PIN_GNSS_RST  35
#define GNSS_BAUD     115200
// LoRa SX1262 (bus SPI propio)
#define LORA_NSS      8
#define LORA_SCK      9
#define LORA_MOSI     10
#define LORA_MISO     11
#define LORA_RST      12
#define LORA_BUSY     13
#define LORA_DIO1     14

#define FW_VERSION "0.1.0-mvp"

// ---- Salida unificada (BLE NUS + USB Serial + log en pantalla) ----
void emit(const String& s);
void emitf(const char* fmt, ...);

// ---- Estado global (para la UI) ----
extern volatile int g_gpsFix;
extern volatile int g_gpsSats;
extern String       g_latStr, g_lonStr, g_utcStr;
extern String       g_mode;          // "idle", "wifi.scan", "lora.sniff", "wardrive"...
extern volatile bool g_bleConnected;

// ---- Comandos / módulos ----
void modules_init();
void cmd_dispatch(const String& line);
void modules_tick();     // trabajo periódico: gps feed, sniff, deauth loop, wardrive
void gps_feed();

// ---- Store de APs para selección de objetivo EN LA PANTALLA (standalone) ----
struct UiAp { char ssid[24]; char bssid[18]; int ch; int rssi; bool open; };
#define UI_AP_MAX 16
extern UiAp g_uiAp[UI_AP_MAX];
extern volatile int  g_uiApCount;
extern volatile bool g_uiScanDone;     // pulso: terminó un wifi.scan (para la UI)
void ui_start_scan();                  // lanza wifi.scan para el picker de la pantalla
void ui_deauth(int idx);               // allow + deauth del AP idx (del picker)
void ui_portal(int idx);               // evil portal clonando el SSID del AP idx
// Karma -> Portal en pantalla (cosecha probes y clona el SSID que pide un cliente)
void ui_karma_start();
int  ui_karma_count();
const char* ui_karma_ssid(int i);
const char* ui_karma_mac(int i);
void ui_karma_to_portal(int i);

// ---- Display / menú ----
void disp_init();
void disp_tick();             // refresco de barra de estado
void disp_log(const String& s);
void disp_menu_next();
void disp_menu_select();
void disp_shutdown();          // pantalla de apagado antes del deep sleep
