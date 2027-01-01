// Copyright (c) 2026 BancoLab. Licenza PolyForm Noncommercial 1.0.0 (file LICENSE); uso commerciale: vedi COMMERCIAL.md
// Server HTTP leggero basato su esp_http_server (ESP-IDF).
// Stessa interfaccia minima di WebServer (on, arg, hasArg, send), ma gestisce piu' connessioni
// insieme: una connessione inattiva del browser non blocca piu' le altre richieste.
#pragma once
#include <Arduino.h>
#include <esp_http_server.h>
#include <lwip/sockets.h>
#include <functional>
#include <vector>
#include <Update.h>

static volatile bool otaActive = false;  // aggiornamento in arrivo: chi disegna sui pannelli si ferma e lascia la radio al Wi-Fi

class FastServer {
 public:
  typedef std::function<void()> Handler;

  void on(const char *uri, int m, Handler h) { routes.push_back({uri, m, h, false}); }
  void onPrefix(const char *uri, int m, Handler h) { routes.push_back({uri, m, h, true}); }  // vale per tutti i percorsi che iniziano cosi'
  const String &path() const { return curPath; }   // percorso della richiesta in corso (senza query)
  const String &rawBody() const { return body; }   // corpo grezzo di POST/PUT (es. JSON)
  void onNotFound(Handler h) { notFound = h; }

  bool running() const { return h != nullptr; }
  volatile uint32_t lastHit = 0;  // ultima richiesta servita
  uint32_t peerIP() const {  // indirizzo IPv4 di chi ha fatto la richiesta in corso (0 = sconosciuto)
    if (!req) return 0;
    struct sockaddr_in6 sa; socklen_t l = sizeof(sa);
    if (getpeername(httpd_req_to_sockfd(req), (struct sockaddr *)&sa, &l) != 0) return 0;
    if (sa.sin6_family == AF_INET) return ((struct sockaddr_in *)&sa)->sin_addr.s_addr;
    return sa.sin6_addr.un.u32_addr[3];
  }
  void begin() {
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.server_port = 80;
    cfg.stack_size = 6144;
    cfg.core_id = 0;
    cfg.max_open_sockets = 3;
    cfg.lru_purge_enable = true;  // chiude da sola le connessioni vecchie
    cfg.recv_wait_timeout = 4;
    cfg.send_wait_timeout = 4;
    cfg.uri_match_fn = httpd_uri_match_wildcard;
    // risposte subito, senza aspettare l'ACK ritardato del browser (Nagle): meno latenza sui comandi
    cfg.open_fn = [](httpd_handle_t, int fd) -> esp_err_t {
      int one = 1;
      setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
      return ESP_OK;
    };
    cfg.max_uri_handlers = 6;
    { esp_err_t e = httpd_start(&h, &cfg); Serial.printf("Server web: %s (%d) RAM %u\n", e == ESP_OK ? "avviato" : "ERRORE", (int)e, (unsigned)ESP.getFreeHeap()); if (e != ESP_OK) { h = nullptr; return; } }
    httpd_uri_t g = {"/*", HTTP_GET, dispatch, this, false, false, nullptr};
    httpd_uri_t p = {"/*", HTTP_POST, dispatch, this, false, false, nullptr};
    httpd_uri_t u = {"/*", HTTP_PUT, dispatch, this, false, false, nullptr};
    httpd_register_uri_handler(h, &g);
    httpd_register_uri_handler(h, &p);
    httpd_register_uri_handler(h, &u);
  }

  bool hasArg(const char *name) const { return find(name, nullptr); }
  String arg(const char *name) const {
    String v;
    find(name, &v);
    return v;
  }

  void send(int code, const char *type, const String &body) {
    if (!req) return;
    httpd_resp_set_status(req, statusText(code));
    httpd_resp_set_type(req, type);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_send(req, body.c_str(), body.length());
  }
  void send(int code, const char *type, const char *body) { send(code, type, String(body)); }
  void sendRaw(int code, const char *type, const char *data, size_t len) {
    if (!req) return;
    httpd_resp_set_status(req, statusText(code));
    httpd_resp_set_type(req, type);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_send(req, data, len);
  }

  void sendGz(const uint8_t *data, unsigned len) {
    if (!req) return;
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    httpd_resp_send(req, (const char *)data, len);
  }

 private:
  struct Route {
    const char *uri;
    int method;
    Handler fn;
    bool prefix;
  };
  std::vector<Route> routes;
  Handler notFound;
  httpd_handle_t h = nullptr;
  httpd_req_t *req = nullptr;
  String params;  // "a=1&b=2" (query + corpo)
  String body;    // corpo grezzo
  String curPath;

  static const char *statusText(int c) {
    switch (c) {
      case 200: return "200 OK";
      case 400: return "400 Bad Request";
      case 404: return "404 Not Found";
      case 409: return "409 Conflict";
      default: return "500 Internal Server Error";
    }
  }

  static int hexv(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  }
  static String decode(const String &in) {
    String o;
    o.reserve(in.length());
    for (unsigned i = 0; i < in.length(); i++) {
      char c = in[i];
      if (c == '+') o += ' ';
      else if (c == '%' && i + 2 < in.length() + 0 && hexv(in[i + 1]) >= 0 && hexv(in[i + 2]) >= 0) {
        o += (char)(hexv(in[i + 1]) * 16 + hexv(in[i + 2]));
        i += 2;
      } else o += c;
    }
    return o;
  }
  bool find(const char *name, String *out) const {
    unsigned n = strlen(name), i = 0, L = params.length();
    while (i < L) {
      int amp = params.indexOf('&', i);
      unsigned end = amp < 0 ? L : (unsigned)amp;
      int eq = params.indexOf('=', i);
      unsigned ke = (eq < 0 || (unsigned)eq > end) ? end : (unsigned)eq;
      if (ke - i == n && strncmp(params.c_str() + i, name, n) == 0) {
        if (out) *out = (ke < end) ? decode(params.substring(ke + 1, end)) : String("");
        return true;
      }
      i = end + 1;
    }
    return false;
  }

  void doOta() {
    size_t total = req->content_len;
    if (total < 200000 || total > 3000000) { send(400, "text/plain", "File non valido: serve BKLightClock.ino.bin"); return; }
    uint8_t *buf = (uint8_t *)malloc(2048);
    if (!buf) { send(500, "text/plain", "Memoria insufficiente"); return; }
    size_t got = 0, fill = 0;
    int idle = 0;
    bool ok = true, started = false;
    while (got < total && ok) {
      int k = httpd_req_recv(req, (char *)buf + fill, (total - got > 2048 - fill ? 2048 - fill : total - got));
      if (k == HTTPD_SOCK_ERR_TIMEOUT) { if (++idle > 10) ok = false; continue; }
      if (k <= 0) { ok = false; break; }
      idle = 0;
      fill += k;
      if (!started) {
        if (fill < 64 && got + fill < total) continue;
        // un'immagine di programma contiene la firma 0xABCD5432 a offset 32: scarta file unione/bootloader
        if (buf[0] != 0xE9 || buf[32] != 0x32 || buf[33] != 0x54 || buf[34] != 0xCD || buf[35] != 0xAB) {
          free(buf);
          send(400, "text/plain", "Non e' il file del programma: usa BKLightClock.ino.bin (non il bootloader ne' l'immagine unita)");
          return;
        }
        if (!Update.begin(total, U_FLASH)) { free(buf); send(500, "text/plain", "Spazio insufficiente"); return; }
        started = true;
      }
      if (Update.write(buf, fill) != fill) { ok = false; break; }
      got += fill;
      fill = 0;
    }
    free(buf);
    if (!ok || !started || !Update.end(true)) {
      if (started) Update.abort();
      send(500, "text/plain", "Aggiornamento non riuscito: la scheda resta con il programma di prima");
      return;
    }
    send(200, "application/json", "{\"ok\":true}");
    xTaskCreate([](void *) { vTaskDelay(1500 / portTICK_PERIOD_MS); ESP.restart(); }, "otaR", 2048, nullptr, 1, nullptr);
  }

  static esp_err_t dispatch(httpd_req_t *r) {
    FastServer *s = (FastServer *)r->user_ctx;
    s->req = r;
    s->lastHit = millis();
    s->params = "";
    s->body = "";
    // percorso senza query
    String path = r->uri;
    int q = path.indexOf('?');
    if (q >= 0) {
      s->params = path.substring(q + 1);
      path = path.substring(0, q);
    }
    s->curPath = path;
    // aggiornamento del firmware via Wi-Fi: il file .bin arriva a pezzi direttamente in flash
    if (r->method == HTTP_POST && path == "/api/ota") {
      otaActive = true;
      s->doOta();
      otaActive = false;
      s->req = nullptr;
      return ESP_OK;
    }
    // corpo (POST, form urlencoded), massimo 24 KB
    if ((r->method == HTTP_POST || r->method == HTTP_PUT) && r->content_len > 0) {
      size_t n = r->content_len > 24576 ? 24576 : r->content_len;
      char *buf = (char *)malloc(n + 1);
      if (buf) {
        size_t got = 0;
        while (got < n) {
          int k = httpd_req_recv(r, buf + got, n - got);
          if (k <= 0) {
            if (k == HTTPD_SOCK_ERR_TIMEOUT) continue;
            break;
          }
          got += k;
        }
        buf[got] = 0;
        s->body = buf;
        if (s->params.length()) s->params += '&';
        s->params += buf;
        free(buf);
      }
    }
    for (auto &rt : s->routes)
      if (!rt.prefix && path == rt.uri && rt.method == (int)r->method) {
        rt.fn();
        s->req = nullptr;
        return ESP_OK;
      }
    for (auto &rt : s->routes)
      if (rt.prefix && path.startsWith(rt.uri) && rt.method == (int)r->method) {
        rt.fn();
        s->req = nullptr;
        return ESP_OK;
      }
    if (s->notFound) s->notFound();
    else s->send(404, "text/plain", "Non trovato");
    s->req = nullptr;
    return ESP_OK;
  }
};
