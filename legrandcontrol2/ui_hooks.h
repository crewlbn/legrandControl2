// Haki między nav.yaml a opcjonalnymi pakietami (wygaszacz), bez zależności od ich id().
#pragma once
#include <cstdint>
#include <cmath>
// Maks. liczba pozycji w grupie (indeks encji = grupa * MAX_ITEMS + idx; szablony: ${(grp|int) * 12 + (idx|int)}).
static const int MAX_ITEMS = 12;
inline bool (*saver_active_fn)() = nullptr;   // ustawia templates/saver.yaml
inline void (*saver_wake_fn)() = nullptr;
inline void (*saver_start_fn)() = nullptr;   // ręczne włączenie (grupa WYGASZACZ, templates/saver_group.yaml)
inline bool saver_active() { return saver_active_fn != nullptr && saver_active_fn(); }
inline void saver_wake_now() { if (saver_wake_fn != nullptr) saver_wake_fn(); }
inline uint32_t (*accent_rgb_fn)() = nullptr;  // ustawia templates/accent.yaml (0 = kolory ról grup)
inline uint32_t accent_rgb_now() { return accent_rgb_fn != nullptr ? accent_rgb_fn() : 0; }
#include <string>
#include <cctype>
// Nazwa / pomieszczenie: wartość z dom.yaml blokuje nadpisanie z HA. room "-" = nie pokazuj.
// Bez nazwy w dom.yaml: do czasu odpowiedzi z HA nazwa z id encji (light.stol -> STOL).
inline void meta_lock_init(std::string &name, std::string &room, int &lock, const std::string &eid) {
  lock = (name.empty() ? 0 : 1) | (room.empty() ? 0 : 2);
  if (room == "-") room.clear();
  if (name.empty()) {
    size_t d = eid.find('.');
    name = (d == std::string::npos) ? eid : eid.substr(d + 1);
    for (auto &c : name) c = (c == '_') ? ' ' : (char) toupper((unsigned char) c);
  }
}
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
  // pierścień nawigacji (układ zoom): kąty od góry zgodnie z ruchem wskazówek (jak diody LED)
  static const int MAXA = 32;
  float focus_a = NAN;           // segment z fokusem (albo luka "powrót do grup")
  int alert_n = 0;
  float alert_a[MAXA] = {};      // segmenty z alarmem: kąt i poziom (1 UWAGA, 2 AWARIA)
  uint8_t alert_l[MAXA] = {};
  // wygaszacz (ustawia templates/saver.yaml): ekran zgaszony, alarm wygaszacza (bez saver_ignore)
  bool saver_dark = false;
  int saver_alert = 0;
  uint32_t seq = 0;              // licznik publikacji (wykrywanie zmian)
};
inline UiState ui_state;
inline void (*ui_state_fn)(const UiState &) = nullptr;
inline void ui_state_publish() {
  ui_state.seq++;
  if (ui_state_fn != nullptr) ui_state_fn(ui_state);
}
// Wywóz śmieci (templates/waste_group.yaml): tekst przypomnienia ("JUTRO: PAPIER · SZKŁO", pusty = brak) i OK = wystawione.
inline std::string (*waste_reminder_fn)(size_t max_len) = nullptr;   // max_len: długość listy frakcji (dłuższa: "ZMIESZANE +2")
inline void (*waste_toggle_fn)(int ymd) = nullptr;
inline std::string waste_reminder(size_t max_len = 22) { return waste_reminder_fn != nullptr ? waste_reminder_fn(max_len) : std::string(); }
