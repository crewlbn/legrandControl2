// Kolor akcentu (legrandcontrol2/settings.yaml): dowolny odcień 0-360 przy stałym nasyceniu i jasności (ring::hsv).
#pragma once
#include <cstdint>
#include <cmath>
namespace accent {
static const float DEFAULT_HUE = 200.0f;   // błękit (jak dawny domyślny #0EA5E9)
// Nazwa najbliższej barwy (podpis na ekranie).
inline const char *name(float h) {
  h = fmodf(h, 360.0f);
  if (h < 0) h += 360.0f;
  static const struct { float to; const char *n; } T[] = {
      {12, "CZERWIEŃ"}, {38, "POMARAŃCZ"}, {62, "ŻÓŁĆ"}, {88, "LIMONKA"}, {148, "ZIELEŃ"}, {182, "TURKUS"},
      {212, "BŁĘKIT"}, {242, "NIEBIESKI"}, {262, "INDYGO"}, {288, "FIOLET"}, {318, "PURPURA"}, {345, "RÓŻ"}, {361, "CZERWIEŃ"}};
  for (auto &t : T) if (h < t.to) return t.n;
  return "CZERWIEŃ";
}
}  // namespace accent
