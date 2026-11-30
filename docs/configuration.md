# Konfiguracja urządzenia

Jeden plik na urządzenie: substytucje (nazwy, ekran, pierścień LED), silnik i blok `legrandcontrol:` z grupami. Ten sam format działa lokalnie (`devices/<nazwa>.yaml`, komponent z `components/`) i w ESPHome Device Builder (silnik i komponent z repozytorium, [device-builder.md](device-builder.md)). Wzór z opisem pól: [`devices/example.yaml`](../devices/example.yaml). W repozytorium jest tylko wzór; pozostałe pliki w `devices/` są w `.gitignore`.

## Substytucje
| Pole | Domyślnie | Znaczenie |
|---|---|---|
| `device_name` | – | nazwa w sieci (małe litery i `-`), unikalna; zmiana = nowe urządzenie w HA |
| `friendly_name` | – | nazwa w HA, przedrostek encji urządzenia |
| `display` | `boe180` | `boe180` (1.8" BOE ST77916, QSPI) albo `gc9b72` (2.1" GC9B72, SPI) |
| `layout` | `zoom` | `zoom`; `dual`, `single` = WIP/POC |
| `led_top`, `led_cw`, `led_calib` | `0`, `1`, `0` | pierścień LED: dioda na godzinie 12, kierunek numeracji, kalibracja ([hardware.md](hardware.md)) |
| `platform` | `esp32` | `sim` = symulator (`esphome -s platform sim run devices/<nazwa>.yaml`) |
| `detection` | `none` | `enabled` = grupa `detection` (obrazy z detektora kamer, alert; ok. +170 KB flash) ([detekcja](#detekcja-z-kamer)) |

## `legrandcontrol:`
```yaml
legrandcontrol:
  saver:                                # wygaszacz: temperatury (opcjonalnie)
    temp_in: climate.salon
    temp_in_attribute: current_temperature
    temp_out: sensor.temperatura_zewnetrzna
  groups:                               # kolejność = kolejność na pierścieniu (od góry, zgodnie z ruchem wskazówek)
    - name: OŚWIETLENIE
      icon: mdi:lightbulb-group
      role: light
      items:
        - dimmer: light.stol
          title: STÓŁ
        - toggle: switch.ekspres
          icon: mdi:coffee-maker
```
* Kolejność grup i pozycji = kolejność wpisów; numerów ani liczności się nie podaje. Limity: 16 grup, 12 pozycji w grupie (błąd przy kompilacji).
* Ikony po nazwie `mdi:…` ([lista](https://pictogrammers.com/library/mdi/)); komponent sam dołącza do czcionek tylko użyte ikony.
* Błędy konfiguracji (zły rodzaj encji, nieznana ikona, brak pola) pokazuje walidacja ESPHome z miejscem w pliku.

## Grupy
Pole `type` (domyślnie `group`):

| `type` | Pola | Pozycje |
|---|---|---|
| `group` | `name`, `icon`, `role` (`light`, `cover`, `heat`, `cool`, `energy`, `system`; kolory ról, gdy nie ma koloru akcentu), `items` | pozycje z tabeli niżej |
| `saver` | `name` (WYGASZACZ), `icon` | OK na ekranie grup włącza wygaszacz; po starcie fokus jest na następnej grupie |
| `calendar` | `name`, `icon`, `entities` (lista `calendar.*`), `hours` (168), `max` (12), `relative_hours` (3) | wydarzenia ([features.md](features.md#kalendarz)) |
| `waste` | `name`, `icon`, `today_until` (8), `wake_hour` (18), `items`: `fraction` (`sensor.*`), `title`, `icon`, `color` (`#RRGGBB` albo `empty`) | frakcje ([features.md](features.md#wywóz-śmieci)) |
| `energy` | `name`, `icon`, `grid_import`, `grid_export` (moc w kW), opcjonalnie `pv`, `load`, `pv_today` (kWh dziś), `import_max`, `export_max`, `pv_max`, `load_max`, `surplus_kw` (1.5), `import_warn_kw` (2), `hysteresis_kw` (0.3), `trend_min` (5), `stale_min` (15) | SIEĆ, PRODUKCJA, ZUŻYCIE ([features.md](features.md#energia)) |
| `settings` | `name` (USTAWIENIA), `icon` | łączność HA i Wi-Fi, wygaszacz, kolor akcentu, kolory prognozy, jasność LED |
| `detection` | `name` (DETEKCJA), `icon` (`mdi:cctv`), `recent` (5), `cameras`, `image_token`, `image_ca`, `alert_timeout` (60s), `colors` | ostatnie detekcje i kamery przypięte ([detekcja](#detekcja-z-kamer)) |

Grupy `saver`, `calendar`, `waste`, `energy` i `settings` mogą wystąpić najwyżej raz.

## Pozycje (`items` grupy `group`)
Rodzaj = klucz z encją. Wspólne pola: `title`, `room`, `caption`, `saver_ignore` (`true` = bez alarmu i budzenia na wygaszaczu, np. stale otwarta brama).

| Rodzaj | Encja | Pola | OK |
|---|---|---|---|
| `toggle` | `switch.*`, `light.*`, `input_boolean.*`, `fan.*` | `icon` (wymagana) | przełącz |
| `dimmer` | `light.*` | – | edycja 0-100%; światło bez ściemniania przełącza |
| `shutter` | `cover.*` z pozycją | – | edycja 0-100% |
| `garage` | `cover.*` | `style` (`garage`, `gate`, `door`), `obstacle` (`binary_sensor.*`: pigułka PRZESZKODA) | otwórz / zamknij / zatrzymaj |
| `climate` | `climate.*` | `window` (`binary_sensor.*`: pigułka OKNO) | edycja temperatury zadanej (krok 0,5°, zakres z HA) |
| `sensor` | `sensor.*` | `unit`, `dec` (1), `icon` (`mdi:thermometer`), `warn_below`, `alarm_below` | tylko odczyt |
| `forecast` | `weather.*` | – | trzy pozycje: temperatura i opady 12 h, następne dni |

## Detekcja z kamer
Obrazy wykrytych obiektów z detektora kamer ([kontrakt detektora](detector-contract.md)): grupa DETEKCJA i alert na ekranie. Wymaga `detection: enabled` w substytucjach (bez tego walidacja zgłasza błąd).
```yaml
substitutions:
  detection: enabled
legrandcontrol:
  groups:
    - type: detection
      image_token: !secret detektor_token   # IMAGE_TOKEN detektora (nagłówek Authorization)
      image_ca: detektor-ca.pem             # HTTPS z lokalnym CA: plik PEM obok pliku urządzenia
      recent: 5                             # sensor.detekcja_ostatnia_1..5 (0 = bez slotów)
      cameras:                              # opcjonalnie: kamery przypięte na stałe (po slotach)
        - sensor.detekcja_podjazd
      alert_timeout: 60s                    # 0s = alert zamykany tylko ręcznie
      colors:                               # opcjonalnie: klasa COCO -> kolor pierścienia, pigułki ALERT i LED
        0: "#EF4444"                        # osoba (domyślnie); pojazdy 2, 3, 5, 7: #F59E0B; reszta: akcent
        16: "#10B981"                       # pies
```
* Pozycje: sloty `sensor.detekcja_ostatnia_N` (najnowsze zdarzenia ze wszystkich kamer; pusty slot jest ukryty), potem kamery z `cameras` (zawsze widoczne, bez zdarzenia: BRAK DETEKCJI). Encje tworzy detektor przez MQTT discovery.
* OK na pozycji: podgląd zdarzenia. Obrót przełącza obiekty (osoby pierwsze), OK albo powrót zamyka.
* Alert: akcja `esphome.<device_name>_show_detection` z automatyzacji HA; wszystkie pola są wymagane (`timeout: 0` = `alert_timeout`). Alert przykrywa menu i wygaszacz; obrót przełącza obiekty i przedłuża alert, OK albo powrót zamyka.
* `image_ca` bez HTTPS niepotrzebne; HTTPS bez `image_ca`: certyfikat sprawdzany pakietem publicznych CA ESP-IDF.
* Sieć: kontroler sam łączy się z detektorem; między VLAN-ami potrzebna reguła zapory `kontroler -> detektor:5050/TCP`.

Automatyzacja HA (jedna dla wszystkich kamer; warunki i filtr klas po stronie HA):
```yaml
- alias: Detekcja na ekran kontrolera
  mode: queued
  triggers:
    - trigger: state
      entity_id: sensor.detekcja_ostatnia_1
  conditions:
    - "{{ trigger.from_state is not none and trigger.to_state.attributes.event_id != trigger.from_state.attributes.event_id }}"
    - "{{ trigger.to_state.attributes.camera_key in ['podjazd', 'taras', 'altana'] }}"
    - "{{ trigger.to_state.attributes.classes.split('|') | select('in', ['0', '2']) | list | count > 0 }}"
    - condition: state
      entity_id: input_boolean.uzbroj_zewnatrz
      state: "on"
    - condition: numeric_state
      entity_id: zone.home
      above: 0
  actions:
    - action: esphome.legrandcontrol2_show_detection
      data:
        camera: "{{ trigger.to_state.attributes.camera }}"
        event_time: "{{ trigger.to_state.attributes.time }}"
        count: "{{ trigger.to_state.attributes.count }}"
        classes: "{{ trigger.to_state.attributes.classes }}"
        labels: "{{ trigger.to_state.attributes.labels }}"
        confidences: "{{ trigger.to_state.attributes.confidences }}"
        url_base: "{{ trigger.to_state.attributes.url_base }}"
        timeout: 0
```

## Napisy: nazwa, pomieszczenie, podpis
**Napis nad nazwą** (para z nazwą grupy nad wartością): pomieszczenie; gdy brak albo takie samo jak nazwa: typ urządzenia (ŚWIATŁO, PRZEŁĄCZNIK, ROLETA, BRAMA / GARAŻ / DRZWI, TERMOSTAT, CZUJNIK) albo `caption`; pozycje USTAWIENIA mają kategorię w `caption` (ŁĄCZNOŚĆ, WYGASZACZ, EKRAN, PROGNOZA, PIERŚCIEŃ LED). Podpis pod nazwą jest zawsze: stan słowem (`WŁĄCZONE`, `OTWARTA`), dla czujnika czas od ostatniej zmiany wartości w HA (`TERAZ`, `3 MIN TEMU`, odświeżany co 30 s), dla ustawień znaczenie minimum (`0 = NIGDY`).

**Nazwa i pomieszczenie z HA** (pozycje `toggle`, `dimmer`, `shutter`, `garage`, `climate`, `sensor`): `title` i `room` są opcjonalne. Pominięty `title` = `friendly_name` z HA bez nazwy pomieszczenia na początku lub końcu, wielkimi literami („Sypialnia nad garażem Światło” → `ŚWIATŁO`); do czasu odpowiedzi HA ekran pokazuje nazwę z id encji (`light.stol` → `STOL`). Pominięty `room` = obszar encji (albo jej urządzenia) z HA; `room: "-"` = nie pokazuj. Wartość wpisana w konfiguracji zawsze wygrywa. Pomieszczenie widać pod nazwą grupy w widoku encji i w edycji (nie na ekranie grupy); nie jest pokazywane, gdy jest takie samo jak nazwa. Wszystko liczy HA: dodaj skrypt `docs/ha/legrandcontrol_meta.yaml` do `scripts.yaml` (id `script.legrandcontrol_meta`). Urządzenie woła go raz po połączeniu (przy błędzie ponawia 3 razy co 30 s) i potem co godzinę; wynik i błędy w logu `[meta]`. Gdy wszystkie encje mają `title` i `room`, skrypt nie jest potrzebny.

Encja, której nie ma w HA albo jest niedostępna, pokazuje `--`, a OK jest na niej ignorowane (powód w logu `[enter]`). Długie nazwy są skracane z `...`.


Encja, której nie ma w HA albo jest niedostępna, pokazuje `--`, a OK jest na niej ignorowane (powód w logu `[enter]`). Długie nazwy są skracane z `...`.

## Parametry układu zoom (`legrandcontrol2/layout_zoom.yaml`)

| Parametr | Domyślnie | Znaczenie |
|---|---|---|
| `zoom_anim_ms` | `480` | czas animacji pierścienia (0 = bez animacji) |
| `zoom_anchor` | `1` | 1 = lewa krawędź łuku grupy stoi, łuk rozwija się zgodnie z ruchem wskazówek zegara (pozostałe grupy zjeżdżają w lukę przed nim), 0 = grupa rośnie symetrycznie |
| `zoom_dot_max` | `4` | maks. rozmiar kropki grupy (stopnie) |
| `ring_direct` | `1` | animacja pierścienia nawigacji wysyłana prosto do ekranu (kafelki), bez przerysowania LVGL |
| `ring_nb`, `ring_inv_grp` | `6`, `1` | podział pierścienia przy unieważnianiu w LVGL (gdy `ring_direct: "0"`) |
| `ring_gap` | `4` | przerwa między segmentami w stopniach |
| `enc_counts_per_step` | `1` | impulsy enkodera na jeden krok. Enkoder ma `resolution: 1` w `hardware.yaml` (1 impuls na ząbek); zmień tylko, jeśli log `[enc]` pokazuje więcej niż 1 impuls na ząbek |
| `zoom_perf` | `0` | `1` = log `[zoom]` po każdej animacji: fps, ms na klatkę, czas przerysowania środka przez LVGL |
| `zoom_selftest` | `0` | `1` = 20 s po starcie automatyczny test wydajności (razem z `zoom_perf: "1"`; wyniki w logu `[selftest]`) |
