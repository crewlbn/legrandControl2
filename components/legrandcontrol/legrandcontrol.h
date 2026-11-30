// legrandControl: rejestracja grup i pozycji, stany i akcje Home Assistant (C++ zamiast szablonów YAML).
#pragma once
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <type_traits>
#include <functional>
#include <string>
#include <vector>
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"
#include "esphome/components/api/api_server.h"
#include "esphome/components/font/font.h"
#include "esphome/components/number/number.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/legrandcontrol/registry.h"
#include "esphome/components/legrandcontrol/calendar.h"
#include "esphome/components/legrandcontrol/forecast.h"
#include "esphome/components/legrandcontrol/waste.h"
#include "esphome/components/legrandcontrol/energy.h"
#include "esphome/components/legrandcontrol/detection.h"

namespace xmb {
// Haki ustawiane przez nav.yaml (kolory ról z theme.yaml, przejście do pozycji) i komponent (akcje OK / edycji).
inline uint32_t role_color[6] = {0x0EA5E9, 0x0EA5E9, 0x0EA5E9, 0x0EA5E9, 0x0EA5E9, 0x0EA5E9};
inline void (*goto_fn)(int g, int i) = nullptr;
inline void (*primary_fn)(int e) = nullptr;
inline void (*send_fn)(int e, float v) = nullptr;
inline void primary(int e) { if (primary_fn) primary_fn(e); }
inline void send(int e, float v) { if (send_fn) send_fn(e, v); }
}  // namespace xmb

namespace esphome {
namespace legrandcontrol {

static const char *const TAG = "legrandcontrol";

enum GroupKind { G_NORMAL = 0, G_CALENDAR, G_SAVER, G_WASTE, G_ENERGY, G_SETTINGS, G_DETECTION };

struct Entry {
  bool group;
  int kind;                        // grupa: GroupKind, pozycja: ent_kind
  std::string entity, title, room, caption, icon, unit, extra, flag;
  int dec = 0, role = 5;
  float warn = -1e9f, alarm = -1e9f;
  bool saver_ignore = false;
  uint32_t color = 0;
};

class LegrandControl : public Component {
 public:
  float get_setup_priority() const override { return 595.0f; }   // po nav.yaml (800), przed zakończeniem rejestracji (590)

  void add_group(int kind, const char *name, const char *icon, int role) {
    Entry en{};
    en.group = true; en.kind = kind; en.title = name; en.icon = icon; en.role = role;
    entries_.push_back(en);
  }
  void add_item(int kind, const char *entity, const char *title, const char *room, const char *caption, const char *icon,
                const char *unit, const char *extra, const char *flag, int dec, float warn, float alarm, bool ign, uint32_t color) {
    Entry en{};
    en.group = false; en.kind = kind; en.entity = entity; en.title = title; en.room = room; en.caption = caption; en.icon = icon;
    en.unit = unit; en.extra = extra; en.flag = flag; en.dec = dec; en.warn = warn; en.alarm = alarm; en.saver_ignore = ign; en.color = color;
    entries_.push_back(en);
  }
  void set_saver_temps(const char *tin, const char *attr, const char *tout) { t_in_ = tin; t_in_attr_ = attr; t_out_ = tout; }
  void set_calendar(const char *ents, int hours, int max, int rel_h) {
    xmb::cfg.cal_entities = ents; xmb::cfg.cal_hours = hours; xmb::cfg.cal_max = max; xmb::cal_rel_s = rel_h * 3600;
  }
  void set_waste(int today_until, int wake_hour) { waste::today_until = today_until; waste::wake_hour = wake_hour; }
  void set_energy(const char *imp, const char *exp, const char *pv, const char *load, const char *pv_today, float imax, float emax,
                  float pvmax, float lmax, float surplus, float warn, float hyst, int trend_min, int stale_min) {
    e_imp_ = imp; e_exp_ = exp; e_pv_ = pv; e_load_ = load; e_pvt_ = pv_today;
    energy::import_max = imax; energy::export_max = emax; energy::pv_max = pvmax; energy::load_max = lmax;
    energy::surplus_kw = surplus; energy::import_warn_kw = warn; energy::hyst_kw = hyst;
    energy::trend_ms = (uint32_t) trend_min * 60000u; energy::stale_ms = (uint32_t) stale_min * 60000u;
  }
  void set_settings_entities(number::Number *smin, number::Number *sbright, number::Number *soff, number::Number *accent,
                             number::Number *led, switch_::Switch *fc) {
    n_saver_min_ = smin; n_saver_bright_ = sbright; n_saver_off_ = soff; n_accent_ = accent; n_led_ = led; s_fc_ = fc;
  }
  void add_icon_fallback(font::Font *base, font::Font *extra) { fallbacks_.push_back({base, extra}); }
  void set_detection(const char *token, uint32_t timeout_ms, int slots) { det::token = token; det::timeout_ms = timeout_ms; det::nslots = slots; }
  void set_det_ca(const char *pem) { det::ca_pem = pem; }
  void add_det_color(int cls, uint32_t rgb) { det::colors.push_back({cls, rgb}); }
  void add_det_icon(int cls, const char *icon) { det::icons.push_back({cls, icon}); }
  void set_det_icons(const char *other, const char *frame, const char *empty, const char *error) {
    det::icon_other = other; det::icon_frame = frame; det::icon_empty = empty; det::icon_error = error;
  }

  void setup() override;
  void loop() override { det::poll(); }
  void primary(int e);
  void send(int e, float v);

 protected:
  struct Bound { int e; number::Number *n; switch_::Switch *s; };
  void register_all_();
  void sub_(const std::string &entity, const char *attr, std::function<void(const std::string &)> f);
  void action_(const char *service, const std::string &entity, const char *key = nullptr, const std::string &value = "");
  void reg_item_(const Entry &en);
  int reg_local_(int kind, const char *name, const char *caption, const char *icon);
  void bind_number_(int e, number::Number *n);
  static float fnum_(const std::string &s) {
    if (s.empty() || s == "unavailable" || s == "unknown" || s == "None") return NAN;
    char *end = nullptr;
    float v = strtof(s.c_str(), &end);
    return end == s.c_str() ? NAN : v;
  }
  void waste_tick_();

  std::vector<Entry> entries_;
  std::vector<std::pair<font::Font *, font::Font *>> fallbacks_;
  std::vector<Bound> bound_;
  std::string t_in_, t_in_attr_, t_out_;
  std::string e_imp_, e_exp_, e_pv_, e_load_, e_pvt_;
  number::Number *n_saver_min_{nullptr}, *n_saver_bright_{nullptr}, *n_saver_off_{nullptr}, *n_accent_{nullptr}, *n_led_{nullptr};
  switch_::Switch *s_fc_{nullptr};
  std::vector<std::string> entity_of_;   // encja HA pozycji (indeks e)
  ESPPreferenceObject waste_pref_;
  int waste_woken_ = 0;
  bool energy_stale_ = true;
};

inline LegrandControl *instance = nullptr;

inline void LegrandControl::sub_(const std::string &entity, const char *attr, std::function<void(const std::string &)> f) {
  if (entity.empty() || api::global_api_server == nullptr) return;
  optional<std::string> a;
  if (attr != nullptr && attr[0]) a = std::string(attr);
  api::global_api_server->subscribe_home_assistant_state(entity, a, [f](StringRef s) { f(std::string(s.c_str(), s.size())); });
}

inline void LegrandControl::action_(const char *service, const std::string &entity, const char *key, const std::string &value) {
  if (api::global_api_server == nullptr) return;
  ESP_LOGI("ha", "wysylam %s -> %s", service, entity.c_str());
  api::HomeassistantActionRequest req;
  // StringRef (ESPHome 2026.10) albo ProgmemStringRef (2026.11+): oba mają konstruktor (wskaźnik, długość)
  auto ref = [](auto &dst, const char *str, size_t len) { dst = std::remove_reference_t<decltype(dst)>(str, len); };
  ref(req.service, service, strlen(service));
  req.data.init(key ? 2 : 1);
  auto &e = req.data.emplace_back();
  ref(e.key, "entity_id", 9);
  ref(e.value, entity.c_str(), entity.size());
  if (key) {
    auto &kv = req.data.emplace_back();
    ref(kv.key, key, strlen(key));
    ref(kv.value, value.c_str(), value.size());
  }
  api::global_api_server->send_homeassistant_action(req);
}

inline int LegrandControl::reg_local_(int kind, const char *name, const char *caption, const char *icon) {
  const int e = xmb::add_item();
  if (e < 0) return e;
  xmb::ent_kind[e] = kind; xmb::ent_state[e] = 0; xmb::ent_name[e] = name; xmb::ent_cap[e] = caption; xmb::ent_icon[e] = icon;
  return e;
}

inline void LegrandControl::bind_number_(int e, number::Number *n) {
  if (e < 0 || n == nullptr) return;
  xmb::ent_min[e] = n->traits.get_min_value();
  xmb::ent_max[e] = n->traits.get_max_value();
  xmb::ent_step[e] = n->traits.get_step();
  xmb::ent_val[e] = n->has_state() ? n->state : xmb::ent_min[e];
  n->add_on_state_callback([e](float x) { xmb::ent_val[e] = x; xmb::render(); });
  bound_.push_back({e, n, nullptr});
}

inline void LegrandControl::reg_item_(const Entry &en) {
  using namespace xmb;
  if (en.kind == 8) {                              // prognoza: trzy pozycje
    static const int KIND[3] = {8, 10, 9};
    static const char *NAME[3] = {"TEMPERATURA", "OPADY", "NASTĘPNE DNI"};
    for (int k = 0; k < 3; k++) {
      const int e = xmb::add_item();
      if (e < 0) return;
      ent_kind[e] = KIND[k]; ent_state[e] = 0; ent_name[e] = NAME[k]; ent_icon[e] = "\U000F0595";
    }
    cfg.weather = en.entity;
    sub_(en.entity, nullptr, [](const std::string &x) { fc::cur_cond = x; render(); });
    sub_(en.entity, "temperature", [](const std::string &x) { fc::cur_temp = fnum_(x); render(); });
    return;
  }
  const int e = xmb::add_item();
  if (e < 0) return;
  if ((int) entity_of_.size() <= e) entity_of_.resize(e + 1);
  entity_of_[e] = en.entity;
  ent_kind[e] = en.kind; ent_saver_ign[e] = en.saver_ignore; ent_dec[e] = en.dec;
  ent_name[e] = en.title; ent_eid[e] = en.entity; ent_room[e] = en.room;
  ent_icon[e] = en.icon; ent_unit[e] = en.unit; ent_cap[e] = en.caption;
  if (en.kind != 14) meta_lock_init(ent_name[e], ent_room[e], ent_meta_lock[e], ent_eid[e]);
  const std::string ent = en.entity;
  auto onoff = [e](const std::string &x) { ent_state[e] = (x == "on") ? 1 : ((x == "off") ? 0 : -1); render(); };
  switch (en.kind) {
    case 0:
      if (ent_cap[e].empty()) ent_cap[e] = ent.rfind("light.", 0) == 0 ? "ŚWIATŁO" : "PRZEŁĄCZNIK";
      sub_(ent, nullptr, onoff);
      break;
    case 1:
      if (ent_cap[e].empty()) ent_cap[e] = "ŚWIATŁO";
      ent_icon[e] = ""; ent_min[e] = 0; ent_max[e] = 100; ent_step[e] = 1;
      sub_(ent, "supported_color_modes", [e](const std::string &x) {
        bool dim = false;
        for (const char *m : {"brightness", "color_temp", "hs", "xy", "rgb", "white"})
          if (x.find(m) != std::string::npos) dim = true;
        ent_flag[e] = (!dim && x.find("onoff") != std::string::npos) ? 1 : 0;
        render();
      });
      sub_(ent, nullptr, onoff);
      sub_(ent, "brightness", [e](const std::string &x) { float v = fnum_(x); ent_val[e] = std::isnan(v) ? NAN : v / 2.55f; render(); });
      break;
    case 2:
      if (ent_cap[e].empty()) ent_cap[e] = "ROLETA";
      ent_icon[e] = ""; ent_min[e] = 0; ent_max[e] = 100; ent_step[e] = 1;
      sub_(ent, nullptr, [e](const std::string &x) {
        ent_state[e] = (x == "opening") ? 1 : ((x == "closing") ? 2 : ((x == "open" || x == "closed") ? 0 : -1));
        render();
      });
      sub_(ent, "current_position", [e](const std::string &x) { ent_val[e] = fnum_(x); render(); });
      break;
    case 3: {
      const std::string st = en.extra;
      if (ent_cap[e].empty()) ent_cap[e] = st == "gate" ? "BRAMA" : (st == "door" ? "DRZWI" : "GARAŻ");
      if (st == "gate") { ent_icon[e] = "\U000F0299"; ent_unit[e] = "\U000F116A"; }
      else if (st == "door") { ent_icon[e] = "\U000F081A"; ent_unit[e] = "\U000F081C"; }
      else { ent_icon[e] = "\U000F06D9"; ent_unit[e] = "\U000F06DA"; }
      sub_(ent, nullptr, [e](const std::string &x) {
        int s = -1;
        if (x == "closed") s = 0; else if (x == "open") s = 1; else if (x == "opening") s = 2;
        else if (x == "closing") s = 3; else if (x == "stopped") s = 4;
        ent_state[e] = s;
        render();
      });
      if (!en.flag.empty())
        sub_(en.flag, nullptr, [e](const std::string &x) { ent_flag[e] = x == "on" ? 1 : 0; ent_alert[e] = x == "on" ? 2 : 0; render(); });
      break;
    }
    case 4:
      if (ent_cap[e].empty()) ent_cap[e] = "TERMOSTAT";
      ent_icon[e] = ""; ent_min[e] = 10; ent_max[e] = 30; ent_step[e] = 0.5f; ent_dec[e] = 1;
      sub_(ent, nullptr, [e](const std::string &x) {
        if (x == "unavailable" || x == "unknown") ent_state[e] = -1;
        else if (x == "off") ent_state[e] = 3;
        else ent_state[e] = ent_raw[e];
        ent_alert[e] = ent_flag[e] ? 1 : 0;
        render();
      });
      sub_(ent, "hvac_action", [e](const std::string &x) {
        ent_raw[e] = (x == "heating") ? 1 : ((x == "cooling") ? 2 : 0);
        if (ent_state[e] >= 0 && ent_state[e] != 3) ent_state[e] = ent_raw[e];
        render();
      });
      sub_(ent, "min_temp", [e](const std::string &x) { float v = fnum_(x); if (!std::isnan(v)) ent_min[e] = v; });
      sub_(ent, "max_temp", [e](const std::string &x) { float v = fnum_(x); if (!std::isnan(v)) ent_max[e] = v; });
      sub_(ent, "current_temperature", [e](const std::string &x) { ent_val[e] = fnum_(x); render(); });
      sub_(ent, "temperature", [e](const std::string &x) { ent_aux[e] = fnum_(x); render(); });
      sub_(ent, "current_humidity", [e](const std::string &x) { ent_aux2[e] = fnum_(x); render(); });
      if (!en.flag.empty())
        sub_(en.flag, nullptr, [e](const std::string &x) { ent_flag[e] = x == "on" ? 1 : 0; ent_alert[e] = x == "on" ? 1 : 0; render(); });
      break;
    case 5: {
      if (ent_cap[e].empty()) ent_cap[e] = "CZUJNIK";
      const float warn = en.warn, alarm = en.alarm;
      sub_(ent, nullptr, [e, warn, alarm](const std::string &s) {
        const float x = fnum_(s);
        if (!(x == ent_val[e])) ent_ts[e] = millis() ? millis() : 1;   // czas ostatniej zmiany (podpis "N MIN TEMU")
        ent_val[e] = x;
        ent_state[e] = std::isnan(x) ? -1 : 0;
        ent_alert[e] = std::isnan(x) ? 0 : ((x < alarm) ? 2 : ((x < warn) ? 1 : 0));
        render();
      });
      break;
    }
    case 18: {                                     // detekcja: slot "ostatnie detekcje" albo kamera przypięta
      ent_room[e] = ""; ent_meta_lock[e] = 3; ent_cap[e] = "";
      const int ri = (int) det::recs.size();
      det::recs.emplace_back();
      ent_raw[e] = ri;
      if (det::first_e < 0) det::first_e = e;
      if (en.extra == "pin") {                      // sensor.detekcja_podjazd -> PODJAZD
        std::string h = ent.substr(ent.find('.') + 1);
        if (h.rfind("detekcja_", 0) == 0) h = h.substr(9);
        for (auto &c : h) c = (c == '_') ? ' ' : (char) toupper((unsigned char) c);
        det::recs[ri].hint = h;
      }
      auto upd = []() { det::remap(); render(); };
      sub_(ent, nullptr, [ri, upd](const std::string &x) { det::recs[ri].time = x; det::recs[ri].ts = det::parse_iso(x); upd(); });
      sub_(ent, "camera", [ri, upd](const std::string &x) { det::recs[ri].camera = x; upd(); });
      sub_(ent, "event_id", [ri](const std::string &x) { det::recs[ri].event_id = x; });
      sub_(ent, "count", [ri, upd](const std::string &x) { det::recs[ri].count = atoi(x.c_str()); upd(); });
      sub_(ent, "classes", [ri, upd](const std::string &x) { det::recs[ri].classes = x; upd(); });
      sub_(ent, "labels", [ri, upd](const std::string &x) { det::recs[ri].labels = x; upd(); });
      sub_(ent, "confidences", [ri](const std::string &x) { det::recs[ri].confs = x; });
      sub_(ent, "url_base", [ri, upd](const std::string &x) { det::recs[ri].url_base = (x == "None") ? std::string() : x; upd(); });
      break;
    }
    case 14:
      ent_room[e] = ""; ent_meta_lock[e] = 3; ent_cap[e] = "WYWÓZ"; ent_rgb[e] = en.color;
      sub_(ent, nullptr, [e](const std::string &x) { ent_raw[e] = waste::parse_ymd(x); ent_state[e] = ent_raw[e] ? 0 : -1; render(); });
      break;
    default:
      break;
  }
}

inline void LegrandControl::register_all_() {
  using namespace xmb;
  for (const auto &en : entries_) {
    if (!en.group) { reg_item_(en); continue; }
    const int g = xmb::add_group();
    if (g < 0) continue;
    group_names[g] = en.title; group_icons[g] = en.icon;
    group_color[g] = role_color[en.role >= 0 && en.role < 6 ? en.role : 5];
    switch (en.kind) {
      case G_SAVER: {
        group_kind[g] = 2;
        const int e = reg_local_(13, en.title.c_str(), "", en.icon.c_str());
        (void) e;
        break;
      }
      case G_CALENDAR: group_kind[g] = 1; group_sizes[g] = 1; cal_group = g; break;
      case G_WASTE: waste::grp = g; break;
      case G_DETECTION: det::grp = g; break;
      case G_ENERGY: {
        energy::grp = g;
        int e = reg_local_(15, "SIEĆ", "SIEĆ", "\U000F0D3E");
        if (e >= 0) ent_dec[e] = 1;
        if (!e_pv_.empty()) { e = reg_local_(16, "PRODUKCJA", "PANELE", "\U000F0A72"); if (e >= 0) ent_dec[e] = 1; }
        if (!e_load_.empty()) { e = reg_local_(17, "ZUŻYCIE", "DOM", "\U000F1903"); if (e >= 0) ent_dec[e] = 1; }
        auto grid = [](const std::string &) { energy::on_grid(millis(), cal::now()); render(); };
        sub_(e_imp_, nullptr, [grid](const std::string &x) { energy::imp = fnum_(x); grid(x); });
        sub_(e_exp_, nullptr, [grid](const std::string &x) { energy::exp_ = fnum_(x); grid(x); });
        sub_(e_pv_, nullptr, [](const std::string &x) { energy::pv = fnum_(x); render(); });
        sub_(e_load_, nullptr, [](const std::string &x) { energy::load = fnum_(x); render(); });
        sub_(e_pvt_, nullptr, [](const std::string &x) { energy::pv_today = fnum_(x); });
        break;
      }
      case G_SETTINGS: {
        int e = reg_local_(6, "HOME ASSISTANT", "ŁĄCZNOŚĆ", "");
        e = reg_local_(6, "WI-FI", "ŁĄCZNOŚĆ", ""); if (e >= 0) ent_flag[e] = 1;
        auto setting = [this](const char *name, const char *cap, const char *unit, const char *icon, const char *zero, number::Number *n) {
          const int e = reg_local_(7, name, cap, icon);
          if (e < 0) return;
          ent_unit[e] = unit; ent_note[e] = zero; ent_dec[e] = 0;
          bind_number_(e, n);
        };
        setting("WŁĄCZ PO", "WYGASZACZ", "min", "\U000F051B", "NIGDY", n_saver_min_);
        setting("JASNOŚĆ", "WYGASZACZ", "%", "\U000F00DF", "EKRAN CIEMNY", n_saver_bright_);
        setting("WYŁĄCZ EKRAN PO", "WYGASZACZ", "min", "\U000F0D90", "NIGDY", n_saver_off_);
        e = reg_local_(11, "KOLOR AKCENTU", "EKRAN", "\U000F03D8");
        bind_number_(e, n_accent_);
        if (e >= 0) { ent_min[e] = 0; ent_max[e] = 355; ent_step[e] = 5; }
        e = reg_local_(12, "KOLORY", "PROGNOZA", "\U000F050F");
        if (e >= 0 && s_fc_ != nullptr) {
          ent_unit[e] = "CIEPŁO / ZIMNO"; ent_note[e] = "KOLOR AKCENTU"; ent_state[e] = s_fc_->state ? 1 : 0;
          s_fc_->add_on_state_callback([e](bool x) { ent_state[e] = x ? 1 : 0; render(); });
          bound_.push_back({e, nullptr, s_fc_});
        }
        setting("JASNOŚĆ", "PIERŚCIEŃ LED", "%", "\U000F032C", "WYŁĄCZONY", n_led_);
        break;
      }
      default: break;
    }
  }
  finish();
  det::remap();                                      // detekcja: pozycje według danych (puste sloty ukryte)
  ESP_LOGI(TAG, "grupy: %d", group_count);
}

inline void LegrandControl::setup() {
  instance = this;
  for (auto &fb : fallbacks_) const_cast<lv_font_t *>(fb.first->get_lv_font())->fallback = fb.second->get_lv_font();
  register_all_();
  sub_(t_in_, t_in_attr_.c_str(), [](const std::string &x) { xmb::saver_t_in = fnum_(x); });
  sub_(t_out_, nullptr, [](const std::string &x) { xmb::saver_t_out = fnum_(x); });
  xmb::primary_fn = [](int e) { if (instance) instance->primary(e); };
  xmb::send_fn = [](int e, float v) { if (instance) instance->send(e, v); };
  // wywóz: potwierdzenie "wystawione" (pamiętane po restarcie), przypomnienie, budzenie ekranu dzień przed
  waste_pref_ = global_preferences->make_preference<int>(0x6C635731u);
  int done = 0;
  if (waste_pref_.load(&done)) waste::done_ymd = done;
  waste_toggle_fn = [](int ymd) {
    if (!ymd || instance == nullptr) return;
    waste::done_ymd = (waste::done_ymd == ymd) ? 0 : ymd;
    instance->waste_pref_.save(&waste::done_ymd);
    ESP_LOGI("waste", "wywóz %d: %s", ymd, waste::done_ymd ? "wystawione" : "cofnięte");
  };
  waste_reminder_fn = [](size_t max_len) -> std::string {
    const int64_t now = cal::now();
    if (!now || waste::grp < 0) return "";
    int best = 99, ymd_best = 0;
    std::vector<std::string> names;
    for (int pass = 0; pass < 2; pass++)
      for (int i = 0; i < xmb::group_sizes[waste::grp] && i < MAX_ITEMS; i++) {
        const int e = waste::grp * MAX_ITEMS + i, ymd = xmb::ent_raw[e];
        if (xmb::ent_kind[e] != 14 || !ymd || ymd == waste::done_ymd) continue;
        const int d = waste::days_to(ymd, now);
        if (!waste::active(d, now)) continue;
        if (pass == 0) { if (d < best) { best = d; ymd_best = ymd; } }
        else if (ymd == ymd_best) names.push_back(xmb::ent_name[e]);
      }
    if (!ymd_best) return "";
    return waste::rel(best, ymd_best) + ": " + waste::join(names, max_len);
  };
  this->set_interval(60000, [this]() {
    waste_tick_();
    const bool st = energy::stale(millis());
    if (energy::grp >= 0 && st != energy_stale_) { energy_stale_ = st; xmb::render(); }
  });
}

inline void LegrandControl::waste_tick_() {
  if (!saver_active() || waste::grp < 0) return;
  const int64_t now = cal::now();
  if (!now || cal::local(now).tm_hour < waste::wake_hour) return;
  for (int i = 0; i < xmb::group_sizes[waste::grp] && i < MAX_ITEMS; i++) {
    const int e = waste::grp * MAX_ITEMS + i, ymd = xmb::ent_raw[e];
    if (xmb::ent_kind[e] != 14 || !ymd || ymd == waste::done_ymd || ymd == waste_woken_) continue;
    if (waste::days_to(ymd, now) != 1) continue;
    waste_woken_ = ymd;
    ESP_LOGI("waste", "przypomnienie: jutro %s, budzę ekran", xmb::ent_name[e].c_str());
    saver_wake_now();
    if (xmb::goto_fn) xmb::goto_fn(waste::grp, i);
    return;
  }
}

inline void LegrandControl::primary(int e) {
  if (e < 0 || e >= MAX_E) return;
  const std::string ent = e < (int) entity_of_.size() ? entity_of_[e] : "";
  switch (xmb::ent_kind[e]) {
    case 0: action_("homeassistant.toggle", ent); break;
    case 1: action_("light.toggle", ent); break;
    case 3: {
      const int s = xmb::ent_state[e];
      if (s == 0) action_("cover.open_cover", ent);
      else if (s == 1) action_("cover.close_cover", ent);
      else if (s == 2 || s == 3) action_("cover.stop_cover", ent);
      break;
    }
    case 12:
      for (auto &b : bound_) if (b.e == e && b.s) b.s->toggle();
      break;
    default: break;
  }
}

inline void LegrandControl::send(int e, float v) {
  if (e < 0 || e >= MAX_E) return;
  const std::string ent = e < (int) entity_of_.size() ? entity_of_[e] : "";
  char b[16];
  switch (xmb::ent_kind[e]) {
    case 1:
      if (v <= 0) action_("light.turn_off", ent);
      else { snprintf(b, sizeof(b), "%d", (int) v); action_("light.turn_on", ent, "brightness_pct", b); }
      break;
    case 2: snprintf(b, sizeof(b), "%d", (int) v); action_("cover.set_cover_position", ent, "position", b); break;
    case 4: snprintf(b, sizeof(b), "%.1f", v); action_("climate.set_temperature", ent, "temperature", b); break;
    case 7:
    case 11:
      for (auto &bd : bound_)
        if (bd.e == e && bd.n) { auto call = bd.n->make_call(); call.set_value(v); call.perform(); }
      break;
    default: break;
  }
}

}  // namespace legrandcontrol
}  // namespace esphome
