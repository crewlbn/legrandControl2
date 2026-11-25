// Pierścienie układu "zoom" (nawigacja + pierścień treści) rysowane własnym kodem zamiast widżetów lv_arc.
//
// Przyczyna wolnych klatek: lv_draw_sw_arc liczy maski (kąt + dwa promienie) dla KAŻDEGO piksela
// przecięcia obszaru przerysowania z kwadratem łuku. Łuki leżą na obwodzie, a ich kwadraty pokrywają
// prawie cały ekran, więc każdy łuk kosztuje tyle co pełny ekran masek, niezależnie od długości.
// Pomiar na ESP32-S3: pierścień treści (3 łuki Ø316) ~30 ms na klatkę, pierścień nawigacji ~50 ms.
//
// Rozwiązanie: każdy łuk rysujemy jako kawałki po PIECE stopni, a każdy kawałek przycinamy do jego
// własnego, ciasnego prostokąta (lv_draw_arc_get_area). Maski liczą się tylko w pobliżu pasma łuku,
// więc koszt jest proporcjonalny do długości łuku, a nie do pola ekranu. Kawałki zachodzą na siebie
// o 1 stopień i są nieprzezroczyste (krycie = kolor zmieszany z czarnym tłem), więc nie ma szwów.
// Zaokrąglone końce to koła rysowane w tym samym kącie co koniec łuku (te same całkowite stopnie).
//
// Unieważnianie: pierścień dzielimy na S.nb kubełków kątowych; przy zmianie odświeżamy tylko
// kubełki, przez które przesunęły się końce łuków.
#pragma once
#include <cmath>
#include "lvgl.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace ring {

static const int N = 23;     // 0-15 grupy i kropki, 16-21 encje, 22 marker powrotu (jedna grupa)
static const int NB_MAX = 48;
typedef uint64_t Mask;

struct Seg {
  float a0 = 0, len = 0;     // kąt początkowy (stopnie, bez zawijania) i długość
  int vis = 0;
  uint32_t color = 0x1E2736;
  int width = 4;
  int opa = 255;             // krycie (przenikanie łuków przy wejściu/wyjściu z grupy)
};

struct State {
  int nb = 12, grp = 1;      // kubełki unieważniania i kubełki na jeden prostokąt
  bool rounded = false;      // zaokrąglone końce segmentów nawigacji
  bool no_content = false;   // test wydajności: bez pierścienia treści
  Seg cur[N], from[N], to[N];
  lv_obj_t *obj = nullptr;
  bool busy = false, inited = false, perf = false, perf_hooked = false, rendered = false;
  uint32_t anim_t0 = 0, ticks = 0, refr_t0 = 0, rend_t0 = 0, refr_us = 0, rend_us = 0, refr_n = 0;
};
// Pierścień treści (encja): 0 brak, 1 wartość (270 stopni skali + dół poza skalą), 2 zapalony, 3 zgaszony, 4 przygaszony
struct Content {
  int mode = 0;
  float pct = 0;             // wypełnienie skali 0-100 (tryb 1)
  bool fill = true;          // tryb 1: rysuj wypełnienie
  float dot = NAN;           // tryb 1: kropka (np. aktualna temperatura), 0-100
  int width = 10;
  uint32_t c_fill = 0, c_track = 0, c_off = 0;
};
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
inline Mask mask_for(float a0, float len) {
  if (len <= 0.0f) return 0;
  if (len >= 358.0f) return (((Mask) 1) << S.nb) - 1;
  float s = norm(a0) - 2.0f, e = s + len + 4.0f;
  Mask m = 0;
  for (int b = 0; b < S.nb; b++) {
    for (int k = -1; k <= 1; k++) {
      float l = b * BW() + 360.0f * k, h = (b + 1) * BW() + 360.0f * k;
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

inline void invalidate(Mask m) {
  if (S.obj == nullptr || m == 0) return;
  for (int g = 0; g * S.grp < S.nb; g++) {
    Mask gm = 0;
    for (int k = 0; k < S.grp; k++) gm |= ((Mask) 1) << (g * S.grp + k);
    if (!(m & gm)) continue;
    lv_area_t a;
    span_area(g * S.grp * BW() - 2.0f, (g + 1) * S.grp * BW() + 2.0f, &a);
    lv_obj_invalidate_area(S.obj, &a);
  }
}

static const int PIECE = 6;   // stopnie na kawałek (360 musi się dzielić)

inline lv_color_t on_black(uint32_t c, int opa) {
  if (opa >= 255) return lv_color_hex(c);
  return lv_color_hex(mix(0x000000, c, opa / 255.0f));
}

inline void draw_disc(lv_layer_t *layer, const lv_area_t &clip, float x, float y, int d, lv_color_t col,
                      int border = 0, lv_color_t bcol = lv_color_black()) {
  lv_area_t a;
  a.x1 = (int) lroundf(x - d / 2.0f);
  a.y1 = (int) lroundf(y - d / 2.0f);
  a.x2 = a.x1 + d - 1;
  a.y2 = a.y1 + d - 1;
  lv_area_t c;
  if (!intersect(&c, &clip, &a)) return;
  lv_draw_rect_dsc_t r;
  lv_draw_rect_dsc_init(&r);
  r.bg_color = col;
  r.bg_opa = LV_OPA_COVER;
  r.radius = LV_RADIUS_CIRCLE;
  r.border_width = border;
  r.border_color = bcol;
  r.border_opa = border ? LV_OPA_COVER : LV_OPA_TRANSP;
  const lv_area_t saved = layer->_clip_area;
  layer->_clip_area = c;
  lv_draw_rect(layer, &r, &a);
  layer->_clip_area = saved;
}

// Pasmo łuku [a0, a0 + len] stopni (0 = prawo, zgodnie z ruchem wskazówek), promień zewnętrzny rr, grubość w.
// opa < 255: prawdziwe przenikanie (bez zakładki kawałków i bez zaokrągleń, żeby nic nie mieszało się podwójnie).
inline void draw_band(lv_layer_t *layer, const lv_area_t &clip, int cx, int cy, int rr, int w,
                      float a0, float len, lv_color_t col, bool rounded, int opa = 255) {
  if (len < 0.5f || w <= 0) return;
  int s = (int) lroundf(a0), e = (int) lroundf(a0 + len);
  if (e <= s) e = s + 1;
  const bool full = (e - s) >= 360;
  if (full) e = s + 360;
  const lv_area_t saved = layer->_clip_area;
  int k0 = (int) floorf((float) s / PIECE), k1 = (int) ceilf((float) e / PIECE);
  for (int k = k0; k < k1; k++) {
    int ps = k * PIECE, pe = ps + PIECE + (opa >= 255 ? 1 : 0);   // +1 stopień zakładki (tylko nieprzezroczyste)
    if (ps < s) ps = s;
    if (pe > e) pe = e;
    if (pe <= ps) continue;
    int base = (int) floorf((float) ps / 360.0f) * 360;
    int as = ps - base, ae = pe - base;                     // as w 0..359, ae w 1..361
    if (ae > 360) ae = 360;
    lv_area_t box;
    lv_draw_arc_get_area(cx, cy, rr, as, ae, w, false, &box);
    lv_area_t c;
    if (!intersect(&c, &clip, &box)) continue;
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.color = col;
    d.width = w;
    d.center.x = cx;
    d.center.y = cy;
    d.radius = rr;
    d.opa = (lv_opa_t) (opa > 255 ? 255 : opa);
    d.rounded = 0;
    d.start_angle = as;
    d.end_angle = ae % 360;
    if (d.start_angle == d.end_angle) continue;
    layer->_clip_area = c;
    lv_draw_arc(layer, &d);
    layer->_clip_area = saved;
  }
  if (rounded && !full && opa >= 255) {
    const float rm = rr - w / 2.0f - 0.5f, k = 3.14159265f / 180.0f;
    draw_disc(layer, clip, cx + cosf(s * k) * rm, cy + sinf(s * k) * rm, w, col);
    draw_disc(layer, clip, cx + cosf(e * k) * rm, cy + sinf(e * k) * rm, w, col);
  }
}

inline void draw_content(lv_layer_t *layer, const lv_area_t &clip, int cx, int cy) {
  if (C.mode == 0 || S.no_content) return;
  const int rr = content_r, w = C.width;
  if (C.mode == 1) {
    draw_band(layer, clip, cx, cy, rr, w, 45.0f, 90.0f, lv_color_hex(C.c_off), false);     // dół: poza skalą
    draw_band(layer, clip, cx, cy, rr, w, 135.0f, 270.0f, lv_color_hex(C.c_track), false); // skala
    float p = C.pct < 0 ? 0 : (C.pct > 100 ? 100 : C.pct);
    if (C.fill && p > 0.2f) draw_band(layer, clip, cx, cy, rr, w, 135.0f, p * 2.7f, lv_color_hex(C.c_fill), true);
    if (!std::isnan(C.dot)) {
      float q = C.dot < 0 ? 0 : (C.dot > 100 ? 100 : C.dot);
      int a = (int) lroundf(135.0f + q * 2.7f);
      const float rm = rr - w / 2.0f - 0.5f, k = 3.14159265f / 180.0f;
      draw_disc(layer, clip, cx + cosf(a * k) * rm, cy + sinf(a * k) * rm, w + 4, lv_color_hex(0xF1F5F9), 2, lv_color_black());
    }
  } else {
    uint32_t c = (C.mode == 3) ? C.c_track : C.c_fill;
    int opa = (C.mode == 2) ? 204 : (C.mode == 4 ? 128 : 255);
    draw_band(layer, clip, cx, cy, rr, w, 270.0f, 360.0f, on_black(c, opa), false);
  }
}

// Rysowanie (zdarzenie DRAW_MAIN obiektu ring_canvas): pierścień treści, potem segmenty nawigacji.
inline void draw_cb(lv_event_t *e) {
  lv_layer_t *layer = lv_event_get_layer(e);
  int cx, cy, r;
  geometry(&cx, &cy, &r);
  const lv_area_t clip = layer->_clip_area;
  draw_content(layer, clip, cx, cy);
  for (int pass = 0; pass < 2; pass++) {          // najpierw łuki znikające, na nich pojawiające się
    for (int i = 0; i < N; i++) {
      const Seg &g = S.cur[i];
      if (!g.vis || g.len < 0.4f || g.opa < 4) continue;
      bool vanishing = S.busy && !S.to[i].vis;
      if ((pass == 0) != vanishing) continue;
      draw_band(layer, clip, cx, cy, r, g.width, g.a0, g.len, lv_color_hex(g.color), S.rounded, g.opa);
    }
  }
  layer->_clip_area = clip;
}

// Unieważnienie pierścienia treści w zakresie kątów [a, b] (cały okrąg: a = 0, b = 360).
inline void invalidate_content(float a, float b, int w) {
  if (S.obj == nullptr) return;
  if (b - a >= 359.0f) {
    for (int g = 0; g < 6; g++) {
      lv_area_t ar;
      span_area_r(content_r, w + 2, g * 60.0f - 2.0f, (g + 1) * 60.0f + 2.0f, &ar);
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
               o.c_off != n.c_off || o.fill != n.fill);
  if (look) {
    int w = o.width > n.width ? o.width : n.width;
    o = n;
    invalidate_content(0, 360, w + 4);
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
  }
  o = n;
}

// ---- pomiar wydajności (log "zoom") ----
inline void perf_refr_start(lv_event_t *) { S.refr_t0 = micros(); S.rendered = false; }
inline void perf_rend_start(lv_event_t *) { S.rend_t0 = micros(); S.rendered = true; }
inline void perf_rend_ready(lv_event_t *) { S.rend_us += micros() - S.rend_t0; }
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
  if (grp < 1 || nb % grp != 0) grp = 1;
  if (S.obj) invalidate((((Mask) 1) << S.nb) - 1);   // stary podział: odmaluj wszystko
  S.nb = nb;
  S.grp = grp;
  if (S.obj) invalidate((((Mask) 1) << S.nb) - 1);
}

inline void init(lv_obj_t *obj, bool perf, int nb, int grp, bool rounded, int content_radius) {
  S.obj = obj;
  content_r = content_radius;
  S.rounded = rounded;
  S.nb = (nb >= 3 && nb <= NB_MAX) ? nb : 12;
  S.grp = (grp >= 1 && S.nb % grp == 0) ? grp : 1;
  S.perf = perf;
  lv_obj_add_event_cb(obj, draw_cb, LV_EVENT_DRAW_MAIN, nullptr);
  if (perf && !S.perf_hooked) {
    S.perf_hooked = true;
    lv_display_t *d = lv_display_get_default();
    lv_display_add_event_cb(d, perf_refr_start, LV_EVENT_REFR_START, nullptr);
    lv_display_add_event_cb(d, perf_rend_start, LV_EVENT_RENDER_START, nullptr);
    lv_display_add_event_cb(d, perf_rend_ready, LV_EVENT_RENDER_READY, nullptr);
    lv_display_add_event_cb(d, perf_refr_ready, LV_EVENT_REFR_READY, nullptr);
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
    int op = (int) lroundf(f.opa + (g.opa - f.opa) * t);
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
  invalidate(m);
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
    if (!same_look) m |= mask_seg(c);
  }
  invalidate(m);
  if (S.perf) {
    uint32_t ms = millis() - S.anim_t0, n = S.refr_n;
    ESP_LOGD("zoom", "animacja %ums: %u odswiezen (%.1f fps), srednio %.1f ms/odswiezenie (render %.1f ms), %u krokow animacji",
             (unsigned) ms, (unsigned) n, n * 1000.0f / (ms ? ms : 1), n ? S.refr_us / 1000.0f / n : 0.0f,
             n ? S.rend_us / 1000.0f / n : 0.0f, (unsigned) S.ticks);
  }
}

// Ustawia cel: geometria (a0, len), widoczność, kolor i grubość każdego z N segmentów.
// zoomed = stan docelowy to poziom 1/2 (widoczność ustawiana od razu), inaczej na końcu animacji.
inline void apply(const float *a0, const float *len, const int *vis, const uint32_t *color, const int *width,
                  bool zoomed, int anim_ms) {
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
    invalidate(m);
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
    invalidate(m);
    return;
  }
  // animacja od aktualnego stanu do celu (przerwana animacja startuje z bieżącej pozycji).
  // Łuki pojawiające się: od razu docelowy kolor, krycie 0 -> 255. Znikające: zachowują kolor, krycie -> 0.
  lv_anim_delete(&S, anim_exec);
  for (int i = 0; i < N; i++) {
    Seg &c = S.cur[i];
    float a = a0[i];
    a -= 360.0f * roundf((a - c.a0) / 360.0f);    // najkrótsza droga kątowa
    if (!c.vis && vis[i]) {
      m |= mask_seg(c);
      c.vis = 1;
      c.opa = 0;
      c.color = color[i];
      c.width = width[i];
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
  invalidate(m);
  if (S.perf) {
    S.refr_us = S.rend_us = S.refr_n = S.ticks = 0;
    S.anim_t0 = millis();
  }
  lv_anim_t an;
  lv_anim_init(&an);
  lv_anim_set_var(&an, &S);
  lv_anim_set_values(&an, 0, 1000);
  lv_anim_set_duration(&an, dur);
  lv_anim_set_path_cb(&an, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&an, anim_exec);
  lv_anim_set_completed_cb(&an, anim_done);
  lv_anim_start(&an);
  S.busy = true;
}

}  // namespace ring
