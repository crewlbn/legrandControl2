// Panel energii (templates/energy_group.yaml): moc z HA (kW), bilans sieci, trend z bufora próbek,
// podpowiedź NADWYŻKA / DUŻY POBÓR z histerezą i wykrywanie braku danych (np. inwerter w nocy).
// Magazyn energii: planowany (battery_power, battery_soc), bez kodu.
#pragma once
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
namespace energy {
// Konfiguracja (z YAML grupy)
inline float import_max = 5, export_max = 5, pv_max = 6, load_max = 5;   // kW na końcu łuku
inline float surplus_kw = 1.5f, import_warn_kw = 2.0f, hyst_kw = 0.3f;
inline uint32_t trend_ms = 5 * 60000u, stale_ms = 15 * 60000u;
inline int grp = -1;
// Stan (kW; NAN = brak / niedostępne)
inline float imp = NAN, exp_ = NAN, pv = NAN, load = NAN, pv_today = NAN;
inline uint32_t t_grid = 0;                       // millis() ostatniej aktualizacji poboru albo oddawania
inline int64_t t_grid_wall = 0;                   // czas ostatniej aktualizacji (zegar HA), do "DANE Z 22:10"
inline int hint = 0;                              // 0 brak, 1 NADWYŻKA, 2 DUŻY POBÓR
struct Sample { uint32_t t; float net; };
inline std::deque<Sample> buf;
// Bilans sieci: + pobór, - oddawanie. NAN bez danych.
inline float net() {
  if (std::isnan(imp) && std::isnan(exp_)) return NAN;
  return (std::isnan(imp) ? 0.0f : imp) - (std::isnan(exp_) ? 0.0f : exp_);
}
inline bool stale(uint32_t now_ms) {
  return t_grid == 0 || std::isnan(net()) || (now_ms - t_grid) > stale_ms;
}
// Bilans sprzed trend_ms (najstarsza próbka nie młodsza niż okno); NAN = za mało historii.
inline float prev(uint32_t now_ms) {
  float v = NAN;
  for (auto &s : buf) {
    if (now_ms - s.t >= trend_ms) v = s.net;
    else break;
  }
  if (std::isnan(v) && !buf.empty() && now_ms - buf.front().t >= trend_ms / 2) v = buf.front().net;
  return v;
}
// Po aktualizacji poboru / oddawania: próbka do bufora, podpowiedź z histerezą.
inline void on_grid(uint32_t now_ms, int64_t wall) {
  t_grid = now_ms ? now_ms : 1;
  t_grid_wall = wall;
  const float n = net();
  if (std::isnan(n)) return;
  buf.push_back({now_ms, n});
  while (buf.size() > 2 && now_ms - buf[1].t > trend_ms) buf.pop_front();   // zostaje jedna próbka starsza niż okno
  while (buf.size() > 64) buf.pop_front();
  if (n <= -surplus_kw) hint = 1;
  else if (n >= import_warn_kw) hint = 2;
  else if (hint == 1 && n > -(surplus_kw - hyst_kw)) hint = 0;
  else if (hint == 2 && n < import_warn_kw - hyst_kw) hint = 0;
}
inline int hint_now(uint32_t now_ms) { return stale(now_ms) ? 0 : hint; }
// Skala pierwiastkowa: małe moce widoczne, koniec łuku = max.
inline float frac(float kw, float mx) {
  if (std::isnan(kw) || mx <= 0) return 0;
  float q = kw / mx;
  if (q < 0) q = 0;
  if (q > 1) q = 1;
  return sqrtf(q);
}
// Bilans jako ułamek łuku dwukierunkowego: -1 (pełne oddawanie) .. 1 (pełny pobór).
inline float bi(float n) {
  if (std::isnan(n)) return NAN;
  return n >= 0 ? frac(n, import_max) : -frac(-n, export_max);
}
inline std::string kw(float v) {
  if (std::isnan(v)) return "--";
  char b[16];
  snprintf(b, sizeof(b), "%.1f", fabsf(v) < 0.05f ? 0.0f : v);
  return b;
}
}  // namespace energy
