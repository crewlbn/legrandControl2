// Detekcja z kamer (grupa detection): zdarzenia z encji HA (sloty "ostatnie detekcje" i kamery przypięte),
// podgląd obiektów i alert. Kontrakt danych: docs/detector-contract.md. Ekran i pobieranie obrazów: pakiet
// legrandcontrol2/detection_on.yaml (haki fetch_fn / show_fn / render_fn); bez niego grupa nie przechodzi walidacji.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/components/legrandcontrol/registry.h"
#include "esphome/components/legrandcontrol/calendar.h"
#include "esphome/core/defines.h"
#ifdef USE_LC_DETECTION                // tylko z grupą detection (komponent dodaje JPEGDEC i klienta HTTP)
#include <algorithm>
#include <new>
#include <JPEGDEC.h>
#include "esp_http_client.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lvgl.h"
#ifdef CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
#include "esp_crt_bundle.h"
#endif
#endif

namespace det {

// Zdarzenie: pola płaskie z atrybutów encji (listy rozdzielone "|"), kolejność obiektów ustala detektor (osoby pierwsze).
struct Rec {
  std::string camera, time, event_id, classes, labels, confs, url_base;
  std::string hint;              // przypięta kamera bez zdarzeń: nazwa z encji (sensor.detekcja_podjazd -> PODJAZD)
  int count = 0;
  int64_t ts = 0;                // czas zdarzenia (epoch), 0 = brak
};
inline std::vector<Rec> recs;    // najpierw sloty (0 .. nslots-1), potem kamery przypięte
inline int nslots = 0;
inline int grp = -1;             // grupa detection
inline int first_e = -1;         // pierwsza pozycja grupy (pozycje są kolejne)
inline std::string token;        // nagłówek Authorization (sekret, tylko w pamięci)
inline uint32_t timeout_ms = 60000;   // alert_timeout (0 = tylko ręcznie)
inline std::vector<std::pair<int, uint32_t>> colors;   // klasa COCO -> kolor (pierścień, pigułka, LED)
inline std::vector<std::pair<int, std::string>> icons; // klasa COCO -> ikona (UTF-8)
inline std::string icon_other, icon_frame, icon_empty, icon_error;

inline std::vector<std::string> split(const std::string &s) {
  std::vector<std::string> out;
  if (s.empty()) return out;
  size_t a = 0;
  while (true) {
    size_t b = s.find('|', a);
    out.push_back(s.substr(a, b == std::string::npos ? std::string::npos : b - a));
    if (b == std::string::npos) break;
    a = b + 1;
  }
  return out;
}
inline bool valid(const Rec &r) { return r.count > 0 && !r.url_base.empty(); }
inline int cls_at(const Rec &r, int i) {
  auto v = split(r.classes);
  return (i >= 0 && i < (int) v.size() && !v[i].empty()) ? atoi(v[i].c_str()) : -2;
}
inline std::string label_at(const Rec &r, int i) {
  auto v = split(r.labels);
  return (i >= 0 && i < (int) v.size()) ? v[i] : std::string();
}
inline int conf_at(const Rec &r, int i) {
  auto v = split(r.confs);
  return (i >= 0 && i < (int) v.size() && !v[i].empty()) ? atoi(v[i].c_str()) : -1;
}
// Kolor klasy; 0 = kolor akcentu
inline uint32_t color_of(int cls) {
  for (auto &c : colors) if (c.first == cls) return c.second;
  return 0;
}
inline const std::string &icon_of(int cls) {
  if (cls == -1) return icon_frame;
  for (auto &c : icons) if (c.first == cls) return c.second;
  return icon_other;
}
// Wielkie litery z polskimi znakami (etykiety detektora są małymi literami)
inline std::string upper(const std::string &s) {
  static const char *LO[] = {"ą", "ć", "ę", "ł", "ń", "ó", "ś", "ź", "ż"};
  static const char *UP[] = {"Ą", "Ć", "Ę", "Ł", "Ń", "Ó", "Ś", "Ź", "Ż"};
  std::string o;
  for (size_t i = 0; i < s.size();) {
    bool hit = false;
    for (int k = 0; k < 9; k++)
      if (s.compare(i, 2, LO[k]) == 0) { o += UP[k]; i += 2; hit = true; break; }
    if (hit) continue;
    o += (char) toupper((unsigned char) s[i]);
    i++;
  }
  return o;
}
// "osoba, samochód" (bez powtórzeń), skrócone do max_len bajtów
inline std::string labels_line(const Rec &r, size_t max_len = 26) {
  std::vector<std::string> seen;
  std::string o;
  for (auto &l : split(r.labels)) {
    if (l.empty()) continue;
    bool dup = false;
    for (auto &x : seen) if (x == l) dup = true;
    if (dup) continue;
    seen.push_back(l);
    std::string next = o.empty() ? l : o + ", " + l;
    if (next.size() > max_len) { o += " +"; break; }
    o = next;
  }
  return o;
}
inline std::string count_text(int n) {
  char b[24];
  const int d = n % 10, t = n % 100;
  snprintf(b, sizeof(b), "%d %s", n, n == 1 ? "OBIEKT" : ((d >= 2 && d <= 4 && (t < 12 || t > 14)) ? "OBIEKTY" : "OBIEKTÓW"));
  return b;
}
inline std::string ago(int64_t ts) {
  const int64_t now = cal::now();
  if (!ts || !now) return "--";
  const int64_t s = now - ts;
  char b[24];
  if (s < 60) return "TERAZ";
  if (s < 3600) snprintf(b, sizeof(b), "%d MIN TEMU", (int) (s / 60));
  else if (s < 86400) snprintf(b, sizeof(b), "%d GODZ. TEMU", (int) (s / 3600));
  else snprintf(b, sizeof(b), "%d DNI TEMU", (int) (s / 86400));
  return b;
}
// ISO 8601 ze strefą ("2026-11-30T21:14:05+01:00", "...Z", ułamki sekund) -> epoch; 0 = błąd
inline int64_t parse_iso(const std::string &s) {
  int Y, M, D, h, m, sec;
  if (sscanf(s.c_str(), "%d-%d-%dT%d:%d:%d", &Y, &M, &D, &h, &m, &sec) != 6 && sscanf(s.c_str(), "%d-%d-%d %d:%d:%d", &Y, &M, &D, &h, &m, &sec) != 6)
    return 0;
  int off = 0;
  if (s.size() > 19) {
    size_t p = s.find_first_of("+-Z", 19);
    if (p != std::string::npos && s[p] != 'Z') {
      int oh = 0, om = 0;
      if (sscanf(s.c_str() + p + 1, "%d:%d", &oh, &om) >= 1) off = (oh * 60 + om) * 60 * (s[p] == '-' ? -1 : 1);
    }
  }
  // dni od 1970-01-01 (algorytm "days from civil")
  const int y = Y - (M <= 2);
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned) (y - era * 400);
  const unsigned doy = (153 * (M + (M > 2 ? -3 : 9)) + 2) / 5 + D - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const int64_t days = (int64_t) era * 146097 + (int64_t) doe - 719468;
  return days * 86400 + h * 3600 + m * 60 + sec - off;
}

// Pozycje grupy: sloty z danymi (pusty slot ukryty), potem kamery przypięte; bez niczego jedna pozycja "BRAK DETEKCJI".
inline void remap() {
  if (grp < 0 || first_e < 0) return;
  int p = 0;
  for (int j = 0; j < nslots && j < (int) recs.size(); j++)
    if (valid(recs[j])) xmb::ent_raw[first_e + p++] = j;
  for (int j = nslots; j < (int) recs.size(); j++) xmb::ent_raw[first_e + p++] = j;
  if (p == 0) { xmb::ent_raw[first_e] = -1; p = 1; }
  xmb::group_sizes[grp] = p;
}
inline const Rec *rec_of(int e) {
  if (e < 0 || e >= MAX_E) return nullptr;
  const int ri = xmb::ent_raw[e];
  return (ri >= 0 && ri < (int) recs.size()) ? &recs[ri] : nullptr;
}
// Najnowsze zdarzenie w grupie (status grupy)
inline const Rec *newest() {
  const Rec *b = nullptr;
  for (auto &r : recs) if (valid(r) && (b == nullptr || r.ts > b->ts)) b = &r;
  return b;
}

// ---------- pobieranie i dekodowanie obrazów (zadanie w tle; pętla główna nie czeka na sieć) ----------
inline std::string ca_pem;       // image_ca: lokalne CA detektora (PEM); puste = pakiet certyfikatów ESP-IDF
inline std::string auth() { return token.empty() ? std::string() : "Bearer " + token; }
#ifdef USE_LC_DETECTION
namespace io {
static const int W = 360, H = 360;
static const size_t JMAX = 256 * 1024;   // największy przyjmowany plik JPEG
inline uint16_t *pix[2] = {nullptr, nullptr};
inline int work = 0;             // bufor, do którego dekoduje zadanie (drugi jest na ekranie)
inline uint8_t *jbuf = nullptr;
inline JPEGDEC *jpeg = nullptr;
inline SemaphoreHandle_t mtx = nullptr;
inline TaskHandle_t task = nullptr;
inline std::string req_url;      // chronione mtx
inline uint32_t req_seq = 0;
inline volatile bool res_ready = false, res_ok = false;
inline volatile uint32_t res_seq = 0;
inline volatile int res_http = 0, res_err = 0, res_bytes = 0, res_ms = 0;
inline uint16_t *dst = nullptr;
inline int off_x = 0, off_y = 0;

inline int draw_cb(JPEGDRAW *d) {
  for (int y = 0; y < d->iHeight; y++) {
    const int ty = d->y + off_y + y;
    if (ty < 0 || ty >= H) continue;
    int x0 = d->x + off_x, sx = 0, w = d->iWidth;
    if (x0 < 0) { sx = -x0; w += x0; x0 = 0; }
    if (x0 + w > W) w = W - x0;
    if (w > 0) memcpy(dst + ty * W + x0, d->pPixels + y * d->iWidth + sx, (size_t) w * 2);
  }
  return 1;
}
// Pobranie (blokujące, w zadaniu) i dekodowanie do pix[work]; obraz większy niż 360 px: skala 1/2..1/8, wyśrodkowanie
inline bool fetch_decode(const std::string &url) {
  const uint32_t t0 = esphome::millis();
  res_http = 0; res_err = 0; res_bytes = 0;
  esp_http_client_config_t c = {};
  c.url = url.c_str();
  c.timeout_ms = 5000;
  c.buffer_size = 2048;
  c.buffer_size_tx = 1024;
  c.keep_alive_enable = false;
  if (url.rfind("https://", 0) == 0) {
    if (!ca_pem.empty()) c.cert_pem = ca_pem.c_str();
#ifdef CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
    else c.crt_bundle_attach = esp_crt_bundle_attach;
#endif
  }
  esp_http_client_handle_t cl = esp_http_client_init(&c);
  if (cl == nullptr) { res_err = 1; return false; }
  const std::string a = auth();
  if (!a.empty()) esp_http_client_set_header(cl, "Authorization", a.c_str());
  esp_err_t er = esp_http_client_open(cl, 0);
  if (er != ESP_OK) { res_err = (int) er; esp_http_client_cleanup(cl); res_ms = esphome::millis() - t0; return false; }
  esp_http_client_fetch_headers(cl);
  res_http = esp_http_client_get_status_code(cl);
  size_t n = 0;
  if (res_http == 200)
    while (n < JMAX) {
      const int r = esp_http_client_read(cl, (char *) jbuf + n, (int) (JMAX - n));
      if (r <= 0) break;
      n += (size_t) r;
    }
  esp_http_client_close(cl);
  esp_http_client_cleanup(cl);
  res_bytes = (int) n;
  res_ms = esphome::millis() - t0;
  if (res_http != 200 || n == 0 || n >= JMAX) return false;
  dst = pix[work];
  memset(dst, 0, (size_t) W * H * 2);
  if (!jpeg->openRAM(jbuf, (int) n, draw_cb)) { res_err = 2; return false; }
  jpeg->setPixelType(RGB565_LITTLE_ENDIAN);
  const int w = jpeg->getWidth(), h = jpeg->getHeight();
  int sc = 1;
  while (sc < 8 && w / (sc * 2) >= W && h / (sc * 2) >= H) sc *= 2;
  off_x = (W - w / sc) / 2;
  off_y = (H - h / sc) / 2;
  const int opt = sc == 2 ? JPEG_SCALE_HALF : (sc == 4 ? JPEG_SCALE_QUARTER : (sc == 8 ? JPEG_SCALE_EIGHTH : 0));
  const int ok = jpeg->decode(0, 0, opt);
  jpeg->close();
  res_ms = esphome::millis() - t0;
  if (ok != 1) { res_err = 3; return false; }
  return true;
}
inline void task_fn(void *) {
  uint32_t done_seq = 0;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    for (;;) {
      xSemaphoreTake(mtx, portMAX_DELAY);
      const std::string url = req_url;
      const uint32_t seq = req_seq;
      xSemaphoreGive(mtx);
      if (seq == done_seq) break;
      while (res_ready) vTaskDelay(pdMS_TO_TICKS(10));   // poprzedni wynik jeszcze nieodebrany
      const bool ok = fetch_decode(url);
      done_seq = seq;
      res_ok = ok;
      res_seq = seq;
      res_ready = true;
    }
  }
}
inline bool start() {
  if (task != nullptr) return true;
  for (int k = 0; k < 2; k++) {
    pix[k] = (uint16_t *) heap_caps_malloc((size_t) W * H * 2, MALLOC_CAP_SPIRAM);
  }
  jbuf = (uint8_t *) heap_caps_malloc(JMAX, MALLOC_CAP_SPIRAM);
  void *jm = heap_caps_malloc(sizeof(JPEGDEC), MALLOC_CAP_SPIRAM);
  if (!pix[0] || !pix[1] || !jbuf || !jm) { ESP_LOGE("det", "brak pamieci PSRAM na obrazy"); return false; }
  jpeg = new (jm) JPEGDEC();
  mtx = xSemaphoreCreateMutex();
  if (xTaskCreatePinnedToCore(task_fn, "det_img", 10240, nullptr, 2, &task, tskNO_AFFINITY) != pdPASS) {
    ESP_LOGE("det", "nie mozna uruchomic zadania pobierania");
    task = nullptr;
    return false;
  }
  return true;
}
// Nowe żądanie (zastępuje oczekujące); zwraca numer żądania
inline uint32_t request(const std::string &url) {
  if (!start()) return 0;
  xSemaphoreTake(mtx, portMAX_DELAY);
  req_url = url;
  const uint32_t s = ++req_seq;
  xSemaphoreGive(mtx);
  xTaskNotifyGive(task);
  return s;
}
}  // namespace io
#endif

// ---------- podgląd i alert ----------
struct View {
  bool open = false, alert = false;
  Rec rec;
  int idx = 0;                   // bieżący obiekt
  int img = 0;                   // 0 pobieranie, 1 gotowy, 2 błąd
  uint32_t seq = 0;              // numer żądania bieżącego obrazu
  uint32_t gen = 0;              // licznik otwarć (nowe zdarzenie: bez obrazu poprzedniego)
  uint32_t t0 = 0, tmo = 0;      // alert: początek / ostatnia interakcja, limit (0 = bez limitu)
};
inline View V;
inline void (*show_fn)(bool open) = nullptr;                 // pakiet: strona podglądu / powrót
inline void (*render_fn)() = nullptr;                        // pakiet: rysowanie podglądu
inline void (*image_fn)(int buf) = nullptr;                  // pakiet: nowy obraz w buforze 0/1 (det_view.h)

inline std::string url(const Rec &r, int i) { return r.url_base + "/" + std::to_string(i + 1) + ".jpg"; }
inline bool active() { return V.open; }
inline void render() { if (render_fn) render_fn(); }
inline void fetch_() {
  V.img = 0;
#ifdef USE_LC_DETECTION
  if (!V.rec.url_base.empty()) { V.seq = io::request(url(V.rec, V.idx)); if (V.seq) return; }
#endif
  V.img = 2;
}
inline void open(const Rec &r, bool alert, uint32_t tmo) {
  const bool was = V.open;
  V.rec = r; V.alert = alert; V.idx = 0; V.t0 = esphome::millis(); V.tmo = alert ? tmo : 0;
  V.gen++;
  V.open = true;
  ESP_LOGI("det", "%s: %s, %d obiekt(y)", alert ? "alert" : "podglad", r.camera.c_str(), r.count);
  if (!was && show_fn) show_fn(true);
  fetch_();
  render();
}
inline void close() {
  if (!V.open) return;
  V.open = false;
  if (show_fn) show_fn(false);
}
inline void step(int dir) {
  V.t0 = esphome::millis();      // obrót przedłuża alert
  if (V.rec.count <= 1) return;
  V.idx = (V.idx + (dir > 0 ? 1 : -1) + V.rec.count) % V.rec.count;
  fetch_();
  render();
}
// Pętla główna (LegrandControl::loop): odbiór wyniku zadania pobierania
inline void poll() {
#ifdef USE_LC_DETECTION
  if (!io::res_ready) return;
  const bool ok = io::res_ok;
  const uint32_t s = io::res_seq;
  const bool current = V.open && s == V.seq;
  if (current) {
    if (ok) {
      const int f = io::work;
      io::work ^= 1;               // zadanie dekoduje odtąd do drugiego bufora
      if (image_fn) image_fn(f);
      ESP_LOGD("det", "obraz %d/%d: %d B, %d ms", V.idx + 1, V.rec.count, (int) io::res_bytes, (int) io::res_ms);
    } else {
      ESP_LOGW("det", "obraz niedostepny: %s (HTTP %d, blad %d, %d ms)", url(V.rec, V.idx).c_str(), (int) io::res_http,
               (int) io::res_err, (int) io::res_ms);
    }
  }
  io::res_ready = false;
  if (current) { V.img = ok ? 1 : 2; render(); }
#endif
}
// Wejście z nav.yaml: 0 obrót (kroki), 1 OK, 2 powrót, 3 strzałki symulatora (kierunek). true = obsłużone.
inline bool input(int code, int steps) {
  if (!V.open) return false;
  if (code == 0 || code == 3) { if (steps != 0) step(steps); }
  else close();
  return true;
}
inline void tick() {
  if (V.open && V.alert && V.tmo && esphome::millis() - V.t0 > V.tmo) { ESP_LOGI("det", "alert: koniec czasu"); close(); }
}
inline void open_item(int e) {
  const Rec *r = rec_of(e);
  if (r == nullptr || !valid(*r)) return;
  open(*r, false, 0);
}
// Akcja API show_detection (automatyzacja HA); timeout_s 0 = alert_timeout z konfiguracji
inline void show_alert(const std::string &camera, const std::string &time, int count, const std::string &classes,
                       const std::string &labels, const std::string &confs, const std::string &url_base, int timeout_s) {
  Rec r;
  r.camera = camera; r.time = time; r.ts = parse_iso(time); r.count = count > 8 ? 8 : count;
  r.classes = classes; r.labels = labels; r.confs = confs; r.url_base = url_base;
  if (!valid(r)) { ESP_LOGW("det", "alert pominiety: brak obiektow albo url_base"); return; }
  open(r, true, timeout_s > 0 ? (uint32_t) timeout_s * 1000u : timeout_ms);
}

}  // namespace det
