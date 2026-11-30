// Podgląd detekcji (pakiet detection_enabled.yaml): obraz z bufora komponentu, ciemna obwódka i segmenty pozycji
// rysowane jednym zdarzeniem DRAW_MAIN obiektu det_box, rasteryzatorem pierścienia (ring::band) zamiast łuków LVGL.
#pragma once
#include <algorithm>
#include <cstring>
#include "lvgl.h"
#include "ring.h"
#include "esphome/components/legrandcontrol/detection.h"

namespace detv {
struct Look {
  int n = 0, idx = 0;            // liczba obiektów, bieżący
  uint32_t focus = 0, idle = 0;  // kolory segmentów
  bool image = false;            // pokaż obraz (gotowy)
  bool operator==(const Look &o) const { return n == o.n && idx == o.idx && focus == o.focus && idle == o.idle && image == o.image; }
};
inline Look L;
inline lv_obj_t *box = nullptr;
inline const uint16_t *shown = nullptr;
inline float ring_r = 178.0f, gap = 4.0f, w_idle = 4.0f, w_focus = 8.0f;
inline float band_w = 16.0f;     // obwódka od krawędzi ekranu
inline int band_opa = 191;       // 75%

inline void draw_cb(lv_event_t *e) {
  lv_layer_t *layer = lv_event_get_layer(e);
  if (layer == nullptr || box == nullptr) return;
  for (int guard = 0; layer->draw_task_head != nullptr && guard < 64; guard++) lv_draw_dispatch_layer(nullptr, layer);
  if (lv_draw_layer_alloc_buf(layer) == nullptr || layer->draw_buf == nullptr) return;
  const bool swapped = (int) layer->draw_buf->header.cf == 0x1B;   // LV_COLOR_FORMAT_RGB565_SWAPPED (LVGL 9.6+)
  if (layer->draw_buf->header.cf != LV_COLOR_FORMAT_RGB565 && !swapped) return;
  ring::Target t;
  t.swapped = swapped;
  t.buf = layer->buf_area;
  t.stride = layer->draw_buf->header.stride;
  t.base = (uint8_t *) layer->draw_buf->data;
  if (!ring::intersect(&t.clip, &layer->_clip_area, &t.buf)) return;
  lv_area_t oc;
  lv_obj_get_coords(box, &oc);
  // obraz 360 x 360
  if (L.image && shown != nullptr) {
    const int W = 360, H = 360;
    const int x1 = std::max((int) oc.x1, (int) t.clip.x1), x2 = std::min({(int) oc.x2, (int) t.clip.x2, (int) oc.x1 + W - 1});
    const int y1 = std::max((int) oc.y1, (int) t.clip.y1), y2 = std::min({(int) oc.y2, (int) t.clip.y2, (int) oc.y1 + H - 1});
    const int w = x2 - x1 + 1;
    for (int y = y1; y <= y2 && w > 0; y++) {
      const uint16_t *src = shown + (size_t) (y - oc.y1) * W + (x1 - oc.x1);
      uint16_t *d = (uint16_t *) (t.base + (size_t) (y - t.buf.y1) * t.stride + (size_t) (x1 - t.buf.x1) * 2);
      if (swapped) for (int i = 0; i < w; i++) d[i] = __builtin_bswap16(src[i]);
      else memcpy(d, src, (size_t) w * 2);
    }
  }
  const float cx = oc.x1 + (lv_area_get_width(&oc) - 1) / 2.0f, cy = oc.y1 + (lv_area_get_height(&oc) - 1) / 2.0f;
  const float edge = lv_area_get_width(&oc) / 2.0f + 0.5f;
  if (L.image && band_w > 0) ring::band(t, cx, cy, edge, band_w, 0, 360, 0x000000, band_opa);
  if (L.n <= 1) ring::band(t, cx, cy, ring_r, w_focus, 0, 360, L.focus, 255);
  else {
    const float span = 360.0f / L.n;
    for (int i = 0; i < L.n; i++) {
      const bool f = (i == L.idx);
      ring::band(t, cx, cy, ring_r, f ? w_focus : w_idle, 270.0f + i * span + gap / 2.0f, span - gap, f ? L.focus : L.idle, 255);
    }
  }
}
inline void attach(lv_obj_t *obj) {
  if (box == obj) return;
  box = obj;
  lv_obj_add_event_cb(obj, draw_cb, LV_EVENT_DRAW_MAIN, nullptr);
}
// Nowy obraz w buforze komponentu (det::image_fn)
inline void show(int buf) {
#ifdef USE_LC_DETECTION
  shown = det::io::pix[buf];
#endif
  if (box) lv_obj_invalidate(box);
}
// Wygląd segmentów / widoczność obrazu; przerysowanie tylko przy zmianie
inline void set(const Look &n) {
  if (n == L) return;
  L = n;
  if (box) lv_obj_invalidate(box);
}
}  // namespace detv
