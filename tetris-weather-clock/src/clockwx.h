// Copyright (c) 2026 BancoLab. Licenza PolyForm Noncommercial 1.0.0 (file LICENSE); uso commerciale: vedi COMMERCIAL.md
// Stile 8 "Tetris meteo": ora a colori, meteo con previsioni e una pila di blocchi che cresce.
// Ogni secondo cade un nuovo pezzo. Codice autonomo (usa solo clock64.h), si prova anche sul computer.
#pragma once
#include "clock64.h"

#define WX_COLS 13  // pila: 13 colonne x 8 righe di celle 2x2 (x 1..26, y 16..31)
#define WX_ROWS 8

struct WxIn {
  bool valid = false;  // meteo disponibile
  int temp = 0;        // temperatura attuale (gia' in C o F)
  int code = 0;        // codice meteo WMO
  char name[48] = "";  // nome citta' (ASCII)
  bool haveFc = false;
  int fx[2] = {0, 0};  // massime di domani e dopodomani
  int fk[2] = {0, 0};  // codici di domani e dopodomani
};

struct WxStack {
  uint8_t g[WX_ROWS][WX_COLS];
  uint32_t rng = 1, t0 = 0;
  int lastSec = -1;
  bool init = false, act = false;
  int pc = 0, rot = 0, c0 = 5, cf = 0, yf = 0;  // pezzo in caduta: tipo, rotazione, colonna di partenza e di arrivo, riga finale
};

static const int8_t WX_SH[7][4][2] = {{{0, 0}, {1, 0}, {2, 0}, {3, 0}}, {{0, 0}, {1, 0}, {0, 1}, {1, 1}}, {{0, 0}, {1, 0}, {2, 0}, {1, 1}}, {{1, 0}, {2, 0}, {0, 1}, {1, 1}},
                                      {{0, 0}, {1, 0}, {1, 1}, {2, 1}}, {{0, 0}, {0, 1}, {1, 1}, {2, 1}}, {{2, 0}, {0, 1}, {1, 1}, {2, 1}}};
static const uint32_t WX_PC[7] = {0x00E1FF, 0xFFE600, 0xC83CFF, 0x28EB46, 0xFF2828, 0x3264FF, 0xFF8C00};

static inline uint32_t wxRnd(WxStack &s) { s.rng = s.rng * 1664525u + 1013904223u; return s.rng >> 8; }
static inline void wxCells(int pc, int rot, int8_t c[4][2]) {
  int mx = 99, my = 99;
  for (int k = 0; k < 4; k++) {
    int x = WX_SH[pc][k][0], y = WX_SH[pc][k][1];
    for (int r = 0; r < rot; r++) { int nx = -y, ny = x; x = nx; y = ny; }
    c[k][0] = x; c[k][1] = y;
    if (x < mx) mx = x;
    if (y < my) my = y;
  }
  for (int k = 0; k < 4; k++) { c[k][0] -= mx; c[k][1] -= my; }
}
static inline bool wxFit(const WxStack &s, const int8_t c[4][2], int x, int y) {
  for (int k = 0; k < 4; k++) {
    int xx = x + c[k][0], yy = y + c[k][1];
    if (xx < 0 || xx >= WX_COLS || yy >= WX_ROWS) return false;
    if (yy >= 0 && s.g[yy][xx]) return false;
  }
  return true;
}
static inline int wxLand(const WxStack &s, const int8_t c[4][2], int x) {
  if (!wxFit(s, c, x, 0)) return -1;
  int y = 0;
  while (wxFit(s, c, x, y + 1)) y++;
  return y;
}
static inline void wxLockPiece(WxStack &s) {
  int8_t c[4][2];
  wxCells(s.pc, s.rot, c);
  for (int k = 0; k < 4; k++) { int yy = s.yf + c[k][1], xx = s.cf + c[k][0]; if (yy >= 0 && yy < WX_ROWS && xx >= 0 && xx < WX_COLS) s.g[yy][xx] = s.pc + 1; }
  for (int r = WX_ROWS - 1; r >= 0; r--) {  // righe complete: scompaiono
    bool full = true;
    for (int x = 0; x < WX_COLS; x++) if (!s.g[r][x]) full = false;
    if (!full) continue;
    for (int y = r; y > 0; y--) memcpy(s.g[y], s.g[y - 1], WX_COLS);
    memset(s.g[0], 0, WX_COLS);
    r++;
  }
  s.act = false;
}
// sceglie dove far cadere il prossimo pezzo: il piu' in basso e con meno buchi
static inline void wxSpawn(WxStack &s, uint32_t now) {
  s.pc = wxRnd(s) % 7;
  for (int attempt = 0; attempt < 2; attempt++) {
    int best = -100000, br = 0, bx = 0, by = -1;
    for (int rot = 0; rot < 4; rot++) {
      int8_t c[4][2];
      wxCells(s.pc, rot, c);
      for (int x = 0; x < WX_COLS; x++) {
        int y = wxLand(s, c, x);
        if (y < 0) continue;
        int bottom = 0, holes = 0;
        for (int k = 0; k < 4; k++) if (y + c[k][1] > bottom) bottom = y + c[k][1];
        for (int k = 0; k < 4; k++) {  // cella piu' bassa di ogni colonna: quanto vuoto resta sotto
          int cx = x + c[k][0], cy = y + c[k][1];
          bool lowest = true;
          for (int j = 0; j < 4; j++) if (c[j][0] == c[k][0] && c[j][1] > c[k][1]) lowest = false;
          if (!lowest) continue;
          for (int yy = cy + 1; yy < WX_ROWS && !s.g[yy][cx]; yy++) holes++;
        }
        int sc = bottom * 10 - holes * 25 + (int)(wxRnd(s) % 8);
        if (sc > best) { best = sc; br = rot; bx = x; by = y; }
      }
    }
    if (by >= 2 || attempt == 1) { s.rot = br; s.cf = bx; s.yf = by < 0 ? 0 : by; break; }
    memset(s.g, 0, sizeof(s.g));  // pila troppo alta: si riparte da zero
  }
  s.c0 = 5;
  s.t0 = now;
  s.act = true;
}
static inline void wxStep(WxStack &s, uint32_t now, int sec) {
  if (!s.init) {
    memset(s.g, 0, sizeof(s.g));
    s.rng = now * 2654435761u + 12345u;
    for (int i = 0; i < 9; i++) { wxSpawn(s, now); wxLockPiece(s); }
    s.init = true;
    s.lastSec = -1;
  }
  if (sec != s.lastSec) {
    if (s.act) wxLockPiece(s);
    wxSpawn(s, now);
    s.lastSec = sec;
  }
}

// ----- icone meteo: 0 sole, 1 parzialmente nuvoloso, 2 nuvoloso, 3 pioggia, 4 neve, 5 temporale, 6 nebbia -----
static inline int wxKind(int c) {
  if (c <= 1) return 0;
  if (c == 2) return 1;
  if (c == 3) return 2;
  if (c == 45 || c == 48) return 6;
  if ((c >= 51 && c <= 67) || (c >= 80 && c <= 82)) return 3;
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return 4;
  if (c >= 95) return 5;
  return 2;
}
static inline uint32_t wxCol(char c) {
  switch (c) {
    case 'Y': return 0xFFC81E; case 'W': return 0xE6EBF5; case 'G': return 0x96A0B4;
    case 'B': return 0x3C8CFF; case 'S': return 0xFFFFFF; case 'L': return 0xFFE632;
  }
  return 0;
}
static inline void wxBmp(Cv64 &g, const char *const *rows, int n, int x, int y) {
  for (int j = 0; j < n; j++) for (int i = 0; rows[j][i]; i++) if (rows[j][i] != '.') g.put(x + i, y + j, wxCol(rows[j][i]));
}
static const char *const WX_CLOUD11[6] = {"...WWWW....", "..WWWWWW.W.", ".WWWWWWWWWW", "WWWWWWWWWWW", "WWWWWWWWWWW", ".WWWWWWWWW."};
static const char *const WX_CLOUD9[4] = {"..WWW....", ".WWWWWW..", "WWWWWWWWW", ".WWWWWWW."};
static inline void wxDisc(Cv64 &g, int cx, int cy, int r2, uint32_t c) {
  for (int dy = -6; dy <= 6; dy++) for (int dx = -6; dx <= 6; dx++) if (dx * dx + dy * dy <= r2) g.put(cx + dx, cy + dy, c);
}
static inline void wxIconBig(Cv64 &g, int kind, int x, int y) {  // 11 x 11
  const uint32_t Y = wxCol('Y');
  if (kind == 0) {
    wxDisc(g, x + 5, y + 5, 10, Y);
    for (int k = 4; k <= 5; k++) { g.put(x + 5, y + 5 - k, Y); g.put(x + 5, y + 5 + k, Y); g.put(x + 5 - k, y + 5, Y); g.put(x + 5 + k, y + 5, Y); }
    for (int s = -1; s <= 1; s += 2) for (int t = -1; t <= 1; t += 2) g.put(x + 5 + 4 * s, y + 5 + 4 * t, Y);
  } else if (kind == 1) {
    wxDisc(g, x + 3, y + 3, 6, Y);
    g.put(x + 3, y, Y); g.put(x + 3, y - 0, Y); g.put(x, y + 3, Y);
    wxBmp(g, WX_CLOUD9, 4, x + 2, y + 5);
  } else if (kind == 2) {
    wxBmp(g, WX_CLOUD11, 6, x, y + 2);
  } else if (kind == 6) {
    static const char *const F[5] = {".GGGGGGGGG.", "GGGGGGGGGGG", ".GGGGGGGGG.", "GGGGGGGGGGG", ".GGGGGGGGG."};
    for (int j = 0; j < 5; j++) { const char *r[1] = {F[j]}; wxBmp(g, r, 1, x, y + 1 + j * 2); }
  } else {
    wxBmp(g, WX_CLOUD11, 6, x, y);
    if (kind == 3) { static const char *const D[3] = {"..B..B..B..", ".B..B..B...", "..B..B..B.."}; wxBmp(g, D, 3, x, y + 7); }
    else if (kind == 4) { static const char *const D[3] = {"..S..S..S..", ".S..S..S...", "..S..S..S.."}; wxBmp(g, D, 3, x, y + 7); }
    else { static const char *const D[4] = {"....LLL....", "...LLL.....", "....LLLL...", ".....LL...."}; wxBmp(g, D, 4, x, y + 7); }
  }
}
static inline void wxIconSmall(Cv64 &g, int kind, int x, int y) {  // 9 x 5
  const uint32_t Y = wxCol('Y');
  if (kind == 0) {
    wxDisc(g, x + 4, y + 2, 5, Y);
    g.put(x, y + 2, Y); g.put(x + 8, y + 2, Y);
    g.put(x + 1, y, Y); g.put(x + 7, y, Y); g.put(x + 1, y + 4, Y); g.put(x + 7, y + 4, Y);
  } else if (kind == 1) {
    static const char *const P[5] = {"YY.WWW...", "YYWWWWWW.", ".WWWWWWWW", "..WWWWWW.", "........."};
    wxBmp(g, P, 5, x, y);
  } else if (kind == 6) {
    static const char *const F[5] = {".GGGGGGG.", ".........", "GGGGGGGGG", ".........", ".GGGGGGG."};
    wxBmp(g, F, 5, x, y);
  } else {
    wxBmp(g, WX_CLOUD9, 4, x, y);
    if (kind == 3) { static const char *const D[1] = {".B..B..B."}; wxBmp(g, D, 1, x, y + 4); }
    else if (kind == 4) { static const char *const D[1] = {".S..S..S."}; wxBmp(g, D, 1, x, y + 4); }
    else if (kind == 5) { static const char *const D[1] = {"...LL...."}; wxBmp(g, D, 1, x, y + 4); }
  }
}

// testo 3x5 limitato a una fascia di colonne
static inline void wxText(Cv64 &g, const char *s, int x, int y, uint32_t col, int xmin, int xmax) {
  for (; *s; s++, x += 4) {
    char ch = *s >= 'a' && *s <= 'z' ? *s - 32 : *s;
    const char *f = strchr(K64_CHARS, ch);
    if (!f || x + 3 < xmin || x > xmax) continue;
    uint16_t gl = K64_GL[f - K64_CHARS];
    for (int i = 0; i < 15; i++) if (gl & (1 << (14 - i))) { int px = x + i % 3; if (px >= xmin && px <= xmax) g.put(px, y + i / 3, col); }
  }
}
static inline void wxTemp(Cv64 &g, bool ok, int v, int xr, int y, uint32_t col) {  // allineata a destra: "24" + gradi
  char b[8];
  if (ok) snprintf(b, sizeof(b), "%d", v); else snprintf(b, sizeof(b), "--");
  int w = (int)strlen(b) * 4 - 1, x = xr - 2 - 1 - w;
  t64(g, b, x, y, col);
  if (ok) g.rect(xr - 1, y, 2, 2, col);
}

static inline void paintClockWx(Cv64 &g, const WxIn &w, WxStack &st, bool colon, bool h12, const struct tm &t, int lang, int font, const uint32_t *pal, uint32_t now) {
  g.clear();
  wxStep(st, now, t.tm_sec);
  const uint32_t LAB = 0x3C9BFF, NAME = 0x6CC8FF, WHITE = 0xFFFFFF;
  t64(g, "TIME", 2, 0, LAB);
  // nome della citta' (scorre avanti e indietro se e' lungo)
  const char *nm = w.valid && w.name[0] ? w.name : "WEATHER";
  int wpx = (int)strlen(nm) * 4 - 1, x0 = 22, wid = 42, xs;
  if (wpx <= wid) xs = x0 + (wid - wpx) / 2;
  else {
    int steps = wpx - wid, T = 70, P = 800, cyc = 2 * (steps * T + P), i = (int)(now % (uint32_t)cyc), off;
    if (i < P) off = 0; else if (i < P + steps * T) off = (i - P) / T; else if (i < 2 * P + steps * T) off = steps; else off = steps - (i - (2 * P + steps * T)) / T;
    xs = x0 - off;
  }
  wxText(g, nm, xs, 0, NAME, x0, 63);
  // ora
  int h = t.tm_hour; if (h12) { h %= 12; if (h == 0) h = 12; }
  int d[4] = {(h12 && h < 10) ? -1 : h / 10, h % 10, t.tm_min / 10, t.tm_min % 10};
  static const int X[4] = {3, 11, 24, 32};
  for (int i = 0; i < 4; i++) if (d[i] >= 0) glyph64(g, d[i], X[i], 6, 7, 10, font, i < 2 ? pal[0] : pal[1]);
  if (colon) { g.rect(20, 8, 2, 2, pal[2]); g.rect(20, 12, 2, 2, pal[2]); }
  // meteo attuale
  if (w.valid) wxIconBig(g, wxKind(w.code), 42, 5);
  wxTemp(g, w.valid, w.temp, 63, 8, WHITE);
  // pila di blocchi
  for (int r = 0; r < WX_ROWS; r++) for (int c = 0; c < WX_COLS; c++) if (st.g[r][c]) g.rect(1 + c * 2, 16 + r * 2, 2, 2, WX_PC[st.g[r][c] - 1]);
  if (st.act) {
    float ms = (float)(now - st.t0);
    float fx = ms / 300.0f, fy = ms / 800.0f;
    if (fx > 1) fx = 1;
    if (fy > 1) fy = 1;
    int cx = st.c0 + (int)lroundf((st.cf - st.c0) * fx), cy = (int)lroundf(st.yf * fy);
    int8_t c[4][2];
    wxCells(st.pc, st.rot, c);
    for (int k = 0; k < 4; k++) g.rect(1 + (cx + c[k][0]) * 2, 16 + (cy + c[k][1]) * 2, 2, 2, WX_PC[st.pc]);
  }
  // previsioni
  static const int CX[3] = {28, 40, 52};
  for (int i = 0; i < 3; i++) {
    const char *lab = K64_DAY[lang][(t.tm_wday + i) % 7];
    t64(g, lab, CX[i] + (11 - ((int)strlen(lab) * 4 - 1)) / 2, 17, 0x46C8FF);
    bool ok = i == 0 ? w.valid : (w.valid && w.haveFc);
    int code = i == 0 ? w.code : w.fk[i - 1], tv = i == 0 ? w.temp : w.fx[i - 1];
    if (ok) wxIconSmall(g, wxKind(code), CX[i] + 1, 22);
    wxTemp(g, ok, tv, CX[i] + 11, 27, WHITE);
    g.rect(CX[i] - 1, 17, 1, 15, 0x1E5A96);
  }
}
