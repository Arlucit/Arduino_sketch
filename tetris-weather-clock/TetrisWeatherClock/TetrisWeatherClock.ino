// Copyright (c) 2026 BancoLab. Licenza PolyForm Noncommercial 1.0.0 (file LICENSE); uso commerciale: vedi COMMERCIAL.md
/*******************************************************************
  Tetris Weather Clock
  ESP32 WROOM + pannello HUB75 64x32 (piedinatura ESP32-Trinity)

  - Ora grande (cifre 12x28 px, tratto spesso) fatta di tetramini veri
    che cadono, ruotano e si impilano; velocita' regolabile dal web
  - Citta' multiple: la prima mostra ora grande + meteo, dalla seconda in
    poi ogni citta' ha una sola schermata con meteo e ora locale
  - Pagine con messaggi scorrevoli, aggiungibili e rimovibili dal web
  - Scorrimento tra le pagine con velocita' regolabile
  - Configurazione WiFi con portale captive (WiFiManager)
  - Ora sincronizzata via NTP, fuso orario preso dalla prima citta'
  - Meteo da Open-Meteo (nessuna chiave API necessaria)
*******************************************************************/

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
extern "C" {
#include "lwip/etharp.h"
#include "lwip/netif.h"
#include "lwip/tcpip.h"
}
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Update.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <Adafruit_GFX.h>
#include <time.h>
#include <ctype.h>
#include <vector>
#include "TetrisEngine.h"
#include "TextUtil.h"
#include "clock64.h"
#include "clockwx.h"
#include "LiveUI.h"
#include "FastServer.h"
#include "WebUI.h"
#include "HaPage.h"

// ===================== Piedinatura ESP32-Trinity =====================
// Se il tuo cablaggio e' diverso, cambia solo questi valori.
#define PIN_R1 25
#define PIN_G1 26
#define PIN_B1 27
#define PIN_R2 14
#define PIN_G2 12
#define PIN_B2 13
#define PIN_A 23
#define PIN_B 19
#define PIN_C 5
#define PIN_D 17
#define PIN_E 18
#define PIN_LAT 4
#define PIN_OE 15
#define PIN_CLK 16
#define PIN_LDR 35  // sensore di luce della Trinity (opzionale)

#define PANEL_W 64
#define PANEL_H 32

// Fuso orario usato finche' non e' nota la citta' (Italia)
#define DEFAULT_TZ "CET-1CEST,M3.5.0,M10.5.0/3"
#define FW_VER "1.5.6"
#define AP_NAME "TetrisClock"
#define HOSTNAME "tetrisclock"
#define AP_PASS "tetrisclock"  // password dell'hotspot (minimo 8 caratteri)
#define WEATHER_REFRESH_MS 600000UL  // 10 minuti

#define MAXC 6  // citta' massime
#define MAXM 6  // messaggi massimi
#define LANG_N 5  // lingue: it, en, es, fr, de

// Posizione x (pixel) delle 4 cifre dell'ora: HH:MM (cifre larghe 12, due punti a x=30..33)
static const int SLOT_X[4] = {2, 16, 36, 50};

// ===================== Tipi (tutti prima della prima funzione) =====================
struct Settings {
  bool fahrenheit = false;
  bool h12 = false;
  uint8_t brightness = 90;
  bool autoBright = false;
  uint16_t timeSecs = 20;  // secondi pagina ora
  uint16_t wxSecs = 8;     // secondi pagina meteo della citta' principale
  uint16_t citySecs = 8;   // secondi di ogni altra citta'
  uint8_t speed = 6;       // caduta blocchi: 1 lenta ... 10 velocissima
  uint8_t trSpeed = 5;     // scorrimento tra pagine: 1 lento ... 10 veloce
  uint8_t msgSpeed = 5;    // scorrimento messaggi: 1 lento ... 10 veloce
  bool nightOn = false;    // luminosita' a orari (giorno/notte)
  uint16_t nightStart = 22 * 60;  // inizio notte, minuti dalla mezzanotte
  uint16_t nightEnd = 7 * 60;     // fine notte
  uint8_t nightBr = 15;           // luminosita' di notte
  uint8_t lang = 0;               // 0 it, 1 en, 2 es, 3 fr, 4 de
  bool apOn = false;              // hotspot di sicurezza (spento di default)
  uint8_t clkStyle = 0;           // stile dell'orologio: 0 Tetris, 1..8 alternativi
  uint8_t clkFont = 0;            // carattere delle cifre (stili digitali)
  bool clkCust = false;           // colori personalizzati
  uint32_t clkC[3] = {0xFFFFFF, 0x32D0FF, 0xFF5A5A};
  uint32_t bg = 0;                // colore di sfondo (dove le pagine sono nere)
  uint8_t bgBr = 100;             // luminosita' dello sfondo, 0..100 %
};

struct CityCfg {
  String name;
  String cc;  // codice ISO a 2 lettere, facoltativo
  bool fc = true;  // mostra la pagina previsioni per questa citta'
};

struct MsgCfg {
  String text;  // testo originale (UTF-8)
  String disp;  // testo mostrato (solo ASCII)
  uint32_t rgb = 0xFFFFFF;
  uint8_t size = 1;  // 1 = piccolo, 2 = grande
  uint32_t id = 0;   // numero del file immagine (/m<id>.bin su LittleFS)
  uint16_t iw = 0;   // larghezza immagine (0 = messaggio di testo)
  uint8_t nf = 1;    // numero fotogrammi (GIF animata se > 1)
  uint16_t fd = 100; // ms per fotogramma
  uint8_t fix = 0;   // 1 = ferma al centro (non scorre)
  uint16_t sec = 6;  // secondi di permanenza se ferma
};
#define IMG_WMAX 128    // larghezza massima di un'immagine (altezza sempre 32)
#define IMG_PXMAX 2048  // larghezza x fotogrammi, al massimo (128 KB per immagine)
struct ImgCache {  // fotogramma corrente di un'immagine (una per pagina)
  uint32_t id = 0;
  int fr = -1;
  uint8_t *buf = nullptr;
  size_t cap = 0;
};


struct Weather {
  bool valid = false;
  float temp = 0;
  int hum = 0;
  int code = 0;
  bool isDay = true;
  char name[48] = "";  // nome citta' (solo ASCII)
  char cc[4] = "";     // codice paese
  char err[40] = "";
  int utcOffset = 0;
  bool haveOffset = false;
  uint32_t updated = 0;
  bool haveFc = false;
  int8_t fcMax[3] = {0, 0, 0};
  int8_t fcMin[3] = {0, 0, 0};
  uint8_t fcHum[3] = {0, 0, 0};
  uint8_t fcCode[3] = {0, 0, 0};
};

struct GeoEnt {
  String key;
  float lat = 0, lon = 0;
  char name[48] = "";
  char cc[4] = "";
  bool bad = false;
};

enum PType { PG_TIME, PG_WX, PG_CITY, PG_FC, PG_MSG, PG_POWER, PG_HAM };
struct Page {
  PType t;
  int i;
};
enum Scene { S_CLEAR, S_PARTLY, S_CLOUDY, S_FOG, S_RAIN, S_DRIZZLE, S_SNOW, S_STORM };

struct WifiJob {
  bool pending = false;
  String ssid;
  String pass;
};

struct Trans {
  bool on;
  Page from, to;
  uint32_t start;
};

// ===================== Stato globale =====================
MatrixPanel_I2S_DMA *display = nullptr;
GFXcanvas16 cvA(PANEL_W, PANEL_H), cvB(PANEL_W, PANEL_H);  // le due pagine durante lo scorrimento
Adafruit_GFX *g = nullptr;                                  // dove disegnano le pagine (pannello o canvas)
FastServer server;
volatile bool apDirty = false;  // da applicare dal loop: accende/spegne l'hotspot
Preferences prefs;
SemaphoreHandle_t mtx;

Settings cfg;
CityCfg cities[MAXC];
int nCity = 0;
MsgCfg msgs[MAXM];
int nMsg = 0;
Weather wxs[MAXC];

static const char *LANG_CODE[LANG_N] = {"it", "en", "es", "fr", "de"};
bool langKnown = false;  // false al primo avvio: la lingua si sceglie nel portale WiFi
volatile bool geoClear = false;
volatile bool wxRefresh = true;
volatile bool replayFlag = false;
bool forceIntro = true;
bool needDraw = true;

// Home Assistant: consumi in diretta, spegnimento, messaggio temporaneo
String haMsg;
volatile bool haMsgNew = false;
volatile float pwW = 0, pwKwh = 0;  // potenza istantanea (W) e energia di oggi (kWh)
volatile uint32_t pwMs = 0;         // quando e' arrivato l'ultimo dato
volatile bool panelOff = false;     // spento da Home Assistant
uint16_t pwSecNorm = 8, pwSecAlert = 20;  // secondi di permanenza della pagina consumi (normale / oltre l'85% del limite), impostabili dalla pagina /ha
float pwLimDay = 3.3f, pwLimNight = 6.0f;  // limiti del contatore in kW (impostabili dalla pagina /ha)
uint32_t haDurMs = 0;

void applyAp();

Page cur = {PG_TIME, 0};
uint32_t pageSince = 0;
Trans tr = {false, {PG_TIME, 0}, {PG_TIME, 0}, 0};

WifiJob wifiJob;
volatile int wifiState = 0;  // 0 nessuna richiesta, 1 in corso, 2 collegato, 3 fallito
String wifiMsg = "";

tet::Engine engine;
uint32_t tickNow = 0, tickAcc = 0, lastClockMs = 0;

// ===================== Utilita' =====================
static inline uint16_t RGB(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

static inline uint16_t rgb24(uint32_t v) { return RGB((v >> 16) & 255, (v >> 8) & 255, v & 255); }

void flip() { display->flipDMABuffer(); }

static inline void put(int x, int y, uint16_t c) {
  if ((unsigned)x < PANEL_W && (unsigned)y < PANEL_H) g->drawPixel(x, y, c);
}

void showLines(const char *l1, const char *l2 = "", const char *l3 = "", const char *l4 = "") {
  display->clearScreen();
  display->setTextSize(1);
  display->setTextWrap(false);
  display->setTextColor(RGB(255, 255, 255));
  const char *L[4] = {l1, l2, l3, l4};
  for (int i = 0; i < 4; i++) {
    display->setCursor(-1, i * 8);
    display->print(L[i]);
  }
  flip();
}

void marquee(const String &msg, uint16_t col, int y) {
  display->setTextSize(1);
  display->setTextWrap(false);
  int w = msg.length() * 6;
  for (int x = PANEL_W; x > -w; x--) {
    display->clearScreen();
    display->setTextColor(col);
    display->setCursor(x, y);
    display->print(msg);
    flip();
    delay(22);
  }
}

String urlEncode(const String &s) {
  String o;
  const char *hex = "0123456789ABCDEF";
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      o += (char)c;
    } else {
      o += '%';
      o += hex[c >> 4];
      o += hex[c & 15];
    }
  }
  return o;
}

// ===================== Impostazioni =====================
void foldMsg(MsgCfg &m) {
  char buf[200];
  asciiFold(m.text.c_str(), buf, sizeof(buf));
  m.disp = buf;
}

void saveCities() {
  JsonDocument d;
  JsonArray a = d.to<JsonArray>();
  for (int i = 0; i < nCity; i++) {
    JsonObject o = a.add<JsonObject>();
    o["n"] = cities[i].name;
    o["c"] = cities[i].cc;
    o["f"] = cities[i].fc;
  }
  String out;
  serializeJson(d, out);
  prefs.putString("cities", out);
}

void saveMsgs() {
  JsonDocument d;
  JsonArray a = d.to<JsonArray>();
  for (int i = 0; i < nMsg; i++) {
    JsonObject o = a.add<JsonObject>();
    o["t"] = msgs[i].text;
    o["c"] = msgs[i].rgb;
    o["s"] = msgs[i].size;
    if (msgs[i].iw) {
      o["w"] = msgs[i].iw;
      o["i"] = msgs[i].id;
      o["n"] = msgs[i].nf;
      o["d"] = msgs[i].fd;
      o["x"] = msgs[i].fix;
      o["u"] = msgs[i].sec;
    }
  }
  String out;
  serializeJson(d, out);
  prefs.putString("msgs", out);
}

void loadSettings() {
  prefs.begin("clock", false);
  cfg.fahrenheit = prefs.getBool("f", false);
  cfg.h12 = prefs.getBool("h12", false);
  cfg.brightness = prefs.getUChar("br", 90);
  cfg.autoBright = prefs.getBool("auto", false);
  cfg.apOn = prefs.getBool("ap2", false);
  cfg.timeSecs = prefs.getUShort("tsec", 20);
  cfg.wxSecs = prefs.getUShort("wsec", 8);
  cfg.citySecs = prefs.getUShort("csec", 8);
  cfg.speed = constrain(prefs.getUChar("spd", 6), 1, 10);
  cfg.trSpeed = constrain(prefs.getUChar("trspd", 5), 1, 10);
  cfg.msgSpeed = constrain(prefs.getUChar("mspd", 5), 1, 10);
  cfg.nightOn = prefs.getBool("non", false);
  cfg.nightStart = constrain(prefs.getUShort("nst", 22 * 60), 0, 1439);
  cfg.nightEnd = constrain(prefs.getUShort("nen", 7 * 60), 0, 1439);
  cfg.nightBr = constrain(prefs.getUChar("nbr", 15), 1, 255);
  langKnown = prefs.isKey("lang");
  cfg.lang = constrain(prefs.getUChar("lang", 0), 0, LANG_N - 1);
  cfg.clkStyle = constrain(prefs.getUChar("cst", 0), 0, CLK_STYLES - 1);
  cfg.clkFont = constrain(prefs.getUChar("cfn", 0), 0, CLK_FONTS - 1);
  cfg.clkCust = prefs.getBool("ccu", false);
  cfg.clkC[0] = prefs.getUInt("cc1", 0xFFFFFF);
  cfg.clkC[1] = prefs.getUInt("cc2", 0x32D0FF);
  cfg.clkC[2] = prefs.getUInt("cc3", 0xFF5A5A);
  cfg.bg = prefs.getUInt("bg", 0) & 0xFFFFFF;
  cfg.bgBr = constrain((int)prefs.getUChar("bgb", 100), 0, 100);

  nCity = 0;
  String cj = prefs.getString("cities", "");
  if (cj.length() > 0) {
    JsonDocument d;
    if (!deserializeJson(d, cj)) {
      for (JsonObject o : d.as<JsonArray>()) {
        if (nCity >= MAXC) break;
        cities[nCity].name = o["n"] | "";
        cities[nCity].cc = o["c"] | "";
        cities[nCity].fc = o["f"] | true;
        if (cities[nCity].name.length() > 0) nCity++;
      }
    }
  } else {
    // versione precedente: una sola citta'
    String c = prefs.getString("city", "");
    if (c.length() > 0) {
      cities[0].name = c;
      cities[0].cc = prefs.getString("country", "");
      nCity = 1;
    }
  }

  nMsg = 0;
  String mj = prefs.getString("msgs", "");
  if (mj.length() > 0) {
    JsonDocument d;
    if (!deserializeJson(d, mj)) {
      for (JsonObject o : d.as<JsonArray>()) {
        if (nMsg >= MAXM) break;
        msgs[nMsg].text = o["t"] | "";
        msgs[nMsg].rgb = o["c"] | 0xFFFFFFu;
        msgs[nMsg].size = constrain((int)(o["s"] | 1), 1, 2);
        msgs[nMsg].iw = o["w"] | 0;
        if (msgs[nMsg].iw) {  // immagine: il file deve esistere
          msgs[nMsg].id = o["i"] | 0;
          msgs[nMsg].nf = constrain((int)(o["n"] | 1), 1, 64);
          msgs[nMsg].fd = constrain((int)(o["d"] | 100), 30, 5000);
          msgs[nMsg].fix = o["x"] | 0;
          msgs[nMsg].sec = constrain((int)(o["u"] | 6), 1, 120);
          char fn[24];
          snprintf(fn, sizeof(fn), "/m%u.bin", (unsigned)msgs[nMsg].id);
          msgs[nMsg].disp = "[img]";
          if (msgs[nMsg].iw > IMG_WMAX || !LittleFS.exists(fn)) continue;
          nMsg++;
          continue;
        }
        foldMsg(msgs[nMsg]);
        if (msgs[nMsg].disp.length() > 0) nMsg++;
      }
    }
  }
}

void saveSettings() {
  prefs.putBool("f", cfg.fahrenheit);
  prefs.putBool("h12", cfg.h12);
  prefs.putUChar("br", cfg.brightness);
  prefs.putBool("auto", cfg.autoBright);
  prefs.putBool("ap2", cfg.apOn);
  prefs.putUShort("tsec", cfg.timeSecs);
  prefs.putUShort("wsec", cfg.wxSecs);
  prefs.putUShort("csec", cfg.citySecs);
  prefs.putUChar("spd", cfg.speed);
  prefs.putUChar("trspd", cfg.trSpeed);
  prefs.putUChar("mspd", cfg.msgSpeed);
  prefs.putBool("non", cfg.nightOn);
  prefs.putUShort("nst", cfg.nightStart);
  prefs.putUShort("nen", cfg.nightEnd);
  prefs.putUChar("nbr", cfg.nightBr);
  prefs.putUChar("lang", cfg.lang);
  prefs.putUChar("cst", cfg.clkStyle);
  prefs.putUChar("cfn", cfg.clkFont);
  prefs.putBool("ccu", cfg.clkCust);
  prefs.putUInt("cc1", cfg.clkC[0]);
  prefs.putUInt("cc2", cfg.clkC[1]);
  prefs.putUInt("cc3", cfg.clkC[2]);
  prefs.putUInt("bg", cfg.bg);
  prefs.putUChar("bgb", cfg.bgBr);
}

// ===================== Meteo (task su core 0) =====================
bool httpsGet(const String &url, String &body) {
  WiFiClientSecure client;
  client.setInsecure();  // dati meteo pubblici: niente verifica del certificato
  client.setTimeout(8);
  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(8000);
  if (!http.begin(client, url)) return false;
  uint32_t t0 = millis();
  int code = http.GET();
  if (code == HTTP_CODE_OK) body = http.getString();
  else Serial.printf("[HTTP] errore %d dopo %u ms, RAM %u blocco %u\n", code, (unsigned)(millis() - t0), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
  http.end();
  return code == HTTP_CODE_OK;
}

// ---- Aggiornamento automatico: la scheda controlla da sola se c'e' una versione nuova e la scarica ----
#define UPD_BASE "https://bancolab70.github.io/ESP32_sketch/tetris-weather-clock/web/"
String updNew = "";  // versione disponibile ("" = nessuna)
String updBin = "";  // percorso del file del programma, relativo a UPD_BASE
String updState = "";
volatile int updPct = -1;
volatile bool updGo = false, updCheckNow = true, updBusy = false;

static int verNum(const String &v) {
  int a = 0, b = 0, c = 0;
  sscanf(v.c_str(), "%d.%d.%d", &a, &b, &c);
  return a * 10000 + b * 100 + c;
}

static void updCheck() {
  updState = "Controllo in corso...";
  WiFiClientSecure c;
  c.setInsecure();
  c.setHandshakeTimeout(10);  // senza questo la stretta di mano TLS puo' restare appesa per sempre ("Controllo in corso...")
  c.setTimeout(10);
  HTTPClient h;
  h.setConnectTimeout(8000);
  h.setTimeout(8000);
  h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!h.begin(c, String(UPD_BASE) + "version.json")) { updState = "Controllo non riuscito"; return; }
  int code = h.GET();
  String body = code == 200 ? h.getString() : String();
  h.end();
  if (code != 200) { updState = "Controllo non riuscito (" + String(code) + ")"; return; }
  JsonDocument d;
  if (deserializeJson(d, body) || !d["v"].is<const char *>() || !d["bin"].is<const char *>()) { updState = "Informazioni di versione non valide"; return; }
  String v = d["v"].as<String>();
  if (verNum(v) > verNum(FW_VER)) { updNew = v; updBin = d["bin"].as<String>(); updState = "Nuova versione " + v + " disponibile"; }
  else { updNew = ""; updState = "Il firmware e' aggiornato"; }
}

static void updInstall() {
  updBusy = true;
  updPct = 0;
  if (ESP.getFreeHeap() < 45000) { updState = "Memoria insufficiente, riprova tra poco"; updPct = -1; updBusy = false; return; }
  updState = "Download in corso...";
  uint8_t *buf = (uint8_t *)malloc(2048);
  WiFiClientSecure c;
  c.setInsecure();
  c.setHandshakeTimeout(12);
  HTTPClient h;
  h.setConnectTimeout(10000);
  h.setTimeout(15000);
  h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  bool ok = false, started = false;
  do {
    if (!buf || !h.begin(c, String(UPD_BASE) + updBin)) { updState = "Download non riuscito"; break; }
    int code = h.GET();
    int total = h.getSize();
    if (code != 200 || total < 200000 || total > 3000000) { updState = "Download non riuscito (" + String(code) + ")"; break; }
    WiFiClient *st = h.getStreamPtr();
    size_t got = 0, fill = 0;
    uint32_t lastData = millis();
    bool bad = false;
    while (got < (size_t)total && !bad) {
      size_t av = st->available();
      if (!av) {
        if (millis() - lastData > 20000 || !h.connected()) { bad = true; break; }
        delay(5);
        continue;
      }
      size_t room = 2048 - fill, want = total - got - fill;
      if (want > room) want = room;
      if (av > want) av = want;
      int k = st->readBytes(buf + fill, av);
      if (k <= 0) { bad = true; break; }
      lastData = millis();
      fill += k;
      if (!started) {
        if (fill < 64 && got + fill < (size_t)total) continue;
        if (buf[0] != 0xE9 || buf[32] != 0x32 || buf[33] != 0x54 || buf[34] != 0xCD || buf[35] != 0xAB) { updState = "File non valido"; bad = true; break; }
        if (!Update.begin(total, U_FLASH)) { updState = "Spazio insufficiente"; bad = true; break; }
        started = true;
      }
      if (Update.write(buf, fill) != fill) { bad = true; break; }
      got += fill;
      fill = 0;
      updPct = got * 100 / total;
    }
    if (bad || !started || !Update.end(true)) {
      if (started) Update.abort();
      if (updState == "Download in corso...") updState = "Aggiornamento non riuscito: resta il programma di prima";
      break;
    }
    ok = true;
  } while (false);
  h.end();
  free(buf);
  if (ok) {
    updState = "Installato: la scheda si riavvia";
    updPct = 100;
    delay(1500);
    ESP.restart();
  }
  updPct = -1;
  updBusy = false;
}

// Un passo dell'aggiornamento: gira nello stesso task del meteo, cosi' non ci sono mai due connessioni HTTPS insieme
static void updStep() {
  static uint32_t last = 0;
  if (WiFi.status() != WL_CONNECTED) return;
  if (updGo) {
    updGo = false;
    if (updNew.length()) updInstall();
    return;
  }
  if (millis() > 90000 && (updCheckNow || millis() - last > 6UL * 3600 * 1000)) {
    updCheckNow = false;
    last = millis();
    if (ESP.getFreeHeap() > 60000) updCheck();
    else updState = "Controllo rinviato: poca memoria";
  }
}

// Memoria delle coordinate gia' trovate (evita di richiedere ogni volta la geocodifica)
GeoEnt geoCache[MAXC + 2];
int geoCount = 0, geoNext = 0;

GeoEnt *geoFind(const String &key) {
  for (int i = 0; i < geoCount; i++)
    if (geoCache[i].key == key) return &geoCache[i];
  return nullptr;
}

GeoEnt *geoAdd() {
  int idx;
  if (geoCount < MAXC + 2) {
    idx = geoCount++;
  } else {
    idx = geoNext;
    geoNext = (geoNext + 1) % (MAXC + 2);
  }
  geoCache[idx] = GeoEnt();
  return &geoCache[idx];
}

// Scrive un errore sulla citta' i, solo se in quel posto c'e' ancora la stessa citta'
void setWxError(int i, const String &city, const String &cc, const char *msg, bool invalidate) {
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i < nCity && cities[i].name == city && cities[i].cc == cc) {
    strlcpy(wxs[i].err, msg, sizeof(wxs[i].err));
    if (invalidate) wxs[i].valid = false;
  }
  xSemaphoreGive(mtx);
}

bool fetchCity(int i, const String &city, const String &cc) {
  if (city.length() == 0) return false;
  String key = city + "|" + cc + "|" + LANG_CODE[cfg.lang];
  GeoEnt *ge = geoFind(key);
  if (!ge) {
    String url = "https://geocoding-api.open-meteo.com/v1/search?name=" + urlEncode(city) +
                 "&count=1&language=" + String(LANG_CODE[cfg.lang]) + "&format=json";
    if (cc.length() == 2) url += "&countryCode=" + cc;
    String body;
    if (!httpsGet(url, body)) {
      setWxError(i, city, cc, "e_net", false);
      return false;
    }
    JsonDocument doc;
    if (deserializeJson(doc, body)) {
      setWxError(i, city, cc, "e_resp", false);
      return false;
    }
    ge = geoAdd();
    ge->key = key;
    if (!doc["results"][0].is<JsonObject>()) {
      ge->bad = true;  // evita di richiedere di continuo una citta' inesistente
    } else {
      JsonObject r = doc["results"][0];
      ge->lat = r["latitude"] | 0.0f;
      ge->lon = r["longitude"] | 0.0f;
      asciiFold(r["name"] | "", ge->name, sizeof(ge->name));
      asciiFold(r["country_code"] | "", ge->cc, sizeof(ge->cc));
    }
  }
  if (ge->bad) {
    setWxError(i, city, cc, "e_geo", true);
    return false;
  }

  char url[360];
  snprintf(url, sizeof(url),
           "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,relative_humidity_2m,weather_code,is_day"
           "&daily=weather_code,temperature_2m_max,temperature_2m_min,relative_humidity_2m_mean"
           "&forecast_days=3&timezone=auto",
           ge->lat, ge->lon);
  String body;
  if (!httpsGet(String(url), body)) {
    setWxError(i, city, cc, "e_wx", false);
    return false;
  }
  JsonDocument doc;
  if (deserializeJson(doc, body) || !doc["current"].is<JsonObject>()) {
    setWxError(i, city, cc, "e_resp", false);
    return false;
  }
  JsonObject c = doc["current"];
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i < nCity && cities[i].name == city && cities[i].cc == cc) {
    Weather &w = wxs[i];
    w.temp = c["temperature_2m"] | 0.0f;
    w.hum = c["relative_humidity_2m"] | 0;
    w.code = c["weather_code"] | 0;
    w.isDay = (c["is_day"] | 1) == 1;
    w.utcOffset = doc["utc_offset_seconds"] | 0;
    w.haveOffset = true;
    JsonObject dd = doc["daily"];
    w.haveFc = dd["temperature_2m_max"].size() >= 3 && dd["temperature_2m_min"].size() >= 3 &&
               dd["weather_code"].size() >= 3;
    if (w.haveFc)
      for (int k = 0; k < 3; k++) {
        w.fcMax[k] = (int8_t)lroundf(dd["temperature_2m_max"][k] | 0.0f);
        w.fcMin[k] = (int8_t)lroundf(dd["temperature_2m_min"][k] | 0.0f);
        w.fcHum[k] = (uint8_t)constrain((int)lroundf(dd["relative_humidity_2m_mean"][k] | 0.0f), 0, 99);
        w.fcCode[k] = (uint8_t)(dd["weather_code"][k] | 0);
      }
    strlcpy(w.name, ge->name, sizeof(w.name));
    strlcpy(w.cc, ge->cc, sizeof(w.cc));
    w.err[0] = 0;
    w.updated = millis();
    w.valid = true;
  }
  xSemaphoreGive(mtx);
  return true;
}

void weatherTask(void *) {
  uint32_t nextDue = 0;
  for (;;) {
    if (WiFi.status() == WL_CONNECTED && (wxRefresh || (int32_t)(millis() - nextDue) >= 0)) {
      wxRefresh = false;
      if (geoClear) {
        geoClear = false;
        geoCount = 0;
        geoNext = 0;
      }
      String cn[MAXC], cc[MAXC];
      int n;
      xSemaphoreTake(mtx, portMAX_DELAY);
      n = nCity;
      for (int i = 0; i < n; i++) {
        cn[i] = cities[i].name;
        cc[i] = cities[i].cc;
      }
      xSemaphoreGive(mtx);
      bool allOk = true;
      for (int i = 0; i < n; i++) {
        if (!fetchCity(i, cn[i], cc[i])) allOk = false;
        if (wxRefresh) break;  // l'elenco e' cambiato: ricomincio subito
      }
      nextDue = millis() + (allOk ? WEATHER_REFRESH_MS : 60000UL);
    }
    updStep();
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

bool getWx(int i, Weather &out) {
  bool ok = false;
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i >= 0 && i < nCity) {
    out = wxs[i];
    ok = out.valid;
  }
  xSemaphoreGive(mtx);
  return ok;
}

// ===================== Ora locale =====================
// Ora della citta' principale (o dell'Italia finche' non e' nota)
bool getLocal(struct tm &tmv) {
  time_t now = time(nullptr);
  if (now < 1700000000) return false;  // NTP non ancora sincronizzato
  bool have = false;
  int off = 0;
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (nCity > 0) {
    have = wxs[0].haveOffset;
    off = wxs[0].utcOffset;
  }
  xSemaphoreGive(mtx);
  if (have) {
    time_t l = now + off;
    gmtime_r(&l, &tmv);
  } else {
    localtime_r(&now, &tmv);
  }
  return true;
}

// ===================== Ora con blocchi Tetris =====================
// Durata di un "tick" dell'animazione in ms, in base alla velocita' 1..10
uint32_t tickMs() {
  static const uint8_t T[10] = {140, 105, 80, 62, 48, 38, 30, 23, 17, 12};
  int s = constrain((int)cfg.speed, 1, 10);
  return T[s - 1];
}

// Durata dello scorrimento tra le pagine, in base alla velocita' 1..10
uint32_t trMs() {
  static const uint16_t T[10] = {1600, 1300, 1050, 850, 700, 580, 470, 370, 280, 200};
  return T[constrain((int)cfg.trSpeed, 1, 10) - 1];
}

// Pixel al secondo dei messaggi scorrevoli
uint32_t msgPps() {
  static const uint16_t T[10] = {18, 26, 36, 48, 62, 78, 96, 118, 142, 170};
  return T[constrain((int)cfg.msgSpeed, 1, 10) - 1];
}

void advanceTicks(uint32_t now) {
  uint32_t dt = now - lastClockMs;
  lastClockMs = now;
  if (dt > 200) dt = 200;  // dopo una pausa lunga non far scattare tanti tick insieme
  tickAcc += dt;
  uint32_t tm = tickMs();
  while (tickAcc >= tm) {
    tickAcc -= tm;
    tickNow++;
  }
}

// Colori vivi dei pezzi: rosso, arancio, giallo, verde, ciano, blu, viola
static const uint8_t KC[7][3] = {{255, 40, 40}, {255, 140, 0}, {255, 230, 0}, {40, 235, 70},
                                 {0, 225, 255}, {50, 100, 255}, {200, 60, 255}};
uint16_t kBase[7], kDark[7], kLight[7];

void initColors() {
  for (int k = 0; k < 7; k++) {
    int r = KC[k][0], g2 = KC[k][1], b = KC[k][2];
    kBase[k] = RGB(r, g2, b);
    kDark[k] = RGB(r * 33 / 100, g2 * 33 / 100, b * 33 / 100);
    kLight[k] = RGB(r + (255 - r) * 6 / 10, g2 + (255 - g2) * 6 / 10, b + (255 - b) * 6 / 10);
  }
}

// Cella 4x4 con rilievo marcato: lato chiaro in alto a sinistra, scuro in basso a destra
void drawCell(int x, int y, int kind) {
  uint16_t b = kBase[kind], l = kLight[kind], d = kDark[kind];
  for (int j = 0; j < 4; j++)
    for (int i = 0; i < 4; i++) {
      uint16_t c = b;
      if (j == 0 || i == 0) c = l;
      if (j == 3 || i == 3) c = d;
      if ((j == 0 && i == 3) || (j == 3 && i == 0)) c = b;
      put(x + i, y + j, c);
    }
}

// Cifre piccole 3x5 (disegnate a scala 2 nelle pagine delle altre citta')
static const uint8_t D35[10][5] = {{7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7}, {5, 5, 7, 1, 1},
                                   {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 1, 1, 1}, {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7}};

void tinyDigit2(int d, int x, int y, uint16_t c) {
  if (d < 0 || d > 9) return;
  for (int r = 0; r < 5; r++)
    for (int b = 0; b < 3; b++)
      if (D35[d][r] & (4 >> b)) g->fillRect(x + b * 2, y + r * 2, 2, 2, c);
}

void computeDigits(const struct tm &t, int d[4]) {
  int h = t.tm_hour;
  if (cfg.h12) {
    h %= 12;
    if (h == 0) h = 12;
  }
  d[0] = (cfg.h12 && h < 10) ? -1 : h / 10;
  d[1] = h % 10;
  d[2] = t.tm_min / 10;
  d[3] = t.tm_min % 10;
}

// Stili alternativi: si disegna in un buffer di colori e poi si copia sul pannello
static Cv64 *clkBuf = nullptr;  // 8 KB: si crea solo se si usa uno stile alternativo
void paintClockAlt(bool colon, bool pm, const struct tm &tmv) {
  uint32_t pal[3];
  if (cfg.clkCust) memcpy(pal, cfg.clkC, sizeof(pal));
  else clkDefaults(cfg.clkStyle, pal);
  if (!clkBuf) clkBuf = (Cv64 *)malloc(sizeof(Cv64));
  if (!clkBuf) return;
  if (cfg.clkStyle == 8) {  // Tetris meteo: blocchi che cadono, meteo e previsioni
    static WxStack wst;
    WxIn wi;
    Weather w;
    if (getWx(0, w)) {
      float f = cfg.fahrenheit ? 9.0f / 5.0f : 1.0f, o = cfg.fahrenheit ? 32.0f : 0.0f;
      wi.valid = true;
      wi.temp = (int)lroundf(w.temp * f + o);
      wi.code = w.code;
      strlcpy(wi.name, w.name, sizeof(wi.name));
      wi.haveFc = w.haveFc;
      for (int k = 0; k < 2; k++) { wi.fx[k] = (int)lroundf(w.fcMax[k + 1] * f + o); wi.fk[k] = w.fcCode[k + 1]; }
    }
    paintClockWx(*clkBuf, wi, wst, colon, cfg.h12, tmv, cfg.lang, cfg.clkFont, pal, millis());
  } else
  paintClock64(*clkBuf, cfg.clkStyle, colon, cfg.h12, tmv, cfg.lang, cfg.clkFont, pal);
  for (int y = 0; y < PANEL_H; y++)
    for (int x = 0; x < PANEL_W; x++) put(x, y, rgb24(clkBuf->px[y * W64 + x]));
  if (cfg.h12 && pm) g->fillRect(31, 28, 2, 2, RGB(0, 225, 255));
}

void paintTime(bool colon, bool pm) {
  if (cfg.clkStyle > 0) {
    struct tm tv;
    if (getLocal(tv)) {
      paintClockAlt(colon, pm, tv);
      return;
    }
  }
  g->fillScreen(0);
  engine.render(tickNow, SLOT_X, [](int x, int y, int k) { drawCell(x, y, k); });
  if (colon) {
    drawCell(30, 10, 2);
    drawCell(30, 18, 2);
  }
  if (cfg.h12 && pm) g->fillRect(31, 27, 2, 2, RGB(0, 225, 255));  // puntino ciano = PM
}

// ===================== Icone meteo animate =====================
const int CX = 11, CY = 20;  // centro dell'icona (occupa x 0..22, y 9..31)

Scene sceneOf(int code) {
  if (code <= 1) return S_CLEAR;
  if (code == 2) return S_PARTLY;
  if (code == 3) return S_CLOUDY;
  if (code == 45 || code == 48) return S_FOG;
  if (code >= 51 && code <= 57) return S_DRIZZLE;
  if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82)) return S_RAIN;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return S_SNOW;
  if (code >= 95) return S_STORM;
  return S_CLOUDY;
}

void drawCloud(int x, int y, uint16_t col) {
  g->fillCircle(x - 5, y + 1, 4, col);
  g->fillCircle(x + 1, y - 2, 5, col);
  g->fillCircle(x + 6, y + 1, 3, col);
  g->fillRect(x - 5, y + 1, 12, 4, col);
}

void drawSun(int cx, int cy, int r, float r1, float r2, uint32_t t) {
  float base = t / 1800.0f;
  uint16_t ray = RGB(255, 160, 0);
  for (int i = 0; i < 8; i++) {
    float a = base + i * 0.7853982f;
    g->drawLine(cx + lroundf(cosf(a) * r1), cy + lroundf(sinf(a) * r1),
                cx + lroundf(cosf(a) * r2), cy + lroundf(sinf(a) * r2), ray);
  }
  g->fillCircle(cx, cy, r, RGB(255, 210, 0));
}

void drawMoon(int cx, int cy, int r) {
  g->fillCircle(cx, cy, r, RGB(235, 235, 190));
  g->fillCircle(cx + r / 2 + 1, cy - r / 3, r - 1, 0);
}

void drawStars(uint32_t t) {
  const int sx[3] = {CX + 7, CX - 8, CX + 8};
  const int sy[3] = {CY - 8, CY + 6, CY + 7};
  for (int i = 0; i < 3; i++) {
    float k = 0.5f + 0.5f * sinf(t / 300.0f + i * 2.1f);
    uint8_t v = 70 + (uint8_t)(185 * k);
    uint16_t c = RGB(v, v, (uint8_t)(v * 0.8f));
    put(sx[i], sy[i], c);
    if (k > 0.75f) {
      put(sx[i] - 1, sy[i], c);
      put(sx[i] + 1, sy[i], c);
      put(sx[i], sy[i] - 1, c);
      put(sx[i], sy[i] + 1, c);
    }
  }
}

void drawRain(int n, uint32_t t, uint16_t col) {
  int sp = 16 / (n - 1);
  for (int i = 0; i < n; i++) {
    int x = CX - 8 + i * sp;
    int y = CY + 2 + ((t / 55 + i * 5) % 10);
    g->drawFastVLine(x, y, 2, col);
    put(x, y - 1, RGB(30, 70, 140));
  }
}

void drawSnow(uint32_t t) {
  for (int i = 0; i < 5; i++) {
    int x = CX - 8 + i * 4 + lroundf(sinf(t / 400.0f + i) * 1.5f);
    int y = CY + 2 + ((t / 110 + i * 5) % 10);
    g->fillRect(x, y, 2, 2, RGB(230, 240, 255));
  }
}

void drawScene(int code, bool isDay, uint32_t t) {
  int drift = lroundf(sinf(t / 1500.0f) * 2);
  switch (sceneOf(code)) {
    case S_CLEAR:
      if (isDay) {
        drawSun(CX, CY, 5, 7.5f, 10.5f, t);
      } else {
        drawMoon(CX, CY, 8);
        drawStars(t);
      }
      break;
    case S_PARTLY:
      if (isDay) {
        drawSun(CX - 3, CY - 5, 4, 5.5f, 8.0f, t);
      } else {
        drawMoon(CX - 3, CY - 5, 6);
        drawStars(t);
      }
      drawCloud(CX + 2 + drift, CY + 3, RGB(205, 210, 220));
      break;
    case S_CLOUDY:
      drawCloud(CX - 3 - drift, CY - 4, RGB(120, 130, 145));
      drawCloud(CX + 2 + drift, CY + 2, RGB(200, 205, 215));
      break;
    case S_FOG:
      for (int i = 0; i < 4; i++) {
        int y = CY - 8 + i * 5;
        int x = CX - 7 + lroundf(sinf(t / 900.0f + i * 1.3f) * 3);
        g->drawFastHLine(x, y, 14, RGB(150, 160, 170));
        g->drawFastHLine(x + 4, y + 2, 8, RGB(85, 92, 100));
      }
      break;
    case S_DRIZZLE:
      drawCloud(CX + drift, CY - 5, RGB(150, 160, 175));
      drawRain(3, t, RGB(90, 170, 255));
      break;
    case S_RAIN:
      drawCloud(CX + drift, CY - 5, RGB(105, 115, 135));
      drawRain(5, t, RGB(60, 140, 255));
      break;
    case S_SNOW:
      drawCloud(CX + drift, CY - 5, RGB(170, 180, 195));
      drawSnow(t);
      break;
    case S_STORM: {
      bool flash = ((t / 120) % 10) < 2;
      drawCloud(CX + drift, CY - 5, flash ? RGB(170, 175, 190) : RGB(80, 85, 100));
      drawRain(3, t, RGB(60, 140, 255));
      if (flash) {
        uint16_t y = RGB(255, 230, 0);
        g->fillTriangle(CX + 2, CY - 1, CX - 3, CY + 6, CX + 1, CY + 6, y);
        g->fillTriangle(CX + 1, CY + 4, CX + 5, CY + 4, CX - 1, CY + 11, y);
      }
      break;
    }
  }
}

uint16_t tempColor(float tc) {
  if (tc < 0) return RGB(130, 190, 255);
  if (tc < 10) return RGB(60, 160, 255);
  if (tc < 18) return RGB(0, 205, 205);
  if (tc < 25) return RGB(90, 225, 90);
  if (tc < 31) return RGB(255, 170, 0);
  return RGB(255, 70, 40);
}

uint16_t humColor(int h) {
  if (h < 30) return RGB(255, 150, 0);
  if (h < 60) return RGB(0, 205, 255);
  return RGB(40, 120, 255);
}

// Piccolo termometro (x 26..30, y 10..20): il mercurio sale e scende con la temperatura
void drawMiniThermo(float tc, uint32_t t, uint16_t col) {
  g->drawRect(27, 10, 3, 7, RGB(120, 120, 135));
  int lv = constrain((int)lroundf((tc + 10.0f) * 4.0f / 50.0f) + 1, 1, 5);
  g->drawFastVLine(28, 16 - lv, lv, col);
  g->fillCircle(28, 18, 2, col);
  if ((t / 250) % 2) put(28, 16 - lv, RGB(255, 255, 255));
}

// Piccola goccia (x 25..31, y 21..31) che ondeggia e brilla
void drawMiniDrop(uint32_t t, uint16_t col) {
  int yb = 26 + lroundf(sinf(t / 380.0f));
  g->fillTriangle(28, yb - 4, 25, yb, 31, yb, col);
  g->fillCircle(28, yb + 1, 3, col);
  if (sinf(t / 260.0f) > 0) {
    put(26, yb + 1, RGB(255, 255, 255));
    put(26, yb + 2, RGB(255, 255, 255));
  }
}

// Valore in carattere piccolo (5x7) con eventuale gradi e unita'. Ritorna la x di fine.
int drawValue(const char *s, int x, int y, uint16_t col, char unit, bool degree) {
  g->setTextSize(1);
  g->setTextWrap(false);
  g->setTextColor(col);
  g->setCursor(x, y);
  g->print(s);
  int xe = x + (int)strlen(s) * 6;
  if (degree) {
    g->drawRect(xe, y, 3, 3, col);
    xe += 4;
  }
  if (unit) {
    g->setCursor(xe, y);
    g->print(unit);
    xe += 6;
  }
  return xe;
}

// Nome citta' e paese in alto; se e' troppo lungo scorre avanti e indietro
void drawCity(const Weather &w, uint32_t t) {
  int nameLen = (int)strlen(w.name);
  int ccLen = (int)strlen(w.cc);
  int chars = nameLen + (ccLen ? ccLen + 1 : 0);
  int wpx = chars * 6 - 1;
  int x;
  if (wpx <= PANEL_W) {
    x = (PANEL_W - wpx) / 2;
  } else {
    int steps = wpx - (PANEL_W - 2), pause = 20;
    int cycle = 2 * (steps + pause);
    int i = (int)((t / 50) % cycle), off;
    if (i < pause) off = 0;
    else if (i < pause + steps) off = i - pause;
    else if (i < 2 * pause + steps) off = steps;
    else off = steps - (i - (2 * pause + steps));
    x = 1 - off;
  }
  g->setTextSize(1);
  g->setTextWrap(false);
  g->setCursor(x, 0);
  g->setTextColor(RGB(235, 240, 255));
  g->print(w.name);
  if (ccLen) {
    g->setTextColor(RGB(110, 150, 210));
    g->print(' ');
    g->print(w.cc);
  }
}

// Pagina meteo della citta' principale (icona, termometro, goccia)
void paintWeather(const Weather &w, uint32_t t) {
  g->fillScreen(0);
  drawScene(w.code, w.isDay, t);
  drawCity(w, t);

  float shown = cfg.fahrenheit ? (w.temp * 9.0f / 5.0f + 32.0f) : w.temp;
  uint16_t tc = tempColor(w.temp);
  drawMiniThermo(w.temp, t, tc);
  char buf[12];
  snprintf(buf, sizeof(buf), "%d", (int)lroundf(shown));
  drawValue(buf, 34, 12, tc, cfg.fahrenheit ? 'F' : 'C', true);

  int hum = constrain(w.hum, 0, 99);
  uint16_t hc = humColor(hum);
  drawMiniDrop(t, hc);
  snprintf(buf, sizeof(buf), "%d", hum);
  drawValue(buf, 34, 23, hc, '%', false);
}

// Pagina delle altre citta': meteo e ora locale insieme
void paintCity(const Weather &w, uint32_t t) {
  g->fillScreen(0);
  drawScene(w.code, w.isDay, t);
  drawCity(w, t);

  // ora locale della citta' (cifre 6x10)
  time_t l = time(nullptr) + w.utcOffset;
  struct tm tt;
  gmtime_r(&l, &tt);
  int h = tt.tm_hour;
  if (cfg.h12) {
    h %= 12;
    if (h == 0) h = 12;
  }
  uint16_t tcol = RGB(255, 225, 80);
  const int x0 = 28, y0 = 10;
  if (!(cfg.h12 && h < 10)) tinyDigit2(h / 10, x0, y0, tcol);
  tinyDigit2(h % 10, x0 + 7, y0, tcol);
  if (((t / 500) & 1) == 0) {
    g->fillRect(x0 + 14, y0 + 2, 2, 2, RGB(0, 225, 255));
    g->fillRect(x0 + 14, y0 + 6, 2, 2, RGB(0, 225, 255));
  }
  tinyDigit2(tt.tm_min / 10, x0 + 18, y0, tcol);
  tinyDigit2(tt.tm_min % 10, x0 + 25, y0, tcol);
  if (cfg.h12 && tt.tm_hour >= 12) g->fillRect(x0 + 31, y0, 1, 2, RGB(0, 225, 255));

  // temperatura e umidita' sulla stessa riga
  float shown = cfg.fahrenheit ? (w.temp * 9.0f / 5.0f + 32.0f) : w.temp;
  char buf[12];
  snprintf(buf, sizeof(buf), "%d", (int)lroundf(shown));
  uint16_t tc = tempColor(w.temp);
  int xe = drawValue(buf, 24, 22, tc, 0, true);  // temperatura con gradi, senza lettera
  int hum = constrain(w.hum, 0, 99);
  snprintf(buf, sizeof(buf), "%d", hum);
  int wh = (int)strlen(buf) * 6 + 6;  // cifre + simbolo %
  int xh = max(xe + 2, PANEL_W - wh);
  drawValue(buf, xh, 22, humColor(hum), xh + wh <= PANEL_W ? '%' : 0, false);
}

// ===================== Pagina previsioni a 3 giorni =====================
static const char *const DAYN[LANG_N][7] = {
    {"Dom", "Lun", "Mar", "Mer", "Gio", "Ven", "Sab"}, {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"},
    {"Dom", "Lun", "Mar", "Mie", "Jue", "Vie", "Sab"}, {"Dim", "Lun", "Mar", "Mer", "Jeu", "Ven", "Sam"},
    {"Son", "Mon", "Die", "Mit", "Don", "Fre", "Sam"}};

void d35(int d, int x, int y, uint16_t c) {
  for (int r = 0; r < 5; r++)
    for (int b = 0; b < 3; b++)
      if (D35[d][r] & (4 >> b)) put(x + b, y + r, c);
}

int n35w(int n) { return n >= 10 ? 7 : 3; }

void n35(int n, int x, int y, uint16_t c) {
  if (n >= 10) {
    d35((n / 10) % 10, x, y, c);
    d35(n % 10, x + 4, y, c);
  } else {
    d35(n % 10, x, y, c);
  }
}

void miniCloud(int x, int y, uint16_t c) {
  g->fillRect(x + 1, y + 2, 5, 3, c);
  g->fillRect(x + 2, y + 1, 3, 1, c);
  put(x, y + 3, c);
  put(x + 6, y + 3, c);
}

// Icona 7x7 (x,y = angolo alto-sinistra) in base al codice meteo
void miniIcon(int code, int x, int y, uint32_t t) {
  int f = (t / 400) % 2;
  const uint16_t Y = RGB(255, 210, 0), O = RGB(255, 160, 0), B = RGB(60, 140, 255);
  if (code == 0 || code == 1) {  // sereno
    g->fillRect(x + 2, y + 2, 3, 3, Y);
    put(x + 3, y, O); put(x + 3, y + 6, O); put(x, y + 3, O); put(x + 6, y + 3, O);
    if (f) { put(x + 1, y + 1, O); put(x + 5, y + 1, O); put(x + 1, y + 5, O); put(x + 5, y + 5, O); }
  } else if (code == 2) {  // parzialmente nuvoloso
    g->fillRect(x, y, 3, 3, Y);
    put(x + 3, y + 1, O); put(x + 1, y + 3, O);
    miniCloud(x, y + 1, RGB(205, 210, 220));
  } else if (code == 3 || code == 45 || code == 48) {  // nuvoloso / nebbia
    miniCloud(x, y + 1, RGB(200, 205, 215));
    g->fillRect(x + 1, y + 5, 5, 1, RGB(120, 130, 145));
  } else if (code >= 95) {  // temporale
    miniCloud(x, y, RGB(90, 95, 110));
    if (f) { put(x + 3, y + 5, RGB(255, 230, 0)); put(x + 2, y + 6, RGB(255, 230, 0)); put(x + 4, y + 6, RGB(255, 230, 0)); }
    else { put(x + 2, y + 5, B); put(x + 5, y + 6, B); }
  } else if ((code >= 71 && code <= 77) || code == 85 || code == 86) {  // neve
    miniCloud(x, y, RGB(150, 160, 180));
    for (int dx = 1; dx <= 5; dx += 2) put(x + dx, y + 5 + ((f + dx) % 2), RGB(240, 245, 255));
  } else {  // pioggia / pioviggine
    miniCloud(x, y, RGB(110, 120, 140));
    for (int dx = 1; dx <= 5; dx += 2) put(x + dx, y + 5 + ((f + dx) % 2), B);
  }
}

void paintForecast(const Weather &w, uint32_t t) {
  g->fillScreen(0);
  // intestazione: citta' a sinistra (scorre se lunga), ora locale a destra
  {
    int nameLen = (int)strlen(w.name), ccLen = (int)strlen(w.cc);
    int wpx = (nameLen + (ccLen ? ccLen + 1 : 0)) * 6 - 1;
    const int AREA = 44;
    int off = 0;
    if (wpx > AREA) {
      int steps = wpx - AREA, pause = 20, cycle = 2 * (steps + pause);
      int i = (int)((t / 50) % cycle);
      if (i < pause) off = 0;
      else if (i < pause + steps) off = i - pause;
      else if (i < 2 * pause + steps) off = steps;
      else off = steps - (i - (2 * pause + steps));
    }
    g->setTextSize(1);
    g->setTextWrap(false);
    g->setCursor(1 - off, 0);
    g->setTextColor(RGB(235, 240, 255));
    g->print(w.name);
    if (ccLen) {
      g->setTextColor(RGB(110, 150, 210));
      g->print(' ');
      g->print(w.cc);
    }
    g->fillRect(AREA, 0, PANEL_W - AREA, 8, 0);
  }
  time_t l = time(nullptr) + w.utcOffset;
  struct tm tt;
  gmtime_r(&l, &tt);
  int h = tt.tm_hour;
  if (cfg.h12) {
    h %= 12;
    if (h == 0) h = 12;
  }
  uint16_t tcol = RGB(255, 225, 80);
  int tx = 46;
  if (h >= 10 || !cfg.h12) { d35(h / 10, tx, 1, tcol); }
  d35(h % 10, tx + 4, 1, tcol);
  if (((t / 500) & 1) == 0) { put(tx + 8, 2, RGB(0, 225, 255)); put(tx + 8, 4, RGB(0, 225, 255)); }
  d35(tt.tm_min / 10, tx + 10, 1, tcol);
  d35(tt.tm_min % 10, tx + 14, 1, tcol);

  int wd = tt.tm_wday;
  const int lg = constrain((int)cfg.lang, 0, LANG_N - 1);
  const uint16_t GRAY = RGB(120, 120, 135);
  for (int k = 0; k < 3; k++) {
    int x = k * 21;
    g->setTextColor(k == 0 ? RGB(255, 230, 0) : RGB(235, 240, 255));
    g->setCursor(x + 2, 8);
    g->print(DAYN[lg][(wd + k) % 7]);
    miniIcon(w.fcCode[k], x + 1, 17, t);
    uint16_t hc = humColor(w.fcHum[k]);
    n35(w.fcHum[k], x + 8, 18, hc);
    {  // simbolo % 4x5 subito dopo le cifre
      static const uint8_t PCT[5] = {9, 1, 6, 8, 9};
      int px = x + 8 + n35w(w.fcHum[k]) + 1;
      for (int r = 0; r < 5; r++)
        for (int b = 0; b < 4; b++)
          if (PCT[r] & (8 >> b)) put(px + b, 18 + r, hc);
    }
    int mx = w.fcMax[k], mn = w.fcMin[k];
    if (cfg.fahrenheit) {
      mx = (int)lroundf(mx * 9.0f / 5.0f + 32.0f);
      mn = (int)lroundf(mn * 9.0f / 5.0f + 32.0f);
    }
    // numeri negativi: segno meno e cifre a 1-2 posizioni; i valori a 3 cifre (F) si limitano a 99
    bool nmx = mx < 0, nmn = mn < 0;
    int amx = min(abs(mx), 99), amn = min(abs(mn), 99);
    int wmax = n35w(amx) + (nmx ? 2 : 0), wmin = n35w(amn) + (nmn ? 2 : 0);
    int tot = wmax + 1 + 3 + 1 + wmin;
    int sx = x + (21 - tot) / 2;
    if (sx < x) sx = x;
    int cx = sx;
    uint16_t cmax = tempColor(w.fcMax[k]);
    if (nmx) { g->fillRect(cx, 27, 2, 1, cmax); cx += 2; }
    n35(amx, cx, 25, cmax);
    int sl = sx + wmax + 1;  // barra
    put(sl + 2, 25, GRAY); put(sl + 1, 26, GRAY); put(sl + 1, 27, GRAY); put(sl, 28, GRAY); put(sl, 29, GRAY);
    cx = sl + 4;
    uint16_t cmin = RGB(90, 130, 220);
    if (nmn) { g->fillRect(cx, 27, 2, 1, cmin); cx += 2; }
    n35(amn, cx, 25, cmin);
    if (k > 0)
      for (int y = 9; y < 32; y += 2) put(x - 1, y, RGB(30, 32, 40));
  }
}

// Pagina con messaggio scorrevole da destra a sinistra
uint32_t msgDurationMs(int i) {
  uint32_t wpx = 0;
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i >= 0 && i < nMsg) {
    if (msgs[i].iw && msgs[i].fix) {
      uint32_t ms = (uint32_t)msgs[i].sec * 1000u;
      xSemaphoreGive(mtx);
      return ms;
    }
    wpx = msgs[i].iw ? msgs[i].iw : (uint32_t)msgs[i].disp.length() * 6u * msgs[i].size;
  }
  xSemaphoreGive(mtx);
  if (wpx == 0) return 0;
  return (uint32_t)(PANEL_W + wpx) * 1000u / msgPps() + 400;
}

// ----- Immagini ed emoji: un fotogramma alla volta dal file su LittleFS (RGB565, 32 righe) -----
static ImgCache icA, icB;  // una per pagina (durante lo scorrimento ce ne sono due)
static uint32_t imgLast = 0;

static void imgFree() {
  free(icA.buf); icA = ImgCache();
  free(icB.buf); icB = ImgCache();
}

static bool imgLoad(ImgCache &c, const MsgCfg &m, int fr) {
  size_t fs = (size_t)m.iw * 64;
  if (c.buf && c.cap < fs) { free(c.buf); c.buf = nullptr; c.id = 0; c.fr = -1; }
  if (!c.buf) {
    c.buf = (uint8_t *)malloc(fs);
    c.cap = fs;
    c.id = 0;
    c.fr = -1;
    if (!c.buf) return false;
  }
  if (c.id == m.id && c.fr == fr) return true;
  char fn[24];
  snprintf(fn, sizeof(fn), "/m%u.bin", (unsigned)m.id);
  File f = LittleFS.open(fn, "r");
  if (!f) return false;
  bool ok = f.seek((size_t)fr * fs) && f.read(c.buf, fs) == fs;
  f.close();
  if (ok) { c.id = m.id; c.fr = fr; }
  return ok;
}

void paintMsg(int i, uint32_t el) {
  g->fillScreen(0);
  MsgCfg m;
  xSemaphoreTake(mtx, portMAX_DELAY);
  bool ok = i >= 0 && i < nMsg;
  if (ok) m = msgs[i];
  xSemaphoreGive(mtx);
  if (!ok) return;
  if (m.iw) {
    imgLast = millis();
    ImgCache &c = (g == &cvB) ? icB : icA;
    int fr = m.nf > 1 ? (int)((el / m.fd) % m.nf) : 0;
    if (!imgLoad(c, m, fr)) return;
    int x0 = m.fix ? (PANEL_W - (int)m.iw) / 2 : PANEL_W - (int)(el * msgPps() / 1000u);
    for (int y = 0; y < PANEL_H; y++)
      for (int x = 0; x < PANEL_W; x++) {
        int sx = x - x0;
        if (sx < 0 || sx >= (int)m.iw) continue;
        const uint8_t *p = c.buf + ((size_t)y * m.iw + sx) * 2;
        uint16_t v = p[0] | (p[1] << 8);
        if (v) g->drawPixel(x, y, v);
      }
    return;
  }
  int x = PANEL_W - (int)(el * msgPps() / 1000u);
  g->setTextSize(m.size);
  g->setTextWrap(false);
  g->setTextColor(rgb24(m.rgb));
  g->setCursor(x, (PANEL_H - 8 * m.size) / 2);
  g->print(m.disp);
  g->setTextSize(1);
}

// ===================== Sfondo, schermo finale e vista live =====================
// Le pagine si disegnano sempre in un canvas: i pixel neri diventano il colore di sfondo,
// poi il canvas va sul pannello (e, se qualcuno guarda /live, in un piccolo archivio circolare).
static uint16_t bgColor() {
  uint32_t v = cfg.bg;
  int r = ((v >> 16) & 255) * cfg.bgBr / 100, gg = ((v >> 8) & 255) * cfg.bgBr / 100, b = (v & 255) * cfg.bgBr / 100;
  return RGB(r, gg, b);
}

#define LF 3  // fotogrammi dell'archivio live (l'ultimo scritto non si legge)
static uint16_t *liveRing = nullptr;
static uint32_t liveSeq = 0, liveUntil = 0, liveLast = 0;
static portMUX_TYPE liveMux = portMUX_INITIALIZER_UNLOCKED;

static uint16_t *liveBegin() {
  uint32_t m = millis();
  if (!liveRing || (int32_t)(liveUntil - m) <= 0 || m - liveLast < 66) return nullptr;
  liveLast = m;
  return liveRing + (size_t)((liveSeq + 1) % LF) * PANEL_W * PANEL_H;
}
static void liveEnd() {
  portENTER_CRITICAL(&liveMux);
  liveSeq++;
  portEXIT_CRITICAL(&liveMux);
}

// src = pagina (canvas 64x32); off > 0: scorrimento verso sinistra con "src2" che entra da destra
static void presentFrame(const uint16_t *a, const uint16_t *b = nullptr, int off = 0) {
  const uint16_t bg = bgColor();
  uint16_t *lv = liveBegin();
  for (int y = 0; y < PANEL_H; y++)
    for (int x = 0; x < PANEL_W; x++) {
      uint16_t c;
      if (b) {
        int sx = x + off;
        c = sx < PANEL_W ? a[y * PANEL_W + sx] : b[y * PANEL_W + sx - PANEL_W];
      } else c = a[y * PANEL_W + x];
      if (!c) c = bg;
      display->drawPixel(x, y, c);
      if (lv) lv[y * PANEL_W + x] = c;
    }
  if (lv) liveEnd();
  flip();
}

static const char B64T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
struct LiveEnc {  // RLE + base64 a pezzi, senza buffer grandi
  char out[512];
  int no = 0;
  uint8_t t[3];
  int nt = 0;
  void flush() { if (no) { server.chunk(out, no); no = 0; } }
  void put(uint8_t b) {
    t[nt++] = b;
    if (nt == 3) {
      uint32_t v = (t[0] << 16) | (t[1] << 8) | t[2];
      out[no++] = B64T[(v >> 18) & 63]; out[no++] = B64T[(v >> 12) & 63]; out[no++] = B64T[(v >> 6) & 63]; out[no++] = B64T[v & 63];
      nt = 0;
      if (no > 500) flush();
    }
  }
  void fin() {
    if (nt == 2) {
      uint32_t v = (t[0] << 16) | (t[1] << 8);
      out[no++] = B64T[(v >> 18) & 63]; out[no++] = B64T[(v >> 12) & 63]; out[no++] = B64T[(v >> 6) & 63]; out[no++] = '=';
    } else if (nt == 1) {
      uint32_t v = t[0] << 16;
      out[no++] = B64T[(v >> 18) & 63]; out[no++] = B64T[(v >> 12) & 63]; out[no++] = '='; out[no++] = '=';
    }
    nt = 0;
  }
  // serie: byte < 128 = (n+1) pixel letterali; byte >= 128 = (n-126) pixel uguali
  void rle(const uint16_t *p, int N) {
    int i = 0;
    while (i < N) {
      int r = 1;
      while (i + r < N && p[i + r] == p[i] && r < 129) r++;
      if (r >= 2) {
        put(128 + (r - 2)); put(p[i] & 255); put(p[i] >> 8);
        i += r;
      } else {
        int st = i, c = 0;
        while (i < N && c < 128 && !(i + 1 < N && p[i + 1] == p[i])) { i++; c++; }
        put(c - 1);
        for (int k = 0; k < c; k++) { put(p[st + k] & 255); put(p[st + k] >> 8); }
      }
    }
  }
};

void handleFrames() {
  liveUntil = millis() + 4000;
  if (!liveRing) {
    if (ESP.getFreeHeap() < 70000) { server.send(503, "text/plain", "memoria"); return; }
    liveRing = (uint16_t *)malloc((size_t)LF * PANEL_W * PANEL_H * 2);
    if (!liveRing) { server.send(503, "text/plain", "memoria"); return; }
    liveSeq = 0;
  }
  const int N = PANEL_W * PANEL_H;
  uint16_t *cu = (uint16_t *)malloc(N * 2), *pv = (uint16_t *)malloc(N * 2);
  if (!cu || !pv) { free(cu); free(pv); server.send(503, "text/plain", "memoria"); return; }
  uint32_t since = strtoul(server.arg("s").c_str(), nullptr, 10);
  uint32_t seq;
  portENTER_CRITICAL(&liveMux);
  seq = liveSeq;
  portEXIT_CRITICAL(&liveMux);
  uint32_t oldest = seq >= (uint32_t)(LF - 1) ? seq - (LF - 1) + 1 : 1;
  uint32_t from = since + 1;
  if (since > seq || from < oldest) from = oldest;
  int n = seq >= from ? (int)(seq - from + 1) : 0;
  char hd[48];
  int hl = snprintf(hd, sizeof(hd), "%u %d 66 %d %d\n", (unsigned)seq, n, PANEL_W, PANEL_H);
  server.chunkBegin("text/plain");
  server.chunk(hd, hl);
  LiveEnc *e = new LiveEnc();
  bool have = false;
  for (uint32_t k = from; k <= seq && n > 0; k++) {
    portENTER_CRITICAL(&liveMux);
    memcpy(cu, liveRing + (size_t)(k % LF) * N, N * 2);
    portEXIT_CRITICAL(&liveMux);
    if (have && memcmp(cu, pv, N * 2) == 0) e->out[e->no++] = '=';  // uguale al precedente
    else e->rle(cu, N);
    e->fin();
    e->out[e->no++] = '\n';
    memcpy(pv, cu, N * 2);
    have = true;
  }
  e->flush();
  delete e;
  server.chunkEnd();
  free(cu);
  free(pv);
}

// ===================== Luminosita' =====================
void updateBrightness(uint32_t now) {
  static uint32_t last = 0;
  static float smooth = -1;
  static int appliedB = -1;
  if (now - last < 400) return;
  last = now;
  int target = cfg.brightness;
  struct tm lt;
  bool night = false;
  if (cfg.nightOn && getLocal(lt)) {
    int m = lt.tm_hour * 60 + lt.tm_min;
    if (cfg.nightStart == cfg.nightEnd) night = false;
    else if (cfg.nightStart < cfg.nightEnd) night = m >= cfg.nightStart && m < cfg.nightEnd;
    else night = m >= cfg.nightStart || m < cfg.nightEnd;  // fascia a cavallo della mezzanotte
  }
  if (night) {
    target = cfg.nightBr;  // di notte vale solo la luminosita' notturna
  } else if (cfg.autoBright) {
    int raw = analogRead(PIN_LDR);
    smooth = (smooth < 0) ? raw : smooth * 0.9f + raw * 0.1f;
    target = constrain((int)map((long)smooth, 100, 3000, 12, 255), 12, 255);
  }
  if (panelOff) target = 0;
  if (target != appliedB) {
    display->setBrightness8(target);
    appliedB = target;
  }
}

// ===================== Interfaccia web =====================


void handleStatus() {
  JsonDocument d;
  struct tm t;
  char tb[12] = "--:--:--";
  if (getLocal(t)) strftime(tb, sizeof(tb), "%H:%M:%S", &t);
  d["ip"] = WiFi.localIP().toString();
  d["heap"] = ESP.getFreeHeap() / 1024;
  d["up"] = (uint32_t)(millis() / 1000);
  d["fw"] = FW_VER;
  d["fwnew"] = updNew;
  d["fwst"] = updState;
  d["fwpct"] = (int)updPct;
  d["ssid"] = WiFi.SSID();
  d["rssi"] = WiFi.RSSI();
  d["time"] = tb;
  xSemaphoreTake(mtx, portMAX_DELAY);
  JsonArray ca = d["cities"].to<JsonArray>();
  for (int i = 0; i < nCity; i++) {
    const Weather &w = wxs[i];
    JsonObject o = ca.add<JsonObject>();
    char place[64];
    if (w.valid && w.cc[0])
      snprintf(place, sizeof(place), "%s, %s", w.name, w.cc);
    else if (w.valid)
      snprintf(place, sizeof(place), "%s", w.name);
    else
      snprintf(place, sizeof(place), "%s", cities[i].name.c_str());
    o["n"] = cities[i].name;
    o["fc"] = cities[i].fc;
    o["place"] = place;
    o["ok"] = w.valid;
    o["temp"] = w.temp;
    if (i == 0 && w.valid) {  // per l'anteprima dello stile 8 nella pagina web
      o["wn"] = w.name;
      o["wk"] = w.code;
      o["wf"] = w.haveFc;
      JsonArray fx = o["fx"].to<JsonArray>(), fk = o["fk"].to<JsonArray>();
      for (int k = 1; k < 3; k++) { fx.add((int)w.fcMax[k]); fk.add((int)w.fcCode[k]); }
    }
    o["hum"] = w.hum;
    o["code"] = w.code;
    o["err"] = w.err;
    o["age"] = w.valid ? (int)((millis() - w.updated) / 1000) : -1;
  }
  JsonArray ma = d["msgs"].to<JsonArray>();
  for (int i = 0; i < nMsg; i++) {
    JsonObject o = ma.add<JsonObject>();
    char hx[10];
    snprintf(hx, sizeof(hx), "#%06X", (unsigned)(msgs[i].rgb & 0xFFFFFF));
    o["t"] = msgs[i].text;
    o["c"] = hx;
    o["s"] = msgs[i].size;
    if (msgs[i].iw) {
      o["w"] = msgs[i].iw;
      o["n"] = msgs[i].nf;
      o["d"] = msgs[i].fd;
      o["x"] = msgs[i].fix;
      o["u"] = msgs[i].sec;
    }
  }
  JsonObject c = d["cfg"].to<JsonObject>();
  {
    char hx[10];
    snprintf(hx, sizeof(hx), "#%06X", (unsigned)(cfg.bg & 0xFFFFFF));
    c["bg"] = hx;
    c["bgb"] = cfg.bgBr;
  }
  c["f"] = cfg.fahrenheit;
  c["h12"] = cfg.h12;
  c["br"] = cfg.brightness;
  c["auto"] = cfg.autoBright;
  c["ap"] = cfg.apOn;
  c["spd"] = cfg.speed;
  c["trspd"] = cfg.trSpeed;
  c["mspd"] = cfg.msgSpeed;
  c["tsec"] = cfg.timeSecs;
  c["wsec"] = cfg.wxSecs;
  c["csec"] = cfg.citySecs;
  c["non"] = cfg.nightOn;
  c["nst"] = cfg.nightStart;
  c["nen"] = cfg.nightEnd;
  c["nbr"] = cfg.nightBr;
  c["lang"] = cfg.lang;
  c["cst"] = cfg.clkStyle;
  c["cfn"] = cfg.clkFont;
  c["ccu"] = cfg.clkCust;
  for (int i = 0; i < 3; i++) {
    char hx[10];
    snprintf(hx, sizeof(hx), "#%06X", (unsigned)(cfg.clkC[i] & 0xFFFFFF));
    c[i == 0 ? "cc1" : i == 1 ? "cc2" : "cc3"] = hx;
  }
  xSemaphoreGive(mtx);
  String out;
  serializeJson(d, out);
  server.send(200, "application/json", out);
}

void handleConfig() {
  xSemaphoreTake(mtx, portMAX_DELAY);
  cfg.fahrenheit = server.arg("units") == "F";
  cfg.h12 = server.arg("fmt") == "12";
  cfg.autoBright = server.arg("auto") == "1";
  {
    bool a = server.arg("ap") != "0";
    if (a != cfg.apOn) apDirty = true;
    cfg.apOn = a;
  }
  cfg.brightness = constrain(server.arg("br").toInt(), 5, 255);
  cfg.speed = constrain(server.arg("spd").toInt(), 1, 10);
  cfg.trSpeed = constrain(server.arg("trspd").toInt(), 1, 10);
  cfg.msgSpeed = constrain(server.arg("mspd").toInt(), 1, 10);
  cfg.timeSecs = constrain(server.arg("tsec").toInt(), 5, 300);
  cfg.wxSecs = constrain(server.arg("wsec").toInt(), 3, 120);
  cfg.citySecs = constrain(server.arg("csec").toInt(), 3, 120);
  cfg.nightOn = server.arg("non") == "1";
  cfg.nightStart = constrain(server.arg("nst").toInt(), 0, 1439);
  cfg.nightEnd = constrain(server.arg("nen").toInt(), 0, 1439);
  cfg.nightBr = constrain(server.arg("nbr").toInt(), 1, 255);
  if (server.hasArg("cst")) {
    cfg.clkStyle = constrain(server.arg("cst").toInt(), 0, CLK_STYLES - 1);
    cfg.clkFont = constrain(server.arg("cfn").toInt(), 0, CLK_FONTS - 1);
    cfg.clkCust = server.arg("ccu") == "1";
    const char *kn[3] = {"cc1", "cc2", "cc3"};
    for (int i = 0; i < 3; i++) {
      String v = server.arg(kn[i]);
      if (v.length() == 7 && v[0] == '#') cfg.clkC[i] = strtoul(v.c_str() + 1, nullptr, 16) & 0xFFFFFF;
    }
  }
  if (server.hasArg("bgb")) cfg.bgBr = constrain(server.arg("bgb").toInt(), 0, 100);
  if (server.hasArg("bg")) {
    String bg = server.arg("bg");
    if (bg.length() == 7 && bg[0] == '#') cfg.bg = strtoul(bg.c_str() + 1, nullptr, 16) & 0xFFFFFF;
  }
  if (server.hasArg("lang")) {
    uint8_t nl = constrain(server.arg("lang").toInt(), 0, LANG_N - 1);
    if (nl != cfg.lang) {
      cfg.lang = nl;
      geoClear = true;  // i nomi delle citta' arrivano nella nuova lingua
      wxRefresh = true;
    }
  }
  saveSettings();
  xSemaphoreGive(mtx);
  needDraw = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

// ----- Citta' -----
void handleCityAdd() {
  String city = server.arg("city");
  city.trim();
  String cc = server.arg("country");
  cc.trim();
  cc.toUpperCase();
  if (cc.length() != 2) cc = "";
  if (city.length() == 0 || city.length() > 40) {
    server.send(400, "text/plain", "s_badcity");
    return;
  }
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (nCity >= MAXC) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_maxcity");
    return;
  }
  cities[nCity].name = city;
  cities[nCity].cc = cc;
  cities[nCity].fc = server.arg("fc") != "0";
  wxs[nCity] = Weather();
  nCity++;
  saveCities();
  xSemaphoreGive(mtx);
  wxRefresh = true;
  needDraw = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleCityDel() {
  int i = server.arg("i").toInt();
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i < 0 || i >= nCity) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_nocity");
    return;
  }
  for (int k = i; k < nCity - 1; k++) {
    cities[k] = cities[k + 1];
    wxs[k] = wxs[k + 1];
  }
  nCity--;
  cities[nCity] = CityCfg();
  wxs[nCity] = Weather();
  saveCities();
  xSemaphoreGive(mtx);
  wxRefresh = true;
  needDraw = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

// Porta la citta' scelta in prima posizione (la principale): cambia anche il fuso dell'ora grande
void handleCityFc() {
  int i = server.arg("i").toInt();
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i < 0 || i >= nCity) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_nocity");
    return;
  }
  cities[i].fc = server.arg("on") == "1";
  saveCities();
  xSemaphoreGive(mtx);
  needDraw = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleCityMain() {
  int i = server.arg("i").toInt();
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i <= 0 || i >= nCity) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_nocity");
    return;
  }
  std::swap(cities[0], cities[i]);
  std::swap(wxs[0], wxs[i]);
  saveCities();
  xSemaphoreGive(mtx);
  wxRefresh = true;
  needDraw = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

// ----- Messaggi -----
void handleMsgAdd() {
  String text = server.arg("text");
  text.trim();
  if (text.length() == 0 || text.length() > 160) {
    server.send(400, "text/plain", "s_msglen");
    return;
  }
  String col = server.arg("color");
  uint32_t rgb = 0xFFD23C;
  if (col.length() == 7 && col[0] == '#') rgb = (uint32_t)strtoul(col.c_str() + 1, nullptr, 16);
  int size = server.arg("size").toInt() == 1 ? 1 : 2;
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (nMsg >= MAXM) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_maxmsg");
    return;
  }
  msgs[nMsg].text = text;
  msgs[nMsg].rgb = rgb;
  msgs[nMsg].size = (uint8_t)size;
  foldMsg(msgs[nMsg]);
  if (msgs[nMsg].disp.length() == 0) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_noprint");
    return;
  }
  nMsg++;
  saveMsgs();
  xSemaphoreGive(mtx);
  server.send(200, "application/json", "{\"ok\":true}");
}

static void imgFile(uint32_t id, char *fn, size_t n) { snprintf(fn, n, "/m%u.bin", (unsigned)id); }

void handleMsgDel() {
  int i = server.arg("i").toInt();
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i < 0 || i >= nMsg) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_nomsg");
    return;
  }
  if (msgs[i].iw) {
    char fn[24];
    imgFile(msgs[i].id, fn, sizeof(fn));
    LittleFS.remove(fn);
  }
  for (int k = i; k < nMsg - 1; k++) msgs[k] = msgs[k + 1];
  nMsg--;
  msgs[nMsg] = MsgCfg();
  saveMsgs();
  xSemaphoreGive(mtx);
  server.send(200, "application/json", "{\"ok\":true}");
}

// Caricamento immagine: i byte (tutti i fotogrammi in fila, RGB565 little endian) arrivano a pezzi in base64
static int b64v(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+' || c == '-') return 62;
  if (c == '/' || c == '_') return 63;
  return -1;
}
static int upW = 0, upN = 0, upGot = 0;
static size_t upBytes = 0;
static void upAbort() {
  LittleFS.remove("/up.bin");
  upW = upN = upGot = 0;
  upBytes = 0;
}

void handleMsgImg() {
  int w = server.arg("w").toInt();
  int n = constrain(server.arg("n").toInt(), 1, 64);
  int c = server.arg("c").toInt(), tc = server.arg("t").toInt();
  String d = server.arg("d");
  if (w < 1 || w > IMG_WMAX || w * n > IMG_PXMAX || c < 0 || c >= tc || d.length() < 4) {
    upAbort();
    server.send(400, "text/plain", "s_badimg");
    return;
  }
  int rep = server.hasArg("rep") ? server.arg("rep").toInt() : -1;
  if (nMsg >= MAXM && rep < 0) {
    upAbort();
    server.send(400, "text/plain", "s_maxmsg");
    return;
  }
  const size_t total = (size_t)w * 64 * n;
  if (c == 0) {
    upAbort();
    if (total + 8192 > LittleFS.totalBytes() - LittleFS.usedBytes()) {  // manca posto: si libera quello della sostituzione
      size_t freed = 0;
      if (rep >= 0 && rep < nMsg && msgs[rep].iw) freed = (size_t)msgs[rep].iw * 64 * msgs[rep].nf;
      if (total + 8192 > LittleFS.totalBytes() - LittleFS.usedBytes() + freed) {
        server.send(400, "text/plain", "s_imgfull");
        return;
      }
    }
    upW = w;
    upN = n;
    upGot = 0;
    upBytes = 0;
  }
  if (c != upGot || w != upW || n != upN) {
    upAbort();
    server.send(400, "text/plain", "s_badimg");
    return;
  }
  File fl = LittleFS.open("/up.bin", c == 0 ? "w" : "a");
  if (!fl) {
    upAbort();
    server.send(500, "text/plain", "s_badimg");
    return;
  }
  uint8_t blk[256];
  int cnt = 0, acc = 0, nb = 0;
  bool bad = false;
  for (unsigned i = 0; i < d.length(); i++) {
    int v = b64v(d[i]);
    if (v < 0) continue;
    acc = ((acc << 6) | v) & 0xFFFF;
    nb += 6;
    if (nb >= 8) {
      nb -= 8;
      blk[cnt++] = (acc >> nb) & 255;
      if (cnt == 256) {
        if (fl.write(blk, cnt) != (size_t)cnt) bad = true;
        upBytes += cnt;
        cnt = 0;
      }
    }
  }
  if (cnt) {
    if (fl.write(blk, cnt) != (size_t)cnt) bad = true;
    upBytes += cnt;
  }
  fl.close();
  if (bad || upBytes > total) {
    upAbort();
    server.send(400, "text/plain", "s_badimg");
    return;
  }
  upGot++;
  if (upGot < tc) {
    server.send(200, "application/json", "{\"ok\":true}");
    return;
  }
  if (upBytes != total) {  // ultimo pezzo: devono esserci tutti i byte
    upAbort();
    server.send(400, "text/plain", "s_badimg");
    return;
  }
  uint32_t id = prefs.getUInt("iid", 0) + 1;
  char fn[24];
  imgFile(id, fn, sizeof(fn));
  upW = upN = upGot = 0;
  if (!LittleFS.rename("/up.bin", fn)) {
    LittleFS.remove("/up.bin");
    server.send(500, "text/plain", "s_badimg");
    return;
  }
  prefs.putUInt("iid", id);
  xSemaphoreTake(mtx, portMAX_DELAY);
  bool replace = rep >= 0 && rep < nMsg;
  if (!replace && nMsg >= MAXM) {
    xSemaphoreGive(mtx);
    LittleFS.remove(fn);
    server.send(400, "text/plain", "s_maxmsg");
    return;
  }
  int k = replace ? rep : nMsg;
  if (replace && msgs[k].iw) {
    char ofn[24];
    imgFile(msgs[k].id, ofn, sizeof(ofn));
    LittleFS.remove(ofn);
  }
  String txt = server.arg("txt");
  txt.trim();
  String col = server.arg("col");
  msgs[k].text = txt.length() ? txt : String("[img]");
  msgs[k].disp = "[img]";
  if (col.length() == 7 && col[0] == '#') msgs[k].rgb = (uint32_t)strtoul(col.c_str() + 1, nullptr, 16);
  msgs[k].size = server.arg("sz").toInt() == 1 ? 1 : 2;
  msgs[k].iw = w;
  msgs[k].nf = n;
  msgs[k].fd = constrain(server.arg("fd").toInt() ? server.arg("fd").toInt() : 100, 30, 5000);
  msgs[k].fix = server.arg("fix").toInt() ? 1 : 0;
  msgs[k].sec = constrain(server.arg("sec").toInt() ? server.arg("sec").toInt() : 6, 1, 120);
  msgs[k].id = id;
  if (!replace) nMsg++;
  saveMsgs();
  xSemaphoreGive(mtx);
  server.send(200, "application/json", "{\"ok\":true}");
}

// un fotogramma dell'immagine (RGB565, little endian) per l'anteprima e le miniature nella pagina
void handleMsgRaw() {
  int i = server.arg("i").toInt(), f = server.arg("f").toInt();
  MsgCfg m;
  xSemaphoreTake(mtx, portMAX_DELAY);
  bool ok = i >= 0 && i < nMsg && msgs[i].iw && f >= 0 && f < msgs[i].nf;
  if (ok) m = msgs[i];
  xSemaphoreGive(mtx);
  if (!ok) {
    server.send(400, "text/plain", "s_nomsg");
    return;
  }
  size_t fs = (size_t)m.iw * 64;
  uint8_t *b = (uint8_t *)malloc(fs);
  if (!b) {
    server.send(503, "text/plain", "memoria");
    return;
  }
  char fn[24];
  imgFile(m.id, fn, sizeof(fn));
  File fl = LittleFS.open(fn, "r");
  bool rd = fl && fl.seek((size_t)f * fs) && fl.read(b, fs) == fs;
  if (fl) fl.close();
  if (rd) server.sendRaw(200, "application/octet-stream", (const char *)b, fs);
  else server.send(404, "text/plain", "s_nomsg");
  free(b);
}

// modifica dei tempi di un'immagine gia' caricata
void handleMsgImgSet() {
  int i = server.arg("i").toInt();
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i < 0 || i >= nMsg || !msgs[i].iw) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_nomsg");
    return;
  }
  msgs[i].fd = constrain(server.arg("fd").toInt(), 30, 5000);
  msgs[i].fix = server.arg("fix").toInt() ? 1 : 0;
  msgs[i].sec = constrain(server.arg("sec").toInt(), 1, 120);
  saveMsgs();
  xSemaphoreGive(mtx);
  server.send(200, "application/json", "{\"ok\":true}");
}

// modifica di un messaggio esistente (testo, colore, dimensione); un'immagine diventa testo
void handleMsgEdit() {
  int i = server.arg("i").toInt();
  String text = server.arg("text");
  text.trim();
  if (text.length() == 0 || text.length() > 160) {
    server.send(400, "text/plain", "s_msglen");
    return;
  }
  String col = server.arg("color");
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i < 0 || i >= nMsg) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_nomsg");
    return;
  }
  MsgCfg n = msgs[i];
  n.text = text;
  if (col.length() == 7 && col[0] == '#') n.rgb = (uint32_t)strtoul(col.c_str() + 1, nullptr, 16);
  n.size = server.arg("size").toInt() == 1 ? 1 : 2;
  foldMsg(n);
  if (n.disp.length() == 0) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_noprint");
    return;
  }
  if (n.iw) {
    char fn[24];
    imgFile(n.id, fn, sizeof(fn));
    LittleFS.remove(fn);
    n.iw = 0;
    n.id = 0;
    n.nf = 1;
  }
  msgs[i] = n;
  saveMsgs();
  xSemaphoreGive(mtx);
  server.send(200, "application/json", "{\"ok\":true}");
}

// ===================== Cambio WiFi dal web =====================
// La scansione parte in background: la pagina richiama finche' "scanning" e' true
void handleWifiScan() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED) {
    WiFi.scanNetworks(true);
    server.send(200, "application/json", "{\"scanning\":true}");
    return;
  }
  if (n == WIFI_SCAN_RUNNING) {
    server.send(200, "application/json", "{\"scanning\":true}");
    return;
  }
  JsonDocument d;
  d["scanning"] = false;
  JsonArray a = d["nets"].to<JsonArray>();
  std::vector<String> seen;
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) continue;
    bool dup = false;
    for (size_t k = 0; k < seen.size(); k++)
      if (seen[k] == s) dup = true;
    if (dup) continue;
    seen.push_back(s);
    JsonObject o = a.add<JsonObject>();
    o["ssid"] = s;
    o["rssi"] = WiFi.RSSI(i);
    o["open"] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
  }
  WiFi.scanDelete();
  String out;
  serializeJson(d, out);
  server.send(200, "application/json", out);
}

void handleWifiConnect() {
  String ssid = server.arg("ssid"), pass = server.arg("pass");
  if (ssid.length() == 0 || ssid.length() > 32) {
    server.send(400, "text/plain", "s_ssid");
    return;
  }
  if (pass.length() > 63 || (pass.length() > 0 && pass.length() < 8)) {
    server.send(400, "text/plain", "s_wpass");
    return;
  }
  if (wifiState == 1) {
    server.send(409, "text/plain", "s_busy");
    return;
  }
  wifiJob.ssid = ssid;
  wifiJob.pass = pass;
  wifiJob.pending = true;
  wifiState = 1;
  wifiMsg = "";
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleWifiState() {
  JsonDocument d;
  d["state"] = (int)wifiState;
  d["msg"] = wifiMsg;
  d["ssid"] = WiFi.SSID();
  d["ip"] = WiFi.localIP().toString();
  String out;
  serializeJson(d, out);
  server.send(200, "application/json", out);
}

// Eseguita dal loop dopo aver risposto alla pagina. Se la nuova rete non risponde
// entro 15 secondi, rimette quella precedente.
void processWifiJob() {
  if (!wifiJob.pending) return;
  wifiJob.pending = false;
  String oldSsid = WiFi.SSID(), oldPass = WiFi.psk();
  String l1 = wifiJob.ssid.substring(0, 10), l2 = wifiJob.ssid.length() > 10 ? wifiJob.ssid.substring(10, 20) : String("");
  showLines("WIFI", "-> ", l1.c_str(), l2.c_str());
  WiFi.begin(wifiJob.ssid.c_str(), wifiJob.pass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(200);
  if (WiFi.status() == WL_CONNECTED) {
    WiFi.setAutoReconnect(true);
    WiFi.setSleep(false);
    MDNS.end();
    if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
    wifiMsg = "Collegato a " + wifiJob.ssid;
    wifiState = 2;
    wxRefresh = true;
    marquee("Config: http://" + WiFi.localIP().toString() + " o http://" HOSTNAME ".local", RGB(0, 220, 255), 12);
  } else {
    WiFi.disconnect();
    if (oldSsid.length() > 0) {
      WiFi.begin(oldSsid.c_str(), oldPass.c_str());
      uint32_t t1 = millis();
      while (WiFi.status() != WL_CONNECTED && millis() - t1 < 10000) delay(200);
    }
    wifiMsg = "w_fail|" + wifiJob.ssid;
    wifiState = 3;
  }
  wifiJob.pass = "";
  lastClockMs = millis();
  needDraw = true;
}

// ===================== Consumi in diretta (dati da Home Assistant) =====================
static bool pwFresh() { return pwMs != 0 && millis() - pwMs < 90000UL; }

static bool easterMonday(int y, int m, int d) {  // lunedi' dell'Angelo (calcolo di Meeus)
  int a = y % 19, b = y / 100, c = y % 100, dd = b / 4, e = b % 4, f = (b + 8) / 25, gg = (b - f + 1) / 3;
  int h = (19 * a + b - dd - gg + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7, mm = (a + 11 * h + 22 * l) / 451;
  int em = (h + l - 7 * mm + 114) / 31, ed = (h + l - 7 * mm + 114) % 31 + 1;  // Pasqua
  struct tm t = {};
  t.tm_year = y - 1900; t.tm_mon = em - 1; t.tm_mday = ed + 1; t.tm_hour = 12;
  mktime(&t);
  return t.tm_mon + 1 == m && t.tm_mday == d;
}
// limite del contatore in kW: 3,3 di giorno; 6 dalle 23:30 alle 7:00, la domenica e i festivi
static float powerLimitKw(const struct tm &t) {
  int m = t.tm_mon + 1, d = t.tm_mday;
  bool hol = t.tm_wday == 0 || (m == 1 && (d == 1 || d == 6)) || (m == 4 && d == 25) || (m == 5 && d == 1) || (m == 6 && d == 2) ||
             (m == 8 && d == 15) || (m == 11 && d == 1) || (m == 12 && (d == 8 || d == 25 || d == 26)) || easterMonday(t.tm_year + 1900, m, d);
  int mins = t.tm_hour * 60 + t.tm_min;
  return (hol || mins >= 23 * 60 + 30 || mins < 7 * 60) ? pwLimNight : pwLimDay;
}
static float curLimitKw() {
  struct tm t;
  if (!getLocal(t)) { time_t n = time(nullptr); localtime_r(&n, &t); }
  return powerLimitKw(t);
}
static bool powerAlert() { return pwFresh() && (pwW / 1000.0f) > 0.85f * curLimitKw(); }
static bool pwOver() { return pwFresh() && (pwW / 1000.0f) > curLimitKw(); }  // oltre il limite del contatore
static bool pwPin = false;      // pagina consumi bloccata per 1 minuto dopo il superamento del limite
static uint32_t pwPinEnd = 0;   // quando si e' sbloccata l'ultima volta
static uint32_t lerpC(uint32_t a, uint32_t b, float t) {  // con segno: i canali scendono e salgono
  int ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255;
  int br = (b >> 16) & 255, bg = (b >> 8) & 255, bb = b & 255;
  int r = ar + (int)((br - ar) * t), gg = ag + (int)((bg - ag) * t), bl = ab + (int)((bb - ab) * t);
  return ((uint32_t)r << 16) | ((uint32_t)gg << 8) | (uint32_t)bl;
}
static uint16_t c565(uint32_t c) { return RGB((c >> 16) & 255, (c >> 8) & 255, c & 255); }
static uint32_t dim16(uint32_t c) { return ((((c >> 16) & 255) * 16 / 100) << 16) | ((((c >> 8) & 255) * 16 / 100) << 8) | ((c & 255) * 16 / 100); }
static const uint8_t DIG57[10][7] = {  // cifre 5x7, un byte per riga (bit 4 = colonna sinistra)
  {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F},
  {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}, {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
  {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},
  {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}};
static void bigDigit(int d, int x, int y, uint16_t c) {  // cifra 5x7 ingrandita 2x (10x14)
  for (int r = 0; r < 7; r++)
    for (int k = 0; k < 5; k++)
      if (DIG57[d][r] & (1 << (4 - k))) g->fillRect(x + k * 2, y + r * 2, 2, 2, c);
}
static void smallText(const char *s, int x, int y, uint16_t c) {
  g->setTextSize(1);
  g->setTextWrap(false);
  g->setTextColor(c);
  g->setCursor(x, y);
  g->print(s);
}
// Pagina consumi: kW grandi, barra a segmenti (verde, ambra, rosso), kWh di oggi e limite in vigore
static void paintPower() {
  float kw = pwW / 1000.0f, lim = curLimitKw();
  float lf = lim > 0 ? kw / lim : 0, f = lf < 0 ? 0 : lf > 1 ? 1 : lf;
  bool inv = pwOver() && ((millis() / 300) & 1);  // oltre il limite: cornice rossa e cifre bianche/colorate alternate, sfondo nero
  g->fillScreen(0);  // sfondo sempre nero: il testo resta nitido; lampeggiano cornice e colore delle cifre
  if (inv) g->drawRect(0, 0, PANEL_W, PANEL_H, RGB(255, 0, 0));  // cornice rossa piena, ben visibile anche da lontano
  uint16_t lc = inv ? RGB(255, 255, 255) : c565(lf < 0.60f ? 0x3DDC84 : lf < 0.85f ? 0xFFB020 : 0xFF463C);
  int v = (int)(kw * 100.0f + 0.5f); if (v > 999) v = 999; if (v < 0) v = 0;
  bigDigit(v / 100, 1, 2, lc);
  g->fillRect(12, 14, 2, 2, lc);
  bigDigit((v / 10) % 10, 16, 2, lc);
  bigDigit(v % 10, 28, 2, lc);
  uint16_t grey = inv ? RGB(255, 255, 255) : RGB(140, 140, 140);
  smallText("kWh", 44, 2, grey);
  char b[12];
  snprintf(b, sizeof(b), "%.1f", pwKwh);
  smallText(b, 40, 11, inv ? RGB(255, 255, 255) : RGB(0, 205, 255));
  const int N = 30, lit = (int)(f * N + 0.5f);
  for (int i = 0; i < N; i++) {
    float t = (float)i / (N - 1);
    uint32_t c = t < 0.6f ? lerpC(0x3CDC78, 0xFFB020, t / 0.6f) : lerpC(0xFFB020, 0xFF463C, (t - 0.6f) / 0.4f);
    if (i >= lit) c = dim16(c);
    uint16_t sc = c565(c);
    if (inv) sc = i >= lit ? RGB(0, 0, 0) : RGB(255, 255, 255);
    g->fillRect(2 + i * 2, 19, 2, 5, sc);
  }
  snprintf(b, sizeof(b), "%.1fkW", lim);
  smallText(b, 62 - 6 * (int)strlen(b) + 1, 25, grey);
  // onda in movimento in basso a sinistra: righe tratteggiate dell'ampiezza, riga centrale grigia e sinusoide (piu alta con piu consumo)
  static float ampS = 1.0f;
  ampS += ((1.0f + 2.0f * f) - ampS) * 0.08f;
  float ph = floorf(millis() / 120.0f);
  uint16_t dash = inv ? RGB(255, 0, 0) : RGB(120, 70, 20), mid = RGB(70, 70, 70);
  for (int x = 2; x <= 30; x++) {
    if ((x & 1) == 0) { g->drawPixel(x, 25, dash); g->drawPixel(x, 31, dash); }
    g->drawPixel(x, 28, mid);
  }
  for (int x = 2; x <= 30; x++) g->drawPixel(x, (int)lroundf(28 - ampS * sinf(6.2831853f * (x - ph) / 12.0f)), lc);
}
// Messaggio scritto da Home Assistant: una volta sola, in giallo
static String haText() { String t = haMsg; return t; }
static uint32_t haDuration() { return (uint32_t)(PANEL_W + (uint32_t)haText().length() * 6u) * 1000u / msgPps() + 400; }
static void paintHaMsg(uint32_t el) {
  g->fillScreen(0);
  int x = PANEL_W - (int)(el * msgPps() / 1000u);
  g->setTextSize(1);
  g->setTextWrap(false);
  g->setTextColor(RGB(255, 210, 60));
  g->setCursor(x, (PANEL_H - 8) / 2);
  g->print(haText());
}

// ===================== Alexa (emulazione lampade Philips Hue, come WLED) =====================
// Alexa cerca "ponti Hue" con SSDP e poi usa la API Hue su HTTP. Due lampade dimmerabili:
//  1) il pannello (acceso/spento + luminosita'), 2) lo stile dell'orologio (la luminosita' 0-100% sceglie lo stile).
String alexaN1 = "Orologio Tetris", alexaN2 = "Stile Tetris";
#define HUE_USER "tetrishue"
static String hueMac() { String m = WiFi.macAddress(); m.replace(":", ""); m.toLowerCase(); return m; }
static String hueIp() { return WiFi.localIP().toString(); }
static int hueBri(int n) { return n == 1 ? constrain((int)cfg.brightness, 1, 254) : constrain((int)(cfg.clkStyle * 254 / (CLK_STYLES - 1)), 1, 254); }
static String hueState(int n) {
  bool on = n == 1 ? !panelOff : true;
  return String("{\"on\":") + (on ? "true" : "false") + ",\"bri\":" + hueBri(n) + ",\"alert\":\"none\",\"mode\":\"homeautomation\",\"reachable\":true}";
}
static String hueLight(int n) {
  return "{\"state\":" + hueState(n) + ",\"type\":\"Dimmable light\",\"name\":\"" + (n == 1 ? alexaN1 : alexaN2) +
         "\",\"modelid\":\"LWB010\",\"manufacturername\":\"Philips\",\"productname\":\"Hue white lamp\",\"uniqueid\":\"00:17:88:02:00:" +
         hueMac().substring(0, 2) + ":" + hueMac().substring(2, 4) + ":0" + n + "-0b\",\"swversion\":\"1.46.13_r26312\"}";
}
static String hueConfig() {
  String m = hueMac();
  return "{\"name\":\"Philips hue\",\"datastoreversion\":\"72\",\"swversion\":\"1962339040\",\"apiversion\":\"1.46.0\",\"mac\":\"" + WiFi.macAddress() +
         "\",\"bridgeid\":\"" + m + "\",\"factorynew\":false,\"modelid\":\"BSB002\",\"ipaddress\":\"" + hueIp() + "\"}";
}
static void hueApply(int n, JsonDocument &d) {
  if (n == 1) {
    if (d["on"].is<bool>()) panelOff = !d["on"].as<bool>();
    if (d["bri"].is<int>()) { cfg.brightness = constrain(d["bri"].as<int>(), 5, 255); cfg.autoBright = false; saveSettings(); }
  } else if (d["bri"].is<int>()) {
    cfg.clkStyle = constrain((d["bri"].as<int>() * (CLK_STYLES - 1) + 127) / 254, 0, CLK_STYLES - 1);
    needDraw = true;
    saveSettings();
  }
}
static void hueTask(void *) {  // risponde alle ricerche SSDP di Alexa (UDP multicast 239.255.255.250:1900)
  WiFiUDP udp;
  bool up = false;
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) { up = false; vTaskDelay(2000 / portTICK_PERIOD_MS); continue; }
    if (!up) up = udp.beginMulticast(IPAddress(239, 255, 255, 250), 1900);
    int n = up ? udp.parsePacket() : 0;
    if (n > 0) {
      char buf[400];
      int k = udp.read(buf, sizeof(buf) - 1);
      if (k < 0) k = 0;
      buf[k] = 0;
      if (strstr(buf, "M-SEARCH") && (strstr(buf, "ssdp:all") || strstr(buf, "upnp:rootdevice") || strstr(buf, "device:basic:1"))) {
        String r = "HTTP/1.1 200 OK\r\nEXT:\r\nCACHE-CONTROL: max-age=100\r\nLOCATION: http://" + hueIp() +
                   ":80/description.xml\r\nSERVER: FreeRTOS/7.4.2, UPnP/1.0, IpBridge/1.46.0\r\nhue-bridgeid: " + hueMac() +
                   "\r\nST: urn:schemas-upnp-org:device:basic:1\r\nUSN: uuid:2f402f80-da50-11e1-9b23-" + hueMac() + "::upnp:rootdevice\r\n\r\n";
        udp.beginPacket(udp.remoteIP(), udp.remotePort());
        udp.write((const uint8_t *)r.c_str(), r.length());
        udp.endPacket();
      }
    } else vTaskDelay(20 / portTICK_PERIOD_MS);
  }
}
static void setupHue() {
  server.on("/description.xml", HTTP_GET, []() {
    String m = hueMac();
    server.send(200, "text/xml", "<?xml version=\"1.0\"?><root xmlns=\"urn:schemas-upnp-org:device-1-0\"><specVersion><major>1</major><minor>0</minor></specVersion><URLBase>http://" +
                                     hueIp() + ":80/</URLBase><device><deviceType>urn:schemas-upnp-org:device:Basic:1</deviceType><friendlyName>Philips hue (" + hueIp() +
                                     ")</friendlyName><manufacturer>Royal Philips Electronics</manufacturer><manufacturerURL>http://www.philips.com</manufacturerURL><modelDescription>Philips hue Personal Wireless Lighting</modelDescription><modelName>Philips hue bridge 2012</modelName><modelNumber>929000226503</modelNumber><modelURL>http://www.meethue.com</modelURL><serialNumber>" +
                                     m + "</serialNumber><UDN>uuid:2f402f80-da50-11e1-9b23-" + m + "</UDN></device></root>");
  });
  server.on("/api", HTTP_POST, []() { server.send(200, "application/json", "[{\"success\":{\"username\":\"" HUE_USER "\"}}]"); });
  server.on("/api/config", HTTP_GET, []() { server.send(200, "application/json", hueConfig()); });
  server.onPrefix("/api/" HUE_USER, HTTP_GET, []() {
    String p = server.path().substring(strlen("/api/" HUE_USER));  // "", "/lights", "/lights/1", "/config"...
    if (p == "/lights") server.send(200, "application/json", "{\"1\":" + hueLight(1) + ",\"2\":" + hueLight(2) + "}");
    else if (p == "/lights/1" || p == "/lights/2") server.send(200, "application/json", hueLight(p.endsWith("1") ? 1 : 2));
    else if (p == "/config") server.send(200, "application/json", hueConfig());
    else if (p == "" || p == "/") server.send(200, "application/json", "{\"lights\":{\"1\":" + hueLight(1) + ",\"2\":" + hueLight(2) + "},\"groups\":{},\"config\":" + hueConfig() + ",\"schedules\":{},\"scenes\":{},\"rules\":{},\"sensors\":{},\"resourcelinks\":{}}");
    else server.send(200, "application/json", "{}");
  });
  server.onPrefix("/api/" HUE_USER, HTTP_PUT, []() {
    String p = server.path();  // /api/tetrishue/lights/N/state
    int i = p.indexOf("/lights/");
    int n = i >= 0 ? p.substring(i + 8).toInt() : 0;
    if (n < 1 || n > 2) { server.send(200, "application/json", "[]"); return; }
    JsonDocument d;
    deserializeJson(d, server.rawBody());
    hueApply(n, d);
    String o = "[";
    bool first = true;
    for (JsonPair kv : d.as<JsonObject>()) {
      if (!first) o += ",";
      first = false;
      String v; serializeJson(kv.value(), v);
      o += String("{\"success\":{\"/lights/") + n + "/state/" + kv.key().c_str() + "\":" + v + "}}";
    }
    server.send(200, "application/json", o + "]");
  });
  server.on("/api/ha/alexa", HTTP_GET, []() { server.send(200, "application/json", "{\"n1\":\"" + alexaN1 + "\",\"n2\":\"" + alexaN2 + "\"}"); });
  server.on("/api/ha/alexa", HTTP_POST, []() {  // n1, n2 = nomi dei dispositivi per Alexa
    String a = server.arg("n1"), b = server.arg("n2");
    a.trim(); b.trim();
    if (a.length() && a.length() < 40) alexaN1 = a;
    if (b.length() && b.length() < 40) alexaN2 = b;
    Preferences hp; hp.begin("tcha", false); hp.putString("n1", alexaN1); hp.putString("n2", alexaN2); hp.end();
    server.send(200, "application/json", "{\"ok\":true}");
  });
  xTaskCreate(hueTask, "hue", 4096, nullptr, 1, nullptr);
}

void setupWeb() {
  server.on("/", HTTP_GET, []() { server.sendGz(INDEX_GZ, INDEX_GZ_LEN); });
  // ----- Home Assistant -----
  setupHue();
  server.on("/ha", HTTP_GET, []() { server.send(200, "text/html; charset=utf-8", HA_PAGE); });
  server.on("/api/ha/limits", HTTP_GET, []() {
    server.send(200, "application/json", "{\"day\":" + String(pwLimDay, 2) + ",\"night\":" + String(pwLimNight, 2) + ",\"sec\":" + String(pwSecNorm) + ",\"seca\":" + String(pwSecAlert) + "}");
  });
  server.on("/api/ha/limits", HTTP_POST, []() {  // day=kW di giorno, night=kW di notte/domenica/festivi
    if (server.hasArg("day")) pwLimDay = constrain(server.arg("day").toFloat(), 0.5f, 30.0f);
    if (server.hasArg("night")) pwLimNight = constrain(server.arg("night").toFloat(), 0.5f, 30.0f);
    if (server.hasArg("sec")) pwSecNorm = constrain(server.arg("sec").toInt(), 3, 120);
    if (server.hasArg("seca")) pwSecAlert = constrain(server.arg("seca").toInt(), 3, 120);
    Preferences hp; hp.begin("tcha", false); hp.putFloat("ld", pwLimDay); hp.putFloat("ln", pwLimNight); hp.putUShort("sc", pwSecNorm); hp.putUShort("sa", pwSecAlert); hp.end();
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/ha/power", HTTP_POST, []() {  // w=watt, kwh=energia di oggi
    if (server.hasArg("w")) pwW = server.arg("w").toFloat();
    if (server.hasArg("kwh")) pwKwh = server.arg("kwh").toFloat();
    pwMs = millis() ? millis() : 1;
    server.send(200, "text/plain", "ok");
  });
  server.on("/api/ha/cmd", HTTP_POST, []() {  // on=0/1, br=5..255, style=n, msg=testo
    if (server.hasArg("on")) panelOff = server.arg("on") == "0";
    bool save = false;
    if (server.hasArg("br")) { cfg.brightness = constrain(server.arg("br").toInt(), 5, 255); cfg.autoBright = false; save = true; }
    if (server.hasArg("style")) { cfg.clkStyle = constrain(server.arg("style").toInt(), 0, CLK_STYLES - 1); needDraw = true; save = true; }
    if (save) saveSettings();
    if (server.hasArg("msg")) {
      String m = server.arg("msg"); m.trim();
      if (m.length() > 0 && m.length() < 160) {
        char out[200];
        asciiFold(m.c_str(), out, sizeof(out));  // il font del pannello e' solo ASCII
        haMsg = out; haMsgNew = true;
      }
    }
    server.send(200, "text/plain", "ok");
  });
  server.on("/api/ha/state", HTTP_GET, []() {
    JsonDocument d;
    d["on"] = !panelOff; d["br"] = cfg.brightness; d["style"] = cfg.clkStyle; d["styles"] = CLK_STYLES;
    d["w"] = (int)pwW; d["kwh"] = pwKwh; d["limit"] = curLimitKw(); d["fresh"] = pwFresh();
    d["ram"] = ESP.getFreeHeap(); d["fw"] = FW_VER; d["rst"] = (int)esp_reset_reason(); d["minheap"] = ESP.getMinFreeHeap(); d["up"] = millis() / 1000;
    String o; serializeJson(d, o);
    server.send(200, "application/json", o);
  });
  server.on("/api/wifi/scan", HTTP_GET, handleWifiScan);
  server.on("/api/wifi/connect", HTTP_POST, handleWifiConnect);
  server.on("/api/wifi/state", HTTP_GET, handleWifiState);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/upd/check", HTTP_POST, []() {
    updCheckNow = true;
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/upd/go", HTTP_POST, []() {
    if (!updNew.length() || updBusy) { server.send(409, "text/plain", "Nessun aggiornamento da installare"); return; }
    updGo = true;
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/config", HTTP_POST, handleConfig);
  server.on("/api/city/add", HTTP_POST, handleCityAdd);
  server.on("/api/city/del", HTTP_POST, handleCityDel);
  server.on("/api/city/main", HTTP_POST, handleCityMain);
  server.on("/api/city/fc", HTTP_POST, handleCityFc);
  server.on("/api/reboot", HTTP_POST, []() {
    server.send(200, "application/json", "{\"ok\":true}");
    delay(400);  // il tempo di far arrivare la risposta al browser
    ESP.restart();
  });
  server.on("/api/msg/add", HTTP_POST, handleMsgAdd);
  server.on("/api/msg/del", HTTP_POST, handleMsgDel);
  server.on("/api/msg/img", HTTP_POST, handleMsgImg);
  server.on("/api/msg/edit", HTTP_POST, handleMsgEdit);
  server.on("/api/msg/imgset", HTTP_POST, handleMsgImgSet);
  server.on("/api/msg/raw", HTTP_GET, handleMsgRaw);
  server.on("/api/frames", HTTP_GET, handleFrames);
  server.on("/live", HTTP_GET, []() { server.sendGz(LIVE_GZ, LIVE_GZ_LEN); });
  server.on("/api/refresh", HTTP_POST, []() {
    wxRefresh = true;
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/replay", HTTP_POST, []() {
    replayFlag = true;
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/wifi-reset", HTTP_POST, []() {
    server.send(200, "application/json", "{\"ok\":true}");
    delay(300);
    WiFiManager wm;
    wm.resetSettings();
    ESP.restart();
  });
  server.onNotFound([]() { server.send(404, "text/plain", "Non trovato"); });
  server.begin();
}

// ===================== Setup / loop =====================
void setupDisplay() {
  HUB75_I2S_CFG::i2s_pins pins = {PIN_R1, PIN_G1, PIN_B1, PIN_R2, PIN_G2, PIN_B2, PIN_A,
                                  PIN_B,  PIN_C,  PIN_D,  PIN_E,  PIN_LAT, PIN_OE, PIN_CLK};
  HUB75_I2S_CFG mxconfig(PANEL_W, PANEL_H, 1, pins);
  mxconfig.double_buff = true;
  // Se i colori sono strani o compaiono disturbi, prova una di queste opzioni:
  // mxconfig.clkphase = false;
  // mxconfig.driver = HUB75_I2S_CFG::FM6124;
  display = new MatrixPanel_I2S_DMA(mxconfig);
  display->begin();
  g = display;
  display->setBrightness8(cfg.brightness);
  display->clearScreen();
  flip();
}

static void netWatchTask(void *);
void setup() {
  Serial.begin(9600);
  Serial.printf("Avvio v" FW_VER ", causa reset %d, RAM libera %u\n", (int)esp_reset_reason(), (unsigned)ESP.getFreeHeap());
  mtx = xSemaphoreCreateMutex();
  setenv("TZ", DEFAULT_TZ, 1);
  tzset();
  if (!LittleFS.begin(true)) Serial.println("LittleFS: errore");
  LittleFS.remove("/up.bin");
  loadSettings();
  { Preferences hp; hp.begin("tcha", true); pwLimDay = hp.getFloat("ld", 3.3f); pwLimNight = hp.getFloat("ln", 6.0f); pwSecNorm = hp.getUShort("sc", 8); pwSecAlert = hp.getUShort("sa", 20); alexaN1 = hp.getString("n1", alexaN1); alexaN2 = hp.getString("n2", alexaN2); hp.end(); }
  initColors();
  setupDisplay();
  showLines("Avvio...");

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);  // sceglie l'access point col segnale migliore, non il primo trovato
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  WiFiManager wm;
  // Scelta della lingua nel portale: un menu a tendina che riempie un campo nascosto
  static char langHtml[700];
  {
    static const char *NAMES[LANG_N] = {"Italiano", "English", "Espa&ntilde;ol", "Fran&ccedil;ais", "Deutsch"};
    String h = "<br/><label for='lsel'>Lingua / Language / Idioma / Langue / Sprache</label>"
               "<select id='lsel' onchange=\"document.getElementById('lang').value=this.value\">";
    for (int i = 0; i < LANG_N; i++) {
      h += "<option value='" + String(LANG_CODE[i]) + "'" + (i == cfg.lang ? " selected" : "") + ">" + NAMES[i] + "</option>";
    }
    h += "</select>";
    strlcpy(langHtml, h.c_str(), sizeof(langHtml));
  }
  WiFiManagerParameter langSelect(langHtml);
  WiFiManagerParameter langField("lang", "", LANG_CODE[cfg.lang], 2, "type='hidden'", WFM_NO_LABEL);
  wm.addParameter(&langSelect);
  wm.addParameter(&langField);
  wm.setConnectTimeout(20);
  wm.setAPCallback([](WiFiManager *) { showLines("SETUP WIFI", "WiFi:", AP_NAME, "192.168.4.1"); });
  if (!wm.autoConnect(AP_NAME)) {
    ESP.restart();
  }
  WiFi.setAutoReconnect(true);
  {
    // lingua scelta nel portale (se e' stato mostrato); altrimenti resta quella salvata
    String l = langField.getValue();
    for (int i = 0; i < LANG_N; i++)
      if (l == LANG_CODE[i] && (i != cfg.lang || !langKnown)) {
        cfg.lang = i;
        prefs.putUChar("lang", cfg.lang);
        langKnown = true;
      }
  }

  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
  setupWeb();

  WiFi.setSleep(false);  // subito: il risparmio energetico fa perdere pacchetti con alcuni router
  // Prima l'ora da internet con la sola connessione al router, poi si accende l'hotspot
  Serial.printf("[WiFi] ip=%s gw=%s dns=%s ch=%d\n", WiFi.localIP().toString().c_str(),
                WiFi.gatewayIP().toString().c_str(), WiFi.dnsIP().toString().c_str(), WiFi.channel());
  configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  showLines("WiFi OK", "NTP", "...");
  for (int i = 0; i < 40 && time(nullptr) < 1700000000; i++) delay(250);
  Serial.printf("[NTP] time=%ld\n", (long)time(nullptr));
  applyAp();

  WiFi.setSleep(false);  // niente risparmio energetico: la pagina web risponde molto piu' in fretta
  xTaskCreatePinnedToCore(weatherTask, "weather", 12288, nullptr, 1, nullptr, 0);
  xTaskCreate(netWatchTask, "netwatch", 4096, nullptr, 1, nullptr);

  String ip = WiFi.localIP().toString();
  marquee("Config: http://" + ip + " o http://" HOSTNAME ".local", RGB(0, 220, 255), 12);
  lastClockMs = millis();
}

// Hotspot di sicurezza: rete TetrisClock sempre disponibile (192.168.4.1), anche senza router
void applyAp() {
  if (cfg.apOn) {
    if (WiFi.getMode() != WIFI_AP_STA) WiFi.mode(WIFI_AP_STA);
    // stesso canale del router: cosi' la connessione al router non viene interrotta
    int ch = WiFi.status() == WL_CONNECTED ? WiFi.channel() : 1;
    WiFi.softAP(AP_NAME, AP_PASS, ch);
    Serial.printf("[AP] %s ch=%d sta=%d\n", AP_NAME, ch, (int)WiFi.status());
  } else {
    WiFi.softAPdisconnect(true);
    if (WiFi.getMode() != WIFI_STA) WiFi.mode(WIFI_STA);
  }
}

// Controllo di rete: ogni 30 s prova il DNS e il router. Se nessuno dei due risponde (collegamento "connesso" ma morto),
// dopo 1,5 minuti riconnette il Wi-Fi e dopo 4 minuti riavvia la scheda. Se risponde il router ma non internet, non fa nulla.
static void garpCb(void *) {
  if (netif_default) etharp_gratuitous(netif_default);
}
static void netWatchTask(void *) {
  int dead = 0;
  uint32_t lastRejoin = 0;
  vTaskDelay(120000 / portTICK_PERIOD_MS);  // lascia finire l'avvio
  for (;;) {
    vTaskDelay(15000 / portTICK_PERIOD_MS);
    if (WiFi.status() != WL_CONNECTED || WiFi.getMode() == WIFI_AP) { dead = 0; continue; }  // ci pensa maintainWifi
    tcpip_callback(garpCb, nullptr);  // annuncia l'indirizzo al router/AP: evita che si "dimentichino" la scheda e che Home Assistant non la raggiunga piu'
    // dati da Home Assistant arrivati in passato ma fermi da oltre 3 minuti, mentre la rete in uscita funziona: ci si riassocia al router
    if (pwMs != 0 && millis() - pwMs > 180000UL && millis() - lastRejoin > 600000UL) {
      lastRejoin = millis();
      Serial.println("[NET] niente da Home Assistant: nuova associazione al Wi-Fi");
      WiFi.disconnect();
      delay(300);
      WiFi.reconnect();
      continue;
    }
    IPAddress ip;
    bool dnsOk = WiFi.hostByName("pool.ntp.org", ip) == 1;
    bool gwOk = true;
    if (!dnsOk) {  // router: una risposta (anche "rifiutato") arriva subito, il silenzio dura fino al timeout
      WiFiClient c;
      uint32_t t0 = millis();
      bool conn = c.connect(WiFi.gatewayIP(), 80, 1500);
      gwOk = conn || millis() - t0 < 1000;
      c.stop();
    }
    if (dnsOk || gwOk) { dead = 0; continue; }
    dead++;
    Serial.printf("[NET] nessuna risposta (%d)\n", dead);
    if (dead == 3) { WiFi.disconnect(); delay(200); WiFi.reconnect(); }
    if (dead >= 8) ESP.restart();
  }
}

void maintainWifi(uint32_t now) {
  static uint32_t last = 0, downSince = 0;
  if (WiFi.status() == WL_CONNECTED) {
    if (downSince && !cfg.apOn) apDirty = true;  // la rete e' tornata: l'hotspot di emergenza si spegne
    downSince = 0;
    return;
  }
  if (!downSince) downSince = now ? now : 1;
  // rete di casa assente da oltre un minuto: si accende l'hotspot di emergenza (non salvato)
  if (now - downSince > 60000 && WiFi.getMode() != WIFI_AP_STA) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(AP_NAME, AP_PASS, 1);
  }
  if (now - last < 30000) return;
  last = now;
  WiFi.reconnect();
}

// ===================== Pagine e scorrimento =====================
// Elenco delle pagine in questo momento: ora, meteo della principale, altre citta', messaggi
int buildPages(Page *pg) {
  int n = 0;
  bool ok[MAXC], fc[MAXC];
  xSemaphoreTake(mtx, portMAX_DELAY);
  int nc = nCity, nm = nMsg;
  for (int i = 0; i < nc; i++) {
    ok[i] = wxs[i].valid && wxs[i].haveOffset;
    fc[i] = ok[i] && wxs[i].haveFc && cities[i].fc;
  }
  xSemaphoreGive(mtx);
  pg[n++] = Page{PG_TIME, 0};
  if (pwFresh()) pg[n++] = Page{PG_POWER, 0};
  if (nc > 0 && ok[0]) pg[n++] = Page{PG_WX, 0};
  if (nc > 0 && fc[0]) pg[n++] = Page{PG_FC, 0};
  for (int i = 1; i < nc; i++) {
    if (ok[i]) pg[n++] = Page{PG_CITY, i};
    if (fc[i]) pg[n++] = Page{PG_FC, i};
  }
  for (int i = 0; i < nm; i++) pg[n++] = Page{PG_MSG, i};
  return n;
}

int findPage(const Page *pg, int n, const Page &p) {
  for (int k = 0; k < n; k++)
    if (pg[k].t == p.t && pg[k].i == p.i) return k;
  return -1;
}

bool pageDone(const Page &p, uint32_t now) {
  uint32_t el = now - pageSince;
  switch (p.t) {
    case PG_TIME: return !engine.animating(tickNow) && el >= cfg.timeSecs * 1000UL;
    case PG_WX: return el >= cfg.wxSecs * 1000UL;
    case PG_CITY: return el >= cfg.citySecs * 1000UL;
    case PG_FC: return el >= (cfg.wxSecs < 8 ? 8 : cfg.wxSecs) * 1000UL;
    case PG_MSG: return el >= msgDurationMs(p.i);
    case PG_POWER:
      if (pwPin) {
        if (el < 60000UL) return false;  // oltre il limite: pagina ferma per 1 minuto
        pwPin = false;
        pwPinEnd = now;
        return true;
      }
      return el >= (powerAlert() ? pwSecAlert : pwSecNorm) * 1000UL;
    case PG_HAM: return el >= haDurMs;
  }
  return false;
}

// Mette le cifre gia' composte (senza animazione), per quando l'ora rientra scorrendo
void snapDigits(const struct tm &tmv) {
  int d[4];
  computeDigits(tmv, d);
  engine.reset();
  engine.seed(esp_random());
  for (int i = 0; i < 4; i++) {
    engine.setDigit(i, d[i], tickNow, 0);
    engine.slot[i].old.clear();
    engine.slot[i].anim = false;
  }
}

// Disegna una pagina su "g" (pannello o canvas). el = ms dall'inizio della pagina
void paintPage(const Page &p, uint32_t now, uint32_t el, const struct tm &tmv) {
  Weather w;
  switch (p.t) {
    case PG_TIME:
      paintTime(((now / 500) & 1) == 0, tmv.tm_hour >= 12);
      break;
    case PG_WX:
      if (getWx(p.i, w)) paintWeather(w, now);
      else g->fillScreen(0);
      break;
    case PG_CITY:
      if (getWx(p.i, w)) paintCity(w, now);
      else g->fillScreen(0);
      break;
    case PG_FC:
      if (getWx(p.i, w)) paintForecast(w, now);
      else g->fillScreen(0);
      break;
    case PG_MSG:
      paintMsg(p.i, el);
      break;
    case PG_POWER:
      paintPower();
      break;
    case PG_HAM:
      paintHaMsg(el);
      break;
  }
}

// Il contenuto scorre verso sinistra: A esce a sinistra, B entra da destra
void loop() {
  {
    static uint32_t lastLog = 0;
    if (millis() - lastLog > 30000) {
      lastLog = millis();
      Serial.printf("RAM libera %u (minima %u, blocco %u) wifi=%d\n", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(),
                    (unsigned)ESP.getMaxAllocHeap(), (int)WiFi.status());
    }
  }
  if (apDirty) {
    apDirty = false;
    applyAp();
  }
  processWifiJob();
  uint32_t now = millis();
  maintainWifi(now);
  updateBrightness(now);
  advanceTicks(now);
  if ((icA.buf || icB.buf) && now - imgLast > 1500) imgFree();  // niente immagini sullo schermo: si libera la memoria
  if (liveRing && (int32_t)(now - liveUntil) > 10000) {         // nessuno guarda /live da un po'
    uint16_t *r = liveRing;
    liveRing = nullptr;
    free(r);
  }
  g = &cvA;

  struct tm tmv;
  if (!getLocal(tmv)) {
    static uint32_t l = 0, r = 0;
    if (now - l > 1000) {
      l = now;
      showLines("NTP", "Sync...");
    }
    if (now - r > 8000) {  // riprova: riconnette il WiFi se serve e richiede l'ora
      r = now;
      Serial.printf("[NTP] attesa: wifi=%d ip=%s dns=%s\n", (int)WiFi.status(), WiFi.localIP().toString().c_str(),
                    WiFi.dnsIP().toString().c_str());
      IPAddress nip;
      int dr = WiFi.hostByName("pool.ntp.org", nip);
      Serial.printf("[DNS] pool.ntp.org r=%d ip=%s rssi=%d gw=%s\n", dr, nip.toString().c_str(), WiFi.RSSI(),
                    WiFi.gatewayIP().toString().c_str());
      if (WiFi.status() != WL_CONNECTED) WiFi.reconnect();
      // dopo un po' si provano anche gli indirizzi IP dei server (se il DNS non risponde)
      if (now > 30000) configTime(0, 0, "162.159.200.1", "216.239.35.0", "pool.ntp.org");
      else configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
    }
    delay(5);
    return;
  }

  Page pg[3 + 2 * MAXC + MAXM];
  int np = buildPages(pg);

  if (replayFlag) {
    replayFlag = false;
    tr.on = false;
    cur = Page{PG_TIME, 0};
    pageSince = now;
    forceIntro = true;
  }

  // la pagina corrente e' stata rimossa: si torna all'ora
  if (!tr.on && cur.t != PG_HAM && findPage(pg, np, cur) < 0) {
    cur = Page{PG_TIME, 0};
    pageSince = now;
    snapDigits(tmv);
    needDraw = true;
  }

  static uint32_t alertAt = 0;
  if (pwPin && !tr.on && (cur.t != PG_POWER || !pwFresh())) { pwPin = false; pwPinEnd = now; }  // sbloccata: dati scaduti o pagina cambiata
  if (!tr.on && haMsgNew) {  // messaggio da Home Assistant: si mostra subito
    haMsgNew = false;
    if (!panelOff && haMsg.length() > 0) {
      haDurMs = haDuration();
      tr.on = true; tr.from = cur; tr.to = Page{PG_HAM, 0}; tr.start = now;
    }
  } else if (!tr.on && cur.t != PG_HAM && !pwPin && pwOver() && (pwPinEnd == 0 || now - pwPinEnd > 60000UL) && findPage(pg, np, Page{PG_POWER, 0}) >= 0) {
    pwPin = true;  // limite superato: la pagina consumi si ferma 1 minuto e lampeggia
    alertAt = now;
    if (cur.t == PG_POWER) pageSince = now;
    else { tr.on = true; tr.from = cur; tr.to = Page{PG_POWER, 0}; tr.start = now; }
  } else if (!tr.on && cur.t != PG_POWER && cur.t != PG_HAM && !pwOver() && powerAlert() && now - alertAt > 60000UL && findPage(pg, np, Page{PG_POWER, 0}) >= 0) {
    alertAt = now;  // consumi vicini al limite: la pagina salta davanti alle altre
    tr.on = true; tr.from = cur; tr.to = Page{PG_POWER, 0}; tr.start = now;
  }

  if (!tr.on && (np > 1 || cur.t == PG_HAM) && pageDone(cur, now)) {
    int ix = findPage(pg, np, cur);
    Page nx = ix < 0 ? pg[0] : pg[(ix + 1) % np];
    if (nx.t == PG_TIME) snapDigits(tmv);
    tr.on = true;
    tr.from = cur;
    tr.to = nx;
    tr.start = now;
  }

  if (tr.on) {
    float p = (float)(now - tr.start) / (float)trMs();
    if (p > 1.0f) p = 1.0f;
    float e = p < 0.5f ? 2 * p * p : 1 - 2 * (1 - p) * (1 - p);
    g = &cvA;
    paintPage(tr.from, now, now - pageSince, tmv);
    g = &cvB;
    paintPage(tr.to, now, 0, tmv);
    g = &cvA;
    presentFrame(cvA.getBuffer(), cvB.getBuffer(), (int)lroundf(e * PANEL_W));
    if (p >= 1.0f) {
      cur = tr.to;
      pageSince = now;
      tr.on = false;
      needDraw = true;
    }
    delay(1);
    return;
  }

  if (cur.t == PG_TIME) {
    int d[4];
    computeDigits(tmv, d);
    if (forceIntro) {
      forceIntro = false;
      engine.reset();
      engine.seed(esp_random());
      for (int i = 0; i < 4; i++) engine.setDigit(i, d[i], tickNow, i * 4);  // le cifre arrivano una dopo l'altra
      needDraw = true;
    } else {
      for (int i = 0; i < 4; i++) engine.setDigit(i, d[i], tickNow, 0);  // cambia solo cio' che e' cambiato
    }
    bool animating = engine.animating(tickNow);

    static uint32_t lastDrawTick = 0xFFFFFFFFu;
    static bool wasAnim = false, lastColon = false;
    bool colon = ((now / 500) & 1) == 0;
    bool tickChanged = tickNow != lastDrawTick;
    static int lastSec = -1;
    static uint32_t lastFast = 0;
    bool fast = cfg.clkStyle == 8 && now - lastFast >= 60;  // stile 8: animazione dei blocchi
    if (fast) lastFast = now;
    bool secChanged = (cfg.clkStyle > 0 && tmv.tm_sec != lastSec) || fast;  // stili alternativi: si ridisegna ogni secondo
    lastSec = tmv.tm_sec;
    if (needDraw || secChanged || colon != lastColon || (cfg.clkStyle == 0 && (animating || wasAnim) && tickChanged)) {
      paintTime(colon, tmv.tm_hour >= 12);
      presentFrame(cvA.getBuffer());
      lastDrawTick = tickNow;
      lastColon = colon;
      needDraw = false;
    }
    wasAnim = animating;
  } else {
    static uint32_t lastDraw = 0;
    if (now - lastDraw >= (cur.t == PG_MSG ? 16u : 33u)) {
      lastDraw = now;
      paintPage(cur, now, now - pageSince, tmv);
      presentFrame(cvA.getBuffer());
    }
  }
  delay(1);
}
