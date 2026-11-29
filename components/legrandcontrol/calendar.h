// Grupa "kalendarz": nadchodzące wydarzenia z encji calendar.* (Home Assistant, akcja calendar.get_events).
// Wydarzenia z kilku kalendarzy trafiają do jednej listy posortowanej po czasie rozpoczęcia.
// Każde wydarzenie to jedna pozycja w grupie XMB (liczba pozycji zmienia się w trakcie działania).
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

namespace cal {

static const int MAX_EV = 12;    // maksymalna liczba wydarzeń (pozycji w grupie)

struct Ev {
  std::string title, desc, loc;
  int64_t start = 0, end = 0;    // sekundy od epoki (UTC)
  bool allday = false;
};

inline std::vector<Ev> evs;
inline bool loaded = false;      // pierwsza odpowiedź z HA dotarła
inline int page = 0;             // strona szczegółów (obrót w szczegółach przewija strony)
inline int pages = 1;
inline int64_t fake_now = 0;     // symulator: stały "teraz" (0 = użyj zegara)
inline int64_t (*now_fn)() = nullptr;   // ustawiane przez legrandcontrol2/nav.yaml (zegar z HA)
inline int64_t now() { return fake_now ? fake_now : (now_fn ? now_fn() : 0); }

// ---------- tekst ----------
// Wielkie litery (ASCII + polskie znaki) i tylko znaki dostępne w czcionkach; reszta (np. emoji) pomijana.
inline std::string sanitize(const char *in, bool upper, size_t max_bytes) {
  static const char *pl_lo[] = {"ą", "ć", "ę", "ł", "ń", "ó", "ś", "ź", "ż"};
  static const char *pl_up[] = {"Ą", "Ć", "Ę", "Ł", "Ń", "Ó", "Ś", "Ź", "Ż"};
  static const char *allowed_ascii = "!\"%()+,-./0123456789:?'&@#*;= ";
  std::string out;
  if (in == nullptr) return out;
  bool space = false;
  for (const unsigned char *p = (const unsigned char *) in; *p && out.size() < max_bytes;) {
    unsigned char c = *p;
    if (c < 0x80) {
      p++;
      if (c == '\n' || c == '\r' || c == '\t') c = ' ';
      if (c == ' ') {
        if (space || out.empty()) continue;
        space = true;
        out += ' ';
        continue;
      }
      space = false;
      if (isalpha(c)) out += (char) (upper ? toupper(c) : c);
      else if (strchr(allowed_ascii, c)) out += (char) c;
      continue;
    }
    int len = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : (c >= 0xC0) ? 2 : 1;
    std::string ch((const char *) p, strnlen((const char *) p, len));
    p += ch.size();
    space = false;
    bool done = false;
    for (int i = 0; i < 9 && !done; i++) {
      if (ch == pl_lo[i]) { out += upper ? pl_up[i] : pl_lo[i]; done = true; }
      else if (ch == pl_up[i]) { out += pl_up[i]; done = true; }
    }
    if (done) continue;
    if (ch == "\u2013" || ch == "\u2014") out += "-";                       // półpauza, pauza
    else if (ch == "\u201E" || ch == "\u201D" || ch == "\u201C") out += "\"";  // cudzysłowy
    else if (ch == "\u2019" || ch == "\u2018") out += "'";
    else if (ch == "\u00B7" || ch == "\u2022") out += "·";
    // pozostałe znaki (emoji, inne alfabety) pomijamy
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

// Tekst do etykiety z kolorowaniem LVGL (#RRGGBB tekst#): bez znaku '#', który zaczyna kolor.
inline std::string no_hash(const std::string &in) {
  std::string out;
  for (char c : in) if (c != '#') out += c;
  return out;
}

// Usuwa znaczniki HTML z opisu (Google Calendar potrafi je wstawić).
inline std::string strip_html(const char *in) {
  std::string out;
  if (in == nullptr) return out;
  bool tag = false;
  for (const char *p = in; *p; p++) {
    if (*p == '<') { tag = true; continue; }
    if (*p == '>') { tag = false; out += ' '; continue; }
    if (!tag) out += *p;
  }
  return out;
}

// ---------- czas ----------
inline int64_t days_from_civil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned) (y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (int64_t) era * 146097 + (int64_t) doe - 719468;
}

// "2025-03-14T10:00:00+01:00" (z przesunięciem) albo "2025-03-14" (cały dzień, północ czasu lokalnego).
inline bool parse_time(const char *s, int64_t *out, bool *allday) {
  if (s == nullptr) return false;
  int Y, M, D, h = 0, mi = 0, se = 0;
  if (sscanf(s, "%d-%d-%d", &Y, &M, &D) != 3) return false;
  const char *t = strchr(s, 'T');
  if (t == nullptr) t = strchr(s, ' ');
  if (t == nullptr) {                                  // sama data: lokalna północ
    *allday = true;
    struct tm tmv = {};
    tmv.tm_year = Y - 1900; tmv.tm_mon = M - 1; tmv.tm_mday = D; tmv.tm_isdst = -1;
    *out = (int64_t) mktime(&tmv);
    return true;
  }
  *allday = false;
  sscanf(t + 1, "%d:%d:%d", &h, &mi, &se);
  int64_t epoch = days_from_civil(Y, M, D) * 86400 + h * 3600 + mi * 60 + se;
  const char *z = t + 1;
  while (*z && *z != '+' && *z != '-' && *z != 'Z') z++;
  if (*z == '+' || *z == '-') {
    int oh = 0, om = 0;
    sscanf(z + 1, "%d:%d", &oh, &om);
    int off = oh * 3600 + om * 60;
    epoch -= (*z == '+') ? off : -off;
  } else if (*z != 'Z') {                              // bez strefy: czas lokalny
    struct tm tmv = {};
    tmv.tm_year = Y - 1900; tmv.tm_mon = M - 1; tmv.tm_mday = D;
    tmv.tm_hour = h; tmv.tm_min = mi; tmv.tm_sec = se; tmv.tm_isdst = -1;
    epoch = (int64_t) mktime(&tmv);
  }
  *out = epoch;
  return true;
}

inline struct tm local(int64_t t) {
  time_t tt = (time_t) t;
  struct tm r;
  localtime_r(&tt, &r);
  return r;
}

// Różnica dni kalendarzowych (lokalnie) między t a now: 0 = dziś, 1 = jutro, -1 = wczoraj.
inline int day_diff(int64_t t, int64_t now) {
  struct tm a = local(t), b = local(now);
  return (int) (days_from_civil(a.tm_year + 1900, a.tm_mon + 1, a.tm_mday) -
                days_from_civil(b.tm_year + 1900, b.tm_mon + 1, b.tm_mday));
}

inline std::string hhmm(int64_t t) {
  struct tm a = local(t);
  char b[8];
  snprintf(b, sizeof(b), "%d:%02d", a.tm_hour, a.tm_min);
  return b;
}

// "DZIŚ", "JUTRO", "PT 14.03"
inline std::string day_label(int64_t t, int64_t now) {
  static const char *WD[] = {"ND", "PN", "WT", "ŚR", "CZ", "PT", "SB"};
  int dd = day_diff(t, now);
  if (dd == 0) return "DZIŚ";
  if (dd == 1) return "JUTRO";
  struct tm a = local(t);
  char b[24];
  snprintf(b, sizeof(b), "%s %d.%02d", WD[a.tm_wday], a.tm_mday, a.tm_mon + 1);
  return b;
}

// ---------- dane z HA ----------
// Odpowiedź calendar.get_events: {"calendar.x": {"events": [{start, end, summary, description, location}]}}.
// Pętlę po JSON robi lambda w legrandcontrol2/calendar.yaml (tam jest ArduinoJson); tu zbieramy i sortujemy.
inline std::vector<Ev> pending;
inline void begin() { pending.clear(); }
inline void add(const char *start, const char *end, const char *summary, const char *desc, const char *loc) {
  Ev ev;
  bool ad = false, ad2 = false;
  if (!parse_time(start, &ev.start, &ad)) return;
  if (!parse_time(end, &ev.end, &ad2)) ev.end = ev.start;
  ev.allday = ad;
  ev.title = sanitize(summary, true, 96);
  if (ev.title.empty()) ev.title = "(BEZ TYTUŁU)";
  std::string d = strip_html(desc);
  ev.desc = sanitize(d.c_str(), false, 280);
  ev.loc = sanitize(loc, false, 96);
  pending.push_back(ev);
}
inline int finish(int max_ev) {
  std::sort(pending.begin(), pending.end(), [](const Ev &a, const Ev &b) { return a.start < b.start; });
  if ((int) pending.size() > max_ev) pending.resize(max_ev);
  evs.swap(pending);
  pending.clear();
  loaded = true;
  return (int) evs.size();
}

// Usuwa wydarzenia, które już się skończyły (między odświeżeniami z HA).
inline bool prune(int64_t now) {
  size_t n = evs.size();
  evs.erase(std::remove_if(evs.begin(), evs.end(), [now](const Ev &e) { return e.end <= now && now > 0; }), evs.end());
  return evs.size() != n;
}

}  // namespace cal
