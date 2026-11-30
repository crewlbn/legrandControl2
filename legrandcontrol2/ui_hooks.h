// Haki między nav.yaml a opcjonalnymi pakietami (wygaszacz), bez zależności od ich id().
#pragma once
#include <cstdint>
#include <cmath>
#include "lvgl.h"
#include "esphome/components/legrandcontrol/registry.h"   // MAX_ITEMS, MAX_GROUPS, xmb::, xi()
#include "esphome/components/legrandcontrol/detection.h"  // det:: (podgląd i alert detekcji przejmują pokrętło)
#include <string>
#include <cctype>
// Znak poziomu alarmu (przed napisem w f_cap_b): 1 = trójkąt (UWAGA), 2 = ośmiokąt (AWARIA).
inline const char *alert_glyph(int lvl) { return lvl == 2 ? "\U000F0029 " : (lvl == 1 ? "\U000F0026 " : ""); }
// Stan UI dla wskaźników poza ekranem (np. pierścień LED pod enkoderem, 8 x WS2812B; zachowanie w osobnym pakiecie).
// nav.yaml wypełnia go na końcu każdego ui_render i woła ui_state_fn; wygaszacz ustawia saver = true.
struct UiState {
  int level = 0;                 // 0 grupy, 1 encje, 2 edycja
  int group = 0, groups = 0;     // bieżąca grupa, liczba grup
  int item = 0, items = 0;       // bieżąca pozycja (-1 = powrót do grup), liczba pozycji w grupie
  int kind = -1;                 // ent_kind bieżącej pozycji (-1 powrót, -2 kalendarz)
  int state = -1;                // ent_state bieżącej pozycji
  float pct = NAN;               // wartość 0-100 (łuk wartości / edycja), NAN = brak
  uint32_t accent = 0;           // RGB koloru akcentu (albo koloru roli grupy)
  int alert = 0;                 // najgorszy alarm we wszystkich grupach: 0 brak, 1 UWAGA, 2 AWARIA
  int alert_group = -1;          // grupa z najgorszym alarmem
  uint8_t group_alert[16] = {};  // alarm każdej grupy
  bool ha_online = false, wifi_ok = false, saver = false;
  // pierścień treści bieżącej pozycji (jak na ekranie): tryb 0-7 (nav.yaml ring_mode), edycja, kreska, wybór, podgląd koloru
  int ring_mode = 0;
  bool edit = false, back = false;
  float dot = NAN;               // termostat: temperatura zadana 0-100 na skali (pct = aktualna)
  int choice_n = 0, choice_sel = -1;
  uint32_t preview = 0;          // kolor akcentu: podgląd odcienia
  float pct2 = NAN;              // drugi odcinek łuku wartości (zużycie z sieci), pct..pct2
  float bi = NAN;                // energia (ring_mode 8): bilans -1 (oddawanie) .. 1 (pobór)
  int energy_hint = 0;           // 0 brak, 1 NADWYŻKA, 2 DUŻY POBÓR (także na wygaszaczu)
  // pierścień nawigacji (układ zoom): kąty od góry zgodnie z ruchem wskazówek (jak diody LED)
  static const int MAXA = 32;
  float focus_a = NAN;           // segment z fokusem (albo luka "powrót do grup")
  int alert_n = 0;
  float alert_a[MAXA] = {};      // segmenty z alarmem: kąt i poziom (1 UWAGA, 2 AWARIA)
  uint8_t alert_l[MAXA] = {};
  // wygaszacz (ustawia legrandcontrol2/saver.yaml): ekran zgaszony, alarm wygaszacza (bez saver_ignore)
  bool saver_dark = false;
  int saver_alert = 0;
  // detekcja (legrandcontrol2/detection_on.yaml): alert na ekranie, kolor klasy bieżącego obiektu (0 = brak alertu)
  uint32_t det_rgb = 0;
  uint32_t seq = 0;              // licznik publikacji (wykrywanie zmian)
};
inline UiState ui_state;
inline void (*ui_state_fn)(const UiState &) = nullptr;
inline void ui_state_publish() {
  ui_state.seq++;
  if (ui_state_fn != nullptr) ui_state_fn(ui_state);
}
// Ukrycie / pokazanie widżetu: lv_obj_set_hidden() w LVGL 9.6+ (ESPHome 2026.11+), flaga HIDDEN w starszych.
inline void ui_hide(lv_obj_t *o, bool h) {
#if LVGL_VERSION_MAJOR > 9 || (LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR >= 6)
  lv_obj_set_hidden(o, h);
#else
  if (h) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
#endif
}
