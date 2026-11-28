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
