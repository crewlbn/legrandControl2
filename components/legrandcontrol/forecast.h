// Prognoza pogody z encji weather.* (Home Assistant, akcja weather.get_forecasts: hourly i daily).
// Dane trafiają tu z legrandcontrol2/forecast.yaml i komponentu; tu są struktury, ikony, nazwy warunków i podsumowania.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "esphome/components/legrandcontrol/calendar.h"   // parse_time, hhmm, local, day_diff

namespace fc {

struct Pt {
  int64_t t = 0;
  float temp = NAN, tlow = NAN, precip = NAN;
  std::string cond;
};

static const int MAX_H = 13;     // godziny: teraz + 12
static const int MAX_D = 6;      // dni: dziś + 5
inline std::vector<Pt> hours, days;
inline bool loaded_h = false, loaded_d = false;
inline std::string cur_cond;     // stan encji weather (aktualne warunki)
inline float cur_temp = NAN;
inline bool thermal = false;     // łuk temperatur: skala ciepło-zimno zamiast akcentu

inline const char *icon(const std::string &c) {
  if (c == "sunny") return "\U000F0599";
  if (c == "clear-night") return "\U000F0594";
  if (c == "partlycloudy") return "\U000F0595";
  if (c == "cloudy") return "\U000F0590";
  if (c == "rainy") return "\U000F0597";
  if (c == "pouring") return "\U000F0596";
  if (c == "snowy") return "\U000F0598";
  if (c == "snowy-rainy") return "\U000F067F";
  if (c == "fog") return "\U000F0591";
  if (c == "hail") return "\U000F0592";
  if (c == "lightning") return "\U000F0593";
  if (c == "lightning-rainy") return "\U000F067E";
  if (c == "windy") return "\U000F059D";
  if (c == "windy-variant") return "\U000F059E";
  return "\U000F0590";
}

inline const char *name(const std::string &c) {
  if (c == "sunny") return "SŁONECZNIE";
  if (c == "clear-night") return "BEZCHMURNIE";
  if (c == "partlycloudy") return "ZMIENNIE";
  if (c == "cloudy") return "POCHMURNO";
  if (c == "rainy") return "DESZCZ";
  if (c == "pouring") return "ULEWA";
  if (c == "snowy") return "ŚNIEG";
  if (c == "snowy-rainy") return "DESZCZ ZE ŚNIEGIEM";
  if (c == "fog") return "MGŁA";
  if (c == "hail") return "GRAD";
  if (c == "lightning" || c == "lightning-rainy") return "BURZA";
  if (c == "windy" || c == "windy-variant") return "WIETRZNIE";
  return "--";
}

// Opady: warunek z deszczem/śniegiem albo >= 0,1 mm.
inline bool wet(const Pt &p) {
  const std::string &c = p.cond;
  if (c == "rainy" || c == "pouring" || c == "snowy" || c == "snowy-rainy" || c == "hail" || c == "lightning-rainy") return true;
  return !std::isnan(p.precip) && p.precip >= 0.1f;
}
inline bool snow(const Pt &p) { return p.cond == "snowy"; }

inline void add(std::vector<Pt> &dst, const char *dt, float temp, float tlow, float precip, const char *cond) {
  Pt p;
  bool ad = false;
  if (!cal::parse_time(dt, &p.t, &ad)) return;
  p.temp = temp; p.tlow = tlow; p.precip = precip;
  p.cond = cond ? cond : "";
  dst.push_back(p);
}

inline std::string deg(float v) {
  if (std::isnan(v)) return "--";
  char b[12];
  snprintf(b, sizeof(b), "%d°", (int) lroundf(v));
  return b;
}

// Opady w najbliższych 12 h: "DESZCZ OD 14:00" (krótko: "DESZCZ 14:00"), "PADA DO 16:00", "BEZ OPADÓW"
inline std::string rain_summary(int64_t now, bool short_form = false) {
  if (hours.empty()) return "";
  int first = -1;
  for (size_t i = 0; i < hours.size(); i++) if (wet(hours[i]) && hours[i].t + 3600 > now) { first = (int) i; break; }
  if (first < 0) return "BEZ OPADÓW";
  const Pt &p = hours[first];
  const char *what = snow(p) ? "ŚNIEG" : "DESZCZ";
  if (p.t <= now) {                                   // pada teraz: do kiedy
    size_t j = first;
    while (j < hours.size() && wet(hours[j])) j++;
    if (j >= hours.size()) return std::string(snow(p) ? "ŚNIEG" : "PADA") + " DŁUŻEJ";
    return std::string(snow(p) ? "ŚNIEG" : "PADA") + " DO " + cal::hhmm(hours[j].t);
  }
  return std::string(what) + (short_form ? " " : " OD ") + cal::hhmm(p.t);
}

// Temperatura w najbliższych godzinach: "CIEPLEJ, DO 12° O 15:00" / "CHŁODNIEJ, DO 3° O 6:00" / "BEZ ZMIAN"
inline std::string trend_summary(float now_temp) {
  if (hours.empty()) return "";
  float base = std::isnan(now_temp) ? hours[0].temp : now_temp;
  int imax = 0, imin = 0;
  for (size_t i = 0; i < hours.size(); i++) {
    if (hours[i].temp > hours[imax].temp) imax = (int) i;
    if (hours[i].temp < hours[imin].temp) imin = (int) i;
  }
  float up = hours[imax].temp - base, dn = base - hours[imin].temp;
  if (up >= 2.0f && up >= dn) return "CIEPLEJ, DO " + deg(hours[imax].temp) + " O " + cal::hhmm(hours[imax].t);
  if (dn >= 2.0f) return "CHŁODNIEJ, DO " + deg(hours[imin].temp) + " O " + cal::hhmm(hours[imin].t);
  return "TEMPERATURA BEZ ZMIAN";
}

inline const char *weekday(int64_t t) {
  static const char *WD[] = {"ND", "PN", "WT", "ŚR", "CZ", "PT", "SB"};
  return WD[cal::local(t).tm_wday];
}

}  // namespace fc
