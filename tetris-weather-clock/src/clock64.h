// Copyright (c) 2026 BancoLab. Licenza PolyForm Noncommercial 1.0.0 (file LICENSE); uso commerciale: vedi COMMERCIAL.md
// Stili alternativi dell'orologio per il pannello HUB75 64x32 (stessa idea del B.K. Light, disposti su 64 punti).
// Disegna in un buffer di colori 0xRRGGBB: la stessa funzione gira anche sul computer per le anteprime.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CLK_STYLES 9  // 0 Tetris (motore del firmware), 1 digitale grande, 2 sette segmenti, 3 con secondi, 4 analogico classico, 5 analogico minimale, 6 analogico piccolo + ora, 7 tutto schermo
#define CLK_FONTS 4   // 0 standard (blocchi), 1 sottile, 2 grassetto, 3 corsivo

static const char *K64_CHARS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-+%.,!?:'/";
static const uint16_t K64_GL[] = {
    075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717,
    025755, 065656, 034443, 065556, 074647, 074644, 034553, 055755, 072227, 011152, 055655, 044447, 057755, 065555, 025552,
    065644, 025563, 065655, 034216, 072222, 055557, 055552, 055775, 055255, 055222, 071247,
    000700, 002720, 051245, 000002, 000024, 022202, 071202, 002020, 022000, 011244};
static const char *const K64_DAY[5][7] = {{"DOM", "LUN", "MAR", "MER", "GIO", "VEN", "SAB"}, {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"},
    {"DOM", "LUN", "MAR", "MIE", "JUE", "VIE", "SAB"}, {"DIM", "LUN", "MAR", "MER", "JEU", "VEN", "SAM"}, {"SON", "MON", "DIE", "MIT", "DON", "FRE", "SAM"}};
static const char *const K64_MON[5][12] = {{"GEN", "FEB", "MAR", "APR", "MAG", "GIU", "LUG", "AGO", "SET", "OTT", "NOV", "DIC"},
    {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"}, {"ENE", "FEB", "MAR", "ABR", "MAY", "JUN", "JUL", "AGO", "SEP", "OCT", "NOV", "DIC"},
    {"JAN", "FEV", "MAR", "AVR", "MAI", "JUN", "JUL", "AOU", "SEP", "OCT", "NOV", "DEC"}, {"JAN", "FEB", "MAR", "APR", "MAI", "JUN", "JUL", "AUG", "SEP", "OKT", "NOV", "DEZ"}};

static inline void clkDefaults(int style, uint32_t *c) {
  static const uint32_t D[CLK_STYLES][3] = {{0xFFFFFF, 0x32D0FF, 0xFF5A5A}, {0xFFFFFF, 0x32D0FF, 0xFF5A5A}, {0xFF2A1E, 0xFF8C28, 0xFF2A1E}, {0x5AE15A, 0xFFAA00, 0x8A8A99},
                                            {0xFFFFFF, 0x32D0FF, 0xFF3C3C}, {0xFFFFFF, 0x32D0FF, 0xFF3C3C}, {0xFFFFFF, 0x32D0FF, 0xFF3C3C}, {0xFFFFFF, 0x32D0FF, 0xFF5A5A}, {0x3CE6A0, 0xFFC832, 0xC850E6}};
  for (int i = 0; i < 3; i++) c[i] = D[style < 0 || style >= CLK_STYLES ? 1 : style][i];
}
static inline uint32_t dimc(uint32_t c, int num, int den) {
  return ((((c >> 16) & 255) * num / den) << 16) | ((((c >> 8) & 255) * num / den) << 8) | ((c & 255) * num / den);
}
static inline int textW(const char *s, int sc = 1) { return (int)strlen(s) * 4 * sc - sc; }

static const int W64 = 64, H64 = 32;
struct Cv64 {
  uint32_t px[H64 * W64];
  void clear() { memset(px, 0, sizeof(px)); }
  void put(int x, int y, uint32_t c) { if ((unsigned)x < (unsigned)W64 && (unsigned)y < (unsigned)H64) px[y * W64 + x] = c; }
  void rect(int x, int y, int w, int h, uint32_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) put(x + i, y + j, c); }
  void line(int x0, int y0, int x1, int y1, uint32_t c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) { put(x0, y0, c); if (x0 == x1 && y0 == y1) break; int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
  }
};
static inline int t64(Cv64 &g, const char *s, int x, int y, uint32_t col, int sc = 1) {
  for (; *s; s++, x += 4 * sc) {
    char ch = *s >= 'a' && *s <= 'z' ? *s - 32 : *s;
    const char *f = strchr(K64_CHARS, ch);
    if (!f || x < -3 * sc || x >= W64) continue;
    uint16_t gl = K64_GL[f - K64_CHARS];
    for (int i = 0; i < 15; i++) if (gl & (1 << (14 - i))) g.rect(x + (i % 3) * sc, y + (i / 3) * sc, sc, sc, col);
  }
  return x;
}
static inline void date64(Cv64 &g, const struct tm &t, int lang, int cx, int y, uint32_t col) {
  char b[16]; snprintf(b, sizeof(b), "%s %d", K64_DAY[lang][t.tm_wday], t.tm_mday);
  t64(g, b, cx - textW(b) / 2, y, col);
}
static inline void glyph64(Cv64 &g, int d, int x, int y, int w, int h, int font, uint32_t c) {
  d = d < 0 ? 0 : d % 10;
  if (font <= 0 || font >= CLK_FONTS) {
    uint16_t gl = K64_GL[d];
    for (int i = 0; i < 15; i++) if (gl & (1 << (14 - i))) { int cx = i % 3, cy = i / 3; g.rect(x + cx * w / 3, y + cy * h / 5, (cx + 1) * w / 3 - cx * w / 3, (cy + 1) * h / 5 - cy * h / 5, c); }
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
  int t = font == 2 ? (h >= 22 ? 4 : big ? 3 : 2) : (big && font == 3 ? 2 : 1);
  int sh = font == 3 ? (h >= 22 ? 5 : big ? 3 : 1) : 0;
  float Wf = (float)(w - t - sh), Hf = (float)(h - t);
  for (int k = 0; k < 5; k++) {
    const float *q = SG[d][k];
    if (q[0] == q[2] && q[1] == q[3]) continue;
    int xa = x + lroundf(q[0] * Wf) + lroundf(sh * (1.0f - q[1] / 2.0f)), ya = y + lroundf(q[1] / 2.0f * Hf);
    int xb = x + lroundf(q[2] * Wf) + lroundf(sh * (1.0f - q[3] / 2.0f)), yb = y + lroundf(q[3] / 2.0f * Hf);
    for (int oy = 0; oy < t; oy++) for (int ox = 0; ox < t; ox++) g.line(xa + ox, ya + oy, xb + ox, yb + oy, c);
  }
}
// sette segmenti in una scatola w x h (spessore s)
static inline void seg64(Cv64 &g, int x, int y, int w, int h, int s, int d, uint32_t on, uint32_t off) {
  static const uint8_t M[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  uint8_t m = M[d % 10]; int hh = (h - 3 * s) / 2;
  auto sg = [&](int k, int sx, int sy, int sw, int sh2) { g.rect(x + sx, y + sy, sw, sh2, (m >> k) & 1 ? on : off); };
  sg(0, s, 0, w - 2 * s, s); sg(1, w - s, s, s, hh); sg(2, w - s, 2 * s + hh, s, hh);
  sg(3, s, h - s, w - 2 * s, s); sg(4, 0, 2 * s + hh, s, hh); sg(5, 0, s, s, hh); sg(6, s, s + hh, w - 2 * s, s);
}
static inline void hand64(Cv64 &g, int cx, int cy, float ang, float len, uint32_t c, float tail = 0) {
  float a = ang * 0.01745329f, dx = sinf(a), dy = -cosf(a);
  g.line(cx - lroundf(dx * tail), cy - lroundf(dy * tail), cx + lroundf(dx * len), cy + lroundf(dy * len), c);
}
static inline void face64(Cv64 &g, int cx, int cy, int r, bool ring, bool all, uint32_t tickc, uint32_t major) {
  if (ring) for (int a = 0; a < 360; a += 2) g.put(cx + lroundf(sinf(a * 0.01745329f) * r), cy - lroundf(cosf(a * 0.01745329f) * r), 0x2A2F40);
  for (int h = 0; h < 12; h++) {
    bool mj = h % 3 == 0; if (!all && !mj) continue;
    float a = h * 30 * 0.01745329f, r0 = mj ? r - 3 : r - 1;
    g.line(cx + lroundf(sinf(a) * r0), cy - lroundf(cosf(a) * r0), cx + lroundf(sinf(a) * r), cy - lroundf(cosf(a) * r), mj ? major : tickc);
  }
}
static inline void colon64(Cv64 &g, int x, int y1, int y2, int s, uint32_t c) { g.rect(x, y1, s, s, c); g.rect(x, y2, s, s, c); }

static inline void paintClock64(Cv64 &g, int style, bool colon, bool h12, const struct tm &t, int lang, int font, const uint32_t *pal) {
  g.clear();
  const uint32_t c1 = pal[0], c2 = pal[1], c3 = pal[2];
  float sec = (float)t.tm_sec, mi = t.tm_min + sec / 60.0f, ho = (t.tm_hour % 12) + mi / 60.0f;
  int h = t.tm_hour; if (h12) { h %= 12; if (h == 0) h = 12; }
  int d[4] = {h / 10, h % 10, t.tm_min / 10, t.tm_min % 10};
  char b[16];
  switch (style) {
    case 1: {  // digitale grande: ore e minuti alti, data e mese sotto, barra dei secondi
      static const int X[4] = {3, 17, 37, 51};
      for (int i = 0; i < 4; i++) glyph64(g, d[i], X[i], 2, 11, 18, font, c1);
      if (colon) colon64(g, 31, 6, 13, 2, c2);
      snprintf(b, sizeof(b), "%s %d %s", K64_DAY[lang][t.tm_wday], t.tm_mday, K64_MON[lang][t.tm_mon]);
      t64(g, b, (W64 - textW(b)) / 2, 23, c2);
      g.rect(0, 30, 64, 1, dimc(c3, 1, 8)); g.rect(0, 30, (t.tm_sec * 64) / 60 + 1, 1, c3);
      break;
    }
    case 2: {  // sette segmenti
      static const int X[4] = {3, 17, 37, 51};
      for (int i = 0; i < 4; i++) seg64(g, X[i], 3, 11, 19, 2, d[i], c1, dimc(c1, 1, 12));
      if (colon) colon64(g, 31, 8, 15, 2, c1);
      date64(g, t, lang, 32, 25, c2);
      for (int i = 0; i < 60; i++) g.put(2 + i, 30, i <= t.tm_sec ? c3 : dimc(c3, 1, 12));
      break;
    }
    case 3: {  // ore e minuti grandi, secondi accanto
      static const int X[4] = {1, 12, 27, 38};
      for (int i = 0; i < 4; i++) glyph64(g, d[i], X[i], 3, 9, 15, font, c1);
      if (colon) colon64(g, 22, 6, 12, 2, c1);
      glyph64(g, t.tm_sec / 10, 50, 8, 6, 10, font, c2); glyph64(g, t.tm_sec % 10, 57, 8, 6, 10, font, c2);
      date64(g, t, lang, 32, 22, c3);
      g.rect(0, 30, 64, 1, dimc(c3, 1, 8)); g.rect(0, 30, (t.tm_sec * 64) / 60 + 1, 1, c3);
      break;
    }
    case 4: {  // analogico classico a sinistra, ora e data a destra
      face64(g, 16, 16, 15, true, true, 0x6A6F80, c1);
      hand64(g, 16, 16, ho * 30, 7, c1); hand64(g, 16, 16, mi * 6, 11, c2); hand64(g, 16, 16, sec * 6, 13, c3, 3);
      g.rect(15, 15, 2, 2, 0xFFD200);
      { static const int X[4] = {33, 40, 51, 58}; for (int i = 0; i < 4; i++) glyph64(g, d[i], X[i], 4, 6, 11, font, c1); if (colon) colon64(g, 47, 7, 11, 2, c2); }
      date64(g, t, lang, 48, 20, c2);
      t64(g, K64_MON[lang][t.tm_mon], 48 - textW(K64_MON[lang][t.tm_mon]) / 2, 26, dimc(c2, 1, 2));
      break;
    }
    case 5: {  // analogico minimale a sinistra, data grande a destra
      face64(g, 16, 16, 15, false, false, 0, c1);
      for (int k = 0; k < 2; k++) { hand64(g, 16 + k, 16, ho * 30, 7, c1); hand64(g, 16 + k, 16, mi * 6, 11, c2); }
      float a = sec * 6 * 0.01745329f; g.rect(15 + lroundf(sinf(a) * 13), 15 - lroundf(cosf(a) * 13), 2, 2, c3);
      snprintf(b, sizeof(b), "%d", t.tm_mday); t64(g, b, 49 - textW(b, 3) / 2, 6, c2, 3);
      t64(g, K64_DAY[lang][t.tm_wday], 49 - textW(K64_DAY[lang][t.tm_wday]) / 2, 24, c1);
      break;
    }
    case 6: {  // doppio: quadrante piccolo a sinistra, ora digitale piccola e data a destra
      face64(g, 15, 15, 13, true, true, 0x6A6F80, c1);
      hand64(g, 15, 15, ho * 30, 6, c1); hand64(g, 15, 15, mi * 6, 10, c2); hand64(g, 15, 15, sec * 6, 11, c3, 2);
      g.put(15, 15, 0xFFD200);
      { static const int X[4] = {33, 40, 51, 58}; for (int i = 0; i < 4; i++) glyph64(g, d[i], X[i], 3, 6, 11, font, c1); if (colon) colon64(g, 47, 6, 10, 2, c2); }
      snprintf(b, sizeof(b), "%s %d", K64_DAY[lang][t.tm_wday], t.tm_mday); t64(g, b, 33, 18, c2);
      t64(g, K64_MON[lang][t.tm_mon], 33, 25, dimc(c2, 1, 2));
      break;
    }
    case 7: {  // tutto schermo: ore e minuti giganti su una riga
      static const int X[4] = {1, 16, 36, 51};
      for (int i = 0; i < 4; i++) glyph64(g, d[i], X[i], 1, 13, 28, font, i < 2 ? c1 : c2);
      if (colon) colon64(g, 31, 9, 19, 3, c1);
      g.rect(0, 31, 64, 1, dimc(c3, 1, 8)); g.rect(0, 31, (t.tm_sec * 64) / 60 + 1, 1, c3);
      break;
    }
  }
}
