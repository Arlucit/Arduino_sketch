// Copyright (c) 2026 BancoLab. Licenza PolyForm Noncommercial 1.0.0 (file LICENSE); uso commerciale: vedi COMMERCIAL.md
// Orologio meteo Tetris per B.K. Light 32x32 (Action ACT1026) - ESP32 WROOM, Bluetooth.
// Scheda "ESP32 Dev Module", Partition Scheme "Huge APP". Librerie: WiFiManager, ArduinoJson.
// Protocollo BLE da github.com/Pupariaa/Bk-Light-AppBypass (licenza MIT, (c) 2025 Puparia).
#include <Arduino.h>
#include <WiFiUdp.h>
#include <esp_coexist.h>
#include <esp_wifi.h>
#include <WiFi.h>
#include <esp_system.h>
#include <WiFiUdp.h>
#include <WiFiManager.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <FFat.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Update.h>
#include <ArduinoJson.h>
#include <BLEDevice.h>
#include <esp_bt.h>
#include <time.h>
#include <ctype.h>
#include <vector>
#include "TetrisEngine.h"
#include "pages.h"
#include "HaPage.h"
#include "TextUtil.h"
#include "FastServer.h"
#include "WebUI.h"
#include "LiveUI.h"

#define DEFAULT_TZ "CET-1CEST,M3.5.0,M10.5.0/3"
#define AP_NAME "OrologioBK"
#define HOSTNAME "bkclock"
#define FW_VER "1.7.26"
#define AP_PASS "orologiobk"
#define WEATHER_REFRESH_MS 600000UL
#define MAXC 6
#define MAXM 6
#define LANG_N 5

volatile uint32_t netActivity = 0;
void traffic() { netActivity = millis(); }
// Orologio del pannello: il pannello mostra l'ora da solo e continua anche se l'ESP32 si spegne
uint8_t pcMode = 0;   // 0 = normale (Tetris e meteo), 1 = sempre orologio del pannello, 2 = solo in una fascia oraria
uint8_t pcStyle = 7;  // stile dell'orologio del pannello
uint8_t pcFrom = 22, pcTo = 7;
volatile bool pcActive = false;
void applyAp();

// ===================== Tipi (tutti prima della prima funzione) =====================
struct Settings {
  bool fahrenheit = false;
  bool h12 = false;
  uint8_t brightness = 150;
  bool autoBright = false;
  uint16_t timeSecs = 20;  // secondi pagina ora
  uint16_t wxSecs = 8;     // secondi pagina meteo della citta' principale
  uint16_t citySecs = 8;   // secondi di ogni altra citta'
  uint8_t clkFont = 0;     // carattere delle cifre degli stili digitali: 0 standard, 1 sottile, 2 grassetto, 3 corsivo
  bool clkCust = false;    // colori scelti dall'utente per gli stili alternativi
  uint32_t clkC[3] = {0xFFFFFF, 0x32D0FF, 0xFF5A5A};
  uint8_t clkStyle = 0;    // stile dell'orologio: 0 Tetris, 1..6 digitali e analogici
  bool fcOn = true;        // false: previsioni disattivate
  uint16_t fcSecs = 8;     // secondi pagina previsioni dei 4 giorni (0 = non mostrarla)
  uint8_t speed = 6;       // caduta blocchi: 1 lenta ... 10 velocissima
  uint8_t trSpeed = 5;     // scorrimento tra pagine: 1 lento ... 10 veloce
  uint8_t msgSpeed = 5;    // scorrimento messaggi: 1 lento ... 10 veloce
  bool nightOn = false;    // luminosita' a orari (giorno/notte)
  uint16_t nightStart = 22 * 60;  // inizio notte, minuti dalla mezzanotte
  uint16_t nightEnd = 7 * 60;     // fine notte
  uint8_t nightBr = 15;           // luminosita' di notte
  uint8_t lang = 0;               // 0 it, 1 en, 2 es, 3 fr, 4 de
  bool apOn = false;              // hotspot di sicurezza (spento di default)
  uint32_t bg = 0;                // colore di sfondo (nero di default)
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
  uint32_t id = 0;   // numero del file immagine
  uint16_t iw = 0;   // larghezza immagine (0 = messaggio di testo)
  uint16_t *img = nullptr;  // immagine RGB565, iw x 32 x nf fotogrammi consecutivi
  uint8_t nf = 1;           // numero fotogrammi (GIF animata se > 1)
  uint16_t fd = 100;        // ms per fotogramma
  uint8_t fix = 0;          // 1 = ferma al centro (non scorre)
  uint16_t sec = 6;         // secondi di permanenza se ferma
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
  int8_t fcMax[4] = {0, 0, 0, 0};   // previsioni dei 4 giorni dopo oggi
  int8_t fcMin[4] = {0, 0, 0, 0};
  uint8_t fcCode[4] = {0, 0, 0, 0};
  uint8_t fcWd[4] = {0, 0, 0, 0};   // giorno della settimana (0 = domenica)
};

struct GeoEnt {
  String key;
  float lat = 0, lon = 0;
  char name[48] = "";
  char cc[4] = "";
  bool bad = false;
};

enum PType { PG_TIME, PG_WX, PG_CITY, PG_MSG, PG_FC, PG_POWER };
struct Page {
  PType t;
  int i;
};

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
Canvas screen, cvA, cvB;  // schermo e le due pagine durante lo scorrimento
FastServer server;
volatile uint32_t loopBeat = 0;
volatile bool setDirty = false, citDirty = false, msgDirty = false;  // salvataggi NVS rimandati al loop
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

Page cur = {PG_TIME, 0};
uint32_t pageSince = 0;
volatile uint32_t sentFrames = 0;  // fotogrammi confermati dal pannello: le onde avanzano di un passo fisso per ognuno, cosi' lo scorrimento e' regolare
Trans tr = {false, {PG_TIME, 0}, {PG_TIME, 0}, 0};

WifiJob wifiJob;
volatile int wifiState = 0;  // 0 nessuna richiesta, 1 in corso, 2 collegato, 3 fallito
String wifiMsg = "";

tet::Engine engine;
uint32_t tickNow = 0, tickAcc = 0, lastClockMs = 0;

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
#define MAXP 4  // al massimo 4 pannelli collegati insieme
int layCols = 1, layRows = 1;
bool layJoin = false;       // false: ogni pannello clona la stessa schermata; true: i pannelli formano un unico schermo
int pCols = 1, pRows = 1;   // disposizione usata per disegnare (1x1 se i pannelli sono clonati)
void *allocBig(size_t n) {
  void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
  return p ? p : malloc(n);
}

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
    if (msgs[i].iw) { o["w"] = msgs[i].iw; o["i"] = msgs[i].id; o["n"] = msgs[i].nf; o["d"] = msgs[i].fd; o["x"] = msgs[i].fix; o["u"] = msgs[i].sec; }
  }
  String out;
  serializeJson(d, out);
  prefs.putString("msgs", out);
}

void loadSettings() {
  prefs.begin("clock", false);
  FFat.begin(true);
  cfg.fahrenheit = prefs.getBool("f", false);
  cfg.h12 = prefs.getBool("h12", false);
  cfg.brightness = prefs.getUChar("br", 150);
  pcMode = constrain((int)prefs.getUChar("pcm", 0), 0, 2);
  pcStyle = constrain((int)prefs.getUChar("pcs", 7), 1, 30);
  pcFrom = constrain((int)prefs.getUChar("pcf", 22), 0, 23);
  pcTo = constrain((int)prefs.getUChar("pct", 7), 0, 23);
  cfg.autoBright = false;
  cfg.apOn = prefs.getBool("ap2", false);
  cfg.timeSecs = prefs.getUShort("tsec", 20);
  cfg.wxSecs = prefs.getUShort("wsec", 8);
  cfg.citySecs = prefs.getUShort("csec", 8);
  cfg.fcSecs = prefs.getUShort("fsec", 8);
  cfg.fcOn = prefs.getUChar("fco", 1) != 0;
  cfg.clkStyle = constrain((int)prefs.getUChar("cst", 0), 0, CLK_STYLES - 1);
  cfg.clkFont = constrain((int)prefs.getUChar("cfn", 0), 0, CLK_FONTS - 1);
  cfg.clkCust = prefs.getBool("ccu", false);
  cfg.clkC[0] = prefs.getUInt("cc1", 0xFFFFFF) & 0xFFFFFF;
  cfg.clkC[1] = prefs.getUInt("cc2", 0x32D0FF) & 0xFFFFFF;
  cfg.clkC[2] = prefs.getUInt("cc3", 0xFF5A5A) & 0xFFFFFF;
  cfg.speed = constrain(prefs.getUChar("spd", 6), 1, 10);
  cfg.trSpeed = constrain(prefs.getUChar("trspd", 5), 1, 10);
  cfg.msgSpeed = constrain(prefs.getUChar("mspd", 5), 1, 10);
  cfg.nightOn = prefs.getBool("non", false);
  cfg.nightStart = constrain(prefs.getUShort("nst", 22 * 60), 0, 1439);
  cfg.nightEnd = constrain(prefs.getUShort("nen", 7 * 60), 0, 1439);
  cfg.nightBr = constrain(prefs.getUChar("nbr", 15), 1, 255);
  cfg.bg = prefs.getUInt("bg", 0) & 0xFFFFFF;
  cfg.bgBr = constrain((int)prefs.getUChar("bgb", 100), 0, 100);
  layCols = constrain((int)prefs.getUChar("cols", 1), 1, 4);
  layRows = constrain((int)prefs.getUChar("rows", 1), 1, 2);
  if (layRows > layCols || layCols * layRows > MAXP) layCols = layRows = 1;
  layJoin = prefs.getUChar("join", 0) != 0;
  pCols = layJoin ? layCols : 1;
  pRows = layJoin ? layRows : 1;
  langKnown = prefs.isKey("lang");
  cfg.lang = constrain(prefs.getUChar("lang", 0), 0, LANG_N - 1);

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
        int iw = o["w"] | 0;
        if (iw > 0 && iw <= 160) {
          char fn[24];
          snprintf(fn, sizeof(fn), "/m%u.bin", (unsigned)(o["i"] | 0));
          File f = FFat.open(fn, "r");
          int nf = constrain((int)(o["n"] | 1), 1, 64);
          size_t tot = (size_t)iw * 64 * nf;
          if (f && f.size() == tot) {
            uint16_t *buf = (uint16_t *)allocBig(tot);
            if (buf && f.read((uint8_t *)buf, tot) == tot) {
              msgs[nMsg].nf = nf;
              msgs[nMsg].fd = constrain((int)(o["d"] | 100), 30, 5000);
              msgs[nMsg].fix = (o["x"] | 0) ? 1 : 0;
              msgs[nMsg].sec = constrain((int)(o["u"] | 6), 1, 120);
              msgs[nMsg].iw = iw;
              msgs[nMsg].id = o["i"] | 0;
              msgs[nMsg].img = buf;
              msgs[nMsg].disp = "[img]";
              nMsg++;
            } else if (buf) free(buf);
          }
          if (f) f.close();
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
  prefs.putUShort("fsec", cfg.fcSecs);
  prefs.putUChar("fco", cfg.fcOn ? 1 : 0);
  prefs.putUChar("cst", cfg.clkStyle);
  prefs.putUChar("cfn", cfg.clkFont);
  prefs.putBool("ccu", cfg.clkCust);
  prefs.putUInt("cc1", cfg.clkC[0]);
  prefs.putUInt("cc2", cfg.clkC[1]);
  prefs.putUInt("cc3", cfg.clkC[2]);
  prefs.putUChar("spd", cfg.speed);
  prefs.putUChar("trspd", cfg.trSpeed);
  prefs.putUChar("mspd", cfg.msgSpeed);
  prefs.putBool("non", cfg.nightOn);
  prefs.putUShort("nst", cfg.nightStart);
  prefs.putUShort("nen", cfg.nightEnd);
  prefs.putUChar("nbr", cfg.nightBr);
  prefs.putUInt("bg", cfg.bg);
  prefs.putUChar("bgb", cfg.bgBr);
  prefs.putUChar("lang", cfg.lang);
}

// ===================== Meteo (task su core 0) =====================
bool httpsGet(const String &url, String &body) {
  // HTTP semplice: con Bluetooth e Wi-Fi insieme la memoria per HTTPS non basta con margine
  WiFiClient client;
  traffic();
  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(8000);
  if (!http.begin(client, url)) return false;
  int code = http.GET();
  if (code == HTTP_CODE_OK) body = http.getString();
  http.end();
  traffic();
  return code == HTTP_CODE_OK;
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
    String url = "http://geocoding-api.open-meteo.com/v1/search?name=" + urlEncode(city) +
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
           "http://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,relative_humidity_2m,weather_code,is_day"
           "&daily=weather_code,temperature_2m_max,temperature_2m_min,relative_humidity_2m_mean"
           "&forecast_days=5&timezone=auto",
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
    w.haveFc = dd["time"].size() >= 5 && dd["temperature_2m_max"].size() >= 5 && dd["temperature_2m_min"].size() >= 5 && dd["weather_code"].size() >= 5;
    if (w.haveFc)
      for (int k = 0; k < 4; k++) {  // si salta il giorno 0 (oggi): e' gia' nella pagina del meteo
        w.fcMax[k] = (int8_t)lroundf(dd["temperature_2m_max"][k + 1] | 0.0f);
        w.fcMin[k] = (int8_t)lroundf(dd["temperature_2m_min"][k + 1] | 0.0f);
        w.fcCode[k] = (uint8_t)(dd["weather_code"][k + 1] | 0);
        int yy = 2000, mm = 1, d2 = 1;
        sscanf(dd["time"][k + 1] | "", "%d-%d-%d", &yy, &mm, &d2);
        static const int T[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};  // giorno della settimana dalla data
        int y2 = mm < 3 ? yy - 1 : yy;
        w.fcWd[k] = (uint8_t)((y2 + y2 / 4 - y2 / 100 + y2 / 400 + T[constrain(mm, 1, 12) - 1] + d2) % 7);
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

// ---- Aggiornamento automatico: la scheda controlla da sola se c'e' una versione nuova e la scarica ----
#define UPD_BASE "https://bancolab70.github.io/ESP32_sketch/bk-light-weather-clock/web/"
String updNew = "";  // versione disponibile ("" = nessuna)
String updBin = "";  // percorso del file del programma, relativo a UPD_BASE
String updState = "";
volatile int updPct = -1;
volatile bool updCheckNow = true, updBusy = false;

static int verNum(const String &v) {
  int a = 0, b = 0, c = 0;
  sscanf(v.c_str(), "%d.%d.%d", &a, &b, &c);
  return a * 10000 + b * 100 + c;
}

static void updCheck() {
  updState = "Controllo in corso...";
  WiFiClientSecure c;
  c.setInsecure();
  c.setHandshakeTimeout(10);  // evita che il controllo resti appeso per sempre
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
  if (ESP.getFreeHeap() < 70000) { updState = "Memoria insufficiente, riprova tra poco"; updPct = -1; updBusy = false; return; }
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

void updTask(void *) {
  uint32_t last = 0;
  for (;;) {
    vTaskDelay(2000 / portTICK_PERIOD_MS);
    if (WiFi.status() != WL_CONNECTED) continue;
    if (millis() > 60000 && (updCheckNow || millis() - last > 6UL * 3600 * 1000)) {
      updCheckNow = false;
      last = millis();
      if (ESP.getFreeHeap() > 70000) updCheck();
      else updState = "Poca memoria: per controllare riavvia la scheda";
    }
  }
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

// ---------- Bluetooth ----------
static BLEUUID SVC_W("0000fa02-0000-1000-8000-00805f9b34fb");
static BLEUUID CH_N("0000fa03-0000-1000-8000-00805f9b34fb");
struct Panel {
  BLEClient *client = nullptr;
  BLERemoteCharacteristic *wr = nullptr;
  BLEAdvertisedDevice *found = nullptr;
  volatile int ack = 0;
  String name = "";
  String saved = "";  // indirizzo scelto; vuoto = (solo pannello 1) il primo "LED_BLE_..."
  uint32_t nextTry = 0;
  // invio in parallelo (solo con piu' pannelli)
  uint8_t *fb = nullptr;      // PNG pronto
  uint32_t *tile = nullptr;   // 32x32 da inviare
  volatile bool pending = false;
  volatile bool ready = false;   // arrivato all'ultimo blocco dell'immagine
  uint32_t pendT = 0;
  uint16_t latH[7] = {0};        // ultimi tempi tra l'invio dell'ultimo blocco e la comparsa (conferma)
  uint8_t latI = 0;
  volatile uint32_t lat = 0;     // valore tipico (mediana), ms
  volatile uint32_t shownAt = 0; // quando ha confermato l'ultima immagine
  uint8_t tileBr = 150;
  uint32_t pendSum = 0, last = 0, lastSend = 0;
  uint8_t lastB = 0;
  BLERemoteCharacteristic *lastWr = nullptr;
  TaskHandle_t task = nullptr;
};
Panel P[MAXP];
int nPan = 1;            // pannelli in uso (colonne x righe)
int vw = PW, vh = PH;    // dimensioni dello schermo grande in pixel
static BigCv big, bigA, bigB;
volatile uint32_t identUntil[MAXP];
volatile bool scanning = false;

static void notifyP(Panel &p, uint8_t *d, size_t n) {
  if (n >= 5 && d[0] == 0x05 && d[2] == 0x02) {
    p.ack = 3;
    static uint32_t lg[MAXP]; int ix = (int)(&p - P);
    if (ix >= 0 && ix < MAXP && millis() - lg[ix] > 4000) { lg[ix] = millis(); Serial.printf("Pannello %d risposta: %02X %02X %02X %02X %02X\n", ix + 1, d[0], d[1], d[2], d[3], d[4]); }
  }
  else if (n >= 8 && d[2] == 0x05) p.ack = 2;
  else if (n >= 11) p.ack = 1;
}
template <int N>
static void onNotifyN(BLERemoteCharacteristic *, uint8_t *d, size_t n, bool) { notifyP(P[N], d, n); }
typedef void (*NotifyFn)(BLERemoteCharacteristic *, uint8_t *, size_t, bool);
static const NotifyFn NOTIFY[MAXP] = {onNotifyN<0>, onNotifyN<1>, onNotifyN<2>, onNotifyN<3>};

bool panOk(int i) { return P[i].client && P[i].client->isConnected() && P[i].wr; }
bool panelOk() {  // almeno un pannello collegato
  for (int i = 0; i < nPan; i++) if (panOk(i)) return true;
  return false;
}
int panelsOk() {
  int n = 0;
  for (int i = 0; i < nPan; i++) if (panOk(i)) n++;
  return n;
}
String panelLabel() {
  String o;
  int n = 0;
  for (int i = 0; i < nPan; i++)
    if (panOk(i)) { if (n++) o += ", "; o += P[i].name; }
  if (nPan > 1 && n) o = String(n) + "/" + String(nPan) + ": " + o;
  return o;
}

// Dispositivi visti durante l'ultima ricerca (per sceglierli dalla pagina web)
struct BleDev { char addr[18]; char name[25]; int rssi; };
#define MAXB 30
BleDev bleList[MAXB];
volatile int bleCount = 0;
volatile bool userScan = false, bleScanReq = false;

static bool wantAddr(int i, const String &addr, const String &name) {
  if (i >= nPan) return false;
  if (P[i].saved.length()) return addr == P[i].saved;
  if (i != 0 || !name.startsWith("LED_BLE_")) return false;
  for (int j = 1; j < nPan; j++) if (P[j].saved == addr) return false;  // e' di un altro posto
  return true;
}
static bool needScan() {
  for (int i = 0; i < nPan; i++)
    if ((i == 0 || P[i].saved.length()) && !panOk(i) && !P[i].found) return true;
  return false;
}

class ScanCb : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice d) override {
    String name = d.getName().c_str();
    String addr = d.getAddress().toString().c_str();
    if (xSemaphoreTake(mtx, pdMS_TO_TICKS(30)) != pdTRUE) return;
    int k = 0;
    while (k < bleCount && addr != bleList[k].addr) k++;
    if (k == MAXB && name.length())  // elenco pieno: chi ha un nome prende il posto di un anonimo
      for (int j = 0; j < MAXB; j++)
        if (!bleList[j].name[0]) {
          k = j;
          strlcpy(bleList[k].addr, addr.c_str(), sizeof(bleList[k].addr));
          Serial.println("BLE: " + addr + "  " + name);
          break;
        }
    if (k == bleCount && bleCount < MAXB) {
      strlcpy(bleList[k].addr, addr.c_str(), sizeof(bleList[k].addr));
      bleList[k].name[0] = 0;
      bleCount = k + 1;
      Serial.println("BLE: " + addr + "  " + name);
    }
    if (k < bleCount) {
      bleList[k].rssi = d.getRSSI();
      if (name.length()) asciiFold(name.c_str(), bleList[k].name, sizeof(bleList[k].name));
    }
    xSemaphoreGive(mtx);
    for (int i = 0; i < nPan; i++)
      if (wantAddr(i, addr, name) && !P[i].found && !(P[i].client && P[i].client->isConnected())) P[i].found = new BLEAdvertisedDevice(d);
    if (!userScan && !needScan()) { BLEDevice::getScan()->stop(); scanning = false; }
  }
};

bool waitAck(Panel &p, int v, uint32_t ms) {
  uint32_t t = millis();
  while (p.ack != v && millis() - t < ms) delay(5);
  return p.ack == v;
}

void scanDone(BLEScanResults) {
  BLEDevice::getScan()->clearResults();
  userScan = false;
  scanning = false;
}

// La ricerca gira in sottofondo: la pagina web resta raggiungibile
bool connectPanel(int i) {
  Panel &p = P[i];
  if (panOk(i)) return true;
  p.wr = nullptr;
  if (scanning) return false;
  if (!p.found) {
    BLEDevice::getScan()->clearResults();
    scanning = true;
    if (!BLEDevice::getScan()->start(4, scanDone, false)) scanning = false;
    return false;
  }
  p.name = p.found->getName().c_str();
  if (!p.name.length()) p.name = p.found->getAddress().toString().c_str();
  Serial.println("Pannello " + String(i + 1) + " trovato: " + p.name);
  if (!p.client) p.client = BLEDevice::createClient();
  bool linked = p.client->connect(p.found);
  delete p.found; p.found = nullptr;
  if (!linked) { Serial.println("Connessione al pannello fallita"); return false; }
  p.client->setMTU(512);
  BLERemoteCharacteristic *nt = nullptr;
  for (auto &s : *p.client->getServices()) {
    for (auto &c : *s.second->getCharacteristics()) {
      if (c.second->getUUID().equals(SVC_W)) p.wr = c.second;
      if (c.second->getUUID().equals(CH_N)) nt = c.second;
    }
  }
  if (!p.wr || !nt) { p.client->disconnect(); p.wr = nullptr; return false; }
  nt->registerForNotify(NOTIFY[i]);
  delay(200);
  uint8_t h1[] = {0x08, 0x00, 0x01, 0x80, 0x0E, 0x06, 0x32, 0x00};
  uint8_t h2[] = {0x04, 0x00, 0x05, 0x80};
  p.ack = 0; p.wr->writeValue(h1, sizeof(h1), false);
  if (!waitAck(p, 1, 5000)) { p.client->disconnect(); p.wr = nullptr; return false; }
  p.ack = 0; p.wr->writeValue(h2, sizeof(h2), false);
  waitAck(p, 2, 2000);  // alcuni pannelli non rispondono
  p.lastWr = nullptr;
  return true;
}

uint8_t curBright = 150;
uint32_t crc32b(const uint8_t *d, size_t n) {
  uint32_t c = 0xFFFFFFFF;
  while (n--) {
    c ^= *d++;
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320 & (0 - (c & 1)));
  }
  return ~c;
}
void be32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
size_t chunk(uint8_t *o, const char *type, const uint8_t *d, size_t n) {
  be32(o, n); memcpy(o + 4, type, 4); memmove(o + 8, d, n);
  be32(o + 8 + n, crc32b(o + 4, n + 4));
  return n + 12;
}
// PNG con deflate "Huffman fisso" + ripetizioni: come i PNG normali, ma senza buffer intermedi
// src = 32x32 pixel 0xRRGGBB (riga dopo riga, passo "stride"); il nero e' lo sfondo
static inline uint8_t rawAt(const uint32_t *src, int stride, uint8_t br, int i) {
  int row = i / 97, col = i % 97;
  if (!col) return 0;
  int px = (col - 1) / 3, ch = (col - 1) % 3;
  uint32_t c = src[row * stride + px];
  if (!c) return ((cfg.bg >> (16 - 8 * ch)) & 255) * cfg.bgBr / 100 * br / 255;  // sfondo: regolazione propria
  return ((c >> (16 - 8 * ch)) & 255) * br / 255;
}
struct BitW {
  uint8_t *p; uint32_t acc; int n;
  void bits(uint32_t v, int k) { acc |= v << n; n += k; while (n >= 8) { *p++ = acc & 255; acc >>= 8; n -= 8; } }
  void code(uint32_t c, int k) { uint32_t r = 0; for (int i = 0; i < k; i++) r |= ((c >> i) & 1) << (k - 1 - i); bits(r, k); }
  void lit(int v) {
    if (v < 144) code(0x30 + v, 8);
    else if (v < 256) code(0x190 + v - 144, 9);
    else if (v < 280) code(v - 256, 7);
    else code(0xC0 + v - 280, 8);
  }
};
size_t makePng(uint8_t *o, const uint32_t *src, int stride, uint8_t br) {
  static const uint16_t LB[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
  static const uint8_t LE[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
  uint8_t *z = o + 8 + 25 + 8;  // composto direttamente al suo posto
  const int RAW = 32 * 97;
  z[0] = 0x78; z[1] = 0x9C;
  BitW w = {z + 2, 0, 0};
  w.bits(1, 1); w.bits(1, 2);  // ultimo blocco, Huffman fisso
  uint32_t a = 1, b = 0;
  int i = 0;
  while (i < RAW) {
    int m = 0;
    if (i >= 3) while (m < 258 && i + m < RAW && rawAt(src, stride, br, i + m) == rawAt(src, stride, br, i + m - 3)) m++;
    int m2 = 0;  // uguale alla riga sopra
    if (i >= 97) while (m2 < 258 && i + m2 < RAW && rawAt(src, stride, br, i + m2) == rawAt(src, stride, br, i + m2 - 97)) m2++;
    bool up = m2 > m;
    if (up) m = m2;
    int adv = 1;
    if (m >= 3) {
      int k = 28; while (LB[k] > m) k--;
      w.lit(257 + k); if (LE[k]) w.bits(m - LB[k], LE[k]);
      if (up) { w.code(13, 5); w.bits(0, 5); }  // distanza 97
      else w.code(2, 5);  // distanza 3
      adv = m;
    } else w.lit(rawAt(src, stride, br, i));
    for (int j = 0; j < adv; j++) { a = (a + rawAt(src, stride, br, i + j)) % 65521; b = (b + a) % 65521; }
    i += adv;
  }
  w.lit(256);
  if (w.n) w.bits(0, 8 - w.n);
  uint8_t *pp = w.p;
  be32(pp, (b << 16) | a); pp += 4;
  size_t zlen = pp - z;
  const uint8_t sig[] = {137, 80, 78, 71, 13, 10, 26, 10};
  const uint8_t ihdr[] = {0, 0, 0, 32, 0, 0, 0, 32, 8, 2, 0, 0, 0};
  memcpy(o, sig, 8);
  size_t n = 8;
  n += chunk(o + n, "IHDR", ihdr, 13);
  n += chunk(o + n, "IDAT", z, zlen);
  n += chunk(o + n, "IEND", ihdr, 0);
  return n;
}
static void latAdd(Panel &p, uint32_t ms) {
  p.latH[p.latI++ % 7] = (uint16_t)min<uint32_t>(ms, 2000);
  uint16_t v[7]; int n = min<int>(p.latI, 7);
  if (p.latI > 200) p.latI -= 98;  // multiplo di 7: resta la posizione
  memcpy(v, p.latH, sizeof(v));
  std::sort(v, v + n);
  p.lat = v[n / 2];
}
// Con piu' pannelli: aspetta che anche gli altri siano arrivati all'ultimo blocco (al massimo 1 s),
// poi chi e' piu' svelto a mostrare l'immagine parte dopo, della differenza misurata
static void waitOthers(Panel &p) {
  p.ready = true;
  uint32_t t0 = millis();
  while (p.pending && millis() - t0 < 1000) {
    bool all = true;
    for (int k = 0; k < nPan; k++) if (P[k].pending && !P[k].ready) all = false;
    if (all) {
      uint32_t mx = p.lat;
      for (int k = 0; k < nPan; k++) if (P[k].pending && P[k].lat > mx) mx = P[k].lat;
      if (mx > p.lat) delay(min<uint32_t>(mx - p.lat, 600));
      break;
    }
    delay(1);
  }
}

bool sendFrame(Panel &p, const uint32_t *src, int stride, uint8_t br) {
  if (!p.wr || !p.client->isConnected()) return false;
  uint8_t *fbuf = p.fb;
  size_t len = makePng(fbuf + 15, src, stride, br), total = len + 15;
  uint32_t crc = crc32b(fbuf + 15, len);
  uint8_t h[15] = {(uint8_t)total, (uint8_t)(total >> 8), 2, 0, 0, (uint8_t)len, (uint8_t)(len >> 8), 0, 0,
                   (uint8_t)crc, (uint8_t)(crc >> 8), (uint8_t)(crc >> 16), (uint8_t)(crc >> 24), 0, 0x65};
  memcpy(fbuf, h, 15);
  size_t step = p.client->getMTU() > 23 ? p.client->getMTU() - 3 : 20;
  p.ack = 0;
  uint32_t tLast = millis();
  for (size_t i = 0; i < total && p.client->isConnected(); i += step) {
    if (i + step >= total) { waitOthers(p); tLast = millis(); }  // l'ultimo blocco fa comparire l'immagine: parte insieme su tutti i pannelli
    p.wr->writeValue(fbuf + i, min(step, total - i), true);
  }
  bool okAck = waitAck(p, 3, 5000);
  if (okAck && nPan > 1) { p.shownAt = millis(); latAdd(p, p.shownAt - tLast); }
  if (!okAck) Serial.println("Pannello: nessuna conferma, mi ricollego");
  if (!okAck) { p.client->disconnect(); p.wr = nullptr; return false; }
  return true;
}

// Mette solo l'ora vera nell'orologio interno del pannello (senza cambiare cio' che mostra)
void sendPanelTime(Panel &p, const struct tm &t) {
  if (!p.wr || !p.client || !p.client->isConnected()) return;
  uint8_t tm8[8] = {0x08, 0x00, 0x01, 0x80, (uint8_t)t.tm_hour, (uint8_t)t.tm_min, (uint8_t)t.tm_sec, 0x00};
  p.ack = 0;
  p.wr->writeValue(tm8, sizeof(tm8), false);
  waitAck(p, 1, 1500);
}

// Mette il pannello in modalita' orologio: prima gli da' l'ora vera, poi sceglie lo stile
// (comandi osservati sull'app originale: ora = 08 00 01 80 hh mm ss 00; orologio = 0B 00 06 01 stile 01 01 aa mm gg sett 00)
void sendClockMode(Panel &p, int style, const struct tm &t) {
  if (!p.wr || !p.client || !p.client->isConnected()) return;
  uint8_t tm8[8] = {0x08, 0x00, 0x01, 0x80, (uint8_t)t.tm_hour, (uint8_t)t.tm_min, (uint8_t)t.tm_sec, 0x00};
  p.ack = 0;
  p.wr->writeValue(tm8, sizeof(tm8), false);
  waitAck(p, 1, 1500);
  uint8_t c[12] = {0x0B, 0x00, 0x06, 0x01, (uint8_t)style, 0x01, 0x01, (uint8_t)(t.tm_year % 100), (uint8_t)(t.tm_mon + 1), (uint8_t)t.tm_mday, (uint8_t)t.tm_wday, 0x00};
  p.wr->writeValue(c, sizeof(c), false);
  delay(250);
}
bool pcWanted(const struct tm &t) {
  if (pcMode == 1) return true;
  if (pcMode != 2) return false;
  int h = t.tm_hour;
  return pcFrom == pcTo ? false : (pcFrom < pcTo ? (h >= pcFrom && h < pcTo) : (h >= pcFrom || h < pcTo));
}

// Con piu' pannelli ognuno ha un suo compito che spedisce l'immagine: i collegamenti lavorano insieme
static void panelTask(void *arg) {
  Panel *p = (Panel *)arg;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    if (!p->pending) continue;
    bool ok = false;
    uint32_t t0 = millis();
    if (p->wr && p->client && p->client->isConnected()) ok = sendFrame(*p, p->tile, 32, p->tileBr);
    { static uint32_t lastLog[MAXP]; int ix = (int)(p - P); if (ix >= 0 && ix < MAXP && millis() - lastLog[ix] > 4000) { lastLog[ix] = millis(); Serial.printf("Pannello %d: invio %s in %u ms (MTU %d)\n", ix + 1, ok ? "ok" : "FALLITO", (unsigned)(millis() - t0), p->client ? (int)p->client->getMTU() : 0); } }
    if (ok) { p->last = p->pendSum; p->lastB = p->tileBr; p->lastWr = p->wr; p->lastSend = millis(); }
    p->pending = false;
    if (ok && nPan == 2 && !P[0].pending && !P[1].pending) {
      static uint32_t lg = 0;
      if (millis() - lg > 2000) { lg = millis(); Serial.printf("Sincronia: scarto %d ms (tempi %u / %u ms)\n", (int)(P[0].shownAt - P[1].shownAt), (unsigned)P[0].lat, (unsigned)P[1].lat); }
    }
  }
}

// ===================== Vista live (pagina /live) =====================
// Ogni 66 ms (solo se qualcuno sta guardando) salva lo schermo in un piccolo archivio circolare
#define LF 6
#define MAXPIX 4096  // massimo di pixel dello schermo grande (4 pannelli)
static uint16_t *liveRing = nullptr;  // LF fotogrammi da MAXPIX pixel, in PSRAM
static int liveW = PW, liveH = PH;
static uint32_t liveSeq = 0;
static uint32_t liveUntil = 0;
static uint32_t liveLast = 0;
static portMUX_TYPE liveMux = portMUX_INITIALIZER_UNLOCKED;

static void liveCapture() {
  uint32_t m = millis();
  if (!liveRing || (int32_t)(liveUntil - m) <= 0 || m - liveLast < 66) return;
  liveLast = m;
  uint32_t bgs = (((cfg.bg >> 16) & 255) * cfg.bgBr / 100) << 16 | (((cfg.bg >> 8) & 255) * cfg.bgBr / 100) << 8 | ((cfg.bg & 255) * cfg.bgBr / 100);
  const int W = vw, H = vh;
  const bool multi = nPan > 1 && big.px;
  portENTER_CRITICAL(&liveMux);
  if (liveW != W || liveH != H) { liveW = W; liveH = H; liveSeq = 0; }  // cambio disposizione: si riparte
  uint16_t *d = liveRing + (size_t)((liveSeq + 1) % LF) * MAXPIX;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      uint32_t c = multi ? big.px[y * W + x] : screen.px[y][x];
      if (!c) c = bgs;
      d[y * W + x] = (uint16_t)(((c >> 19) & 31) << 11 | ((c >> 10) & 63) << 5 | ((c >> 3) & 31));
    }
  liveSeq++;
  portEXIT_CRITICAL(&liveMux);
}

struct TileCv {
  uint32_t *p;
  void rect(int x, int y, int w, int h, uint32_t c) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if ((unsigned)(x + i) < 32 && (unsigned)(y + j) < 32) p[(y + j) * 32 + x + i] = c;
  }
};
static void drawIdent(uint32_t *t, int i) {  // il numero del pannello, per riconoscerlo
  memset(t, 0, 32 * 32 * 4);
  TileCv g{t};
  char s[2] = {(char)('1' + i), 0};
  textT(g, 32, s, 10, 6, 0xFFFFFF, 4);
}
static uint32_t fnv(const uint32_t *p, int n) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

static bool pwOver();
// Invia lo schermo solo se e' cambiato rispetto all'ultimo fotogramma confermato
void flip() {
  liveCapture();
  if (nPan <= 1) {
    Panel &p = P[0];
    if (!panOk(0)) { p.lastWr = nullptr; return; }
    if (millis() - p.lastSend < 50) return;  // pausa minima tra due fotogrammi
    uint32_t sum = crc32b((const uint8_t *)screen.px, sizeof(screen.px));
    // anche se lo schermo non cambia, rispedisce ogni 3 s: cosi' si accorge subito se il pannello e' stato spento/riacceso
    if (p.wr == p.lastWr && curBright == p.lastB && sum == p.last && millis() - p.lastSend < 3000) return;
    if (sendFrame(p, &screen.px[0][0], PW, curBright)) { p.last = sum; p.lastB = curBright; p.lastWr = p.wr; p.lastSend = millis(); sentFrames++; }
    return;
  }
  static uint32_t lastRun = 0;
  if (otaActive) return;
  // icone e onde animate: un fotogramma ogni 0,6 s basta, il resto del tempo la radio e' del Wi-Fi.
  // Ora (pezzi che cadono, puntini), passaggi di pagina, messaggi e consumi oltre il limite restano veloci
  bool calm = !tr.on && (cur.t == PG_WX || cur.t == PG_CITY || cur.t == PG_FC || (cur.t == PG_POWER && !pwOver()));
  if (!big.px || millis() - lastRun < (calm ? (cur.t == PG_POWER ? 400u : 600u) : 30u)) return;
  lastRun = millis();
  // nuovo giro solo quando tutti hanno finito: partono dalla stessa immagine (chi si e' bloccato non ferma gli altri)
  for (int i = 0; i < nPan; i++) if (P[i].pending && panOk(i) && millis() - P[i].pendT < 1500) return;
  bool go[MAXP] = {false};
  for (int i = 0; i < nPan; i++) {
    Panel &p = P[i];
    if (!panOk(i)) { p.lastWr = nullptr; continue; }
    if (p.pending || !p.tile || !p.fb) continue;
    int tx = layJoin ? i % pCols : 0, ty = layJoin ? i / pCols : 0;  // clonati: tutti copiano la stessa schermata
    for (int y = 0; y < 32; y++) memcpy(p.tile + y * 32, big.px + (ty * 32 + y) * vw + tx * 32, 32 * 4);
    if (identUntil[i] && (int32_t)(identUntil[i] - millis()) > 0) drawIdent(p.tile, i);
    uint32_t sum = fnv(p.tile, 1024);
    if (p.wr == p.lastWr && curBright == p.lastB && sum == p.last && millis() - p.lastSend < 8000) continue;
    p.tileBr = curBright;
    p.pendSum = sum;
    p.pendT = millis();
    p.ready = false;
    p.pending = true;
    go[i] = true;
  }
  for (int i = 0; i < nPan; i++) if (go[i]) xTaskNotifyGive(P[i].task);  // tutti segnati prima di partire
}

// ===================== Luminosita' =====================
void updateBrightness() {
  int target = cfg.brightness;
  struct tm lt;
  bool night = false;
  if (cfg.nightOn && getLocal(lt)) {
    int m = lt.tm_hour * 60 + lt.tm_min;
    if (cfg.nightStart == cfg.nightEnd) night = false;
    else if (cfg.nightStart < cfg.nightEnd) night = m >= cfg.nightStart && m < cfg.nightEnd;
    else night = m >= cfg.nightStart || m < cfg.nightEnd;  // fascia a cavallo della mezzanotte
  }
  curBright = night ? cfg.nightBr : target;
}
// ===================== Pagine =====================
// Scritta scorrevole di servizio (indirizzo, avvisi): bloccante
void showScroll(const String &s, uint32_t col) {
  if (!panelOk()) return;
  uint32_t t0 = millis();
  const int K = pRows;
  int total = vw + msgWidth(s.c_str(), 1) * K;
  for (int x = 0; x < total && panelOk(); x = (millis() - t0) * 30 * K / 1000) {
    if (nPan > 1) pageMsgBig(big, s.c_str(), col, 1, x, K);
    else pageMsg(screen, s.c_str(), col, 1, x);
    flip();
    loopBeat = millis();
    delay(10);
  }
}

View viewOf(const Weather &w) {
  float v = cfg.fahrenheit ? w.temp * 9.0f / 5.0f + 32.0f : w.temp;
  return View{w.name, w.temp, (int)lroundf(v), w.hum, w.code, w.isDay};
}

uint32_t msgDurationMs(int i) {
  uint32_t wpx = 0;
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i >= 0 && i < nMsg) {
    if (msgs[i].iw && msgs[i].fix) {
      uint32_t ms = (uint32_t)msgs[i].sec * 1000u;
      xSemaphoreGive(mtx);
      return ms;
    }
    wpx = (msgs[i].iw ? msgs[i].iw : msgWidth(msgs[i].disp.c_str(), msgs[i].size)) * pRows;
  }
  xSemaphoreGive(mtx);
  return wpx ? (uint32_t)(vw + wpx) * 1000u / msgPps() + 400 : 0;
}

void paintTime(Canvas &g, bool colon, const struct tm &t) {
  if (cfg.clkStyle > 0) {
    uint32_t pal[3];
    if (cfg.clkCust) for (int i = 0; i < 3; i++) pal[i] = cfg.clkC[i];
    else clkDefaults(cfg.clkStyle, pal);
    paintClock(g, cfg.clkStyle, colon, cfg.h12, t, constrain((int)cfg.lang, 0, LANG_N - 1), cfg.clkFont, pal);
    return;
  }
  g.clear();
  engine.render(tickNow, SLOT_X, [&](int x, int y, int k) { g.put(x, y, PIECE_RGB[k]); });
  char day[12];
  int lg = constrain((int)cfg.lang, 0, LANG_N - 1);
  snprintf(day, sizeof(day), "%s %d", DAYN[lg][t.tm_wday], t.tm_mday);
  clockExtras(g, colon, cfg.h12 && t.tm_hour >= 12, day, MONN[lg][t.tm_mon]);
}


// ===================== Consumi in diretta (dati da Home Assistant) =====================
String haMsg;
volatile bool haMsgNew = false;
volatile float pwW = 0, pwKwh = 0;       // potenza istantanea (W) e energia di oggi (kWh)
volatile uint32_t pwMs = 0;              // quando e' arrivato l'ultimo dato
volatile bool panelOff = false;          // spento da Home Assistant
#define PW_EURO_KWH 0.28f
static volatile uint32_t haIp = 0;        // indirizzo di Home Assistant (chi manda i consumi)
static volatile uint32_t pwGapAt = 0;     // ultima volta che i consumi sono arrivati in ritardo
static bool pwFresh() { return pwMs != 0 && millis() - pwMs < 30000UL; }

static bool easterMonday(int y, int m, int d) {  // lunedi' dell'Angelo (calcolo di Meeus)
  int a = y % 19, b = y / 100, c = y % 100, dd = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3;
  int h = (19 * a + b - dd - g + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7, mm = (a + 11 * h + 22 * l) / 451;
  int em = (h + l - 7 * mm + 114) / 31, ed = (h + l - 7 * mm + 114) % 31 + 1;  // Pasqua
  struct tm t = {};
  t.tm_year = y - 1900; t.tm_mon = em - 1; t.tm_mday = ed + 1; t.tm_hour = 12;
  mktime(&t);
  return t.tm_mon + 1 == m && t.tm_mday == d;
}
uint16_t pwSecNorm = 8, pwSecAlert = 20;  // secondi di permanenza della pagina consumi (normale / sopra l'85% del limite), impostabili dalla pagina /ha
float pwLimDay = 3.3f, pwLimNight = 6.0f;  // limiti in kW (impostabili dalla pagina /ha)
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
static bool pwPin = false;     // pagina consumi ferma per 1 minuto dopo il superamento del limite
static uint32_t pwPinEnd = 0;  // quando si e' sbloccata l'ultima volta
static uint32_t pwColor(float f) {  // livello rispetto al limite: verde, ambra, rosso
  return f < 0.60f ? 0x3DDC84 : f < 0.85f ? 0xFFB020 : 0xFF463C;
}
static uint32_t lerpC(uint32_t a, uint32_t b, float t) {
  int ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255;
  int br = (b >> 16) & 255, bg = (b >> 8) & 255, bb = b & 255;
  int r = ar + (int)((br - ar) * t);
  int g = ag + (int)((bg - ag) * t);
  int bl = ab + (int)((bb - ab) * t);
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl;
}
static uint32_t dim16(uint32_t c) { return ((((c >> 16) & 255) * 16 / 100) << 16) | ((((c >> 8) & 255) * 16 / 100) << 8) | ((c & 255) * 16 / 100); }
static const uint8_t DIG57[10][7] = {  // cifre 5x7, un byte per riga (bit 4 = colonna sinistra)
  {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F},
  {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}, {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
  {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},
  {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}};
static void dig57(Canvas &g, int d, int x, int y, uint32_t c) {
  for (int r = 0; r < 7; r++) for (int k = 0; k < 5; k++) if (DIG57[d][r] & (1 << (4 - k))) g.put(x + k, y + r, c);
}
static float ampS = 1.0f;
static bool pwInv(uint32_t ms) { return pwOver() && ((ms / 100) & 1); }
static void pageWave(Canvas &g, int xo, uint32_t lc) {  // onda in movimento; xo = posizione del pannello nella striscia
  const int cy = 26;
  float ph = nPan > 1 ? millis() / 250.0f : sentFrames * 0.8f;
  for (int x = 0; x < PW; x += 2) { g.put(x, cy - 3, 0x784614); g.put(x, cy + 3, 0x784614); }
  for (int x = 0; x < PW; x++) g.put(x, cy, 0x464646);
  for (int x = 0; x < PW; x++) g.put(x, (int)lroundf(cy - ampS * sinf(6.2831853f * (x + xo - floorf(ph)) / 16.0f)), lc);
}
static void pagePower(Canvas &g) {
  g.clear();
  uint32_t ms = millis();
  float kw = pwW / 1000.0f, lim = curLimitKw();
  float lf = kw / lim;
  float f = lf < 0 ? 0 : (lf > 1 ? 1 : lf);
  uint32_t lc = pwColor(lf);
  bool inv = pwInv(ms);  // oltre il limite: cornice rossa e cifre bianche, sfondo sempre nero
  uint32_t dc = inv ? 0xFFFFFF : lc;
  // semicerchio in alto: fascia di 2 pixel con gradiente verde-ambra-rosso, la parte oltre il consumo e' spenta (o lascia lo sfondo, se colorato)
  for (int y = 0; y < 16; y++) for (int x = 0; x < PW; x++) {
    float dx = x - 15.5f, dy = y - 15.5f;
    float r = sqrtf(dx * dx + dy * dy);
    if (r < 13.0f || r > 14.8f || dy > -0.5f) continue;
    float t = (atan2f(dy, dx) * 57.29578f + 180.0f) / 180.0f;
    uint32_t c = t < 0.6f ? lerpC(0x3CDC78, 0xFFB020, t / 0.6f) : lerpC(0xFFB020, 0xFF463C, (t - 0.6f) / 0.4f);
    if (t > f) {
      if (cfg.bg && cfg.bgBr) continue;  // con uno sfondo colorato la parte oltre il consumo resta sfondo
      c = dim16(c);
    }
    g.put(x, y, c);
  }
  int v = (int)(kw * 100.0f + 0.5f); if (v > 999) v = 999; if (v < 0) v = 0;
  dig57(g, v / 100, 7, 7, dc);
  g.put(13, 13, dc);
  dig57(g, (v / 10) % 10, 15, 7, dc);
  dig57(g, v % 10, 21, 7, dc);
  // sotto le cifre: "kW" e, ogni 4 secondi, i kWh di oggi
  if (((ms / 4000) & 1) && pwKwh > 0.0f) {
    // kWh di oggi: cifre strette 3x7 (il glifo 3x5 allungato) e "kWh" 3x5 a destra; sempre dentro l'arco
    char nb[8];
    if (pwKwh < 10.0f) snprintf(nb, sizeof(nb), "%.1f", pwKwh); else snprintf(nb, sizeof(nb), "%d", (int)(pwKwh + 0.5f));
    int n = strlen(nb), nw = 0;
    for (int i = 0; i < n; i++) nw += nb[i] == '.' ? 2 : 4;
    nw -= 1;
    int x = (PW - (nw + 3 + 11)) / 2;
    uint32_t kc = 0x78AAFF;
    for (int i = 0; i < n; i++) {
      const char *f = strchr(CHARS, nb[i]);
      if (nb[i] == '.') g.put(x, 21, kc);
      else if (f) {
        uint16_t gl = GL[f - CHARS];
        static const uint8_t rowmap[7] = {0, 1, 1, 2, 3, 3, 4};
        for (int r = 0; r < 7; r++) for (int c = 0; c < 3; c++) if (gl & (1 << (14 - (rowmap[r] * 3 + c)))) g.put(x + c, 15 + r, kc);
      }
      x += nb[i] == '.' ? 2 : 4;
    }
    text(g, "kWh", x + 2, 17, kc);
  } else {
    text(g, "kW", 13, 15, 0x8C8C8C);
  }
  // onda in movimento, nitida a pixel interi
  ampS += ((1.0f + 2.0f * f) - ampS) * 0.08f;
  pageWave(g, 0, lc);
  if (inv) for (int k = 0; k < PW; k++) { g.put(k, 0, 0xFF0000); g.put(k, PH - 1, 0xFF0000); g.put(0, k, 0xFF0000); g.put(PW - 1, k, 0xFF0000); }
}

// el = ms dall'inizio della pagina
void paintPage(Canvas &g, const Page &p, uint32_t now, uint32_t el, const struct tm &tmv) {
  Weather w;
  if (panelOff) { g.clear(); return; }
  switch (p.t) {
    case PG_POWER:
      pagePower(g);
      break;
    case PG_TIME:
      paintTime(g, ((now / (nPan > 1 ? 1000 : 500)) & 1) == 0, tmv);
      break;
    case PG_WX:
      if (getWx(p.i, w)) pageWeather(g, viewOf(w), now);
      else g.clear();
      break;
    case PG_FC:
      if (getWx(p.i, w) && w.haveFc) {
        FcView f;
        for (int k = 0; k < 4; k++) {
          f.wd[k] = w.fcWd[k]; f.code[k] = w.fcCode[k];
          f.mxC[k] = w.fcMax[k]; f.mnC[k] = w.fcMin[k];
          f.mx[k] = (int)lroundf(cfg.fahrenheit ? w.fcMax[k] * 9.0f / 5.0f + 32.0f : (float)w.fcMax[k]);
          f.mn[k] = (int)lroundf(cfg.fahrenheit ? w.fcMin[k] * 9.0f / 5.0f + 32.0f : (float)w.fcMin[k]);
        }
        pageForecast4(g, f, constrain((int)cfg.lang, 0, LANG_N - 1), now);
      } else g.clear();
      break;
    case PG_CITY:
      if (getWx(p.i, w)) {
        time_t l = time(nullptr) + w.utcOffset;
        struct tm tt;
        gmtime_r(&l, &tt);
        int h = tt.tm_hour;
        if (cfg.h12) { h %= 12; if (h == 0) h = 12; }
        pageCity(g, viewOf(w), h, tt.tm_min, ((now / (nPan > 1 ? 1000 : 500)) & 1) == 0, now);
      } else g.clear();
      break;
    case PG_MSG: {
      MsgCfg m;
      xSemaphoreTake(mtx, portMAX_DELAY);
      bool ok = p.i >= 0 && p.i < nMsg;
      if (ok && msgs[p.i].iw) {  // immagine: disegnata col blocco preso, il buffer non puo' sparire
        const MsgCfg &mi = msgs[p.i];
        int fr = mi.nf > 1 ? (int)((el / mi.fd) % mi.nf) : 0;
        int sc = mi.fix ? PW - (PW - (int)mi.iw) / 2 : (int)(el * msgPps() / 1000u);
        pageImg(g, mi.img + (size_t)fr * mi.iw * 32, mi.iw, sc);
        xSemaphoreGive(mtx);
        break;
      }
      if (ok) m = msgs[p.i];
      xSemaphoreGive(mtx);
      if (ok) pageMsg(g, m.disp.c_str(), m.rgb, m.size, (int)(el * msgPps() / 1000u));
      else g.clear();
      break;
    }
  }
}

// ---------- Piu' pannelli: schermo grande ----------
static Canvas cvT;  // pagina 32x32 di appoggio
static int dashOff = 0;

// ---------- Pagine per piu' pannelli uniti in fila: stesso disegno dell'orologio HUB75 (64x32), centrato ----------
struct Gx {  // piccolo disegnatore su schermo grande, con spostamento orizzontale
  BigCv &g;
  int ox;
  void put(int x, int y, uint32_t c) { g.put(x + ox, y, c); }
  void rect(int x, int y, int w, int h, uint32_t c) { g.rect(x + ox, y, w, h, c); }
  void line(int x0, int y0, int x1, int y1, uint32_t c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
      put(x0, y0, c);
      if (x0 == x1 && y0 == y1) break;
      int e2 = 2 * e;
      if (e2 >= dy) { e += dy; x0 += sx; }
      if (e2 <= dx) { e += dx; y0 += sy; }
    }
  }
  void circle(int cx, int cy, int r, uint32_t c) {
    for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r + r / 2) put(cx + i, cy + j, c);
  }
  void tri(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t c) {
    int mnx = min(x0, min(x1, x2)), mxx = max(x0, max(x1, x2)), mny = min(y0, min(y1, y2)), mxy = max(y0, max(y1, y2));
    auto ed = [](int ax, int ay, int bx, int by, int px, int py) { return (bx - ax) * (py - ay) - (by - ay) * (px - ax); };
    for (int y = mny; y <= mxy; y++) for (int x = mnx; x <= mxx; x++) {
      int a = ed(x0, y0, x1, y1, x, y), b = ed(x1, y1, x2, y2, x, y), d = ed(x2, y2, x0, y0, x, y);
      if ((a >= 0 && b >= 0 && d >= 0) || (a <= 0 && b <= 0 && d <= 0)) put(x, y, c);
    }
  }
};
static inline uint32_t RGBc(int r, int g, int b) { return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b; }
static const int WCX = 11, WCY = 20;  // centro dell'icona (x 0..22, y 9..31)
static void wCloud(Gx &g, int x, int y, uint32_t col) {
  g.circle(x - 5, y + 1, 4, col);
  g.circle(x + 1, y - 2, 5, col);
  g.circle(x + 6, y + 1, 3, col);
  g.rect(x - 5, y + 1, 12, 4, col);
}
static void wSun(Gx &g, int cx, int cy, int r, float r1, float r2, uint32_t t) {
  float base = t / 1800.0f;
  for (int i = 0; i < 8; i++) {
    float a = base + i * 0.7853982f;
    g.line(cx + lroundf(cosf(a) * r1), cy + lroundf(sinf(a) * r1), cx + lroundf(cosf(a) * r2), cy + lroundf(sinf(a) * r2), 0xFFA000);
  }
  g.circle(cx, cy, r, 0xFFD200);
}
static void wMoon(Gx &g, int cx, int cy, int r) {
  g.circle(cx, cy, r, 0xEBEBBE);
  g.circle(cx + r / 2 + 1, cy - r / 3, r - 1, 0);
}
static void wStars(Gx &g, uint32_t t) {
  const int sx[3] = {WCX + 7, WCX - 8, WCX + 8}, sy[3] = {WCY - 8, WCY + 6, WCY + 7};
  for (int i = 0; i < 3; i++) {
    float k = 0.5f + 0.5f * sinf(t / 300.0f + i * 2.1f);
    int v = 70 + (int)(185 * k);
    uint32_t c = RGBc(v, v, (int)(v * 0.8f));
    g.put(sx[i], sy[i], c);
    if (k > 0.75f) { g.put(sx[i] - 1, sy[i], c); g.put(sx[i] + 1, sy[i], c); g.put(sx[i], sy[i] - 1, c); g.put(sx[i], sy[i] + 1, c); }
  }
}
static void wRain(Gx &g, int n, uint32_t t, uint32_t col) {
  int sp = 16 / (n - 1);
  for (int i = 0; i < n; i++) {
    int x = WCX - 8 + i * sp, y = WCY + 2 + ((t / 55 + i * 5) % 10);
    g.rect(x, y, 1, 2, col);
    g.put(x, y - 1, RGBc(30, 70, 140));
  }
}
static void wSnow(Gx &g, uint32_t t) {
  for (int i = 0; i < 5; i++) g.rect(WCX - 8 + i * 4 + lroundf(sinf(t / 400.0f + i) * 1.5f), WCY + 2 + ((t / 110 + i * 5) % 10), 2, 2, RGBc(230, 240, 255));
}
static void wScene(Gx &g, int code, bool isDay, uint32_t t) {
  int drift = lroundf(sinf(t / 1500.0f) * 2);
  switch (sceneOf(code)) {
    case S_CLEAR:
      if (isDay) wSun(g, WCX, WCY, 5, 7.5f, 10.5f, t);
      else { wMoon(g, WCX, WCY, 8); wStars(g, t); }
      break;
    case S_PARTLY:
      if (isDay) wSun(g, WCX - 3, WCY - 5, 4, 5.5f, 8.0f, t);
      else { wMoon(g, WCX - 3, WCY - 5, 6); wStars(g, t); }
      wCloud(g, WCX + 2 + drift, WCY + 3, RGBc(205, 210, 220));
      break;
    case S_CLOUDY:
      wCloud(g, WCX - 3 - drift, WCY - 4, RGBc(120, 130, 145));
      wCloud(g, WCX + 2 + drift, WCY + 2, RGBc(200, 205, 215));
      break;
    case S_FOG:
      for (int i = 0; i < 4; i++) {
        int y = WCY - 8 + i * 5, x = WCX - 7 + lroundf(sinf(t / 900.0f + i * 1.3f) * 3);
        g.rect(x, y, 14, 1, RGBc(150, 160, 170));
        g.rect(x + 4, y + 2, 8, 1, RGBc(85, 92, 100));
      }
      break;
    case S_DRIZZLE:
      wCloud(g, WCX + drift, WCY - 5, RGBc(150, 160, 175));
      wRain(g, 3, t, RGBc(90, 170, 255));
      break;
    case S_RAIN:
      wCloud(g, WCX + drift, WCY - 5, RGBc(105, 115, 135));
      wRain(g, 5, t, RGBc(60, 140, 255));
      break;
    case S_SNOW:
      wCloud(g, WCX + drift, WCY - 5, RGBc(170, 180, 195));
      wSnow(g, t);
      break;
    case S_STORM: {
      bool flash = ((t / 120) % 10) < 2;
      wCloud(g, WCX + drift, WCY - 5, flash ? RGBc(170, 175, 190) : RGBc(80, 85, 100));
      wRain(g, 3, t, RGBc(60, 140, 255));
      if (flash) {
        g.tri(WCX + 2, WCY - 1, WCX - 3, WCY + 6, WCX + 1, WCY + 6, 0xFFE600);
        g.tri(WCX + 1, WCY + 4, WCX + 5, WCY + 4, WCX - 1, WCY + 11, 0xFFE600);
      }
      break;
    }
  }
}
// glifo 5x7: cifre, C, F, %
static void g57(Gx &g, char ch, int x, int y, uint32_t c) {
  static const uint8_t CC[7] = {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, FF[7] = {0x1F,0x10,0x1E,0x10,0x10,0x10,0x10}, PC[7] = {0x18,0x19,0x02,0x04,0x08,0x13,0x03};
  const uint8_t *gl = ch >= '0' && ch <= '9' ? DIG57[ch - '0'] : ch == 'C' ? CC : ch == 'F' ? FF : ch == '%' ? PC : nullptr;
  if (!gl) return;
  for (int r = 0; r < 7; r++) for (int k = 0; k < 5; k++) if (gl[r] & (1 << (4 - k))) g.put(x + k, y + r, c);
}
static int wValue(Gx &g, const char *s, int x, int y, uint32_t c, char unit, bool degree) {
  for (; *s; s++, x += 6) { if (*s == '-') g.rect(x + 1, y + 3, 3, 1, c); else g57(g, *s, x, y, c); }
  if (degree) { g.rect(x, y, 3, 1, c); g.rect(x, y + 2, 3, 1, c); g.put(x, y + 1, c); g.put(x + 2, y + 1, c); x += 4; }
  if (unit) { g57(g, unit, x, y, c); x += 6; }
  return x;
}
// temperatura e umidita' con le cifre a blocchi dell'ora (6x10, tratto 2); da x=37, staccate dalle icone
static int wBoldW(const char *s) { int w = 0; for (; *s; s++) w += *s == '-' ? 4 : *s == '1' ? 4 : 8; return w; }
static void wBold(Gx &g, const char *s, int y, uint32_t c, char unit) {
  static const char *const UC[10] = {"XXXXXX", "XXXXXX", "XX....", "XX....", "XX....", "XX....", "XX....", "XX....", "XXXXXX", "XXXXXX"};
  static const char *const UF[10] = {"XXXXXX", "XXXXXX", "XX....", "XX....", "XXXXX.", "XXXXX.", "XX....", "XX....", "XX....", "XX...."};
  static const char *const UP[10] = {"XXX...XX", "XXX...XX", "XXX..XX.", "....XX..", "....XX..", "..XX....", "..XX....", ".XX..XXX", "XX...XXX", "XX...XXX"};
  auto draw = [&](const char *const *m, int x, int x0) { for (int r = 0; r < 10; r++) for (int k = x0; m[r][k]; k++) if (m[r][k] == 'X') g.put(x + k - x0, y + r, c); };
  int w = wBoldW(s) + (unit == '%' ? 8 : 10);  // cifre (con spazio) + unita' (gradi 3 + spazio 1 + lettera 6)
  bool letter = true;
  if (w > 30) { letter = false; w -= 7; }  // es. 104 gradi F: resta solo il simbolo dei gradi
  int x = min(37, 64 - w);
  for (; *s; s++) {
    if (*s == '-') { g.rect(x, y + 4, 3, 2, c); x += 4; }
    else if (*s == '1') { draw(tet::FONT[1], x, 4); x += 4; }
    else { draw(tet::FONT[*s - '0'], x, 0); x += 8; }
  }
  if (unit == '%') { draw(UP, x, 0); return; }
  g.rect(x, y, 3, 1, c); g.rect(x, y + 2, 3, 1, c); g.put(x, y + 1, c); g.put(x + 2, y + 1, c);
  if (letter) draw(unit == 'F' ? UF : UC, x + 4, 0);
}
// testo 5x7 (lettere e cifre), passo 6 punti
static const uint8_t LET57[26][7] = {
  {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E},
  {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, {0x11,0x11,0x11,0x1F,0x11,0x11,0x11},
  {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}, {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, {0x10,0x10,0x10,0x10,0x10,0x10,0x1F},
  {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, {0x11,0x11,0x19,0x15,0x13,0x11,0x11}, {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},
  {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, {0x1F,0x04,0x04,0x04,0x04,0x04,0x04},
  {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}, {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},
  {0x11,0x11,0x11,0x0A,0x04,0x04,0x04}, {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}};
static void text57(Gx &g, const char *s, int x, int y, uint32_t c, bool low = false) {
  for (; *s; s++, x += 6) {
    if (x < -5 || x >= 64) continue;
    static const uint8_t KL[7] = {0x10,0x10,0x12,0x14,0x18,0x14,0x12}, HL[7] = {0x10,0x10,0x16,0x19,0x11,0x11,0x11};  // k e h minuscole (unita')
    char ch = *s >= 'a' && *s <= 'z' ? *s - 32 : *s;
    const uint8_t *gl = low && *s == 'k' ? KL : low && *s == 'h' ? HL : ch >= 'A' && ch <= 'Z' ? LET57[ch - 'A'] : ch >= '0' && ch <= '9' ? DIG57[ch - '0'] : nullptr;
    if (gl) { for (int r = 0; r < 7; r++) for (int k = 0; k < 5; k++) if ((gl[r] & (1 << (4 - k))) && x + k >= 0 && x + k < 64) g.put(x + k, y + r, c); }
    else if (ch == '-') g.rect(x + 1, y + 3, 3, 1, c);
    else if (ch == '\'') g.rect(x + 2, y, 1, 2, c);
    else if (ch == '.') g.rect(x + 1, y + 5, 2, 2, c);
  }
}
// meteo di una citta': icona a sinistra, termometro e goccia al centro, valori a destra; ox centra la pagina sulla striscia
static void weather64(BigCv &bg, const View &w, int ox, uint32_t t) {
  Gx g{bg, ox};
  wScene(g, w.code, w.day, t);
  // nome citta' in alto, centrato (scorre avanti e indietro se e' piu' largo di 64 pixel)
  int wpx = (int)strlen(w.name) * 6 - 1, x = (64 - wpx) / 2;
  if (wpx > 62) {
    int steps = wpx - 62, pause = 20, cyc = 2 * (steps + pause), i = (int)((t / 50) % cyc), off;
    if (i < pause) off = 0; else if (i < pause + steps) off = i - pause; else if (i < 2 * pause + steps) off = steps; else off = steps - (i - (2 * pause + steps));
    x = 1 - off;
  }
  text57(g, w.name, x, 0, 0xEBF0FF);
  uint32_t tc = tempColor(w.tempC);
  g.rect(26, 9, 3, 1, 0x787887); g.rect(26, 15, 3, 1, 0x787887); g.rect(26, 9, 1, 7, 0x787887); g.rect(28, 9, 1, 7, 0x787887);  // termometro
  int lv = constrain((int)lroundf((w.tempC + 10.0f) * 4.0f / 50.0f) + 1, 1, 5);
  g.rect(27, 15 - lv, 1, lv, tc);
  g.circle(27, 17, 2, tc);
  if ((t / 250) % 2) g.put(27, 15 - lv, 0xFFFFFF);
  char b[12];
  snprintf(b, sizeof(b), "%d", w.shown);
  wBold(g, b, 9, tc, cfg.fahrenheit ? 'F' : 'C');
  int hum = constrain(w.hum, 0, 99);
  uint32_t hc = humColor(hum);
  int yb = sinf(t / 380.0f) > 0 ? 27 : 26;  // goccia che ondeggia
  g.tri(27, yb - 4, 24, yb, 30, yb, hc);
  g.circle(27, yb + 1, 3, hc);
  if (sinf(t / 260.0f) > 0) { g.put(25, yb + 1, 0xFFFFFF); g.put(25, yb + 2, 0xFFFFFF); }
  snprintf(b, sizeof(b), "%d", hum);
  wBold(g, b, 21, hc, '%');
}
// consumi su due o piu' pannelli in fila: stessa pagina dell'HUB75 64x32 (kW grandi, barra a segmenti, kWh di oggi, limite, onda)
static void power64(BigCv &bg, int ox) {
  Gx g{bg, ox};
  uint32_t ms = millis();
  float kw = pwW / 1000.0f, lim = curLimitKw();
  float lf = lim > 0 ? kw / lim : 0, f = lf < 0 ? 0 : lf > 1 ? 1 : lf;
  bool inv = pwOver() && ((ms / 500) & 1);  // oltre il limite: cornice rossa e cifre bianche/colorate alternate
  g.rect(0, 0, 64, 32, pwOver() ? 0x010101 : 0);  // in allarme lo sfondo e' sempre nero, anche se ne e' stato scelto uno colorato
  uint32_t lc = inv ? 0xFFFFFF : pwColor(lf), grey = inv ? 0xFFFFFF : 0x8C8C8C;
  int v = (int)(kw * 100.0f + 0.5f); if (v > 999) v = 999; if (v < 0) v = 0;
  auto big = [&](int d, int x) { for (int r = 0; r < 7; r++) for (int k = 0; k < 5; k++) if (DIG57[d][r] & (1 << (4 - k))) g.rect(x + k * 2, 2 + r * 2, 2, 2, lc); };
  big(v / 100, 1);
  g.rect(12, 14, 2, 2, lc);
  big((v / 10) % 10, 16);
  big(v % 10, 28);
  text57(g, "kWh", 44, 2, grey, true);
  char b[12];
  snprintf(b, sizeof(b), pwKwh < 100 ? "%.1f" : "%.0f", (float)pwKwh);
  text57(g, b, 40, 11, inv ? 0xFFFFFF : 0x00CDFF);
  const int N = 30, lit = (int)(f * N + 0.5f);
  for (int i = 0; i < N; i++) {
    float t = (float)i / (N - 1);
    uint32_t c = t < 0.6f ? lerpC(0x3CDC78, 0xFFB020, t / 0.6f) : lerpC(0xFFB020, 0xFF463C, (t - 0.6f) / 0.4f);
    if (i >= lit) c = dim16(c);
    if (inv) c = i >= lit ? 0x010101 : 0xFFFFFF;
    g.rect(2 + i * 2, 19, 2, 5, c);
  }
  snprintf(b, sizeof(b), "%.1fkW", lim);
  text57(g, b, 62 - 6 * (int)strlen(b) + 1, 25, grey, true);
  ampS += ((1.0f + 2.0f * f) - ampS) * 0.3f;
  float ph = floorf(ms / 200.0f);
  for (int x = 2; x <= 30; x++) {
    if ((x & 1) == 0) { uint32_t dash = inv ? 0xFF0000 : 0x784614; g.put(x, 25, dash); g.put(x, 31, dash); }
    g.put(x, 28, 0x464646);
  }
  for (int x = 2; x <= 30; x++) g.put(x, (int)lroundf(28 - ampS * sinf(6.2831853f * (x - ph) / 12.0f)), lc);
  if (inv) { bg.rect(0, 0, bg.w, 1, 0xFF0000); bg.rect(0, bg.h - 1, bg.w, 1, 0xFF0000); bg.rect(0, 0, 1, bg.h, 0xFF0000); bg.rect(bg.w - 1, 0, 1, bg.h, 0xFF0000); }
}
// ora grande sui due pannelli (HH:MM): i pezzi del motore Tetris a grandezza doppia (cifre 12x20, tratto 4, spazi 2)
static void bigTime(BigCv &bg, uint32_t now) {
  static const int XS[4] = {1, 8, 18, 25};  // in celle da 2 punti: 2, 16, 36, 50
  Gx g{bg, (vw - 64) / 2};
  engine.render(tickNow, XS, [&](int x, int y, int k) { g.rect(x * 2, (y - tet::GLYPH_Y) * 2 + 6, 2, 2, PIECE_RGB[k]); });
  if (((now / 1000) & 1) == 0) { g.rect(30, 10, 4, 4, 0xFFFFFF); g.rect(30, 18, 4, 4, 0xFFFFFF); }
}
// numero in grassetto alto 7 punti (le cifre a blocchi dell'ora, accorciate), centrato in una colonna da 16
static void fcNum(Gx &g, int v, int cx, int y, uint32_t c) {
  static const uint8_t ROW[7] = {0, 2, 3, 4, 6, 7, 9};
  char b[8];
  snprintf(b, sizeof(b), "%d", v);
  int w = -1;
  for (const char *s = b; *s; s++) w += (*s == '-' ? 3 : *s == '1' ? 2 : 6) + 1;
  if (w > 15) {  // es. -28 o 104: non ci sta in grassetto, cifre sottili
    textT(g, 64, b, cx + (16 - textW(b)) / 2, y + 1, c);
    return;
  }
  int x = cx + (16 - w) / 2;
  for (const char *s = b; *s; s++) {
    if (*s == '-') { g.rect(x, y + 3, 3, 1, c); x += 4; continue; }
    int cw = *s == '1' ? 2 : 6, x0 = *s == '1' ? 4 : 0;
    for (int r = 0; r < 7; r++) for (int k = 0; k < cw; k++) if (tet::FONT[*s - '0'][ROW[r]][k + x0] == 'X') g.put(x + k, y + r, c);
    x += cw + 1;
  }
}
// previsioni: i 4 giorni in colonne da 16 pixel, centrate; massima e minima in grassetto
static void forecastRow(BigCv &bg, const Weather &w, uint32_t now) {
  int x0 = (vw - 64) / 2;
  int lg = constrain((int)cfg.lang, 0, LANG_N - 1);
  Gx g{bg, x0};
  for (int k = 0; k < 4; k++) {
    int cx = k * 16;
    bool we = w.fcWd[k] == 0 || w.fcWd[k] == 6;
    textT(g, 64, DAYN[lg][w.fcWd[k] % 7], cx + 2, 0, we ? 0xFFB050 : 0xEBF0FF);
    cvT.clear();
    fcIcon(cvT, w.fcCode[k], 2, 2, now);
    for (int y = 0; y < 10; y++) for (int x = 0; x < 12; x++) if (cvT.px[y][x]) g.put(cx + 2 + x, 6 + y, cvT.px[y][x]);
    int mx = cfg.fahrenheit ? (int)lroundf(w.fcMax[k] * 9.0f / 5.0f + 32.0f) : w.fcMax[k];
    int mn = cfg.fahrenheit ? (int)lroundf(w.fcMin[k] * 9.0f / 5.0f + 32.0f) : w.fcMin[k];
    if (k > 0) for (int y = 1; y < 32; y += 2) g.put(cx - 1, y, 0x1E2028);
    fcNum(g, mx, cx, 17, tempColor(w.fcMax[k]));
    fcNum(g, mn, cx, 25, 0x5A96FF);
  }
}

void paintBigPage(BigCv &g, const Page &p, uint32_t now, uint32_t el, const struct tm &tmv) {
  g.clear();
  const int K = pRows;
  if (p.t == PG_MSG) {
    MsgCfg m;
    xSemaphoreTake(mtx, portMAX_DELAY);
    bool ok = p.i >= 0 && p.i < nMsg;
    if (ok && msgs[p.i].iw) {  // immagine: disegnata col blocco preso, il buffer non puo' sparire
      const MsgCfg &mi = msgs[p.i];
      int fr = mi.nf > 1 ? (int)((el / mi.fd) % mi.nf) : 0;
      int x0 = mi.fix ? (vw - (int)mi.iw * K) / 2 : vw - (int)(el * msgPps() / 1000u);
      pageImgBig(g, mi.img + (size_t)fr * mi.iw * 32, mi.iw, x0, K);
      xSemaphoreGive(mtx);
      return;
    }
    if (ok) m = msgs[p.i];
    xSemaphoreGive(mtx);
    if (ok) pageMsgBig(g, m.disp.c_str(), m.rgb, m.size, (int)(el * msgPps() / 1000u), K);
    return;
  }
  if (pCols == pRows) {  // 1x1 (clonati) o 2x2: la pagina intera, ingrandita
    paintPage(cvT, p, now, el, tmv);
    blitScaled(g, cvT, 0, 0, K);
    return;
  }
  if (vw < 64) {  // pannelli uno sopra l'altro: non c'e' posto per le pagine larghe, ognuno mostra la pagina intera
    paintPage(cvT, p, now, el, tmv);
    for (int s = 0; s < pRows; s++) blitScaled(g, cvT, 0, s * PH, 1);
    return;
  }
  if (p.t == PG_POWER) { power64(g, (vw - 64) / 2); return; }
  if (p.t == PG_TIME) { bigTime(g, now); return; }
  if (p.t == PG_FC) {
    Weather w;
    if (getWx(0, w) && w.haveFc) forecastRow(g, w, now);
    return;
  }
  // meteo (citta' principale e altre): stesso disegno dell'HUB75
  Weather w;
  if (getWx(p.i, w)) weather64(g, viewOf(w), (vw - 64) / 2, now);
}
void handlePClock() {
  pcMode = constrain(server.arg("mode").toInt(), 0, 2);
  pcStyle = constrain(server.arg("style").toInt(), 1, 30);
  pcFrom = constrain(server.arg("from").toInt(), 0, 23);
  pcTo = constrain(server.arg("to").toInt(), 0, 23);
  prefs.putUChar("pcm", pcMode);
  prefs.putUChar("pcs", pcStyle);
  prefs.putUChar("pcf", pcFrom);
  prefs.putUChar("pct", pcTo);
  pcActive = false;  // forza il rinvio del comando
  server.send(200, "application/json", "{\"ok\":true}");
}
void handleStatus() {
  traffic();
  JsonDocument d;
  d["panel"] = panelLabel();
  d["pcm"] = pcMode;
  d["pcs"] = pcStyle;
  d["pcf"] = pcFrom;
  d["pct"] = pcTo;
  d["pcon"] = (bool)pcActive;
  d["fw"] = FW_VER;
  d["fwnew"] = updNew;
  d["fwst"] = updState;
  d["fwpct"] = (int)updPct;
  struct tm t;
  char tb[12] = "--:--:--";
  if (getLocal(t)) strftime(tb, sizeof(tb), "%H:%M:%S", &t);
  d["ip"] = WiFi.localIP().toString();
  d["heap"] = ESP.getFreeHeap() / 1024;
  d["up"] = (uint32_t)(millis() / 1000);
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
    if (msgs[i].iw) { o["w"] = msgs[i].iw; o["n"] = msgs[i].nf; o["d"] = msgs[i].fd; o["x"] = msgs[i].fix; o["u"] = msgs[i].sec; }
  }
  JsonObject c = d["cfg"].to<JsonObject>();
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
  c["fsec"] = cfg.fcSecs;
  c["fco"] = cfg.fcOn;
  c["cst"] = cfg.clkStyle;
  c["cfn"] = cfg.clkFont;
  c["ccu"] = cfg.clkCust;
  for (int i = 0; i < 3; i++) {
    char hx[10];
    snprintf(hx, sizeof(hx), "#%06X", (unsigned)(cfg.clkC[i] & 0xFFFFFF));
    c[i == 0 ? "cc1" : i == 1 ? "cc2" : "cc3"] = hx;
  }
  c["non"] = cfg.nightOn;
  c["nst"] = cfg.nightStart;
  c["nen"] = cfg.nightEnd;
  c["nbr"] = cfg.nightBr;
  {
    char bgx[10];
    snprintf(bgx, sizeof(bgx), "#%06X", (unsigned)(cfg.bg & 0xFFFFFF));
    c["bg"] = bgx;
    c["bgb"] = cfg.bgBr;
    c["cols"] = pCols;
    c["rows"] = pRows;
  }
  c["lang"] = cfg.lang;
  xSemaphoreGive(mtx);
  String out;
  serializeJson(d, out);
  server.send(200, "application/json", out);
}

void handleConfig() {
  traffic();
  xSemaphoreTake(mtx, portMAX_DELAY);
  cfg.fahrenheit = server.arg("units") == "F";
  cfg.h12 = server.arg("fmt") == "12";
  cfg.autoBright = false;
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
  if (server.hasArg("cst")) cfg.clkStyle = constrain(server.arg("cst").toInt(), 0, CLK_STYLES - 1);
  if (server.hasArg("cfn")) cfg.clkFont = constrain(server.arg("cfn").toInt(), 0, CLK_FONTS - 1);
  if (server.hasArg("ccu")) cfg.clkCust = server.arg("ccu") == "1";
  for (int i = 0; i < 3; i++) {
    String cv = server.arg(i == 0 ? "cc1" : i == 1 ? "cc2" : "cc3");
    if (cv.length() == 7 && cv[0] == '#') cfg.clkC[i] = (uint32_t)strtoul(cv.c_str() + 1, nullptr, 16) & 0xFFFFFF;
  }
  if (server.hasArg("fco")) cfg.fcOn = server.arg("fco") == "1";
  if (server.hasArg("fsec")) cfg.fcSecs = constrain(server.arg("fsec").toInt(), 0, 120);
  cfg.nightOn = server.arg("non") == "1";
  cfg.nightStart = constrain(server.arg("nst").toInt(), 0, 1439);
  cfg.nightEnd = constrain(server.arg("nen").toInt(), 0, 1439);
  cfg.nightBr = constrain(server.arg("nbr").toInt(), 1, 255);
  if (server.hasArg("bgb")) cfg.bgBr = constrain(server.arg("bgb").toInt(), 0, 100);
  {
    String bg = server.arg("bg");
    if (bg.length() == 7 && bg[0] == '#') cfg.bg = (uint32_t)strtoul(bg.c_str() + 1, nullptr, 16) & 0xFFFFFF;
  }
  if (server.hasArg("lang")) {
    uint8_t nl = constrain(server.arg("lang").toInt(), 0, LANG_N - 1);
    if (nl != cfg.lang) {
      cfg.lang = nl;
      geoClear = true;  // i nomi delle citta' arrivano nella nuova lingua
      wxRefresh = true;
    }
  }
  setDirty = true;
  xSemaphoreGive(mtx);
  needDraw = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

// ----- Citta' -----
void handleCityAdd() {
  traffic();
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
  citDirty = true;
  xSemaphoreGive(mtx);
  wxRefresh = true;
  needDraw = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleCityDel() {
  traffic();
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
  citDirty = true;
  xSemaphoreGive(mtx);
  wxRefresh = true;
  needDraw = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleCityMain() {
  traffic();
  int i = server.arg("i").toInt();
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i <= 0 || i >= nCity) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_nocity");
    return;
  }
  std::swap(cities[0], cities[i]);
  std::swap(wxs[0], wxs[i]);
  citDirty = true;
  xSemaphoreGive(mtx);
  wxRefresh = true;
  needDraw = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

// ----- Messaggi -----
void handleMsgAdd() {
  traffic();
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


// ----- Immagini ed emoji: la pagina web le riduce a 32 pixel di altezza e le manda in RGB565 (base64) -----
static int b64v(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+' || c == '-') return 62;
  if (c == '/' || c == '_') return 63;
  return -1;
}

// Caricamento immagine: un POST per fotogramma (f = 0..n-1); all'ultimo si salva
static uint16_t *pbuf = nullptr;
static int pw = 0, pn = 0, pgot = 0;

static void pendFree() {
  if (pbuf) free(pbuf);
  pbuf = nullptr;
  pw = pn = pgot = 0;
}

void handleMsgImg() {
  traffic();
  int w = server.arg("w").toInt();
  int n = constrain(server.arg("n").toInt(), 1, 64);
  int f = server.arg("f").toInt();
  String d = server.arg("d");
  if (w < 1 || w > 160 || (long)w * n > 3200 || f < 0 || f >= n || (int)d.length() < w * 64 * 4 / 3) {
    pendFree();
    server.send(400, "text/plain", "s_badimg");
    return;
  }
  int rep = server.hasArg("rep") ? server.arg("rep").toInt() : -1;
  if (nMsg >= MAXM && rep < 0) {
    pendFree();
    server.send(400, "text/plain", "s_maxmsg");
    return;
  }
  if (f == 0) {
    pendFree();
    pbuf = (uint16_t *)allocBig((size_t)w * 64 * n);
    if (!pbuf) {
      server.send(400, "text/plain", "s_badimg");
      return;
    }
    pw = w;
    pn = n;
    pgot = 0;
  }
  if (!pbuf || f != pgot || w != pw || n != pn) {
    pendFree();
    server.send(400, "text/plain", "s_badimg");
    return;
  }
  uint8_t *o = (uint8_t *)pbuf + (size_t)f * w * 64;
  int cnt = 0, acc = 0, nb = 0;
  for (unsigned i = 0; i < d.length() && cnt < w * 64; i++) {
    int v = b64v(d[i]);
    if (v < 0) continue;
    acc = ((acc << 6) | v) & 0xFFFF;
    nb += 6;
    if (nb >= 8) { nb -= 8; o[cnt++] = (acc >> nb) & 255; }
  }
  if (cnt != w * 64) {
    pendFree();
    server.send(400, "text/plain", "s_badimg");
    return;
  }
  pgot++;
  if (pgot < pn) {
    server.send(200, "application/json", "{\"ok\":true}");
    return;
  }
  // ultimo fotogramma: salva su flash e inserisci
  uint16_t *buf = pbuf;
  pbuf = nullptr;
  size_t tot = (size_t)w * 64 * n;
  pendFree();
  uint32_t id = prefs.getUInt("iid", 0) + 1;
  char fn[24];
  snprintf(fn, sizeof(fn), "/m%u.bin", (unsigned)id);
  File fl = FFat.open(fn, "w");
  bool wrote = fl && fl.write((uint8_t *)buf, tot) == tot;
  if (fl) fl.close();
  if (!wrote) {
    FFat.remove(fn);
    free(buf);
    server.send(500, "text/plain", "s_badimg");
    return;
  }
  prefs.putUInt("iid", id);
  xSemaphoreTake(mtx, portMAX_DELAY);
  bool replace = rep >= 0 && rep < nMsg;
  if (!replace && nMsg >= MAXM) {
    xSemaphoreGive(mtx);
    FFat.remove(fn);
    free(buf);
    server.send(400, "text/plain", "s_maxmsg");
    return;
  }
  int k = replace ? rep : nMsg;
  if (replace && msgs[k].iw) {
    char ofn[24];
    snprintf(ofn, sizeof(ofn), "/m%u.bin", (unsigned)msgs[k].id);
    FFat.remove(ofn);
    free(msgs[k].img);
    msgs[k].img = nullptr;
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
  msgs[k].img = buf;
  if (!replace) nMsg++;
  xSemaphoreGive(mtx);
  msgDirty = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

// Modifica dei tempi di un'immagine gia' caricata
void handleMsgRaw() {  // un fotogramma dell'immagine (RGB565, little endian) per l'anteprima nella pagina
  int i = server.arg("i").toInt(), f = server.arg("f").toInt();
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i < 0 || i >= nMsg || !msgs[i].iw || !msgs[i].img || f < 0 || f >= msgs[i].nf) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_nomsg");
    return;
  }
  size_t n = (size_t)msgs[i].iw * 32 * 2;
  uint8_t *b = (uint8_t *)allocBig(n);
  if (b) memcpy(b, msgs[i].img + (size_t)f * msgs[i].iw * 32, n);
  xSemaphoreGive(mtx);
  if (!b) { server.send(503, "text/plain", "mem"); return; }
  server.sendRaw(200, "application/octet-stream", (const char *)b, n);
  free(b);
}
void handleMsgImgSet() {
  traffic();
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
  xSemaphoreGive(mtx);
  msgDirty = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

// Modifica di un messaggio esistente (testo, colore, dimensione); un'immagine diventa testo
void handleMsgEdit() {
  traffic();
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
    snprintf(fn, sizeof(fn), "/m%u.bin", (unsigned)n.id);
    FFat.remove(fn);
    free(n.img);
    n.img = nullptr; n.iw = 0; n.id = 0; n.nf = 1;
  }
  msgs[i] = n;
  saveMsgs();
  xSemaphoreGive(mtx);
  server.send(200, "application/json", "{\"ok\":true}");
}

// Fotogrammi recenti per la pagina /live: "seq n ms" + n righe base64 (RGB565 little endian)
static const char B64T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
// Compressione a serie: byte < 128 = (n+1) pixel letterali; byte >= 128 = (n-126) pixel uguali
static int liveRle(const uint16_t *p, uint8_t *o, int N) {
  int n = 0, i = 0;
  while (i < N) {
    int r = 1;
    while (i + r < N && p[i + r] == p[i] && r < 129) r++;
    if (r >= 2) {
      o[n++] = 128 + (r - 2);
      o[n++] = p[i] & 255;
      o[n++] = p[i] >> 8;
      i += r;
    } else {
      int st = i, c = 0;
      while (i < N && c < 128 && !(i + 1 < N && p[i + 1] == p[i])) { i++; c++; }
      o[n++] = c - 1;
      for (int k = 0; k < c; k++) { o[n++] = p[st + k] & 255; o[n++] = p[st + k] >> 8; }
    }
  }
  return n;
}
static int liveB64(const uint8_t *b, int L, char *out) {
  int o = 0, i = 0;
  for (; i + 3 <= L; i += 3) {
    uint32_t v = (b[i] << 16) | (b[i + 1] << 8) | b[i + 2];
    out[o++] = B64T[(v >> 18) & 63]; out[o++] = B64T[(v >> 12) & 63]; out[o++] = B64T[(v >> 6) & 63]; out[o++] = B64T[v & 63];
  }
  if (L - i == 2) {
    uint32_t v = (b[i] << 16) | (b[i + 1] << 8);
    out[o++] = B64T[(v >> 18) & 63]; out[o++] = B64T[(v >> 12) & 63]; out[o++] = B64T[(v >> 6) & 63]; out[o++] = '=';
  } else if (L - i == 1) {
    uint32_t v = b[i] << 16;
    out[o++] = B64T[(v >> 18) & 63]; out[o++] = B64T[(v >> 12) & 63]; out[o++] = '='; out[o++] = '=';
  }
  return o;
}
void handleFrames() {
  traffic();
  liveUntil = millis() + 4000;
  static uint16_t *tmp = nullptr;
  static uint8_t *enc = nullptr;
  static char *out = nullptr;
  if (!tmp && liveRing) {
    tmp = (uint16_t *)allocBig((size_t)LF * MAXPIX * 2);
    enc = (uint8_t *)allocBig(MAXPIX * 2 + 128);
    out = (char *)allocBig((size_t)LF * 11200 + 64);
  }
  if (!tmp || !enc || !out) {
    server.send(503, "text/plain", "memoria");
    return;
  }
  uint32_t since = strtoul(server.arg("s").c_str(), nullptr, 10);
  int n = 0, W, H;
  uint32_t seq;
  portENTER_CRITICAL(&liveMux);
  seq = liveSeq;
  W = liveW;
  H = liveH;
  uint32_t oldest = seq >= LF ? seq - LF + 1 : 1;
  uint32_t from = since + 1;
  if (since > seq || from < oldest) from = oldest;
  for (uint32_t k = from; k <= seq && n < LF; k++) memcpy(tmp + (size_t)(n++) * MAXPIX, liveRing + (size_t)(k % LF) * MAXPIX, (size_t)W * H * 2);
  portEXIT_CRITICAL(&liveMux);
  const int N = W * H;
  int o = snprintf(out, 64, "%u %d 66 %d %d\n", (unsigned)seq, n, W, H);
  for (int f = 0; f < n; f++) {
    uint16_t *cu = tmp + (size_t)f * MAXPIX;
    if (f > 0 && memcmp(cu, tmp + (size_t)(f - 1) * MAXPIX, (size_t)N * 2) == 0) {
      out[o++] = '=';  // uguale al precedente
    } else {
      o += liveB64(enc, liveRle(cu, enc, N), out + o);
    }
    out[o++] = '\n';
  }
  server.sendRaw(200, "text/plain", out, o);
}

void handleMsgDel() {
  traffic();
  int i = server.arg("i").toInt();
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (i < 0 || i >= nMsg) {
    xSemaphoreGive(mtx);
    server.send(400, "text/plain", "s_nomsg");
    return;
  }
  if (msgs[i].iw) {
    char fn[24];
    snprintf(fn, sizeof(fn), "/m%u.bin", (unsigned)msgs[i].id);
    FFat.remove(fn);
    free(msgs[i].img);
    msgs[i].img = nullptr;
  }
  for (int k = i; k < nMsg - 1; k++) msgs[k] = msgs[k + 1];
  nMsg--;
  msgs[nMsg] = MsgCfg();
  saveMsgs();
  xSemaphoreGive(mtx);
  server.send(200, "application/json", "{\"ok\":true}");
}

// ===================== Cambio WiFi dal web =====================
// La scansione parte in background: la pagina richiama finche' "scanning" e' true
void handleWifiScan() {
  traffic();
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
  traffic();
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
  traffic();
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
  WiFi.begin(wifiJob.ssid.c_str(), wifiJob.pass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(200);
  if (WiFi.status() == WL_CONNECTED) {
    WiFi.setAutoReconnect(true);
    WiFi.setSleep(true);
    MDNS.end();
    if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
    wifiMsg = "Collegato a " + wifiJob.ssid;
    wifiState = 2;
    wxRefresh = true;
    showScroll("http://" + WiFi.localIP().toString(), 0x00DCFF);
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

void handleBleList() {
  traffic();
  JsonDocument d;
  d["scanning"] = (bool)(bleScanReq || userScan);
  d["panel"] = panelLabel();
  d["cols"] = layCols;
  d["rows"] = layRows;
  d["join"] = layJoin;
  JsonArray sl = d["slots"].to<JsonArray>();
  for (int i = 0; i < nPan; i++) {
    JsonObject o = sl.add<JsonObject>();
    o["saved"] = P[i].saved;
    o["ok"] = panOk(i);
    o["name"] = P[i].name;
  }
  JsonArray a = d["devs"].to<JsonArray>();
  xSemaphoreTake(mtx, portMAX_DELAY);
  d["saved"] = P[0].saved;
  for (int i = 0; i < bleCount; i++) {
    JsonObject o = a.add<JsonObject>();
    o["addr"] = bleList[i].addr;
    o["name"] = bleList[i].name;
    o["rssi"] = bleList[i].rssi;
  }
  xSemaphoreGive(mtx);
  String out;
  serializeJson(d, out);
  server.send(200, "application/json", out);
}

volatile bool bleChanged = false;
volatile uint8_t bleChgMask = 0;
volatile bool layoutDirty = false;

// Applica la disposizione dei pannelli (colonne x righe): buffer, compiti d'invio, schermo grande
void applyLayout() {
  int n = layCols * layRows;
  for (int i = n; i < MAXP; i++) {
    if (P[i].client && P[i].client->isConnected()) P[i].client->disconnect();
    P[i].wr = nullptr;
    delete P[i].found;
    P[i].found = nullptr;
  }
  for (int i = 0; i < n; i++) {
    if (!P[i].fb) P[i].fb = (uint8_t *)allocBig(4200);
    if (n > 1 && !P[i].tile) P[i].tile = (uint32_t *)allocBig(32 * 32 * 4);
    if (n > 1 && !P[i].task) xTaskCreatePinnedToCore(panelTask, "pannello", 4096, &P[i], 2, &P[i].task, 0);
    P[i].lastWr = nullptr;
  }
  pCols = layJoin ? layCols : 1;
  pRows = layJoin ? layRows : 1;
  vw = pCols * PW;
  vh = pRows * PH;
  big.w = bigA.w = bigB.w = vw;
  big.h = bigA.h = bigB.h = vh;
  big.clear();
  nPan = n;
  tr.on = false;
  replayFlag = true;
  needDraw = true;
  Serial.printf("Disposizione: %d x %d pannelli (%d x %d pixel)\n", layCols, layRows, vw, vh);
}

// ===================== LED RGB della scheda (come sulla chiavetta) =====================
// Rosso = niente Wi-Fi, arancio = Wi-Fi ok ma pannello non collegato, verde = pannello collegato, blu = traffico di rete.
// Sulle ESP32-S3-DevKitC-1 il LED WS2812 e' su GPIO48 (v1.0) o GPIO38 (v1.1): si pilotano entrambi, uno dei due non e' collegato a nulla.
#include "esp32-hal-rmt.h"
volatile uint8_t ledPct = 20;   // luminosita' del LED in % (0 = spento)
uint8_t ledLast = 20;           // ultima luminosita' non nulla (per riaccendere)
static rmt_obj_t *ledRmt[2] = {nullptr, nullptr};
static const int LED_PINS[2] = {48, 38};
static void ledWrite(uint8_t r, uint8_t g, uint8_t b) {
  rmt_data_t d[24];
  int color[] = {g, r, b};  // il WS2812 vuole l'ordine verde, rosso, blu
  int i = 0;
  for (int c = 0; c < 3; c++)
    for (int bit = 0; bit < 8; bit++, i++) {
      bool one = color[c] & (1 << (7 - bit));
      d[i].level0 = 1; d[i].duration0 = one ? 8 : 4;
      d[i].level1 = 0; d[i].duration1 = one ? 4 : 8;
    }
  for (int k = 0; k < 2; k++)
    if (ledRmt[k]) rmtWriteBlocking(ledRmt[k], d, 24);
}
static void ledTask(void *) {
  for (int k = 0; k < 2; k++) {
    ledRmt[k] = rmtInit(LED_PINS[k], RMT_TX_MODE, RMT_MEM_64);
    if (ledRmt[k]) rmtSetTick(ledRmt[k], 100);
  }
  uint32_t lastKey = 0xFFFFFFFF;
  for (;;) {
    bool online = WiFi.status() == WL_CONNECTED;
    bool busy = millis() - netActivity < 400;
    uint8_t r, g, b;
    if (!online) { r = 255; g = 0; b = 0; }
    else if (busy) { r = 0; g = 80; b = 255; }
    else if (panelOk()) { r = 0; g = 255; b = 0; }
    else { r = 255; g = 140; b = 0; }
    uint8_t p = ledPct;
    uint32_t key = ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | p;
    if (key != lastKey) {
      lastKey = key;
      ledWrite((uint16_t)r * p / 100, (uint16_t)g * p / 100, (uint16_t)b * p / 100);
    }
    vTaskDelay(40 / portTICK_PERIOD_MS);
  }
}
static void ledSetPct(int v, bool save = true) {
  v = constrain(v, 0, 100);
  if (v > 0) ledLast = v;
  ledPct = v;
  if (save) { Preferences hp; hp.begin("bkha", false); hp.putUChar("lb", (uint8_t)v); hp.end(); }
}

// ===================== Alexa (emulazione lampade Philips Hue, come WLED) =====================
// Alexa cerca "ponti Hue" con SSDP e poi usa la API Hue su HTTP. Qui si espongono due lampade dimmerabili:
//  1) il pannello (acceso/spento + luminosita'), 2) lo stile dell'orologio (la luminosita' 0-100% sceglie lo stile 0-7).
String alexaN1 = "Pannello orologio", alexaN2 = "Stile orologio", alexaN3 = "LED scheda";
#define HUE_USER "bkclockhue"
static String hueMac() { String m = WiFi.macAddress(); m.replace(":", ""); m.toLowerCase(); return m; }
static String hueIp() { return WiFi.localIP().toString(); }
static int hueBri1() { return constrain((int)cfg.brightness, 1, 254); }
static int hueBri2() { return constrain((int)(cfg.clkStyle * 254 / (CLK_STYLES - 1)), 1, 254); }
static int hueBri3() { return constrain((int)(ledPct * 254 / 100), 1, 254); }
static String hueState(int n) {
  bool on = n == 1 ? !panelOff : n == 3 ? ledPct > 0 : true;
  int bri = n == 1 ? hueBri1() : n == 3 ? hueBri3() : hueBri2();
  return String("{\"on\":") + (on ? "true" : "false") + ",\"bri\":" + bri + ",\"alert\":\"none\",\"mode\":\"homeautomation\",\"reachable\":true}";
}
static String hueLight(int n) {
  return "{\"state\":" + hueState(n) + ",\"type\":\"Dimmable light\",\"name\":\"" + (n == 1 ? alexaN1 : n == 3 ? alexaN3 : alexaN2) +
         "\",\"modelid\":\"LWB010\",\"manufacturername\":\"Philips\",\"productname\":\"Hue white lamp\",\"uniqueid\":\"00:17:88:01:00:" +
         hueMac().substring(0, 2) + ":" + hueMac().substring(2, 4) + ":0" + n + "-0b\",\"swversion\":\"1.46.13_r26312\"}";
}
static String hueConfig() {
  String m = hueMac();
  return "{\"name\":\"Philips hue\",\"datastoreversion\":\"72\",\"swversion\":\"1962339040\",\"apiversion\":\"1.46.0\",\"mac\":\"" + WiFi.macAddress() +
         "\",\"bridgeid\":\"" + m + "\",\"factorynew\":false,\"modelid\":\"BSB002\",\"ipaddress\":\"" + hueIp() + "\"}";
}
static void hueApply(int n, JsonDocument &d) {
  if (n == 3) {
    if (d["on"].is<bool>()) { if (d["on"].as<bool>()) { if (ledPct == 0) ledSetPct(ledLast ? ledLast : 20); } else { if (ledPct) ledLast = ledPct; ledSetPct(0); } }
    if (d["bri"].is<int>()) ledSetPct(max(1, (d["bri"].as<int>() * 100 + 126) / 254));
  } else if (n == 1) {
    if (d["on"].is<bool>()) panelOff = !d["on"].as<bool>();
    if (d["bri"].is<int>()) { cfg.brightness = constrain(d["bri"].as<int>(), 5, 255); cfg.autoBright = false; setDirty = true; }
  } else if (d["bri"].is<int>()) {
    cfg.clkStyle = constrain((d["bri"].as<int>() * (CLK_STYLES - 1) + 127) / 254, 0, CLK_STYLES - 1);
    setDirty = true;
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
    if (p == "/lights") server.send(200, "application/json", "{\"1\":" + hueLight(1) + ",\"2\":" + hueLight(2) + ",\"3\":" + hueLight(3) + "}");
    else if (p == "/lights/1" || p == "/lights/2" || p == "/lights/3") server.send(200, "application/json", hueLight(p.endsWith("1") ? 1 : p.endsWith("3") ? 3 : 2));
    else if (p == "/config") server.send(200, "application/json", hueConfig());
    else if (p == "" || p == "/") server.send(200, "application/json", "{\"lights\":{\"1\":" + hueLight(1) + ",\"2\":" + hueLight(2) + ",\"3\":" + hueLight(3) + "},\"groups\":{},\"config\":" + hueConfig() + ",\"schedules\":{},\"scenes\":{},\"rules\":{},\"sensors\":{},\"resourcelinks\":{}}");
    else server.send(200, "application/json", "{}");
  });
  server.onPrefix("/api/" HUE_USER, HTTP_PUT, []() {
    String p = server.path();  // /api/bkclockhue/lights/N/state
    int i = p.indexOf("/lights/");
    int n = i >= 0 ? p.substring(i + 8).toInt() : 0;
    if (n < 1 || n > 3) { server.send(200, "application/json", "[]"); return; }
    traffic();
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
  server.on("/api/ha/led", HTTP_POST, []() {  // br=0..100 (%), 0 = LED spento
    if (server.hasArg("br")) ledSetPct(server.arg("br").toInt());
    server.send(200, "application/json", "{\"led\":" + String((int)ledPct) + "}");
  });
  server.on("/api/ha/alexa", HTTP_GET, []() { server.send(200, "application/json", "{\"n1\":\"" + alexaN1 + "\",\"n2\":\"" + alexaN2 + "\",\"n3\":\"" + alexaN3 + "\"}"); });
  server.on("/api/ha/alexa", HTTP_POST, []() {  // n1, n2 = nomi dei dispositivi per Alexa
    auto clean = [](String s) { s.trim(); s.replace("\"", ""); s.replace("\\", ""); return s.substring(0, 30); };
    String a = clean(server.arg("n1")), b = clean(server.arg("n2")), c = clean(server.arg("n3"));
    if (a.length()) alexaN1 = a;
    if (b.length()) alexaN2 = b;
    if (c.length()) alexaN3 = c;
    Preferences hp; hp.begin("bkha", false); hp.putString("n1", alexaN1); hp.putString("n2", alexaN2); hp.putString("n3", alexaN3); hp.end();
    server.send(200, "application/json", "{\"ok\":true}");
  });
  xTaskCreate(hueTask, "hue", 4096, nullptr, 1, nullptr);
}

void setupWeb() {
  server.on("/api/ble/list", HTTP_GET, handleBleList);
  server.on("/api/ble/scan", HTTP_POST, []() {
    traffic();
    bleScanReq = true;
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/ble/select", HTTP_POST, []() {
    traffic();
    String a = server.arg("addr");  // vuoto = torna alla scelta automatica
    if (a.length() != 0 && a.length() != 17) {
      server.send(400, "text/plain", "error");
      return;
    }
    int slot = constrain(server.arg("slot").toInt(), 0, MAXP - 1);
    xSemaphoreTake(mtx, portMAX_DELAY);
    P[slot].saved = a;
    xSemaphoreGive(mtx);
    prefs.putString(slot ? (String("ble") + slot).c_str() : "ble", a);
    bleChgMask = bleChgMask | (1 << slot);
    bleChanged = true;
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/ble/identify", HTTP_POST, []() {
    traffic();
    int slot = constrain(server.arg("slot").toInt(), 0, MAXP - 1);
    identUntil[slot] = millis() + 4000;
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/layout", HTTP_POST, []() {
    traffic();
    int c = server.arg("cols").toInt(), r = server.arg("rows").toInt();
    if (c < 1 || c > 4 || r < 1 || r > 2 || r > c || c * r > MAXP) {
      server.send(400, "text/plain", "error");
      return;
    }
    layCols = c;
    layRows = r;
    if (server.hasArg("join")) {
      layJoin = server.arg("join").toInt() != 0;
      prefs.putUChar("join", layJoin ? 1 : 0);
    }
    prefs.putUChar("cols", c);
    prefs.putUChar("rows", r);
    layoutDirty = true;
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/", HTTP_GET, []() { traffic(); server.sendGz(INDEX_GZ, INDEX_GZ_LEN); });
  server.on("/api/wifi/scan", HTTP_GET, handleWifiScan);
  server.on("/api/wifi/connect", HTTP_POST, handleWifiConnect);
  server.on("/api/wifi/state", HTTP_GET, handleWifiState);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/pclock", HTTP_POST, handlePClock);
  server.on("/api/upd/check", HTTP_POST, []() {
    updCheckNow = true;
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/upd/go", HTTP_POST, []() {
    if (!updNew.length() || updBusy) { server.send(409, "text/plain", "Nessun aggiornamento da installare"); return; }
    // si scarica al riavvio, prima di Bluetooth e server web: li' la memoria e' quasi tutta libera
    prefs.putBool("updgo", true);
    server.send(200, "application/json", "{\"ok\":true}");
    delay(400);
    ESP.restart();
  });
  server.on("/api/config", HTTP_POST, handleConfig);
  server.on("/api/city/add", HTTP_POST, handleCityAdd);
  server.on("/api/city/del", HTTP_POST, handleCityDel);
  server.on("/api/city/main", HTTP_POST, handleCityMain);
  setupHue();
  xTaskCreate(ledTask, "led", 3072, nullptr, 1, nullptr);
  // ----- Home Assistant -----
  server.on("/ha", HTTP_GET, []() { traffic(); server.send(200, "text/html; charset=utf-8", HA_PAGE); });
  server.on("/api/ha/limits", HTTP_GET, []() {
    server.send(200, "application/json", "{\"day\":" + String(pwLimDay, 2) + ",\"night\":" + String(pwLimNight, 2) + ",\"sec\":" + String(pwSecNorm) + ",\"seca\":" + String(pwSecAlert) + "}");
  });
  server.on("/api/ha/limits", HTTP_POST, []() {  // day=kW di giorno, night=kW di notte/domenica/festivi
    if (server.hasArg("day")) pwLimDay = constrain(server.arg("day").toFloat(), 0.5f, 30.0f);
    if (server.hasArg("night")) pwLimNight = constrain(server.arg("night").toFloat(), 0.5f, 30.0f);
    if (server.hasArg("sec")) pwSecNorm = constrain(server.arg("sec").toInt(), 3, 120);
    if (server.hasArg("seca")) pwSecAlert = constrain(server.arg("seca").toInt(), 3, 120);
    Preferences hp; hp.begin("bkha", false); hp.putFloat("ld", pwLimDay); hp.putFloat("ln", pwLimNight); hp.putUShort("sc", pwSecNorm); hp.putUShort("sa", pwSecAlert); hp.end();
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/api/ha/power", HTTP_POST, []() {  // w=watt, kwh=energia di oggi
    if (server.hasArg("w")) pwW = server.arg("w").toFloat();
    if (server.hasArg("kwh")) pwKwh = server.arg("kwh").toFloat();
    if (pwMs && millis() - pwMs > 20000) pwGapAt = millis();
    pwMs = millis() ? millis() : 1;
    haIp = server.peerIP();
    server.send(200, "text/plain", "ok");
  });
  server.on("/api/ha/cmd", HTTP_POST, []() {  // on=0/1, br=5..255, style=n, msg=testo
    traffic();
    if (server.hasArg("on")) panelOff = server.arg("on") == "0";
    if (server.hasArg("br")) { cfg.brightness = constrain(server.arg("br").toInt(), 5, 255); cfg.autoBright = false; setDirty = true; }
    if (server.hasArg("style")) { cfg.clkStyle = constrain(server.arg("style").toInt(), 0, CLK_STYLES - 1); setDirty = true; }
    if (server.hasArg("msg")) {
      String m = server.arg("msg"); m.trim();
      if (m.length() > 0 && m.length() < 160) { haMsg = m; haMsgNew = true; }
    }
    server.send(200, "text/plain", "ok");
  });
  server.on("/api/ha/state", HTTP_GET, []() {
    JsonDocument d;
    d["on"] = !panelOff; d["br"] = cfg.brightness; d["style"] = cfg.clkStyle; d["styles"] = CLK_STYLES;
    d["w"] = (int)pwW; d["kwh"] = pwKwh; d["limit"] = curLimitKw(); d["fresh"] = pwFresh();
    d["panel"] = panelOk(); d["ram"] = ESP.getFreeHeap(); d["led"] = (int)ledPct; d["fw"] = FW_VER; d["rst"] = (int)esp_reset_reason(); d["minheap"] = ESP.getMinFreeHeap(); d["up"] = millis() / 1000;
    String o; serializeJson(d, o);
    server.send(200, "application/json", o);
  });
  server.on("/api/reboot", HTTP_POST, []() {
    server.send(200, "application/json", "{\"ok\":true}");
    delay(400);  // il tempo di far arrivare la risposta al browser
    ESP.restart();
  });
  server.on("/api/msg/add", HTTP_POST, handleMsgAdd);
  server.on("/api/msg/del", HTTP_POST, handleMsgDel);
  server.on("/api/msg/img", HTTP_POST, handleMsgImg);
  server.on("/api/msg/edit", HTTP_POST, handleMsgEdit);
  server.on("/api/frames", HTTP_GET, handleFrames);
  server.on("/live", HTTP_GET, []() { traffic(); server.sendGz(LIVE_GZ, LIVE_GZ_LEN); });
  server.on("/api/msg/imgset", HTTP_POST, handleMsgImgSet);
  server.on("/api/msg/raw", HTTP_GET, handleMsgRaw);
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


// Hotspot di sicurezza (rete OrologioBK, 192.168.4.1)

// ----- Controllo di salute: ping al router + prova del server web, con riavvio automatico -----
static bool pingGateway() {
  // Il router risponde in pochi ms (anche con un rifiuto): se il tentativo si trascina, il collegamento e' morto
  WiFiClient c;
  uint32_t t0 = millis();
  c.connect(WiFi.gatewayIP(), 80, 1200);
  uint32_t dt = millis() - t0;
  c.stop();
  return dt < 900;
}

static bool selfWebOk() {
  WiFiClient c;
  bool ok = c.connect(WiFi.localIP(), 80, 1500);
  c.stop();
  return ok;
}

static void healthCheck() {
  static uint32_t last = 0, lastLog = 0;
  static int badPing = 0, badWeb = 0;
  uint32_t now = millis();
  if (now - last < 20000) return;
  last = now;
  if (WiFi.status() != WL_CONNECTED) return;
  bool pg = pingGateway();
  bool sw = selfWebOk() || (server.lastHit && millis() - server.lastHit < 60000);  // se ha appena risposto a qualcuno e' vivo, solo occupato
  badPing = pg ? 0 : badPing + 1;
  badWeb = sw ? 0 : badWeb + 1;
  if (now - lastLog > 60000 || !pg || !sw) {
    lastLog = now;
    Serial.printf("Salute: router=%s web=%s RSSI=%d RAM=%uKB max=%uKB min=%uKB\n", pg ? "ok" : "NO", sw ? "ok" : "NO",
                  WiFi.RSSI(), (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMaxAllocHeap() / 1024),
                  (unsigned)(ESP.getMinFreeHeap() / 1024));
  }
  if (badWeb >= 3) { Serial.println("Server web non risponde: riavvio"); delay(100); ESP.restart(); }
  // Nessuna riconnessione se il router non risponde sulla porta 80: UniFi la scarta in silenzio e il Wi-Fi era buono (RSSI ok).
  // Alla caduta vera del collegamento pensa maintainWifi().
}

static void apCare();
static void healthTask(void *) {
  for (;;) {
    if (otaActive) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }  // il server web e' occupato dall'aggiornamento: non e' un guasto
    if (millis() - loopBeat > 30000) {
      Serial.println("Programma principale fermo da 30 s (Bluetooth?): riavvio");
      delay(100);
      ESP.restart();
    }
    apCare();
    healthCheck();
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

// Con Wi-Fi e Bluetooth sulla stessa radio il Wi-Fi dorme tra un beacon e l'altro: con due pannelli collegati i beacon
// si perdono e i dati in arrivo restano fermi nell'access point. Un pacchetto minimo in uscita sveglia il Wi-Fi e li fa consegnare;
// mandarlo anche a Home Assistant tiene fresco il nostro indirizzo da lui (ARP).
// ----- Scelta dell'access point -----
// Con piu' access point sulla stessa rete puo' capitare che uno, pur con buon segnale, non consegni al BK i dati in arrivo.
// Se Home Assistant mandava i consumi e smettono di arrivare, si prova un altro access point; quello buono viene ricordato.
static bool apLocked = false;
static uint32_t apSince = 0;
static uint8_t apBad[6] = {0};
static void apJoin(const uint8_t *bssid) {  // nullptr = torna alla scelta libera (il migliore per segnale)
  wifi_config_t c;
  if (esp_wifi_get_config(WIFI_IF_STA, &c) != ESP_OK) return;
  c.sta.bssid_set = bssid != nullptr;
  if (bssid) memcpy(c.sta.bssid, bssid, 6);
  c.sta.channel = 0;
  c.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
  c.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
  esp_wifi_set_storage(WIFI_STORAGE_RAM);  // solo per questa accensione: la rete salvata resta libera
  esp_wifi_disconnect();
  vTaskDelay(pdMS_TO_TICKS(200));
  esp_wifi_set_config(WIFI_IF_STA, &c);
  esp_wifi_connect();
  esp_wifi_set_storage(WIFI_STORAGE_FLASH);
  apLocked = bssid != nullptr;
  apSince = millis();
}
static void apCare() {  // chiamata ogni secondo
  static uint8_t cur[6] = {0}, good[6] = {0};
  static bool loaded = false, known = false;
  static uint32_t down = 0;
  uint32_t now = millis();
  if (!loaded) {
    loaded = true;
    Preferences hp; hp.begin("bkha", true); known = hp.getBool("push", false); hp.getBytes("goodap", good, 6); hp.end();
  }
  if (WiFi.status() != WL_CONNECTED) {
    if (!down) down = now ? now : 1;
    if (apLocked && now - down > 20000) { Serial.println("Rete: access point scelto non disponibile, scelta libera"); apJoin(nullptr); down = 0; }
    return;
  }
  down = 0;
  const uint8_t *b = WiFi.BSSID();
  if (!b) return;
  if (memcmp(cur, b, 6)) { memcpy(cur, b, 6); apSince = now; }
  static const uint8_t none[6] = {0};
  if (pwMs && now - apSince > 180000 && now - pwGapAt > 180000 && now - pwMs < 20000 && memcmp(good, cur, 6)) {
    memcpy(good, cur, 6);
    Preferences hp; hp.begin("bkha", false); hp.putBytes("goodap", good, 6); hp.end();
    Serial.println("Rete: access point buono memorizzato " + WiFi.BSSIDstr());
  }
  if (pwMs && !known) { known = true; Preferences hp; hp.begin("bkha", false); hp.putBool("push", true); hp.end(); }
  static int first = -1;  // mai visto Home Assistant: si provano gli altri access point solo una volta nella vita della scheda
  if (!known) {
    if (first < 0) { Preferences hp; hp.begin("bkha", true); first = hp.getBool("aptry", false) ? 9 : 0; hp.end(); }
    if (first >= 4) return;
  }  // nessun Home Assistant: niente da controllare
  uint32_t lastOk = pwMs && (int32_t)(pwMs - apSince) > 0 ? (uint32_t)pwMs : apSince;
  bool haveGood = memcmp(good, none, 6) && memcmp(good, cur, 6) && memcmp(good, apBad, 6);
  if (now - lastOk < (haveGood ? 40000u : 75000u)) return;
  static uint32_t lastSw = 0; static int tries = 0;
  if (now - pwMs < 300000 && pwMs) tries = 0;
  if (lastSw && now - lastSw < (tries < 4 ? 60000u : 900000u)) return;  // se nessuno va (Home Assistant spento) si calma
  lastSw = now; tries++;
  if (!known && ++first >= 4) { Preferences hp; hp.begin("bkha", false); hp.putBool("aptry", true); hp.end(); }
  String net = WiFi.SSID();
  int n = WiFi.scanNetworks(false, false, false, 200), best = -1;
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i) != net || !memcmp(WiFi.BSSID(i), cur, 6) || WiFi.RSSI(i) < -84) continue;
    if (haveGood && !memcmp(WiFi.BSSID(i), good, 6)) { best = i; break; }
    if (n > 2 && !memcmp(WiFi.BSSID(i), apBad, 6)) continue;
    if (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best)) best = i;
  }
  if (best >= 0) {
    uint8_t to[6]; memcpy(to, WiFi.BSSID(best), 6);
    Serial.printf("Rete: da %s non arriva niente, passo a %s (%d dBm)\n", WiFi.BSSIDstr().c_str(), WiFi.BSSIDstr(best).c_str(), (int)WiFi.RSSI(best));
    memcpy(apBad, cur, 6);
    WiFi.scanDelete();
    apJoin(to);
  } else { WiFi.scanDelete(); Serial.println("Rete: nessun altro access point utile"); }
}

static void wakeTask(void *) {
  WiFiUDP u;
  uint32_t lastFind = 0, n = 0, lastLog = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(150));
    if (nPan < 2 || WiFi.status() != WL_CONNECTED) continue;
    if (!haIp && (!lastFind || millis() - lastFind > 120000)) {
      lastFind = millis();
      IPAddress ip = MDNS.queryHost("homeassistant", 1500);
      if ((uint32_t)ip) haIp = (uint32_t)ip;
    }
    IPAddress to = (n++ & 1) && haIp ? IPAddress((uint32_t)haIp) : WiFi.gatewayIP();
    if (u.beginPacket(to, 9)) { u.write((uint8_t)0); u.endPacket(); }
    if (millis() - lastLog > 10000) {
      lastLog = millis();
      Serial.printf("Rete: " FW_VER " AP %s canale %d RSSI %d HA %s consumi %d s fa\n", WiFi.BSSIDstr().c_str(), (int)WiFi.channel(), (int)WiFi.RSSI(),
                    IPAddress((uint32_t)haIp).toString().c_str(), pwMs ? (int)((millis() - pwMs) / 1000) : -1);
    }
  }
}

void applyAp() {
  if (cfg.apOn) {
    if (WiFi.getMode() != WIFI_AP_STA) WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(AP_NAME, AP_PASS, WiFi.status() == WL_CONNECTED ? WiFi.channel() : 1);
  } else {
    WiFi.softAPdisconnect(true);
    if (WiFi.getMode() != WIFI_STA) WiFi.mode(WIFI_STA);
  }
}

void maintainWifi(uint32_t now) {
  static uint32_t last = 0, downSince = 0;
  if (WiFi.status() == WL_CONNECTED) {
    if (downSince && !cfg.apOn) apDirty = true;
    downSince = 0;
    return;
  }
  if (!downSince) downSince = now ? now : 1;
  if (now - downSince > 60000 && WiFi.getMode() != WIFI_AP_STA) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(AP_NAME, AP_PASS, 1);
  }
  if (now - last < 30000) return;
  last = now;
  WiFi.reconnect();
}

// BOOT tenuto 3 secondi: cancella la rete. LED blu: sfarfalla col traffico di rete.
void resetTask(void *) {
  int held = 0;
  uint32_t tick = 0;
  for (;;) {
    bool online = WiFi.status() == WL_CONNECTED;
    tick++;
    bool busy = millis() - netActivity < 400;
#ifndef CONFIG_IDF_TARGET_ESP32S3
    digitalWrite(2, online && (busy ? tick % 2 : tick % 20 == 0));
#endif
    if (tick % 50 == 0) {
      if (online) Serial.println("Wi-Fi: " + WiFi.SSID() + "  IP: " + WiFi.localIP().toString() + "  Pannello: " +
                                 (panelOk() ? "collegato" : "non collegato") + "  RAM libera: " + String(ESP.getFreeHeap() / 1024) + " KB  blocco max: " + String(ESP.getMaxAllocHeap() / 1024) + " KB  minimo: " + String(ESP.getMinFreeHeap() / 1024) + " KB");
      else Serial.println("Wi-Fi non collegato. Rete " AP_NAME ", pagina 192.168.4.1");
    }
    held = digitalRead(0) == LOW ? held + 1 : 0;
    if (held >= 30) {
      Preferences old;
      old.begin("bk");
      old.remove("ssid");
      old.remove("pass");
      old.end();
      WiFiManager wm;
      wm.resetSettings();
      Serial.println("Wi-Fi cancellato, riavvio");
      while (digitalRead(0) == LOW) delay(50);
      ESP.restart();
    }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

// Passa al nuovo firmware la rete Wi-Fi e la citta' salvate dalla versione precedente
void migrateOld() {
  Preferences old;
  old.begin("bk");
  String s = old.getString("ssid", ""), p = old.getString("pass", ""), c = old.getString("city", "");
  old.remove("ssid");
  old.remove("pass");
  old.end();
  if (nCity == 0) {
    cities[0].name = c.length() ? c : String("Modena");
    nCity = 1;
    saveCities();
  }
  if (s.length()) {
    WiFi.begin(s.c_str(), p.c_str());
    for (int i = 0; i < 60 && WiFi.status() != WL_CONNECTED; i++) delay(250);
  }
}

void setup() {
  Serial.begin(9600);
  pinMode(0, INPUT_PULLUP);
#ifndef CONFIG_IDF_TARGET_ESP32S3
  pinMode(2, OUTPUT);
#endif
  mtx = xSemaphoreCreateMutex();
  setenv("TZ", DEFAULT_TZ, 1);
  tzset();
  loadSettings();
  for (int i = 0; i < MAXP; i++) P[i].saved = prefs.getString(i ? (String("ble") + i).c_str() : "ble", "");
  big.px = (uint32_t *)allocBig(MAXPIX * 4);
  bigA.px = (uint32_t *)allocBig(MAXPIX * 4);
  bigB.px = (uint32_t *)allocBig(MAXPIX * 4);
  liveRing = (uint16_t *)allocBig((size_t)LF * MAXPIX * 2);
  applyLayout();
  curBright = cfg.brightness;

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);  // sceglie l'access point col segnale migliore, non il primo trovato
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  migrateOld();
  { Preferences hp; hp.begin("bkha", true); pwLimDay = hp.getFloat("ld", 3.3f); pwLimNight = hp.getFloat("ln", 6.0f); pwSecNorm = hp.getUShort("sc", 8); pwSecAlert = hp.getUShort("sa", 20); alexaN1 = hp.getString("n1", alexaN1); alexaN2 = hp.getString("n2", alexaN2); alexaN3 = hp.getString("n3", alexaN3); ledPct = hp.getUChar("lb", 20); if (ledPct) ledLast = ledPct; hp.end(); }
  xTaskCreate(resetTask, "reset", 2560, nullptr, 1, nullptr);

  WiFiManager wm;  // portale con ricerca delle reti e scelta della lingua
  static char langHtml[700];
  {
    static const char *NAMES[LANG_N] = {"Italiano", "English", "Espa&ntilde;ol", "Fran&ccedil;ais", "Deutsch"};
    String h = "<br/><label for='lsel'>Lingua / Language</label>"
               "<select id='lsel' onchange=\"document.getElementById('lang').value=this.value\">";
    for (int i = 0; i < LANG_N; i++)
      h += "<option value='" + String(LANG_CODE[i]) + "'" + (i == cfg.lang ? " selected" : "") + ">" + NAMES[i] + "</option>";
    h += "</select>";
    strlcpy(langHtml, h.c_str(), sizeof(langHtml));
  }
  WiFiManagerParameter langSelect(langHtml);
  WiFiManagerParameter langField("lang", "", LANG_CODE[cfg.lang], 2, "type='hidden'", WFM_NO_LABEL);
  wm.addParameter(&langSelect);
  wm.addParameter(&langField);
  wm.setConnectTimeout(20);
  wm.setConfigPortalTimeout(300);  // dopo 5 minuti riprova la rete salvata
  {  // prima prova l'access point che l'ultima volta funzionava bene
    uint8_t g[6] = {0};
    Preferences hp; hp.begin("bkha", true); size_t k = hp.getBytes("goodap", g, 6); hp.end();
    if (k == 6 && WiFi.status() != WL_CONNECTED) {
      apJoin(g);
      for (int i = 0; i < 50 && WiFi.status() != WL_CONNECTED; i++) delay(200);
      if (WiFi.status() != WL_CONNECTED) apJoin(nullptr);
      for (int i = 0; i < 50 && WiFi.status() != WL_CONNECTED; i++) delay(200);
    }
  }
  if (WiFi.status() != WL_CONNECTED && !wm.autoConnect(AP_NAME)) ESP.restart();
  WiFi.setAutoReconnect(true);
  for (int i = 0; i < LANG_N; i++)
    if (String(langField.getValue()) == LANG_CODE[i] && (i != cfg.lang || !langKnown)) {
      cfg.lang = i;
      prefs.putUChar("lang", cfg.lang);
      langKnown = true;
    }

  // Controllo (ed eventuale installazione richiesta) con Bluetooth e server web ancora spenti
  {
    bool go = prefs.getBool("updgo", false);
    if (go) prefs.remove("updgo");  // tolto subito: se qualcosa va storto non si riprova all'infinito
    updCheck();
    updCheckNow = false;
    if (go && updNew.length()) updInstall();  // se riesce riavvia; se no l'avvio prosegue normalmente
  }

  WiFi.setSleep(true);  // obbligatorio con Wi-Fi + Bluetooth
  Serial.printf("Priorita' radio al Wi-Fi: %d\n", (int)esp_coex_preference_set(ESP_COEX_PREFER_WIFI));
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
  setupWeb();
  xTaskCreatePinnedToCore(wakeTask, "sveglia", 3584, nullptr, 3, nullptr, 0);
  configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  setenv("TZ", DEFAULT_TZ, 1);  // configTime azzera il fuso: lo reimposto (Europa/Roma)
  tzset();
  applyAp();

  // Solo Bluetooth LE: la memoria del Bluetooth classico torna disponibile
#ifndef CONFIG_IDF_TARGET_ESP32S3
  esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
  esp_bt_controller_config_t bt = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
  bt.mode = ESP_BT_MODE_BLE;
  if (esp_bt_controller_init(&bt) != ESP_OK || esp_bt_controller_enable(ESP_BT_MODE_BLE) != ESP_OK)
    Serial.println("Avvio Bluetooth LE fallito");
#endif
  BLEDevice::init("OrologioBK");
  BLEDevice::getScan()->setAdvertisedDeviceCallbacks(new ScanCb(), true);
  BLEDevice::getScan()->setActiveScan(true);
  BLEDevice::getScan()->setInterval(160);
  BLEDevice::getScan()->setWindow(48);
  loopBeat = millis();
  xTaskCreatePinnedToCore(healthTask, "salute", 5120, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(weatherTask, "weather", 5120, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(updTask, "aggiorna", 10240, nullptr, 1, nullptr, 0);
  lastClockMs = millis();
  Serial.println("Pagina web: http://" + WiFi.localIP().toString() + "  http://" HOSTNAME ".local");
}

// ===================== Pagine e scorrimento =====================
int buildPages(Page *pg) {
  int n = 0;
  bool ok[MAXC];
  xSemaphoreTake(mtx, portMAX_DELAY);
  int nc = nCity, nm = nMsg;
  for (int i = 0; i < nc; i++) ok[i] = wxs[i].valid && wxs[i].haveOffset;
  bool fc = nc > 0 && wxs[0].valid && wxs[0].haveFc && cfg.fcSecs > 0 && cfg.fcOn;
  xSemaphoreGive(mtx);
  pg[n++] = Page{PG_TIME, 0};
  bool strip = nPan > 1 && pCols != pRows;  // in fila: l'ora e il meteo stanno nella stessa pagina
  if (nc > 0 && ok[0]) pg[n++] = Page{PG_WX, 0};
  if (nc > 0 && ok[0] && fc) pg[n++] = Page{PG_FC, 0};
  for (int i = 1; i < nc; i++)
    if (ok[i]) pg[n++] = Page{PG_CITY, i};
  if (pwFresh()) pg[n++] = Page{PG_POWER, 0};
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
    case PG_TIME: return (cfg.clkStyle > 0 || !engine.animating(tickNow)) && el >= cfg.timeSecs * 1000UL;
    case PG_WX: return el >= cfg.wxSecs * 1000UL;
    case PG_CITY: return el >= cfg.citySecs * 1000UL;
    case PG_FC: return el >= cfg.fcSecs * 1000UL;
    case PG_POWER:
      if (pwPin) {
        if (el < 60000UL) return false;  // oltre il limite: pagina ferma per 1 minuto
        pwPin = false;
        pwPinEnd = now;
        return true;
      }
      return el >= (powerAlert() ? pwSecAlert : pwSecNorm) * 1000UL;
    case PG_MSG: return el >= msgDurationMs(p.i);
  }
  return false;
}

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

void loop() {
  loopBeat = millis();
  {  // tiene sveglio il collegamento Wi-Fi (il router non perde piu' l'ESP32 in risparmio energetico)
    static uint32_t lastKa = 0;
    static WiFiUDP ka;
    if (WiFi.status() == WL_CONNECTED && millis() - lastKa > 2000) {
      lastKa = millis();
      if (ka.beginPacket(WiFi.gatewayIP(), 9)) { ka.write((const uint8_t *)"k", 1); ka.endPacket(); }
    }
  }
  {
    static uint32_t lastChk = 0;
    if (millis() - lastChk > 5000) {
      lastChk = millis();
      if (!server.running()) { Serial.println("Server web fermo: lo riavvio"); server.begin(); }
    }
  }
  if (setDirty) { setDirty = false; saveSettings(); }
  if (citDirty) { citDirty = false; saveCities(); }
  if (msgDirty) { msgDirty = false; xSemaphoreTake(mtx, portMAX_DELAY); saveMsgs(); xSemaphoreGive(mtx); }
  if (apDirty) { apDirty = false; applyAp(); }
  processWifiJob();
  uint32_t now = millis();
  maintainWifi(now);

  static bool wasLinked = false, greeted = false;
  if (layoutDirty) { layoutDirty = false; applyLayout(); }
  if (bleChanged && !scanning) {  // nuovo pannello scelto: lascia quello attuale e ricollega
    bleChanged = false;
    for (int i = 0; i < MAXP; i++)
      if (bleChgMask & (1 << i)) {
        if (P[i].client && P[i].client->isConnected()) P[i].client->disconnect();
        P[i].wr = nullptr;
        delete P[i].found;
        P[i].found = nullptr;
        P[i].nextTry = now;
      }
    bleChgMask = 0;
  }
  if (bleScanReq && !scanning) {
    xSemaphoreTake(mtx, portMAX_DELAY);
    bleCount = 0;
    xSemaphoreGive(mtx);
    for (int i = 0; i < MAXP; i++) { delete P[i].found; P[i].found = nullptr; }
    userScan = scanning = true;
    bleScanReq = false;
    BLEDevice::getScan()->clearResults();
    if (!BLEDevice::getScan()->start(6, scanDone, false)) userScan = scanning = false;
  }
  for (int i = 0; i < nPan; i++) {  // collega i pannelli che mancano
    if (panOk(i) || !(i == 0 || P[i].saved.length())) continue;
    if (!scanning && (P[i].found || (int32_t)(now - P[i].nextTry) >= 0)) {
      connectPanel(i);
      P[i].nextTry = millis() + 20000;
      now = millis();
    }
  }
  if (!panelOk()) {
    wasLinked = false;
    delay(5);
    return;
  }
  if (!wasLinked) {  // appena collegato: mostra l'indirizzo (una volta) e rifa' cadere i blocchi
    wasLinked = true;
    updateBrightness();
    if (!greeted) { greeted = true; showScroll("http://" + WiFi.localIP().toString(), 0x00DCFF); }
    replayFlag = true;
    lastClockMs = millis();
  }
  now = millis();
  updateBrightness();
  advanceTicks(now);
  {  // se l'ora non arriva (rete appena configurata, DNS non pronto) richiede NTP ogni 20 s
    static uint32_t ntpTry = 0;
    if (time(nullptr) < 1700000000 && WiFi.status() == WL_CONNECTED && now - ntpTry > 20000UL) {
      ntpTry = now;
      configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
      setenv("TZ", DEFAULT_TZ, 1);
      tzset();
    }
  }
  if (haMsgNew) { haMsgNew = false; if (!panelOff) { showScroll(haMsg, 0xFFD23C); now = millis(); } }

  struct tm tmv;
  if (!getLocal(tmv)) {
    if (nPan > 1) { big.clear(); textT(big, vw, "ORA...", vw / 2 - 12, vh / 2 - 3, 0xFFFFFF, 1); }
    else { screen.clear(); text(screen, "ORA...", 5, 13, 0xFFFFFF); }
    flip();
    delay(200);
    return;
  }

  {  // sincronizza l'ora interna del pannello: appena c'e' l'ora, a ogni nuova connessione e ogni 30 minuti
    static uint32_t lastSync = 0;
    static bool wasOk[MAXP] = {false};
    bool need = lastSync == 0 || millis() - lastSync > 1800000UL;
    for (int i = 0; i < nPan; i++) {
      bool ok = panOk(i);
      if (ok && (need || !wasOk[i])) { sendPanelTime(P[i], tmv); if (i == nPan - 1) lastSync = millis(); }
      wasOk[i] = ok;
    }
  }

  {  // orologio del pannello: il pannello fa da solo, l'ESP32 non manda immagini
    static uint32_t lastPc = 0;
    static bool pcWas = false;
    bool want = pcWanted(tmv);
    if (want) {
      if (!pcActive || millis() - lastPc > 60000) {
        for (int i = 0; i < nPan; i++) if (panOk(i)) sendClockMode(P[i], pcStyle, tmv);
        pcActive = true;
        lastPc = millis();
      }
      pcWas = true;
      delay(200);
      return;
    }
    pcActive = false;
    if (pcWas) {  // torna a Tetris e meteo: rimanda subito l'immagine
      pcWas = false;
      for (int i = 0; i < MAXP; i++) { P[i].lastWr = nullptr; P[i].last = 0; }
      replayFlag = true;
    }
  }

  Page pg[2 + MAXC + MAXM];
  int np = buildPages(pg);
  if (replayFlag) {
    replayFlag = false;
    tr.on = false;
    cur = Page{PG_TIME, 0};
    pageSince = now;
    forceIntro = true;
  }
  if (!tr.on && findPage(pg, np, cur) < 0) {
    cur = Page{PG_TIME, 0};
    pageSince = now;
    snapDigits(tmv);
  }
  static uint32_t alertAt = 0;
  if (pwPin && !tr.on && (cur.t != PG_POWER || !pwFresh())) { pwPin = false; pwPinEnd = now; }  // sbloccata: dati scaduti o pagina cambiata
  if (!tr.on && !pwPin && pwOver() && (pwPinEnd == 0 || now - pwPinEnd > 60000UL) && findPage(pg, np, Page{PG_POWER, 0}) >= 0) {
    pwPin = true;  // limite superato: la pagina consumi si ferma 1 minuto e lampeggia
    alertAt = now;
    if (cur.t == PG_POWER) pageSince = now;
    else { tr.on = true; tr.from = cur; tr.to = Page{PG_POWER, 0}; tr.start = now; }
  }
  if (!tr.on && cur.t != PG_POWER && !pwOver() && powerAlert() && now - alertAt > 60000UL && findPage(pg, np, Page{PG_POWER, 0}) >= 0) {
    alertAt = now;  // consumo oltre l'85% del limite: la pagina Consumi passa in primo piano
    tr.on = true; tr.from = cur; tr.to = Page{PG_POWER, 0}; tr.start = now;
  }
  if (!tr.on && np > 1 && pageDone(cur, now)) {
    Page nx = pg[(findPage(pg, np, cur) + 1) % np];
    if (nx.t == PG_TIME) snapDigits(tmv);
    if (nx.t == PG_TIME && nPan > 1 && pCols != pRows) dashOff += nPan - 1;
    tr.on = true;
    tr.from = cur;
    tr.to = nx;
    tr.start = now;
  }
  if (tr.on) {  // la pagina scorre da destra a sinistra
    float p = (float)(now - tr.start) / (float)trMs();
    if (p > 1.0f) p = 1.0f;
    if (nPan > 1) {
      paintBigPage(bigA, tr.from, now, now - pageSince, tmv);
      paintBigPage(bigB, tr.to, now, 0, tmv);
      int off = (int)lroundf(p * vw);
      for (int y = 0; y < vh; y++)
        for (int x = 0; x < vw; x++) big.px[y * vw + x] = x + off < vw ? bigA.px[y * vw + x + off] : bigB.px[y * vw + x + off - vw];
    } else {
      paintPage(cvA, tr.from, now, now - pageSince, tmv);
      paintPage(cvB, tr.to, now, 0, tmv);
      int off = (int)lroundf(p * PW);
      for (int y = 0; y < PH; y++)
        for (int x = 0; x < PW; x++) screen.px[y][x] = x + off < PW ? cvA.px[y][x + off] : cvB.px[y][x + off - PW];
    }
    flip();
    if (p >= 1.0f) {
      cur = tr.to;
      pageSince = millis();
      tr.on = false;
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
      for (int i = 0; i < 4; i++) engine.setDigit(i, d[i], tickNow, i * 4);
    } else {
      for (int i = 0; i < 4; i++) engine.setDigit(i, d[i], tickNow, 0);
    }
  }
  if (nPan > 1) paintBigPage(big, cur, now, now - pageSince, tmv);
  else paintPage(screen, cur, now, now - pageSince, tmv);
  flip();  // spedisce solo se qualcosa e' cambiato
  delay(5);
}
