// Pierścienie układu "zoom" (nawigacja + pierścień treści) rysowane własnym rasteryzatorem.
//
// Przyczyna wolnych klatek: lv_draw_sw_arc liczy maski (kąt + dwa promienie) dla każdego piksela
// przecięcia obszaru przerysowania z kwadratem łuku, z dużym narzutem na każde wywołanie.
// Pomiar na ESP32-S3 (wejście do grupy): 80-120 ms na klatkę, z czego ~50 ms sam pierścień nawigacji.
// Cięcie łuków na kawałki z ciasnym przycięciem nic nie dało (narzut na wywołanie).
//
// Rozwiązanie: piksele pasm łuków liczymy sami i piszemy bezpośrednio do bufora warstwy LVGL
// (RGB565) w zdarzeniu DRAW_MAIN. Dla każdego wiersza liczone są tylko piksele w paśmie pierścienia
// (2 pierwiastki na wiersz, 1 na piksel), krawędzie są antyaliasowane, kąty mają dokładność
// ułamka stopnia (płynna animacja). Bez LVGL draw tasków, bez masek, bez szwów.
// LVGL bez wątków (LV_USE_OS = NONE) wykonuje zadania rysowania od razu, więc w DRAW_MAIN bufor
// zawiera już tło; etykiety rysowane później lądują na wierzchu.
//
// Animacja bez LVGL: strefa r >= 146 px należy wyłącznie do pierścieni (teksty LVGL kończą się na r ~ 143).
// Pierścień nawigacji pokrywa kilkanaście prostokątnych "kafelków" leżących w całości w tej strefie.
// Zmiana pierścienia nawigacji = narysuj dotknięte kafelki do małego bufora w RAM i wyślij je prosto
// do ekranu (display->draw_pixels_at, te same parametry co LVGL). LVGL nie przerysowuje wtedy nic.
// Gdy LVGL sam przerysowuje obszar (np. zmiana treści), draw_cb rysuje ten sam stan, więc obraz jest spójny.
// Maski zmian: 48 kubełków kątowych po 7,5 stopnia.
#pragma once
#include <cmath>
#include "lvgl.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/core/macros.h"
#include "esphome/core/version.h"
#include "esphome/components/display/display.h"
#include <vector>
#include <cstring>

namespace ring {

static const int N = 29;     // 0-15 grupy i kropki, 16-27 encje (max 12, kalendarz), 28 marker powrotu (jedna grupa)
static const int NB_MAX = 48;
typedef uint64_t Mask;

struct Seg {
  float a0 = 0, len = 0;     // kąt początkowy (stopnie, bez zawijania) i długość
  int vis = 0;
  uint32_t color = 0x1E2736;
  int width = 4;
  int opa = 255;             // krycie (przenikanie łuków przy wejściu/wyjściu z grupy)
  int fade = 0;              // animacja: 1 pojawia się (krycie w 1. połowie), -1 znika (krycie w 2. połowie)
};

struct State {
  int nb = 12, grp = 1;      // kubełki unieważniania i kubełki na jeden prostokąt
  bool no_content = false;   // test wydajności: bez pierścienia treści
  Seg cur[N], from[N], to[N];
  float start_a0[N] = {}, start_len[N] = {};   // geometria startowa łuku pojawiającego się (set_start), jednorazowo
  bool start_set[N] = {};
  int dir = 0;               // kierunek ruchu przy następnym apply(): 0 najkrótsza droga, 1 zgodnie z ruchem wskazówek, -1 przeciwnie
  int pat[N] = {};           // wzór segmentu: 0 pełny, 1/2 alarm UWAGA/AWARIA (nacięcia; krótkie kropki: grubsze)
  lv_obj_t *obj = nullptr;
  bool busy = false, inited = false, perf = false, perf_hooked = false, rendered = false;
  uint32_t anim_t0 = 0, ticks = 0, refr_t0 = 0, rend_t0 = 0, refr_us = 0, rend_us = 0, refr_n = 0;
  uint32_t cb_us = 0, wait_us = 0, cb_n = 0, clip_px = 0, inv_n = 0, fl_t0 = 0, fl_us = 0, fl_n = 0, fl_px = 0, tile_us = 0, tile_n = 0, tile_px = 0, push_n = 0;
  bool anim_pending = false;
  bool paused = false;       // inna strona LVGL na ekranie (podgląd detekcji): bez wysyłania kafelków prosto do ekranu
  int pending_dur = 0;
  uint32_t stage_t0 = 0, stage_ms = 0;   // czekanie na odświeżenie LVGL przed startem animacji   // pomiar: czas w draw_cb, czekanie na LVGL, wywołania, piksele obszarów
};
// Pierścień treści (encja): 0 brak, 1 wartość (270 stopni skali + dół poza skalą), 2 zapalony, 3 zgaszony, 4 przygaszony
struct Content {
  int mode = 0;
  float pct = 0;             // wypełnienie skali 0-100 (tryb 1)
  float pct2 = NAN;          // tryb 1: drugi odcinek pct..pct2 w kolorze c_neg (np. zużycie: panele + sieć)
  bool fill = true;          // tryb 1: rysuj wypełnienie
  float dot = NAN;           // tryb 1: kreska (np. temperatura zadana), 0-100
  int width = 10;
  uint32_t c_fill = 0, c_track = 0, c_off = 0;
  // tryb 5: pierścień prognozy (tylko odczyt): łuk temperatur albo słupki opadów; "teraz" grubsze i jaśniejsze
  int fn = 0;                // liczba pozycji (12 godzin albo 6 dni), pozycja k na kącie 270 + k * 360 / fn
  uint32_t fcol[12] = {};    // kolor odcinka łuku temperatur (0 = brak)
  float fbar[12] = {};       // długość słupka opadów w px (0 = brak)
  uint32_t c_tick = 0;
  int fnow = -1;             // pozycja "teraz" (bieżąca godzina / dziś): wyróżniona; tryb 6: wybrana opcja
  // tryb 6: wybór jednej z fn opcji (fn odcinków od góry zgodnie z ruchem wskazówek, wybrany w c_fill)
  // tryb 8: łuk dwukierunkowy (energia): zero u góry, bi < 0 w prawo (c_fill), bi > 0 w lewo (c_neg), -1..1 = 135 st.;
  //         bi_prev = kreska trendu, NAN bi = brak danych (sam tor)
  float bi = NAN, bi_prev = NAN;
  uint32_t c_neg = 0;
  // tryb 7: koło barw (odcień 0 u góry), znacznik na odcieniu dot (0-360); sat / val jak hsv() poniżej
};
// Kolor z odcienia (0-360) przy stałym nasyceniu i jasności (kolor akcentu, koło barw).
inline uint32_t hsv(float h, float s = 0.80f, float v = 0.95f) {
  h = fmodf(h, 360.0f);
  if (h < 0) h += 360.0f;
  const float c = v * s, x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f)), m = v - c;
  float r = 0, g = 0, b = 0;
  if (h < 60) { r = c; g = x; } else if (h < 120) { r = x; g = c; } else if (h < 180) { g = c; b = x; }
  else if (h < 240) { g = x; b = c; } else if (h < 300) { r = x; b = c; } else { r = c; b = x; }
  auto u = [&](float q) -> uint32_t { return (uint32_t) lroundf((q + m) * 255.0f) & 0xFF; };
  return (u(r) << 16) | (u(g) << 8) | u(b);
}
inline Content C;
inline State S;
inline float BW() { return 360.0f / S.nb; }

inline uint32_t mix(uint32_t a, uint32_t b, float t) {
  uint32_t out = 0;
  for (int sh = 0; sh <= 16; sh += 8) {
    float ca = (a >> sh) & 0xFF, cb = (b >> sh) & 0xFF;
    out |= ((uint32_t) lroundf(ca + (cb - ca) * t) & 0xFF) << sh;
  }
  return out;
}

inline float norm(float a) {
  a = fmodf(a, 360.0f);
  return a < 0 ? a + 360.0f : a;
}

// Maska kubełków, których dotyka łuk (z zapasem na zaokrąglenia i antyaliasing).
static const int MB = 48;               // kubełki masek zmian
static const Mask MALL = (((Mask) 1) << MB) - 1;
inline Mask mask_for(float a0, float len) {
  if (len <= 0.0f) return 0;
  if (len >= 358.0f) return MALL;
  float s = norm(a0) - 2.0f, e = s + len + 4.0f;
  Mask m = 0;
  for (int b = 0; b < MB; b++) {
    for (int k = -1; k <= 1; k++) {
      float l = b * 7.5f + 360.0f * k, h = (b + 1) * 7.5f + 360.0f * k;
      if (s < h && e > l) m |= ((Mask) 1) << b;
    }
  }
  return m;
}
inline Mask mask_seg(const Seg &g) { return g.vis ? mask_for(g.a0, g.len) : 0; }

inline bool intersect(lv_area_t *res, const lv_area_t *a, const lv_area_t *b) {
  res->x1 = a->x1 > b->x1 ? a->x1 : b->x1;
  res->y1 = a->y1 > b->y1 ? a->y1 : b->y1;
  res->x2 = a->x2 < b->x2 ? a->x2 : b->x2;
  res->y2 = a->y2 < b->y2 ? a->y2 : b->y2;
  return res->x1 <= res->x2 && res->y1 <= res->y2;
}

// Kubełki zmienione między starym a nowym położeniem łuku. Przy nakładających się przedziałach
// wystarczą oba końce (różnica symetryczna), czyli przy płynnym ruchu tylko "czubki" łuku.
inline Mask delta_mask(const Seg &o, float a0, float len) {
  if (!o.vis) return 0;
  float oe = o.a0 + o.len, ne = a0 + len;
  if (fmaxf(o.a0, a0) >= fminf(oe, ne)) return mask_for(o.a0, o.len) | mask_for(a0, len);   // rozłączne
  Mask m = 0;
  float sl = fabsf(a0 - o.a0), el = fabsf(ne - oe);
  if (sl > 0.01f) m |= mask_for(fminf(o.a0, a0), sl);
  if (el > 0.01f) m |= mask_for(fminf(oe, ne), el);
  return m;
}

inline void geometry(int *cx, int *cy, int *r) {
  lv_area_t oc;
  lv_obj_get_coords(S.obj, &oc);
  int w = lv_area_get_width(&oc);
  *cx = oc.x1 + w / 2;
  *cy = oc.y1 + lv_area_get_height(&oc) / 2;
  *r = w / 2;
}

// Promień zewnętrzny pierścienia treści (ustawiany z YAML: arc_d / 2).
inline int content_r = 158;
// Prostokąt otaczający kątów [a, b] stopni (obie wartości mogą wychodzić poza 0-360) dla promienia rr.
inline void span_area_r(int rr, int w, float a, float b, lv_area_t *out) {
  int cx, cy, r;
  geometry(&cx, &cy, &r);
  int s = ((int) floorf(a) % 360 + 360) % 360;
  int e = ((int) ceilf(b) % 360 + 360) % 360;
  lv_draw_arc_get_area(cx, cy, rr, s, e, w, false, out);
}
inline void span_area(float a, float b, lv_area_t *out) {
  int cx, cy, r;
  geometry(&cx, &cy, &r);
  span_area_r(r, 10, a, b, out);
}
inline void bucket_area(int b, lv_area_t *a) { span_area(b * BW() - 2.0f, (b + 1) * BW() + 2.0f, a); }

// Unieważnienie w LVGL (gdy nie ma bezpośredniego wysyłania): S.nb kubełków, po S.grp na prostokąt.
inline void invalidate(Mask m) {
  if (S.obj == nullptr || m == 0) return;
  const int per = MB / S.nb;                         // kubełki maski na kubełek LVGL
  for (int g = 0; g * S.grp < S.nb; g++) {
    Mask gm = 0;
    for (int k = 0; k < S.grp * per; k++) gm |= ((Mask) 1) << (g * S.grp * per + k);
    if (!(m & gm)) continue;
    lv_area_t a;
    span_area(g * S.grp * BW() - 2.0f, (g + 1) * S.grp * BW() + 2.0f, &a);
    lv_obj_invalidate_area(S.obj, &a);
    S.inv_n++;
  }
}

// ---------- rasteryzator ----------
struct Target {
  uint8_t *base = nullptr;   // piksel (buf_area.x1, buf_area.y1)
  int stride = 0;
  lv_area_t buf{};           // obszar bufora (współrzędne ekranu)
  lv_area_t clip{};          // obszar, w którym wolno rysować
  bool swapped = false;      // bufor RGB565 z zamienionymi bajtami (LVGL 9.6 / ESPHome 2026.11+)
};

static inline void blend565(uint16_t *p, uint16_t c, uint32_t a32) {   // a32: 0..32
  if (a32 >= 32) { *p = c; return; }
  if (a32 == 0) return;
  uint32_t fg = (c | ((uint32_t) c << 16)) & 0x07E0F81F;
  uint32_t bg = (*p | ((uint32_t) *p << 16)) & 0x07E0F81F;
  uint32_t r = ((((fg - bg) * a32) >> 5) + bg) & 0x07E0F81F;
  *p = (uint16_t) ((r >> 16) | r);
}

static inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

// Szybka podłoga dla wartości > -4096 (bez wywołań biblioteki).
static inline int ffloor(float v) { return (int) (v + 4096.0f) - 4096; }
static inline int fceil(float v) { return 4096 - (int) (4096.0f - v); }

// Pamięć podręczna połówek szerokości wiersza: hw = sqrt(R^2 - dy^2) dla stałych promieni (bez sqrtf w pętli).
struct HwCache { float R = -1; float cy = 0; int h = 0; float *v = nullptr; };
inline HwCache hw_cache[16];
inline const float *hw_rows(float R, float cy, int h) {
  for (auto &c : hw_cache)
    if (c.v && fabsf(c.R - R) < 0.01f && fabsf(c.cy - cy) < 0.01f && c.h == h) return c.v;
  for (auto &c : hw_cache) {
    if (c.v) continue;
    c.v = new float[h];
    c.R = R; c.cy = cy; c.h = h;
    for (int y = 0; y < h; y++) {
      float q = R * R - (y - cy) * (y - cy);
      c.v[y] = q > 0 ? sqrtf(q) : -1.0f;
    }
    return c.v;
  }
  return nullptr;
}
inline int screen_h = 360;

// Pasmo pierścienia: promień zewnętrzny ro (krawędź), grubość w, kąty [a0, a0 + len] stopni
// (0 = prawo, rosną zgodnie z ruchem wskazówek zegara), krycie 0-255. Ostre, antyaliasowane końce.
// Pokrycie krawędzi promieniowych liczone liniowo z d^2 (bez pierwiastka na piksel).
inline void band(const Target &t, float cx, float cy, float ro, float w, float a0, float len, uint32_t rgb, int opa) {
  if (len <= 0.05f || w <= 0.0f || opa <= 0) return;
  const float ri = ro - w;
  const bool full = len >= 359.9f;
  const float k = 3.14159265f / 180.0f;
  const float c0 = cosf(a0 * k), s0 = sinf(a0 * k);
  const float c1 = cosf((a0 + len) * k), s1 = sinf((a0 + len) * k);
  const bool wide = len > 180.0f;
  const uint16_t col = lv_color_to_u16(lv_color_hex(rgb));
  const uint16_t colw = t.swapped ? __builtin_bswap16(col) : col;   // wartość do zapisu w buforze
  float bx1 = cx - ro - 1, bx2 = cx + ro + 1, by1 = cy - ro - 1, by2 = cy + ro + 1;
  if (!full && len < 90.0f) {
    float xs[4] = {cx + c0 * ro, cx + c0 * ri, cx + c1 * ro, cx + c1 * ri};
    float ys[4] = {cy + s0 * ro, cy + s0 * ri, cy + s1 * ro, cy + s1 * ri};
    bx1 = bx2 = xs[0]; by1 = by2 = ys[0];
    for (int i = 1; i < 4; i++) { bx1 = fminf(bx1, xs[i]); bx2 = fmaxf(bx2, xs[i]); by1 = fminf(by1, ys[i]); by2 = fmaxf(by2, ys[i]); }
    for (int q = 0; q < 4; q++) {
      float qa = q * 90.0f;
      float d = fmodf(qa - a0, 360.0f);
      if (d < 0) d += 360.0f;
      if (d <= len) {
        float qx = cx + (q == 0 ? ro : (q == 2 ? -ro : 0)), qy = cy + (q == 1 ? ro : (q == 3 ? -ro : 0));
        bx1 = fminf(bx1, qx); bx2 = fmaxf(bx2, qx); by1 = fminf(by1, qy); by2 = fmaxf(by2, qy);
      }
    }
    bx1 -= 1.5f; bx2 += 1.5f; by1 -= 1.5f; by2 += 1.5f;
  }
  int y1 = ffloor(by1), y2 = fceil(by2), x1b = ffloor(bx1), x2b = fceil(bx2);
  if (y1 < t.clip.y1) y1 = t.clip.y1;
  if (y2 > t.clip.y2) y2 = t.clip.y2;
  if (x1b < t.clip.x1) x1b = t.clip.x1;
  if (x2b > t.clip.x2) x2b = t.clip.x2;
  if (y1 > y2 || x1b > x2b) return;
  const float ro1 = ro + 0.5f, ri1 = ri - 0.5f;
  const float rof2 = (ro - 0.5f) * (ro - 0.5f), rif2 = (ri + 0.5f) * (ri + 0.5f);
  const float ro1_2 = ro1 * ro1, ri1_2 = ri1 > 0 ? ri1 * ri1 : 0.0f;
  const float inv_o = 1.0f / (2.0f * ro + 1.0f), inv_i = ri > 0.6f ? 1.0f / (2.0f * ri - 1.0f) : 1.0f;
  const float a32s = opa * (32.0f / 255.0f);
  const bool opaque = opa >= 255;
  const float *hwo = (y2 < screen_h) ? hw_rows(ro1, cy, screen_h) : nullptr;
  const float *hwi = (y2 < screen_h && ri1 > 0) ? hw_rows(ri1, cy, screen_h) : nullptr;
  for (int y = y1; y <= y2; y++) {
    const float dy = y - cy, dy2 = dy * dy;
    float ox, ix;
    if (hwo && y >= 0) ox = hwo[y];
    else { float o2 = ro1_2 - dy2; ox = o2 > 0 ? sqrtf(o2) : -1.0f; }
    if (ox < 0) continue;
    if (ri1 <= 0) ix = -1.0f;
    else if (hwi && y >= 0) ix = hwi[y];
    else { float i2 = ri1_2 - dy2; ix = i2 > 0 ? sqrtf(i2) : -1.0f; }
    uint16_t *row = (uint16_t *) (t.base + (y - t.buf.y1) * t.stride) - t.buf.x1;
    const float e0b = c0 * dy + 0.5f, e1b = -c1 * dy + 0.5f;
    for (int side = 0; side < 2; side++) {
      int xa, xb;
      if (ix < 0) {
        if (side) break;
        xa = ffloor(cx - ox); xb = fceil(cx + ox);
      } else if (side == 0) {
        xa = ffloor(cx - ox); xb = fceil(cx - ix);
      } else {
        xa = ffloor(cx + ix); xb = fceil(cx + ox);
      }
      if (xa < x1b) xa = x1b;
      if (xb > x2b) xb = x2b;
      float dx = xa - cx;
      float d2 = dx * dx + dy2;
      for (int x = xa; x <= xb; x++, d2 += 2.0f * dx + 1.0f, dx += 1.0f) {
        if (d2 >= ro1_2 || d2 <= ri1_2) continue;
        float cov = 1.0f;
        if (d2 > rof2) cov = (ro1_2 - d2) * inv_o;               // krawędź zewnętrzna
        if (d2 < rif2) cov *= (d2 - ri1_2) * inv_i;              // krawędź wewnętrzna
        if (!full) {
          float e0 = e0b - s0 * dx, e1 = s1 * dx + e1b;
          if (wide) {
            if (e0 <= 0.0f && e1 <= 0.0f) continue;
            if (e0 < 1.0f && e1 < 1.0f) cov *= fmaxf(clamp01(e0), clamp01(e1));
          } else {
            if (e0 <= 0.0f || e1 <= 0.0f) continue;
            if (e0 < 1.0f) cov *= e0;
            if (e1 < 1.0f) cov *= e1;
          }
        }
        if (opaque && cov >= 0.985f) { row[x] = colw; continue; }
        if (t.swapped) {
          uint16_t v = __builtin_bswap16(row[x]);
          blend565(&v, col, (uint32_t) (cov * a32s + 0.5f));
          row[x] = __builtin_bswap16(v);
        } else blend565(&row[x], col, (uint32_t) (cov * a32s + 0.5f));
      }
    }
  }
}

inline void draw_content(const Target &t, float cx, float cy) {
  if (C.mode == 0 || S.no_content) return;
  const float rr = content_r, w = C.width;
  if (C.mode == 1) {
    band(t, cx, cy, rr, w, 45.0f, 90.0f, C.c_off, 255);          // dół: poza skalą
    band(t, cx, cy, rr, w, 135.0f, 270.0f, C.c_track, 255);      // skala
    float p = C.pct < 0 ? 0 : (C.pct > 100 ? 100 : C.pct);
    if (C.fill && p > 0.05f) band(t, cx, cy, rr, w, 135.0f, p * 2.7f, C.c_fill, 255);
    if (C.fill && !std::isnan(C.pct2)) {
      float p2 = C.pct2 > 100 ? 100 : C.pct2;
      if (p2 - p > 0.05f) band(t, cx, cy, rr, w, 135.0f + p * 2.7f, (p2 - p) * 2.7f, C.c_neg, 255);
    }
    if (!std::isnan(C.dot)) {                                       // kreska (np. temperatura zadana termostatu)
      float q = C.dot < 0 ? 0 : (C.dot > 100 ? 100 : C.dot);
      float a = 135.0f + q * 2.7f;
      band(t, cx, cy, rr + 4, w + 8, a - 1.9f, 3.8f, 0x000000, 255);   // czarna obwódka
      band(t, cx, cy, rr + 3, w + 6, a - 0.9f, 1.8f, 0xF1F5F9, 255);
    }
  } else if (C.mode == 5) {
    const int n = C.fn > 0 && C.fn <= 12 ? C.fn : 12;
    const float step = 360.0f / n;
    for (int k = 0; k < n; k++) {
      const float a = 270.0f + k * step;
      // podziałka: krótkie kreski na zewnątrz pasma, mocniejsze co 3 pozycje (12, 3, 6, 9)
      const bool cur = (k == C.fnow);
      if (C.fcol[k]) {                                                                                   // łuk temperatur: teraz grubszy (kolory liczy nav.yaml)
        if (cur) band(t, cx, cy, rr - 1, 8.0f, a - step / 2.0f + 1.5f, step - 3.0f, C.fcol[k], 255);
        else band(t, cx, cy, rr - 3, 4.0f, a - step / 2.0f + 1.5f, step - 3.0f, C.fcol[k], 255);
      }
      if (C.fbar[k] > 0.5f) band(t, cx, cy, rr - 2, C.fbar[k], a - 2.6f, 5.2f, cur ? C.c_fill : mix(0x000000, C.c_fill, 0.7f), 255);   // słupek opadów
    }
  } else if (C.mode == 6) {                                       // wybór: odcinki z przerwami, wybrany w kolorze
    const int n = C.fn >= 2 && C.fn <= 12 ? C.fn : 2;
    const float step = 360.0f / n, gap = 6.0f;
    for (int k = 0; k < n; k++)
      band(t, cx, cy, rr, w, 270.0f + k * step + gap / 2.0f, step - gap, k == C.fnow ? C.c_fill : C.c_track, 255);
  } else if (C.mode == 8) {                                       // energia: tor 270 st. jak skala wartości, zero u góry
    band(t, cx, cy, rr, w, 45.0f, 90.0f, C.c_off, 255);
    band(t, cx, cy, rr, w, 135.0f, 270.0f, C.c_track, 255);
    if (!std::isnan(C.bi)) {
      const float b = C.bi < -1 ? -1 : (C.bi > 1 ? 1 : C.bi);
      if (b > 0.002f) band(t, cx, cy, rr, w, 270.0f - b * 135.0f, b * 135.0f, C.c_neg, 255);        // pobór: w lewo
      else if (b < -0.002f) band(t, cx, cy, rr, w, 270.0f, -b * 135.0f, C.c_fill, 255);            // oddawanie: w prawo
      band(t, cx, cy, rr + 1, w + 2, 270.0f - 0.6f, 1.2f, 0x46505F, 255);                        // zero
      if (!std::isnan(C.bi_prev)) {                                                              // trend: bilans sprzed kilku minut
        const float bp = C.bi_prev < -1 ? -1 : (C.bi_prev > 1 ? 1 : C.bi_prev);
        const float a = 270.0f - bp * 135.0f;
        band(t, cx, cy, rr + 3, w + 6, a - 1.4f, 2.8f, 0x000000, 255);
        band(t, cx, cy, rr + 2, w + 4, a - 0.6f, 1.2f, 0x8A94A6, 255);
      }
    }
  } else if (C.mode == 7) {                                       // koło barw: 72 odcinki po 5 stopni (z zakładką, bez szwów)
    for (int k = 0; k < 72; k++) band(t, cx, cy, rr, w, 270.0f + k * 5.0f - 2.5f, 5.6f, hsv(k * 5.0f), 255);
    if (!std::isnan(C.dot)) {                                     // znacznik wybranego odcienia
      const float a = 270.0f + C.dot;
      band(t, cx, cy, rr + 4, w + 8, a - 2.4f, 4.8f, 0x000000, 255);
      band(t, cx, cy, rr + 3, w + 6, a - 1.2f, 2.4f, 0xF1F5F9, 255);
    }
  } else {
    uint32_t c = (C.mode == 3) ? C.c_track : C.c_fill;
    int opa = (C.mode == 2) ? 204 : (C.mode == 4 ? 128 : 255);
    band(t, cx, cy, rr, w, 0.0f, 360.0f, c, opa);
  }
}

inline void draw_nav(const Target &t, float cx, float cy, float r) {
  for (int pass = 0; pass < 2; pass++) {          // najpierw łuki znikające, na nich pojawiające się
    for (int i = 0; i < N; i++) {
      const Seg &g = S.cur[i];
      if (!g.vis || g.len < 0.2f || g.opa < 4) continue;
      bool vanishing = S.busy && !S.to[i].vis;
      if ((pass == 0) != vanishing) continue;
      if (S.pat[i] >= 1 && g.len >= 12.0f) {     // alarm: odcinki 5° z nacięciami 2.5° w połowie jasności (kształt niezależny od koloru)
        const float gap = 2.5f;
        band(t, cx, cy, r, g.width, g.a0, g.len, mix(0x000000, g.color, 0.5f), g.opa);   // tło nacięć
        int k = (int) lroundf((g.len + gap) / (5.0f + gap));
        if (k < 2) k = 2;
        const float piece = (g.len + gap) / k - gap;
        for (int j = 0; j < k; j++) band(t, cx, cy, r, g.width, g.a0 + j * (piece + gap), piece, g.color, g.opa);
      } else if (S.pat[i] >= 1) {                 // kropka / krótki odcinek z alarmem: grubszy (do środka)
        band(t, cx, cy, r, g.width + 5, g.a0, g.len, g.color, g.opa);
      } else {
        band(t, cx, cy, r, g.width, g.a0, g.len, g.color, g.opa);
      }
    }
  }
}

// Rysowanie (zdarzenie DRAW_MAIN obiektu ring_canvas): pierścień treści, potem segmenty nawigacji.
inline void draw_cb(lv_event_t *e) {
  lv_layer_t *layer = lv_event_get_layer(e);
  if (layer == nullptr) return;
  const uint32_t t_in = micros();
  // dokończ wcześniejsze zadania LVGL (tło), żeby nie zamazały naszych pikseli
  for (int guard = 0; layer->draw_task_head != nullptr && guard < 64; guard++) lv_draw_dispatch_layer(nullptr, layer);
  const uint32_t t_draw = micros();
  S.wait_us += t_draw - t_in;
  S.cb_n++;
  S.clip_px += (uint32_t) lv_area_get_size(&layer->_clip_area);
  if (lv_draw_layer_alloc_buf(layer) == nullptr || layer->draw_buf == nullptr) return;
  const bool swapped = (int) layer->draw_buf->header.cf == 0x1B;   // LV_COLOR_FORMAT_RGB565_SWAPPED (LVGL 9.6+)
  if (layer->draw_buf->header.cf != LV_COLOR_FORMAT_RGB565 && !swapped) {
    static bool warned = false;
    if (!warned) { warned = true; ESP_LOGE("ring", "nieobslugiwany format bufora %d (wymagany RGB565 albo RGB565_SWAPPED)", (int) layer->draw_buf->header.cf); }
    return;
  }
  Target t;
  t.swapped = swapped;
  t.buf = layer->buf_area;
  t.stride = layer->draw_buf->header.stride;
  t.base = (uint8_t *) layer->draw_buf->data;
  if (!intersect(&t.clip, &layer->_clip_area, &t.buf)) return;
  lv_area_t oc;
  lv_obj_get_coords(S.obj, &oc);
  const float cx = oc.x1 + (lv_area_get_width(&oc) - 1) / 2.0f;
  const float cy = oc.y1 + (lv_area_get_height(&oc) - 1) / 2.0f;
  const float r = lv_area_get_width(&oc) / 2.0f;
  draw_content(t, cx, cy);
  draw_nav(t, cx, cy, r);
  S.cb_us += micros() - t_draw;
}

// ---------- bezpośrednie wysyłanie kafelków pierścienia nawigacji ----------
struct Tile { int x1, y1, x2, y2; Mask mask; };
inline std::vector<Tile> tiles;
inline esphome::display::Display *disp = nullptr;
inline bool disp_big_endian = true;
inline uint16_t *tbuf = nullptr;
inline bool tiles_ready = false;
static const float R_SAFE = 146.0f;   // poniżej tego promienia rysuje LVGL (teksty kończą się na ~143)

inline void geom_f(float *cx, float *cy, float *r) {
  lv_area_t oc;
  lv_obj_get_coords(S.obj, &oc);
  *cx = oc.x1 + (lv_area_get_width(&oc) - 1) / 2.0f;
  *cy = oc.y1 + (lv_area_get_height(&oc) - 1) / 2.0f;
  *r = lv_area_get_width(&oc) / 2.0f;
}

// Kafelki: pasy wierszy, każdy w całości w strefie r >= R_SAFE, razem pokrywają pasmo nawigacji.
// Wyrównanie do 2 px (wymóg kontrolera ekranu, jak draw_rounding w LVGL).
inline void build_tiles() {
  tiles.clear();
  lv_obj_update_layout(S.obj);
  float cx, cy, R;
  geom_f(&cx, &cy, &R);
  const int W = lv_display_get_horizontal_resolution(nullptr), H = lv_display_get_vertical_resolution(nullptr);
  screen_h = H;
  const float RN = R - 10.0f, RO = R + 1.5f;       // pokryj od wewnętrznej krawędzi pasma (szer. maks. 8) z zapasem
  auto add = [&](int ya, int yb, float xa, float xb) {
    int x1 = ffloor(xa), x2 = fceil(xb);
    x1 &= ~1; if (!(x2 & 1)) x2++;
    ya &= ~1; if (!(yb & 1)) yb++;
    if (x1 < 0) x1 = 0;
    if (x2 > W - 1) x2 = W - 1;
    if (ya < 0) ya = 0;
    if (yb > H - 1) yb = H - 1;
    if (x1 > x2 || ya > yb) return;
    Tile tl{x1, ya, x2, yb, 0};
    for (int y = ya; y <= yb; y++)                   // maska kątowa kafelka (piksele pasma nawigacji)
      for (int x = x1; x <= x2; x++) {
        float dx = x - cx, dy = y - cy, d = sqrtf(dx * dx + dy * dy);
        if (d < RN - 2 || d > RO + 1) continue;
        float a = atan2f(dy, dx) * 57.29578f;
        if (a < 0) a += 360.0f;
        int b = (int) (a / 7.5f);
        if (b >= MB) b = MB - 1;
        tl.mask |= ((Mask) 1) << b;
      }
    tiles.push_back(tl);
  };
  // pasy górny i dolny: wiersze, w których pasmo nie ma "dziury" (|dy| >= RN)
  int yt1 = ffloor(cy - RO), yt2 = fceil(cy - RN), yb1 = ffloor(cy + RN), yb2 = fceil(cy + RO);
  {
    float d = cy - (yt2 + 0.0f); float hw = sqrtf(fmaxf(0, RO * RO - d * d));
    add(yt1, yt2, cx - hw, cx + hw);
    d = (yb1 + 0.0f) - cy; hw = sqrtf(fmaxf(0, RO * RO - d * d));
    add(yb1, yb2, cx - hw, cx + hw);
  }
  // pasy boczne: rozszerzaj pas, dopóki wewnętrzna krawędź mieści się w strefie R_SAFE
  int y = yt2 + 1;
  if (y & 1) y++;
  while (y < yb1) {
    int ya = y, yb = y + 1;
    auto ok = [&](int a, int b) {
      float dmin = fminf(fabsf(a - cy), fabsf(b - cy)), dmax = fmaxf(fabsf(a - cy), fabsf(b - cy));
      if (a <= cy && b >= cy) dmin = 0;
      float allowed = sqrtf(fmaxf(0, R_SAFE * R_SAFE - dmin * dmin)) + 1.0f;   // +1: wyrównanie do 2 px
      float need = sqrtf(fmaxf(0, RN * RN - dmax * dmax));
      return allowed <= need;
    };
    while (yb + 2 < yb1 && ok(ya, yb + 2)) yb += 2;
    if (yb >= yb1) yb = yb1 - 1;
    float dmin = (ya <= cy && yb >= cy) ? 0 : fminf(fabsf(ya - cy), fabsf(yb - cy));
    float xin = sqrtf(fmaxf(0, R_SAFE * R_SAFE - dmin * dmin)) + 1.0f;
    float xout = sqrtf(fmaxf(0, RO * RO - dmin * dmin));
    add(ya, yb, cx + xin, cx + xout);
    add(ya, yb, cx - xout, cx - xin);
    y = yb + 1;
  }
  size_t mx = 0;
  for (auto &tl : tiles) mx = std::max(mx, (size_t) (tl.x2 - tl.x1 + 1) * (tl.y2 - tl.y1 + 1));
  delete[] tbuf;
  tbuf = new uint16_t[mx];
  tiles_ready = true;
  size_t total = 0;
  for (auto &tl : tiles) total += (size_t) (tl.x2 - tl.x1 + 1) * (tl.y2 - tl.y1 + 1);
  ESP_LOGD("ring", "kafelki pierscienia: %u, razem %u px, najwiekszy %u px", (unsigned) tiles.size(), (unsigned) total, (unsigned) mx);
}

inline void push_tiles(Mask m) {
  if (!tiles_ready) build_tiles();
  float cx, cy, r;
  geom_f(&cx, &cy, &r);
  const uint32_t t0 = micros();
  for (auto &tl : tiles) {
    if (!(tl.mask & m)) continue;
    const int w = tl.x2 - tl.x1 + 1, h = tl.y2 - tl.y1 + 1;
    memset(tbuf, 0, (size_t) w * h * 2);             // tło: czarne (c_bg)
    Target t;
    t.base = (uint8_t *) tbuf;
    t.stride = w * 2;
    t.buf = {tl.x1, tl.y1, tl.x2, tl.y2};
    t.clip = t.buf;
    draw_content(t, cx, cy);
    draw_nav(t, cx, cy, r);
    if (disp_big_endian) {                           // jak LVGL (LV_COLOR_16_SWAP): zamiana bajtów tuż przed wysłaniem
      uint16_t *q = tbuf;
      for (int i = w * h; i > 0; i--, q++) *q = (uint16_t) ((*q << 8) | (*q >> 8));
    }
#if ESPHOME_VERSION_CODE >= VERSION_CODE(2026, 11, 0)
    // 2026.11+: wersja z ColorOrder jest przestarzała i w klasie bazowej rysuje piksel po pikselu (sterownik jej nie przejmuje)
    disp->draw_pixels_at(tl.x1, tl.y1, w, h, (const uint8_t *) tbuf, esphome::display::COLOR_BITNESS_565, disp_big_endian, 0, 0, 0);
#else
    disp->draw_pixels_at(tl.x1, tl.y1, w, h, (const uint8_t *) tbuf, esphome::display::COLOR_ORDER_RGB,
                         esphome::display::COLOR_BITNESS_565, disp_big_endian, 0, 0, 0);
#endif
    S.tile_n++;
    S.tile_px += (uint32_t) (w * h);
  }
  S.tile_us += micros() - t0;
  S.push_n++;
}

// Zmiana pierścienia nawigacji: kafelki prosto do ekranu, a bez wyświetlacza przez LVGL.
inline void refresh(Mask m) {
  if (m == 0 || S.obj == nullptr || S.paused) return;
  if (disp != nullptr) push_tiles(m);
  else invalidate(m);
}

// Unieważnienie pierścienia treści w zakresie kątów [a, b] (cały okrąg: a = 0, b = 360).
inline void invalidate_content(float a, float b, int w, int rr = 0) {
  if (S.obj == nullptr) return;
  if (rr == 0) rr = content_r;
  if (b - a >= 359.0f) {
    for (int g = 0; g < 6; g++) {
      lv_area_t ar;
      span_area_r(rr, w + 2, g * 60.0f - 2.0f, (g + 1) * 60.0f + 2.0f, &ar);
      lv_obj_invalidate_area(S.obj, &ar);
    }
    return;
  }
  for (float x = a; x < b; x += 60.0f) {
    lv_area_t ar;
    span_area_r(content_r, w + 4, x - 3.0f, fminf(x + 60.0f, b) + 3.0f, &ar);
    lv_obj_invalidate_area(S.obj, &ar);
  }
}

// Ustawia pierścień treści; odświeża tylko zmieniony zakres (np. przy obrocie w trybie edycji).
inline void set_content(const Content &n) {
  Content &o = C;
  bool look = (o.mode != n.mode || o.width != n.width || o.c_fill != n.c_fill || o.c_track != n.c_track ||
               o.c_off != n.c_off || o.fill != n.fill || o.fn != n.fn || o.c_tick != n.c_tick || o.fnow != n.fnow ||
               memcmp(o.fcol, n.fcol, sizeof(o.fcol)) != 0 || memcmp(o.fbar, n.fbar, sizeof(o.fbar)) != 0 ||
               std::isnan(o.pct2) != std::isnan(n.pct2) || (!std::isnan(n.pct2) && (fabsf(o.pct2 - n.pct2) > 0.01f || fabsf(o.pct - n.pct) > 0.01f || o.c_neg != n.c_neg)) ||
               (n.mode == 8 && (o.c_neg != n.c_neg || std::isnan(o.bi) != std::isnan(n.bi) || std::isnan(o.bi_prev) != std::isnan(n.bi_prev) ||
                                fabsf(o.bi - n.bi) > 0.001f || fabsf(o.bi_prev - n.bi_prev) > 0.001f)));
  if (look) {
    int w = o.width > n.width ? o.width : n.width;
    bool f5 = (o.mode == 5 || n.mode == 5 || o.mode == 8 || n.mode == 8);   // prognoza, energia: kreski poza pasmem
    o = n;
    if (f5) invalidate_content(0, 360, 34, content_r + 10);   // podziałka sięga r + 8
    else invalidate_content(0, 360, w + 4);
    return;
  }
  if (n.mode == 1) {
    float pa = 135.0f + fminf(o.pct, n.pct) * 2.7f, pb = 135.0f + fmaxf(o.pct, n.pct) * 2.7f;
    if (fabsf(o.pct - n.pct) > 0.01f) invalidate_content(pa, pb, n.width + 4);
    bool dn = std::isnan(o.dot) != std::isnan(n.dot) || (!std::isnan(n.dot) && fabsf(o.dot - n.dot) > 0.01f);
    if (dn) {
      if (!std::isnan(o.dot)) invalidate_content(135.0f + o.dot * 2.7f - 2, 135.0f + o.dot * 2.7f + 2, n.width + 8);
      if (!std::isnan(n.dot)) invalidate_content(135.0f + n.dot * 2.7f - 2, 135.0f + n.dot * 2.7f + 2, n.width + 8);
    }
  } else if (n.mode == 7) {                                       // koło barw: tylko okolice starego i nowego znacznika
    bool dn = std::isnan(o.dot) != std::isnan(n.dot) || (!std::isnan(n.dot) && fabsf(o.dot - n.dot) > 0.01f);
    if (dn) {
      auto inv = [&](float d) {
        if (std::isnan(d)) return;
        float a = norm(270.0f + d);
        if (a < 4.0f || a > 356.0f) { invalidate_content(0, 6, n.width + 8); invalidate_content(354, 360, n.width + 8); }
        else invalidate_content(a - 3, a + 3, n.width + 8);
      };
      inv(o.dot);
      inv(n.dot);
    }
  }
  o = n;
}

// ---- pomiar wydajności (log "zoom") ----
inline void perf_refr_start(lv_event_t *) { S.refr_t0 = micros(); S.rendered = false; }
inline void perf_rend_start(lv_event_t *) { S.rend_t0 = micros(); S.rendered = true; }
inline void perf_rend_ready(lv_event_t *) { S.rend_us += micros() - S.rend_t0; }
inline void perf_flush_start(lv_event_t *e) {
  S.fl_t0 = micros();
  S.fl_n++;
  lv_area_t *a = (lv_area_t *) lv_event_get_param(e);
  if (a) S.fl_px += (uint32_t) lv_area_get_size(a);
}
inline void perf_flush_finish(lv_event_t *) { S.fl_us += micros() - S.fl_t0; }
inline void perf_refr_ready(lv_event_t *) {
  if (S.rendered) {
    S.refr_us += micros() - S.refr_t0;
    S.refr_n++;
  }
}

// nb = liczba kubełków rysowania (<= 48), grp = ile kubełków na jeden prostokąt unieważniania (nb % grp == 0).
// Prostokątów unieważniania musi być mniej niż 32 (LVGL: LV_INV_BUF_SIZE), inaczej odświeża cały ekran.
inline void configure(int nb, int grp) {
  if (nb < 3) nb = 3;
  if (nb > NB_MAX) nb = NB_MAX;
  while (MB % nb != 0) nb++;
  if (grp < 1 || nb % grp != 0) grp = 1;
  if (S.obj) invalidate(MALL);                       // stary podział: odmaluj wszystko
  S.nb = nb;
  S.grp = grp;
  if (S.obj) invalidate(MALL);
}

inline void on_refr_ready(lv_event_t *);
inline void init(lv_obj_t *obj, bool perf, int nb, int grp, int content_radius, esphome::display::Display *d = nullptr,
                 bool big_endian = true) {
  S.obj = obj;
  disp = d;
  disp_big_endian = big_endian;
  content_r = content_radius;
  S.nb = (nb >= 3 && nb <= NB_MAX && MB % nb == 0) ? nb : 12;
  S.grp = (grp >= 1 && S.nb % grp == 0) ? grp : 1;
  S.perf = perf;
  lv_obj_add_event_cb(obj, draw_cb, LV_EVENT_DRAW_MAIN, nullptr);
  lv_display_add_event_cb(lv_display_get_default(), [](lv_event_t *e) { on_refr_ready(e); }, LV_EVENT_REFR_READY, nullptr);
  if (perf && !S.perf_hooked) {
    S.perf_hooked = true;
    lv_display_t *d = lv_display_get_default();
    lv_display_add_event_cb(d, perf_refr_start, LV_EVENT_REFR_START, nullptr);
    lv_display_add_event_cb(d, perf_rend_start, LV_EVENT_RENDER_START, nullptr);
    lv_display_add_event_cb(d, perf_rend_ready, LV_EVENT_RENDER_READY, nullptr);
    lv_display_add_event_cb(d, perf_refr_ready, LV_EVENT_REFR_READY, nullptr);
    lv_display_add_event_cb(d, perf_flush_start, LV_EVENT_FLUSH_START, nullptr);
    lv_display_add_event_cb(d, perf_flush_finish, LV_EVENT_FLUSH_FINISH, nullptr);
  }
}

inline void anim_exec(void *, int32_t v) {
  float t = v / 1000.0f;
  Mask m = 0;
  S.ticks++;
  for (int i = 0; i < N; i++) {
    Seg &c = S.cur[i];
    const Seg &f = S.from[i], &g = S.to[i];
    float a0 = f.a0 + (g.a0 - f.a0) * t, l = f.len + (g.len - f.len) * t;
    uint32_t col = mix(f.color, g.color, t);
    int w = (int) lroundf(f.width + (g.width - f.width) * t);
    int op;
    if (f.fade > 0) op = (int) lroundf(f.opa + (255 - f.opa) * fminf(1.0f, 2.0f * t));        // pojawia się: 1. połowa
    else if (f.fade < 0) op = (int) lroundf(f.opa * (1.0f - fmaxf(0.0f, 2.0f * t - 1.0f)));   // znika: 2. połowa
    else op = (int) lroundf(f.opa + (g.opa - f.opa) * t);
    if (fabsf(a0 - c.a0) < 0.01f && fabsf(l - c.len) < 0.01f && col == c.color && w == c.width && op == c.opa) continue;
    bool same_look = (col == c.color && w == c.width && op == c.opa);
    if (same_look) m |= delta_mask(c, a0, l);       // tylko zmienione końce łuku
    else m |= mask_seg(c);                           // zmiana koloru/grubości: stary cały łuk
    c.a0 = a0;
    c.len = l;
    c.color = col;
    c.width = w;
    c.opa = op;
    if (!same_look) m |= mask_seg(c);                // ... i nowy cały łuk
  }
  refresh(m);
}

inline void anim_done(lv_anim_t *) {
  S.busy = false;
  Mask m = 0;
  for (int i = 0; i < N; i++) {
    Seg &c = S.cur[i];
    const Seg &g = S.to[i];
    bool same_look = (c.vis == g.vis && c.color == g.color && c.width == g.width && c.opa == 255);
    if (same_look) m |= delta_mask(c, g.a0, g.len);
    else m |= mask_seg(c);
    c.a0 = g.a0;
    c.len = g.len;
    c.vis = g.vis;
    c.color = g.color;
    c.width = g.width;
    c.opa = 255;
    c.fade = 0;
    if (!same_look) m |= mask_seg(c);
  }
  refresh(m);
  if (S.perf) {
    uint32_t ms = millis() - S.anim_t0, n = S.refr_n;
    if (disp != nullptr) {                           // tryb kafelków: LVGL nie uczestniczy w animacji
      uint32_t p = S.push_n;
      ESP_LOGI("zoom", "animacja %ums: %u klatek (%.1f fps), %.1f ms/klatke, %.1f kafelkow, %.0f kpx/klatke; przed animacja LVGL %u ms",
               (unsigned) ms, (unsigned) p, p * 1000.0f / (ms ? ms : 1), p ? S.tile_us / 1000.0f / p : 0.0f,
               p ? (float) S.tile_n / p : 0.0f, p ? S.tile_px / 1000.0f / p : 0.0f, (unsigned) S.stage_ms);
    } else {                                         // tryb LVGL (ring_direct: "0")
      ESP_LOGI("zoom", "animacja %ums: %u odswiezen (%.1f fps), %.1f ms/odswiezenie (pierscienie %.1f ms, flush %.1f ms, %.0f kpx)",
               (unsigned) ms, (unsigned) n, n * 1000.0f / (ms ? ms : 1), n ? S.refr_us / 1000.0f / n : 0.0f,
               n ? S.cb_us / 1000.0f / n : 0.0f, n ? S.fl_us / 1000.0f / n : 0.0f, n ? S.clip_px / 1000.0f / n : 0.0f);
    }
  }
}

// Ustawia cel: geometria (a0, len), widoczność, kolor i grubość każdego z N segmentów.
// zoomed = stan docelowy to poziom 1/2 (widoczność ustawiana od razu), inaczej na końcu animacji.
// Geometria, z której pojawi się łuk i przy następnym apply() (np. łuk grupy przy wyjściu z listy encji).
inline void set_start(int i, float a0, float len) {
  if (i < 0 || i >= N) return;
  S.start_a0[i] = a0; S.start_len[i] = len; S.start_set[i] = true;
}
// Wzory segmentów (alarm = nacięcia); zmiana odświeża tylko dotknięte segmenty. Wołać przed apply().
inline void set_pattern(const int *pat) {
  Mask m = 0;
  for (int i = 0; i < N; i++) {
    if (S.pat[i] == pat[i]) continue;
    S.pat[i] = pat[i];
    m |= mask_seg(S.cur[i]) | mask_seg(S.to[i]);
  }
  if (m) refresh(m);
}
inline void apply(const float *a0, const float *len, const int *vis, const uint32_t *color, const int *width,
                  bool zoomed, int anim_ms) {
  struct ClearStart { ~ClearStart() { for (int i = 0; i < N; i++) S.start_set[i] = false; } } clear_start;   // set_start działa tylko raz
  Mask m = 0;
  bool changed = !S.inited;
  for (int i = 0; i < N && !changed; i++) {
    float d = fmodf(fabsf(a0[i] - S.to[i].a0), 360.0f);
    if (d > 180.0f) d = 360.0f - d;
    if (d > 0.2f || fabsf(len[i] - S.to[i].len) > 0.2f) changed = true;
  }
  int dur = anim_ms;
  if (!changed && !S.busy && S.inited && anim_ms > 0) {
    bool look = false;                               // zmiana fokusu: krótkie przejście koloru i grubości
    for (int i = 0; i < N; i++)
      if (S.cur[i].vis == vis[i] && vis[i] && (S.cur[i].color != color[i] || S.cur[i].width != width[i])) look = true;
    if (look) {
      changed = true;
      dur = anim_ms * 2 / 3;
    }
  }
  if (!changed) {
    for (int i = 0; i < N; i++) {                    // kolor i grubość bez zmiany geometrii
      Seg &c = S.cur[i];
      if (S.busy) {                                  // w trakcie animacji zmieniamy tylko cel
        S.to[i].color = color[i];
        S.to[i].width = width[i];
      } else if (c.color != color[i] || c.width != width[i]) {
        m |= mask_seg(c);
        c.color = S.to[i].color = color[i];
        c.width = S.to[i].width = width[i];
        m |= mask_seg(c);
      }
    }
    if (!S.busy) {
      for (int i = 0; i < N; i++) {
        if (S.cur[i].vis != vis[i]) {
          m |= mask_seg(S.cur[i]);
          S.cur[i].vis = S.to[i].vis = vis[i];
          m |= mask_seg(S.cur[i]);
        }
      }
    }
    refresh(m);
    return;
  }
  if (!S.inited || anim_ms <= 0) {
    lv_anim_delete(&S, anim_exec);
    for (int i = 0; i < N; i++) {
      m |= mask_seg(S.cur[i]);
      Seg &c = S.cur[i];
      c.a0 = a0[i];
      c.len = len[i];
      c.vis = vis[i];
      c.color = color[i];
      c.width = width[i];
      S.to[i] = c;
      m |= mask_seg(c);
    }
    S.inited = true;
    S.busy = false;
    refresh(m);
    return;
  }
  // animacja od aktualnego stanu do celu (przerwana animacja startuje z bieżącej pozycji).
  // Łuki pojawiające się: od razu docelowy kolor, krycie 0 -> 255 w 1. połowie. Znikające: zachowują kolor,
  // jadą do swojej geometrii docelowej i gasną w 2. połowie (przenikanie bez ciemnej dziury).
  lv_anim_delete(&S, anim_exec);
  for (int i = 0; i < N; i++) {
    Seg &c = S.cur[i];
    if (S.start_set[i] && !c.vis && vis[i]) { c.a0 = S.start_a0[i]; c.len = S.start_len[i]; }
    S.start_set[i] = false;
    float a = a0[i];
    const int dir = S.dir;
    if (dir != 0 && i >= 16) {                    // encje: w kierunku ruchu, z zapasem 60° wstecz (cele tuż przed startem)
      if (dir > 0) a -= 360.0f * floorf((a - (c.a0 - 60.0f)) / 360.0f);   // a w [start - 60, start + 300)
      else a += 360.0f * floorf(((c.a0 + 60.0f) - a) / 360.0f);           // a w (start - 300, start + 60]
    } else if (dir > 0) {                                // zgodnie z ruchem wskazówek (rozwijanie od stałej krawędzi)
      a -= 360.0f * floorf((a - c.a0) / 360.0f);
      if (a - c.a0 > 359.0f) a -= 360.0f;
    } else if (dir < 0) {                         // przeciwnie (zwijanie)
      a += 360.0f * floorf((c.a0 - a) / 360.0f);
      if (c.a0 - a > 359.0f) a += 360.0f;
    } else {
      a -= 360.0f * roundf((a - c.a0) / 360.0f);  // najkrótsza droga kątowa
    }
    c.fade = 0;
    if (!c.vis && vis[i]) {
      m |= mask_seg(c);
      c.vis = 1;
      c.opa = 0;
      c.color = color[i];
      c.width = width[i];
      c.fade = 1;
    } else if (c.vis && !vis[i]) {
      c.fade = -1;
    }
    S.from[i] = c;
    S.to[i].a0 = a;
    S.to[i].len = len[i];
    S.to[i].vis = vis[i];
    if (c.vis && !vis[i]) {                       // znikający: zostaje pełny pod pojawiającymi się (rysowany pierwszy)
      S.to[i].color = c.color;
      S.to[i].width = c.width;
      S.to[i].opa = 255;
    } else {
      S.to[i].color = color[i];
      S.to[i].width = width[i];
      S.to[i].opa = 255;
    }
  }
  refresh(m);
  // Start animacji dopiero po najbliższym odświeżeniu LVGL: zmiana treści środka (teksty, pierścień treści)
  // renderuje się raz, zanim pierścień zacznie się ruszać, więc długa klatka LVGL nie "zjada" początku animacji.
  S.pending_dur = dur;
  S.anim_pending = true;
  S.stage_t0 = millis();
  S.busy = true;
}

inline void start_anim() {
  S.anim_pending = false;
  S.stage_ms = millis() - S.stage_t0;
  if (S.perf) {
    S.refr_us = S.rend_us = S.refr_n = S.ticks = 0;
    S.cb_us = S.wait_us = S.cb_n = S.clip_px = S.inv_n = S.fl_us = S.fl_n = S.fl_px = 0;
    S.tile_us = S.tile_n = S.tile_px = S.push_n = 0;
    S.anim_t0 = millis();
  }
  lv_anim_t an;
  lv_anim_init(&an);
  lv_anim_set_var(&an, &S);
  lv_anim_set_values(&an, 0, 1000);
  lv_anim_set_duration(&an, S.pending_dur);
  lv_anim_set_path_cb(&an, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&an, anim_exec);
  lv_anim_set_completed_cb(&an, anim_done);
  lv_anim_start(&an);
}

// Wywoływane po każdym odświeżeniu LVGL (także gdy nic nie było do narysowania).
inline void on_refr_ready(lv_event_t *) {
  if (S.anim_pending) start_anim();
}

}  // namespace ring
