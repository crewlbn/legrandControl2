// Pierścień segmentowy układu "zoom" rysowany własnym kodem zamiast ~23 widżetów lv_arc.
//
// Dlaczego: lv_draw_sw_arc maluje maski (kąt + dwa promienie) po CAŁYM przecięciu obszaru
// przerysowania z kwadratem 356x356, niezależnie od długości łuku. Koszt klatki rośnie więc
// jak (liczba widocznych łuków) x (obszar przerysowania). Pomiar na ESP32-S3: ~17 ms na łuk
// przy pełnym ekranie, wejście/wyjście z grupy 90-120 ms na klatkę.
//
// Tutaj: pierścień dzielimy na 48 "kubełków" po 7,5 stopnia. Każdy kubełek ma ciasny prostokąt
// (lv_draw_arc_get_area). Przy rysowaniu przycinamy obszar rysowania do tego prostokąta.
// Przy zmianach unieważniamy dotknięte grupy po 2 kubełki (15 stopni, max 24 prostokąty;
// LVGL ma 32 miejsca na obszary i po przekroczeniu odświeża cały ekran).
// Koszt jest proporcjonalny do pola cienkiego pierścienia, nie do całego ekranu.
// Kolory i grubości są interpolowane razem z geometrią; łuki znikające zachowują kolor, pojawiające się mają od razu docelowy.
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
  int nb = 12, grp = 1;
  bool rounded = false;      // zaokrąglone końce segmentów      // liczba kubełków rysowania i kubełków na jeden prostokąt unieważniania
  Seg cur[N], from[N], to[N];
  lv_obj_t *obj = nullptr;
  bool busy = false, inited = false, perf = false, perf_hooked = false, rendered = false;
  uint32_t anim_t0 = 0, ticks = 0, refr_t0 = 0, rend_t0 = 0, refr_us = 0, rend_us = 0, refr_n = 0;
};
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

// Prostokąt otaczający kątów [a, b] stopni (obie wartości mogą wychodzić poza 0-360).
inline void span_area(float a, float b, lv_area_t *out) {
  int cx, cy, r;
  geometry(&cx, &cy, &r);
  int s = ((int) floorf(a) % 360 + 360) % 360;
  int e = ((int) ceilf(b) % 360 + 360) % 360;
  lv_draw_arc_get_area(cx, cy, r, s, e, 10, false, out);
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

// Rysowanie: kubełek po kubełku, każdy łuk przycięty do prostokąta kubełka.
inline void draw_cb(lv_event_t *e) {
  lv_layer_t *layer = lv_event_get_layer(e);
  int cx, cy, r;
  geometry(&cx, &cy, &r);
  const lv_area_t saved = layer->_clip_area;
  for (int b = 0; b < S.nb; b++) {
    lv_area_t ba, clip;
    bucket_area(b, &ba);
    if (!intersect(&clip, &saved, &ba)) continue;
    const float lo = b * BW() - 1.0f, hi = (b + 1) * BW() + 1.0f;    // 1 stopień zakładki: brak szwów
    for (int i = 0; i < N; i++) {
      const Seg &g = S.cur[i];
      if (!g.vis || g.len < 0.4f || g.opa < 4) continue;
      float s0 = norm(g.a0), e0 = s0 + g.len;
      lv_draw_arc_dsc_t d;
      lv_draw_arc_dsc_init(&d);
      d.color = lv_color_hex(g.color);
      d.width = g.width;
      d.center.x = cx;
      d.center.y = cy;
      d.radius = r;
      d.opa = (lv_opa_t) g.opa;
      if (S.rounded) {
        // Cały segment z zaokrąglonymi końcami, przycięty do kubełka (koszt zależy od pola kubełka, nie od kąta).
        // Zaokrąglenie wystaje poza kąt segmentu o pół grubości, stąd zapas 3 stopnie.
        bool hit = false;
        for (int k = -1; k <= 1 && !hit; k++)
          if (fminf(e0 + 360.0f * k, hi + 3.0f) - fmaxf(s0 + 360.0f * k, lo - 3.0f) > 0) hit = true;
        if (!hit) continue;
        d.rounded = 1;
        d.start_angle = (lv_value_precise_t) (((int) roundf(s0)) % 360);
        d.end_angle = (lv_value_precise_t) (((int) roundf(e0)) % 360);
        if (d.start_angle == d.end_angle) continue;
        layer->_clip_area = clip;
        lv_draw_arc(layer, &d);
        layer->_clip_area = saved;
        continue;
      }
      for (int k = -1; k <= 1; k++) {                            // zawinięcie przez 360
        float ps = fmaxf(s0 + 360.0f * k, lo), pe = fminf(e0 + 360.0f * k, hi);
        if (pe - ps < 0.3f) continue;
        d.rounded = 0;
        d.start_angle = (lv_value_precise_t) (((int) roundf(ps)) % 360 + (ps < 0 ? 360 : 0));
        d.end_angle = (lv_value_precise_t) (((int) roundf(pe)) % 360);
        if (d.start_angle == d.end_angle) continue;
        layer->_clip_area = clip;
        lv_draw_arc(layer, &d);
        layer->_clip_area = saved;
      }
    }
  }
  layer->_clip_area = saved;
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

inline void init(lv_obj_t *obj, bool perf, int nb, int grp, bool rounded) {
  S.obj = obj;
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
    if (c.vis && !vis[i]) {
      S.to[i].color = c.color;
      S.to[i].width = c.width;
      S.to[i].opa = 0;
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
