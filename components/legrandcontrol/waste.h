// Wywóz śmieci (templates/waste_group.yaml + templates/waste.yaml): daty z sensorów integracji
// Waste Collection Schedule (HACS, stan np. "on Wed, 09.12.2026"), daty względne i przypomnienia.
#pragma once
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "esphome/components/legrandcontrol/calendar.h"   // days_from_civil, local, now
namespace waste {
// Data z tekstu stanu: "dd.mm.yyyy" (domyślny format integracji) albo "yyyy-mm-dd". 0 = brak.
inline int parse_ymd(const std::string &s) {
  const char *p = s.c_str();
  for (size_t i = 0; i + 10 <= s.size(); i++) {
    int d, m, y;
    char c1, c2;
    if (sscanf(p + i, "%2d%c%2d%c%4d", &d, &c1, &m, &c2, &y) == 5 && c1 == '.' && c2 == '.' && y > 2000 && m >= 1 && m <= 12 && d >= 1 && d <= 31)
      return y * 10000 + m * 100 + d;
    if (sscanf(p + i, "%4d%c%2d%c%2d", &y, &c1, &m, &c2, &d) == 5 && c1 == '-' && c2 == '-' && y > 2000 && m >= 1 && m <= 12 && d >= 1 && d <= 31)
      return y * 10000 + m * 100 + d;
  }
  return 0;
}
// Dni od dziś (0 = dziś, 1 = jutro). Bez zegara albo daty: -1000.
inline int days_to(int ymd, int64_t now) {
  if (!ymd || !now) return -1000;
  struct tm b = cal::local(now);
  return (int) (cal::days_from_civil(ymd / 10000, (ymd / 100) % 100, ymd % 100) -
                cal::days_from_civil(b.tm_year + 1900, b.tm_mon + 1, b.tm_mday));
}
inline int weekday(int ymd) {   // 0 = niedziela
  long z = cal::days_from_civil(ymd / 10000, (ymd / 100) % 100, ymd % 100);
  return (int) (((z % 7) + 11) % 7);   // 1970-01-01 = czwartek (4)
}
// Data względna: DZIŚ, JUTRO, POJUTRZE, dzień tygodnia (do 6 dni), ZA N DNI.
inline std::string rel(int d, int ymd) {
  static const char *WD[] = {"NIEDZIELA", "PONIEDZIAŁEK", "WTOREK", "ŚRODA", "CZWARTEK", "PIĄTEK", "SOBOTA"};
  if (d == 0) return "DZIŚ";
  if (d == 1) return "JUTRO";
  if (d == 2) return "POJUTRZE";
  if (d > 2 && d < 7) return WD[weekday(ymd)];
  char b[24];
  snprintf(b, sizeof(b), "ZA %d DNI", d);
  return b;
}
inline std::string date_short(int ymd) {   // "PT 11.12"
  static const char *WD[] = {"ND", "PN", "WT", "ŚR", "CZ", "PT", "SB"};
  char b[24];
  snprintf(b, sizeof(b), "%s %d.%02d", WD[weekday(ymd)], ymd % 100, (ymd / 100) % 100);
  return b;
}
// Lista frakcji w jednej linii: "PAPIER · SZKŁO", przy dłuższej "ZMIESZANE +2" (pełna lista w grupie).
inline std::string join(const std::vector<std::string> &n, size_t max_len = 22) {
  std::string all;
  for (auto &x : n) all += (all.empty() ? "" : " · ") + x;
  if (n.size() <= 1 || all.size() <= max_len) return all;
  char b[16];
  snprintf(b, sizeof(b), " +%d", (int) n.size() - 1);
  return n[0] + b;
}
// Ustawienia (templates/waste_group.yaml)
inline int grp = -1;            // grupa ŚMIECI
inline int today_until = 8;     // "DZIŚ" do tej godziny (odbiór rano)
inline int wake_hour = 18;      // od tej godziny dzień przed wywozem przypomnienie budzi ekran
inline int done_ymd = 0;        // data wywozu potwierdzonego OK ("wystawione"), dla wszystkich frakcji tego dnia
// Czy przypomnienie dla d dni do wywozu jest aktywne teraz.
inline bool active(int d, int64_t now) {
  if (d == 1 || d == 2) return true;
  if (d == 0) return cal::local(now).tm_hour < today_until;
  return false;
}
}  // namespace waste
