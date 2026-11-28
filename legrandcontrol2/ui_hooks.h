// Haki między nav.yaml a opcjonalnymi pakietami (wygaszacz), bez zależności od ich id().
#pragma once
#include <cstdint>
// Maks. liczba pozycji w grupie (indeks encji = grupa * MAX_ITEMS + idx; szablony: ${(grp|int) * 12 + (idx|int)}).
static const int MAX_ITEMS = 12;
inline bool (*saver_active_fn)() = nullptr;   // ustawia templates/saver.yaml
inline void (*saver_wake_fn)() = nullptr;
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
