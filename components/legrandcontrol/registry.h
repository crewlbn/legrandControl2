// Rejestr grup i pozycji (wspólny dla komponentu legrandcontrol i lambd nav.yaml).
// Indeks pozycji e = grupa * MAX_ITEMS + numer w grupie; komórka MAX_GROUPS * MAX_ITEMS = zapasowa (xi(-1)).
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <cctype>
#include "esphome/core/log.h"
static const int MAX_ITEMS = 12;
static const int MAX_GROUPS = 16;
static const int MAX_E = MAX_GROUPS * MAX_ITEMS + 1;
namespace xmb {
// grupy
inline int group_count = 0;
inline int group_sizes[MAX_GROUPS] = {};
inline uint32_t group_color[MAX_GROUPS] = {};
inline int group_kind[MAX_GROUPS] = {};        // 0 zwykła, 1 kalendarz, 2 akcja WYGASZACZ
inline std::string group_icons[MAX_GROUPS];
inline std::string group_names[MAX_GROUPS];
inline int cal_group = -1;
inline int cal_rel_s = 10800;                  // kalendarz: czas względny do N sekund przed startem
// pozycje
inline int ent_kind[MAX_E] = {}, ent_state[MAX_E] = {}, ent_flag[MAX_E] = {}, ent_alert[MAX_E] = {}, ent_dec[MAX_E] = {}, ent_raw[MAX_E] = {};
inline float ent_val[MAX_E] = {}, ent_aux[MAX_E] = {}, ent_aux2[MAX_E] = {}, ent_min[MAX_E] = {}, ent_max[MAX_E] = {}, ent_step[MAX_E] = {};
inline std::string ent_name[MAX_E], ent_unit[MAX_E], ent_icon[MAX_E], ent_note[MAX_E], ent_cap[MAX_E], ent_eid[MAX_E], ent_room[MAX_E];
inline uint32_t ent_ts[MAX_E] = {}, ent_rgb[MAX_E] = {};
inline bool ent_saver_ign[MAX_E] = {};
inline int ent_meta_lock[MAX_E] = {};
// konfiguracja grup specjalnych (komponent; czytają ją pakiety kalendarza, prognozy i wygaszacza)
struct Config {
  std::string cal_entities;                    // "calendar.a,calendar.b"
  int cal_hours = 168, cal_max = 12;
  std::string weather;                         // encja weather.* prognozy (pusta = bez prognozy)
};
inline Config cfg;
inline float saver_t_in = NAN, saver_t_out = NAN;
inline void (*render_fn)() = nullptr;          // ustawia nav.yaml (skrypt ui_render)
inline void render() { if (render_fn) render_fn(); }
// rejestracja (komponent, w kolejności z konfiguracji)
inline int reg_cur = -1;
inline int reg_n[MAX_GROUPS] = {};
inline int add_group() {
  if (group_count >= MAX_GROUPS) { ESP_LOGE("xmb", "za dużo grup (max %d), grupa pominięta", MAX_GROUPS); reg_cur = -1; return -1; }
  reg_cur = group_count++;
  return reg_cur;
}
inline int add_item() {
  if (reg_cur < 0) return -1;
  if (reg_n[reg_cur] >= MAX_ITEMS) { ESP_LOGE("xmb", "grupa %d: za dużo pozycji (max %d), pozycja pominięta", reg_cur, MAX_ITEMS); return -1; }
  const int e = reg_cur * MAX_ITEMS + reg_n[reg_cur]++;
  ent_state[e] = -1; ent_val[e] = ent_aux[e] = ent_aux2[e] = NAN;
  return e;
}
inline void finish() {
  for (int g = 0; g < group_count; g++) if (group_kind[g] != 1) group_sizes[g] = reg_n[g];
}
}  // namespace xmb
inline bool (*saver_active_fn)() = nullptr;   // ustawia legrandcontrol2/saver.yaml
inline void (*saver_wake_fn)() = nullptr;
inline void (*saver_start_fn)() = nullptr;   // ręczne włączenie (grupa WYGASZACZ, grupa saver)
inline bool saver_active() { return saver_active_fn != nullptr && saver_active_fn(); }
inline void saver_wake_now() { if (saver_wake_fn != nullptr) saver_wake_fn(); }
inline uint32_t (*accent_rgb_fn)() = nullptr;  // ustawia legrandcontrol2/settings.yaml (0 = kolory ról grup)
inline uint32_t accent_rgb_now() { return accent_rgb_fn != nullptr ? accent_rgb_fn() : 0; }
// Nazwa / pomieszczenie: wartość z groups.yaml blokuje nadpisanie z HA. room "-" = nie pokazuj.
// Bez nazwy w groups.yaml: do czasu odpowiedzi z HA nazwa z id encji (light.stol -> STOL).
inline void meta_lock_init(std::string &name, std::string &room, int &lock, const std::string &eid) {
  lock = (name.empty() ? 0 : 1) | (room.empty() ? 0 : 2);
  if (room == "-") room.clear();
  if (name.empty()) {
    size_t d = eid.find('.');
    name = (d == std::string::npos) ? eid : eid.substr(d + 1);
    for (auto &c : name) c = (c == '_') ? ' ' : (char) toupper((unsigned char) c);
  }
}
// Wywóz śmieci (grupa waste): tekst przypomnienia ("JUTRO: PAPIER · SZKŁO", pusty = brak) i OK = wystawione.
inline std::string (*waste_reminder_fn)(size_t max_len) = nullptr;   // max_len: długość listy frakcji (dłuższa: "ZMIESZANE +2")
inline void (*waste_toggle_fn)(int ymd) = nullptr;
inline std::string waste_reminder(size_t max_len = 22) { return waste_reminder_fn != nullptr ? waste_reminder_fn(max_len) : std::string(); }
inline int xi(int e) { return e >= 0 ? e : MAX_GROUPS * MAX_ITEMS; }
