// Copyright (c) 2026 BancoLab. Licenza PolyForm Noncommercial 1.0.0 (file LICENSE); uso commerciale: vedi COMMERCIAL.md
// Disegno delle pagine 32x32. C++ puro: lo stesso codice genera l'anteprima sul computer.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const int PW = 32, PH = 32;
struct Canvas {
  uint32_t px[PH][PW];
  void clear() { memset(px, 0, sizeof(px)); }
  void put(int x, int y, uint32_t c) { if ((unsigned)x < PW && (unsigned)y < PH) px[y][x] = c; }
  void rect(int x, int y, int w, int h, uint32_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) put(x + i, y + j, c); }
  void disc(int cx, int cy, int r, uint32_t c) {
    for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) if (x * x + y * y <= r * r + r / 2) put(cx + x, cy + y, c);
  }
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
};

// Schermo grande (piu' pannelli): w x h pixel, fino a 4096 in tutto
struct BigCv {
  uint32_t *px = nullptr;
  int w = PW, h = PH;
  void clear() { if (px) memset(px, 0, (size_t)w * h * 4); }
  void put(int x, int y, uint32_t c) { if (px && (unsigned)x < (unsigned)w && (unsigned)y < (unsigned)h) px[y * w + x] = c; }
  void rect(int x, int y, int rw, int rh, uint32_t c) { for (int j = 0; j < rh; j++) for (int i = 0; i < rw; i++) put(x + i, y + j, c); }
};

// ---------- Testo 3x5 ----------
static const char *CHARS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-+%.,!?:'/";
static const uint16_t GL[] = {
    075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717,
    025755, 065656, 034443, 065556, 074647, 074644, 034553, 055755, 072227, 011152, 055655, 044447, 057755, 065555, 025552,
    065644, 025563, 065655, 034216, 072222, 055557, 055552, 055775, 055255, 055222, 071247,
    000700, 002720, 051245, 000002, 000024, 022202, 071202, 002020, 022000, 011244};
static inline int textW(const char *s, int sc = 1) { return (int)strlen(s) * 4 * sc - sc; }
template <class C>
static inline int textT(C &g, int W, const char *s, int x, int y, uint32_t col, int sc = 1) {
  for (; *s; s++, x += 4 * sc) {
    char ch = *s >= 'a' && *s <= 'z' ? *s - 32 : *s;
    const char *f = strchr(CHARS, ch);
    if (!f || x < -3 * sc || x >= W) continue;
    uint16_t gl = GL[f - CHARS];
    for (int i = 0; i < 15; i++)
      if (gl & (1 << (14 - i))) g.rect(x + (i % 3) * sc, y + (i / 3) * sc, sc, sc, col);
  }
  return x;
}
static inline int text(Canvas &g, const char *s, int x, int y, uint32_t col, int sc = 1) { return textT(g, PW, s, x, y, col, sc); }
// testo centrato; se non ci sta scorre avanti e indietro
static inline void title(Canvas &g, const char *s, int y, uint32_t col, uint32_t t) {
  int w = textW(s);
  int x = (PW - w) / 2;
  if (w > PW) {
    int steps = w - PW, pause = 12, cycle = 2 * (steps + pause);
    int i = (int)((t / 120) % cycle);
    x = -(i < pause ? 0 : i < pause + steps ? i - pause : i < 2 * pause + steps ? steps : steps - (i - 2 * pause - steps));
  }
  text(g, s, x, y, col);
}

// ---------- Icone meteo animate ----------
enum Scene { S_CLEAR, S_PARTLY, S_CLOUDY, S_FOG, S_RAIN, S_DRIZZLE, S_SNOW, S_STORM };
static inline Scene sceneOf(int code) {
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
static inline void cloud(Canvas &g, int x, int y, uint32_t c) {
  g.disc(x - 5, y + 1, 3, c);
  g.disc(x, y - 1, 5, c);
  g.disc(x + 5, y + 1, 3, c);
  g.rect(x - 5, y + 1, 11, 4, c);
}
static inline void sun(Canvas &g, int cx, int cy, int r, float r1, float r2, uint32_t t) {
  float base = t / 1800.0f;
  for (int i = 0; i < 8; i++) {
    float a = base + i * 0.7853982f;
    g.line(cx + lroundf(cosf(a) * r1), cy + lroundf(sinf(a) * r1), cx + lroundf(cosf(a) * r2), cy + lroundf(sinf(a) * r2), 0xFFA000);
  }
  g.disc(cx, cy, r, 0xFFD200);
}
static inline void moon(Canvas &g, int cx, int cy, int r) {
  g.disc(cx, cy, r, 0xEBEBBE);
  g.disc(cx + r / 2 + 1, cy - r / 3, r - 1, 0);
}
static inline void stars(Canvas &g, uint32_t t) {
  const int sx[3] = {25, 5, 27}, sy[3] = {9, 20, 21};
  for (int i = 0; i < 3; i++) {
    float k = 0.5f + 0.5f * sinf(t / 300.0f + i * 2.1f);
    uint32_t v = 70 + (uint32_t)(185 * k), c = (v << 16) | (v << 8) | (v * 8 / 10);
    g.put(sx[i], sy[i], c);
    if (k > 0.75f) { g.put(sx[i] - 1, sy[i], c); g.put(sx[i] + 1, sy[i], c); g.put(sx[i], sy[i] - 1, c); g.put(sx[i], sy[i] + 1, c); }
  }
}
static inline void rain(Canvas &g, int n, uint32_t t) {
  for (int i = 0; i < n; i++) {
    int x = 9 + i * (13 / (n - 1)), y = 17 + (int)((t / 110 + i * 3) % 7);
    g.put(x, y, 0x1E468C);
    g.rect(x, y + 1, 1, 2, 0x3C8CFF);
  }
}
static inline void scene(Canvas &g, int code, bool day, uint32_t t) {
  const int cx = 15, cy = 15;
  int drift = lroundf(sinf(t / 1500.0f) * 2);
  switch (sceneOf(code)) {
    case S_CLEAR:
      if (day) sun(g, cx, cy, 5, 7.5f, 9.5f, t);
      else { moon(g, cx, cy, 7); stars(g, t); }
      break;
    case S_PARTLY:
      if (day) sun(g, cx - 4, cy - 3, 4, 5.5f, 7.5f, t);
      else { moon(g, cx - 4, cy - 3, 5); stars(g, t); }
      cloud(g, cx + 2 + drift, cy + 3, 0xCDD2DC);
      break;
    case S_CLOUDY:
      cloud(g, cx - 3 - drift, cy - 3, 0x788291);
      cloud(g, cx + 2 + drift, cy + 3, 0xC8CDD7);
      break;
    case S_FOG:
      for (int i = 0; i < 4; i++) {
        int y = cy - 7 + i * 5, x = cx - 7 + lroundf(sinf(t / 900.0f + i * 1.3f) * 3);
        g.rect(x, y, 14, 1, 0x96A0AA);
        g.rect(x + 4, y + 2, 8, 1, 0x555C64);
      }
      break;
    case S_DRIZZLE: cloud(g, cx + drift, cy - 3, 0x96A0AF); rain(g, 3, t); break;
    case S_RAIN: cloud(g, cx + drift, cy - 3, 0x697387); rain(g, 5, t); break;
    case S_SNOW:
      cloud(g, cx + drift, cy - 3, 0xAAB4C3);
      for (int i = 0; i < 5; i++)
        g.put(8 + i * 4 + lroundf(sinf(t / 400.0f + i) * 1.5f), 18 + (int)((t / 220 + i * 3) % 8), 0xE6F0FF);
      break;
    case S_STORM: {
      bool flash = ((t / 120) % 10) < 3;
      cloud(g, cx + drift, cy - 3, flash ? 0xAAAFBE : 0x505564);
      rain(g, 3, t);
      if (flash) { g.line(cx + 2, cy + 2, cx - 1, cy + 6, 0xFFE600); g.rect(cx - 1, cy + 6, 4, 1, 0xFFE600); g.line(cx + 2, cy + 7, cx - 1, cy + 11, 0xFFE600); }
      break;
    }
  }
}
static inline uint32_t tempColor(float tc) {
  return tc < 0 ? 0x82BEFF : tc < 10 ? 0x3CA0FF : tc < 18 ? 0x00CDCD : tc < 25 ? 0x5AE15A : tc < 31 ? 0xFFAA00 : 0xFF4628;
}
static inline uint32_t humColor(int h) { return h < 30 ? 0xFF9600 : h < 60 ? 0x00CDFF : 0x2878FF; }

struct View {
  const char *name;
  float tempC;
  int shown;  // temperatura nell'unita' scelta
  int hum, code;
  bool day;
};
static inline int degValue(Canvas &g, int v, int x, int y, uint32_t c) {
  char b[8];
  snprintf(b, sizeof(b), "%d", v);
  x = text(g, b, x, y, c);
  g.rect(x, y, 2, 2, c);
  return x + 3;
}
// Icona 7x7 per la pagina delle altre citta'
static inline void miniIcon(Canvas &g, int code, bool day, int x, int y, uint32_t t) {
  Scene s = sceneOf(code);
  int f4 = (t / 160) % 4, f2 = (t / 300) % 2;
  static const int DR[8] = {0, 1, 2, 2, 2, 1, 0, 0};
  int dx0 = s != S_CLEAR ? DR[(t / 260) % 8] : 0;  // le nuvole vanno avanti e indietro di 2 punti
  auto mc = [&](int cx, int cy, uint32_t c) { g.rect(cx + 1, y + cy + 2, 7, 3, c); g.rect(cx + 2, y + cy + 1, 4, 1, c); g.rect(cx, y + cy + 3, 9, 1, c); };
  if (s == S_CLEAR) {
    if (!day) {
      moon(g, x + 4, y + 4, 3);
      const uint32_t c = f4 < 2 ? 0xFFFFFF : 0x606060;
      g.put(x + 8, y + 1, c);
      g.put(x, y + 7, f4 < 2 ? 0x606060 : 0xFFFFFF);
      return;
    }
    g.disc(x + 4, y + 4, 2, f2 ? 0xFFE040 : 0xFFD200);
    const uint32_t r = 0xFFA000;
    if (f2) {  // raggi in croce
      g.put(x + 4, y, r); g.put(x + 4, y + 8, r); g.put(x, y + 4, r); g.put(x + 8, y + 4, r);
      g.put(x + 4, y + 1, 0x805000); g.put(x + 4, y + 7, 0x805000); g.put(x + 1, y + 4, 0x805000); g.put(x + 7, y + 4, 0x805000);
    } else {  // raggi in diagonale
      g.put(x + 1, y + 1, r); g.put(x + 7, y + 1, r); g.put(x + 1, y + 7, r); g.put(x + 7, y + 7, r);
      g.put(x + 2, y + 2, 0x805000); g.put(x + 6, y + 2, 0x805000); g.put(x + 2, y + 6, 0x805000); g.put(x + 6, y + 6, 0x805000);
    }
  } else if (s == S_PARTLY) {
    g.disc(x + 2, y + 2, 2, day ? (f2 ? 0xFFE040 : 0xFFD200) : 0xEBEBBE);
    if (day) { g.put(x + (f2 ? 0 : 3), y, 0xFFA000); g.put(x, y + (f2 ? 3 : 0), 0xFFA000); }
    mc(x + dx0, 2, 0xCDD2DC);
  } else if (s == S_CLOUDY) {
    mc(x + 2 - dx0, 0, 0x788291);
    mc(x + dx0, 2, 0xC8CDD7);
  } else if (s == S_FOG) {
    for (int i = 0; i < 4; i++) {
      int o = (int)((t / 220 + i * 3) % 6) - 3;
      g.rect(x + 1 + (o < 0 ? -o : o) - 1 + (i % 2), y + 1 + i * 2, 6, 1, i % 2 ? 0x96A0AA : 0x6A737C);
    }
  } else {
    mc(x + 1 + dx0 / 2, 0, s == S_STORM ? 0x555B6E : 0x78829B);
    uint32_t c = s == S_SNOW ? 0xF0F5FF : 0x3C8CFF;
    for (int k = 0; k < 3; k++) {
      int px = x + 1 + k * 3 + (s == S_SNOW ? ((f4 + k) % 3 == 0 ? 1 : 0) : 0);
      int ph = (int)((t / (s == S_SNOW ? 260 : 130) + k * 2) % 4);  // posizione verticale: la goccia cade
      g.put(px, y + 5 + ph, c);
      if (s != S_SNOW && ph > 0) g.put(px, y + 4 + ph, 0x1E468C);
    }
    if (s == S_STORM && (t / 140) % 7 < 2) {  // lampo
      g.put(x + 5, y + 4, 0xFFE600); g.put(x + 4, y + 5, 0xFFE600); g.put(x + 5, y + 5, 0xFFE600); g.put(x + 4, y + 6, 0xFFE600); g.put(x + 3, y + 7, 0xFFE600);
    }
  }
}
// Meteo della citta' principale: nome, temperatura e umidita' grandi, icona piccola e quasi ferma
static inline void pageWeather(Canvas &g, const View &w, uint32_t t) {
  g.clear();
  title(g, w.name, 0, 0xEBF0FF, t);
  char b[8];
  snprintf(b, sizeof(b), "%d", w.shown);
  int total = textW(b, 2) + 4;  // cifre + spazio + simbolo dei gradi
  uint32_t tc = tempColor(w.tempC);
  int x = (PW - total) / 2;
  if (total <= 19) {  // c'e' posto per l'icona a sinistra
    x = PW - total;
    miniIcon(g, w.code, w.day, 0, 8, t);
  }
  x = text(g, b, x, 7, tc, 2);
  g.rect(x, 7, 2, 2, tc);
  snprintf(b, sizeof(b), "%d%%", w.hum > 99 ? 99 : w.hum);
  text(g, b, (PW - textW(b, 2)) / 2, 19, humColor(w.hum), 2);
}
// Altre citta': nome, ora locale grande, icona, temperatura e umidita'
static inline void pageCity(Canvas &g, const View &w, int h, int m, bool blink, uint32_t t) {
  g.clear();
  title(g, w.name, 0, 0xEBF0FF, t);
  char b[8];
  if (h >= 0) {
    snprintf(b, sizeof(b), "%2d", h);
    for (int i = 0; i < 2; i++) { char c[2] = {b[i], 0}; text(g, c, 1 + i * 7, 7, 0xFFE150, 2); }
    snprintf(b, sizeof(b), "%02d", m);
    for (int i = 0; i < 2; i++) { char c[2] = {b[i], 0}; text(g, c, 18 + i * 7, 7, 0xFFE150, 2); }
  }
  if (blink) { g.rect(15, 9, 2, 2, 0x00E1FF); g.rect(15, 13, 2, 2, 0x00E1FF); }
  miniIcon(g, w.code, w.day, 2, 21, t);
  degValue(g, w.shown, 17, 20, tempColor(w.tempC));
  snprintf(b, sizeof(b), "%d%%", w.hum > 99 ? 99 : w.hum);
  text(g, b, 17, 27, humColor(w.hum));
}
// Messaggio scorrevole: size 1 = lettere 6x10, size 2 = lettere 9x15
static inline void pageMsg(Canvas &g, const char *s, uint32_t rgb, int size, int scrolled) {
  g.clear();
  int sc = size == 2 ? 3 : 2;
  text(g, s, PW - scrolled, (PH - 5 * sc) / 2, rgb, sc);
}
// Immagine/emoji scorrevole: iw x 32, RGB565; il nero resta trasparente (si vede lo sfondo)
static inline void pageImg(Canvas &g, const uint16_t *img, int iw, int scrolled) {
  g.clear();
  if (!img) return;
  int x0 = PW - scrolled;
  for (int c = 0; c < iw; c++) {
    int x = x0 + c;
    if ((unsigned)x >= PW) continue;
    for (int y = 0; y < PH; y++) {
      uint16_t v = img[y * iw + c];
      if (!v) continue;
      uint32_t r = ((v >> 11) & 31) * 255 / 31, gg = ((v >> 5) & 63) * 255 / 63, b = (v & 31) * 255 / 31;
      g.px[y][x] = (r << 16) | (gg << 8) | b;
    }
  }
}
// Versioni per lo schermo grande: K = fattore di ingrandimento (righe di pannelli)
static inline void pageMsgBig(BigCv &g, const char *s, uint32_t rgb, int size, int scrolled, int K) {
  g.clear();
  int sc = (size == 2 ? 3 : 2) * K;
  textT(g, g.w, s, g.w - scrolled, (g.h - 5 * sc) / 2, rgb, sc);
}
static inline void pageImgBig(BigCv &g, const uint16_t *img, int iw, int x0, int K) {
  g.clear();
  if (!img) return;
  for (int c = 0; c < iw; c++)
    for (int kx = 0; kx < K; kx++) {
      int x = x0 + c * K + kx;
      if ((unsigned)x >= (unsigned)g.w) continue;
      for (int y = 0; y < PH; y++) {
        uint16_t v = img[y * iw + c];
        if (!v) continue;
        uint32_t r = ((v >> 11) & 31) * 255 / 31, gg = ((v >> 5) & 63) * 255 / 63, b = (v & 31) * 255 / 31, col = (r << 16) | (gg << 8) | b;
        for (int ky = 0; ky < K; ky++) g.put(x, y * K + ky, col);
      }
    }
}
// copia un Canvas 32x32 ingrandito K volte con l'angolo in (ox, oy)
static inline void blitScaled(BigCv &g, const Canvas &c, int ox, int oy, int K) {
  for (int y = 0; y < PH; y++)
    for (int x = 0; x < PW; x++) {
      uint32_t v = c.px[y][x];
      if (!v) continue;
      for (int j = 0; j < K; j++) for (int i = 0; i < K; i++) g.put(ox + x * K + i, oy + y * K + j, v);
    }
}
static inline int msgWidth(const char *s, int size) { return (int)strlen(s) * 4 * (size == 2 ? 3 : 2); }
// Pagina dell'ora: le cifre le disegna il motore Tetris, qui il resto
static inline void clockExtras(Canvas &g, bool colon, bool pm, const char *day, const char *month) {
  if (colon) { g.rect(15, 7, 2, 2, 0xFFFFFF); g.rect(15, 11, 2, 2, 0xFFFFFF); }
  text(g, day, (PW - textW(day)) / 2, 20, 0x32D0FF);
  text(g, month, (PW - textW(month)) / 2, 26, 0x8A8A99);
  if (pm) g.rect(31, 18, 1, 1, 0x00E1FF);
}
static const char *const DAYN[5][7] = {{"DOM", "LUN", "MAR", "MER", "GIO", "VEN", "SAB"}, {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"},
    {"DOM", "LUN", "MAR", "MIE", "JUE", "VIE", "SAB"}, {"DIM", "LUN", "MAR", "MER", "JEU", "VEN", "SAM"}, {"SON", "MON", "DIE", "MIT", "DON", "FRE", "SAM"}};
static const char *const MONN[5][12] = {{"GEN", "FEB", "MAR", "APR", "MAG", "GIU", "LUG", "AGO", "SET", "OTT", "NOV", "DIC"},
    {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"}, {"ENE", "FEB", "MAR", "ABR", "MAY", "JUN", "JUL", "AGO", "SEP", "OCT", "NOV", "DIC"},
    {"JAN", "FEV", "MAR", "AVR", "MAI", "JUN", "JUL", "AOU", "SEP", "OCT", "NOV", "DEC"}, {"JAN", "FEB", "MAR", "APR", "MAI", "JUN", "JUL", "AUG", "SEP", "OKT", "NOV", "DEZ"}};

// ---------- Previsioni dei prossimi 4 giorni: giorno, mini icona 5x5, massima e minima ----------
struct FcView {
  int wd[4], code[4], mx[4], mn[4];  // giorno della settimana (0=dom), codice meteo, massima e minima nell'unita' scelta
  float mxC[4], mnC[4];              // gli stessi valori in gradi Celsius, per i colori
};
static inline void fcIcon(Canvas &g, int code, int x, int y, uint32_t t) {
  const uint32_t Y = 0xFFD200, O = 0xFFA000, C = 0xC8CDD7, G = 0x78829B, F = 0x96A0AA, B = 0x3C8CFF, S = 0xF0F5FF, L = 0xFFE600;
  const int f2 = (t / 450) % 2, dx = ((t / 600) % 4 == 1 || (t / 600) % 4 == 2) ? 1 : 0;
  auto P = [&](int i, int j, uint32_t c) { g.put(x + i, y + j, c); };
  auto R = [&](int i, int j, int w, uint32_t c) { for (int k = 0; k < w; k++) P(i + k, j, c); };
  switch (sceneOf(code)) {
    case S_CLEAR:  // i raggi passano da croce a diagonale
      g.rect(x + 1, y + 1, 3, 3, f2 ? 0xFFE040 : Y);
      if (f2) { P(2, 0, O); P(0, 2, O); P(4, 2, O); P(2, 4, O); }
      else { P(0, 0, O); P(4, 0, O); P(0, 4, O); P(4, 4, O); }
      break;
    case S_PARTLY:  // sole che respira e nuvola che va avanti e indietro
      g.rect(x, y, 2, 2, f2 ? 0xFFE040 : Y);
      P(f2 ? 2 : 0, f2 ? 0 : 2, O);
      R(dx + 1, 2, 2, C); R(dx, 3, 4, C); R(dx, 4, 4, C);
      break;
    case S_CLOUDY:  // due nuvole che si incrociano
      R(dx + 1, 0, 2, G); R(dx, 1, 4, G);
      R(1 - dx + 1, 2, 2, C); R(1 - dx, 3, 4, C); R(1 - dx, 4, 4, C);
      break;
    case S_FOG:
      for (int i = 0; i < 3; i++) R(((t / 350 + i) % 4 < 2 ? 0 : 1) + (i % 2), i * 2, 4, i % 2 ? 0x6A737C : F);
      break;
    case S_RAIN:
      R(2, 0, 2, G); R(1, 1, 4, G); R(0, 2, 5, G);
      if (f2) { P(1, 3, B); P(3, 3, B); P(0, 4, B); P(4, 4, B); } else { P(0, 3, B); P(4, 3, B); P(1, 4, B); P(3, 4, B); }
      break;
    case S_DRIZZLE:
      R(2, 0, 2, G); R(1, 1, 4, G); R(0, 2, 5, G);
      if (f2) { P(1, 3, B); P(3, 4, B); } else { P(3, 3, B); P(1, 4, B); }
      break;
    case S_SNOW:
      R(2, 0, 2, C); R(1, 1, 4, C); R(0, 2, 5, C);
      if (f2) { P(1, 3, S); P(3, 3, S); P(2, 4, S); } else { P(2, 3, S); P(1, 4, S); P(3, 4, S); }
      break;
    case S_STORM: {
      bool fl = (t / 160) % 5 < 2;
      uint32_t cc = fl ? 0xAAAFBE : G;
      R(2, 0, 2, cc); R(1, 1, 4, cc); R(0, 2, 5, cc);
      if (fl) { P(2, 3, L); P(3, 3, L); P(1, 4, L); }
      break;
    }
  }
}
static inline void pageForecast(Canvas &g, const FcView &f, int lang, uint32_t t = 0) {
  g.clear();
  for (int r = 0; r < 4; r++) {
    int y = 1 + r * 8;
    bool we = f.wd[r] == 0 || f.wd[r] == 6;
    text(g, DAYN[lang][f.wd[r]], 0, y + 1, we ? 0xFFB050 : 0xEBF0FF);
    fcIcon(g, f.code[r], 11, y + 1, t);
    char b[8];
    snprintf(b, sizeof(b), "%d", f.mx[r]);
    text(g, b, 24 - textW(b), y + 1, tempColor(f.mxC[r]));
    snprintf(b, sizeof(b), "%d", f.mn[r]);
    text(g, b, 32 - textW(b), y + 1, tempColor(f.mnC[r]));
    if (r < 3) g.rect(0, y + 7, 32, 1, 0x14141E);
  }
}
// Variante: i 4 giorni nei 4 angoli (2x2): giorno in alto, a sinistra l'icona, a destra massima e minima una sopra l'altra
static inline void pageForecast4(Canvas &g, const FcView &f, int lang, uint32_t t = 0) {
  g.clear();
  for (int r = 0; r < 4; r++) {
    int x0 = (r % 2) * 16, y0 = (r / 2) * 16;
    bool we = f.wd[r] == 0 || f.wd[r] == 6;
    text(g, DAYN[lang][f.wd[r]], x0 + 2, y0, we ? 0xFFB050 : 0xEBF0FF);
    fcIcon(g, f.code[r], x0 + 1, y0 + 8, t);
    char b[8];
    snprintf(b, sizeof(b), "%d", f.mx[r]);
    text(g, b, x0 + 15 - textW(b), y0 + 6, tempColor(f.mxC[r]));
    snprintf(b, sizeof(b), "%d", f.mn[r]);
    text(g, b, x0 + 15 - textW(b), y0 + 11, tempColor(f.mnC[r]));
  }
  g.rect(15, 0, 1, 32, 0x14141E);
}

// ---------- Stili alternativi dell'orologio (0 = Tetris, disegnato dal motore a blocchi) ----------
#define CLK_STYLES 8  // 0 Tetris, 1 digitale grande, 2 sette segmenti, 3 con secondi, 4 analogico classico, 5 analogico minimale, 6 analogico con data, 7 tutto schermo
#define CLK_FONTS 4   // 0 standard (a blocchi), 1 sottile, 2 grassetto, 3 corsivo
// colori di partenza di ogni stile: colore 1, 2 e 3 (il loro uso cambia da stile a stile)
static inline void clkDefaults(int style, uint32_t *c) {
  static const uint32_t D[CLK_STYLES][3] = {{0xFFFFFF, 0x32D0FF, 0xFF5A5A}, {0xFFFFFF, 0x32D0FF, 0xFF5A5A}, {0xFF2A1E, 0xFF8C28, 0xFF2A1E}, {0x5AE15A, 0xFFAA00, 0x8A8A99},
                                            {0xFFFFFF, 0x32D0FF, 0xFF3C3C}, {0xFFFFFF, 0x32D0FF, 0xFF3C3C}, {0xFFFFFF, 0x32D0FF, 0xFF3C3C}, {0xFFFFFF, 0x32D0FF, 0xFF5A5A}};
  for (int i = 0; i < 3; i++) c[i] = D[style < 0 || style >= CLK_STYLES ? 1 : style][i];
}
static inline uint32_t dimc(uint32_t c, int num, int den) {
  return ((((c >> 16) & 255) * num / den) << 16) | ((((c >> 8) & 255) * num / den) << 8) | ((c & 255) * num / den);
}
static inline void clkDateText(Canvas &g, const struct tm &t, int lang, int y, uint32_t col) {
  char b[16];
  snprintf(b, sizeof(b), "%s %d", DAYN[lang][t.tm_wday], t.tm_mday);
  text(g, b, (PW - textW(b)) / 2, y, col);
}
// Cifra disegnata in una scatola w x h con il carattere scelto. Il carattere standard e' quello a blocchi 3x5;
// gli altri sono tracciati con linee (sottile = 1 punto, grassetto = piu' punti, corsivo = inclinato)
static inline void clkGlyph(Canvas &g, int d, int x, int y, int w, int h, int font, uint32_t c) {
  d = d < 0 ? 0 : d % 10;
  if (font <= 0 || font >= CLK_FONTS) {
    const char *f = strchr(CHARS, '0' + d);
    uint16_t gl = GL[f - CHARS];
    for (int i = 0; i < 15; i++)
      if (gl & (1 << (14 - i))) {
        int cx = i % 3, cy = i / 3;
        g.rect(x + cx * w / 3, y + cy * h / 5, (cx + 1) * w / 3 - cx * w / 3, (cy + 1) * h / 5 - cy * h / 5, c);
      }
    return;
  }
  static const float SG[10][5][4] = {
      {{0, 0, 1, 0}, {1, 0, 1, 2}, {1, 2, 0, 2}, {0, 2, 0, 0}, {0, 0, 0, 0}},
      {{0.5f, 0, 0.5f, 2}, {0.5f, 0, 0, 0.5f}, {0.5f, 0, 0.5f, 0}, {0.5f, 0, 0.5f, 0}, {0.5f, 0, 0.5f, 0}},
      {{0, 0, 1, 0}, {1, 0, 1, 1}, {1, 1, 0, 1}, {0, 1, 0, 2}, {0, 2, 1, 2}},
      {{0, 0, 1, 0}, {1, 0, 1, 2}, {1, 2, 0, 2}, {0.3f, 1, 1, 1}, {0, 0, 0, 0}},
      {{0, 0, 0, 1}, {0, 1, 1, 1}, {1, 0, 1, 2}, {1, 0, 1, 0}, {1, 0, 1, 0}},
      {{1, 0, 0, 0}, {0, 0, 0, 1}, {0, 1, 1, 1}, {1, 1, 1, 2}, {1, 2, 0, 2}},
      {{1, 0, 0, 0}, {0, 0, 0, 2}, {0, 2, 1, 2}, {1, 2, 1, 1}, {1, 1, 0, 1}},
      {{0, 0, 1, 0}, {1, 0, 0.35f, 2}, {1, 0, 1, 0}, {1, 0, 1, 0}, {1, 0, 1, 0}},
      {{0, 0, 1, 0}, {1, 0, 1, 2}, {1, 2, 0, 2}, {0, 2, 0, 0}, {0, 1, 1, 1}},
      {{1, 1, 0, 1}, {0, 1, 0, 0}, {0, 0, 1, 0}, {1, 0, 1, 2}, {1, 2, 0, 2}}};
  bool big = h >= 14;
  int t = font == 2 ? (big ? 3 : 2) : (big && font == 3 ? 2 : 1);
  int sh = font == 3 ? (big ? 3 : 1) : 0;  // inclinazione: quanto si sposta la parte alta
  float W = (float)(w - t - sh), H = (float)(h - t);
  for (int k = 0; k < 5; k++) {
    const float *q = SG[d][k];
    if (q[0] == q[2] && q[1] == q[3]) continue;
    int xa = x + lroundf(q[0] * W) + lroundf(sh * (1.0f - q[1] / 2.0f)), ya = y + lroundf(q[1] / 2.0f * H);
    int xb = x + lroundf(q[2] * W) + lroundf(sh * (1.0f - q[3] / 2.0f)), yb = y + lroundf(q[3] / 2.0f * H);
    for (int oy = 0; oy < t; oy++)
      for (int ox = 0; ox < t; ox++) g.line(xa + ox, ya + oy, xb + ox, yb + oy, c);
  }
}
// sette segmenti 6x11: a b c d e f g
static inline void seg7(Canvas &g, int x, int y, int d, uint32_t on, uint32_t off) {
  static const uint8_t M[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  uint8_t m = M[d % 10];
  auto sg = [&](int k, int sx, int sy, int w, int h) { g.rect(x + sx, y + sy, w, h, (m >> k) & 1 ? on : off); };
  sg(0, 1, 0, 4, 1); sg(1, 5, 1, 1, 4); sg(2, 5, 6, 1, 4); sg(3, 1, 10, 4, 1); sg(4, 0, 6, 1, 4); sg(5, 0, 1, 1, 4); sg(6, 1, 5, 4, 1);
}
static inline void clkHand(Canvas &g, int cx, int cy, float ang, float len, uint32_t c, float tail = 0) {
  float a = ang * 0.01745329f;  // gradi dalle 12, in senso orario
  float dx = sinf(a), dy = -cosf(a);
  g.line(cx - lroundf(dx * tail), cy - lroundf(dy * tail), cx + lroundf(dx * len), cy + lroundf(dy * len), c);
}
static inline void clkFace(Canvas &g, int cx, int cy, int r, bool ring, bool all, uint32_t tickc, uint32_t major) {
  if (ring) for (int a = 0; a < 360; a += 3) g.put(cx + lroundf(sinf(a * 0.01745329f) * r), cy - lroundf(cosf(a * 0.01745329f) * r), 0x2A2F40);
  for (int h = 0; h < 12; h++) {
    bool mj = h % 3 == 0;
    if (!all && !mj) continue;
    float a = h * 30 * 0.01745329f;
    float r0 = mj ? r - 3 : r - 1, r1 = r;
    g.line(cx + lroundf(sinf(a) * r0), cy - lroundf(cosf(a) * r0), cx + lroundf(sinf(a) * r1), cy - lroundf(cosf(a) * r1), mj ? major : tickc);
  }
}
// pal = colori 1, 2, 3 (da clkDefaults o scelti dall'utente); font = 0..3 (vale per gli stili digitali)
static inline void paintClock(Canvas &g, int style, bool colon, bool h12, const struct tm &t, int lang, int font, const uint32_t *pal) {
  g.clear();
  const uint32_t c1 = pal[0], c2 = pal[1], c3 = pal[2];
  float sec = (float)t.tm_sec, mi = t.tm_min + sec / 60.0f, ho = (t.tm_hour % 12) + mi / 60.0f;
  int h = t.tm_hour;
  if (h12) { h %= 12; if (h == 0) h = 12; }
  int d[4] = {h / 10, h % 10, t.tm_min / 10, t.tm_min % 10};
  switch (style) {
    case 1: {  // digitale grande: ore e minuti a doppia altezza, data e barra dei secondi
      static const int X[4] = {0, 8, 18, 26};
      for (int i = 0; i < 4; i++) clkGlyph(g, d[i], X[i], 3, 6, 10, font, c1);
      if (colon) { g.rect(15, 5, 2, 2, c2); g.rect(15, 10, 2, 2, c2); }
      clkDateText(g, t, lang, 17, c2);
      text(g, MONN[lang][t.tm_mon], (PW - 11) / 2, 23, dimc(c2, 1, 2));
      g.rect(0, 30, 32, 1, dimc(c3, 1, 8));
      g.rect(0, 30, (t.tm_sec * 32) / 60 + 1, 1, c3);
      break;
    }
    case 2: {  // sette segmenti, come una sveglia
      static const int X[4] = {1, 8, 18, 25};
      for (int i = 0; i < 4; i++) seg7(g, X[i], 4, d[i], c1, dimc(c1, 1, 12));
      if (colon) { g.rect(15, 7, 2, 2, c1); g.rect(15, 11, 2, 2, c1); }
      clkDateText(g, t, lang, 20, c2);
      for (int i = 0; i < 30; i++) g.put(1 + i, 28, i <= t.tm_sec / 2 ? c3 : dimc(c3, 1, 12));
      break;
    }
    case 3: {  // ore e minuti grandi, secondi grandi sotto
      static const int X[4] = {0, 8, 18, 26};
      for (int i = 0; i < 4; i++) clkGlyph(g, d[i], X[i], 2, 6, 10, font, c1);
      if (colon) { g.rect(15, 4, 2, 2, c1); g.rect(15, 9, 2, 2, c1); }
      clkGlyph(g, t.tm_sec / 10, 9, 15, 6, 10, font, c2);
      clkGlyph(g, t.tm_sec % 10, 17, 15, 6, 10, font, c2);
      clkDateText(g, t, lang, 27, c3);
      break;
    }
    case 4:  // analogico classico: 12 tacche, tre lancette
      clkFace(g, 16, 16, 15, true, true, 0x6A6F80, c1);
      clkHand(g, 16, 16, ho * 30, 7, c1);
      clkHand(g, 16, 16, mi * 6, 11, c2);
      clkHand(g, 16, 16, sec * 6, 13, c3, 3);
      g.rect(15, 15, 2, 2, 0xFFD200);
      break;
    case 5: {  // analogico minimale: 4 tacche, lancette spesse e un puntino per i secondi
      clkFace(g, 16, 16, 15, false, false, 0, c1);
      for (int k = 0; k < 2; k++) {
        clkHand(g, 16 + k, 16, ho * 30, 7, c1);
        clkHand(g, 16 + k, 16, mi * 6, 11, c2);
      }
      float a = sec * 6 * 0.01745329f;
      g.rect(15 + lroundf(sinf(a) * 13), 15 - lroundf(cosf(a) * 13), 2, 2, c3);
      break;
    }
    case 6: {  // quadrante piccolo in alto, data sotto
      clkFace(g, 16, 12, 11, true, true, 0x6A6F80, c1);
      clkHand(g, 16, 12, ho * 30, 5, c1);
      clkHand(g, 16, 12, mi * 6, 8, c2);
      clkHand(g, 16, 12, sec * 6, 9, c3, 2);
      g.put(16, 12, 0xFFD200);
      clkDateText(g, t, lang, 26, c2);
      break;
    }
    case 7:  // solo ore e minuti, a tutto schermo: ore sopra e minuti sotto, 15x15 punti per cifra
      clkGlyph(g, d[0], 0, 0, 15, 15, font, c1);
      clkGlyph(g, d[1], 16, 0, 15, 15, font, c1);
      clkGlyph(g, d[2], 0, 16, 15, 15, font, c2);
      clkGlyph(g, d[3], 16, 16, 15, 15, font, c2);
      g.rect(0, 31, 32, 1, dimc(c3, 1, 8));
      g.rect(0, 31, (t.tm_sec * 32) / 60 + 1, 1, c3);
      break;
  }
}
static const uint32_t PIECE_RGB[7] = {0xFF2828, 0xFF8C00, 0xFFE600, 0x28EB46, 0x00E1FF, 0x3264FF, 0xC83CFF};
static const int SLOT_X[4] = {1, 8, 18, 25};
