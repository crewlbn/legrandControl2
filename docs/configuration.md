# Konfiguracja urządzeń, grup i encji

## Urządzenia (`devices/`)
Każde urządzenie ma własny folder z dwoma plikami. W repozytorium jest tylko wzór `devices/example/`; pozostałe foldery w `devices/` są w `.gitignore` (konfiguracja domu nie trafia do repozytorium).
```text
devices/
  example/            # wzór (w repozytorium), z niego korzysta symulator
    device.yaml       #   nazwa w sieci i w HA, ekran, układ, kalibracja pierścienia LED
    groups.yaml       #   grupy i pozycje
  salon/              # Twoje urządzenie (poza repozytorium)
    device.yaml
    groups.yaml
```
Nowe urządzenie:
1. `cp -r devices/example devices/salon`
2. W `devices/salon/device.yaml` zmień `device_name` (nazwa hosta: małe litery i `-`, unikalna w sieci; zmiana = nowe urządzenie w HA) i `friendly_name` (nazwa w HA, przedrostek encji urządzenia). Opcjonalnie `display` (`boe180` | `gc9b72`), `layout` i kalibrację LED ([hardware.md](hardware.md)).
3. W `devices/salon/groups.yaml` ustaw grupy i encje (niżej).
4. `esphome run devices/salon/device.yaml` ([build.md](build.md)).

`legrandcontrol2/secrets.yaml` (Wi-Fi) jest jeden, wspólny dla wszystkich urządzeń ([build.md](build.md)).

## Grupy i pozycje (`groups.yaml`)
Kolejność wpisów = kolejność na pierścieniu (pierwsza grupa u góry, dalej zgodnie z ruchem wskazówek zegara) i kolejność pozycji w grupie. Numerów, liczby pozycji ani liczby grup nie wpisuje się: urządzenie liczy je przy starcie. Każda pozycja jest wewnątrz `items:` swojej grupy, więc poziom grupy i poziom encji są rozdzielone wcięciem.
```yaml
packages:
  - !include
    file: ../../templates/group.yaml
    vars:
      name: OŚWIETLENIE            # nazwa grupy na ekranie
      icon: "\U000F1253"           # duża ikona ekranu grupy (lista f_icon_l w ui_base.yaml)
      role: light                  # light | cover | heat | cool | energy | system (kolory ról, tylko bez accent.yaml)
      items:
        packages:                  # pozycje grupy, max 12 (słowo packages: jest wymagane przez ESPHome)
          - !include { file: ../../templates/toggle.yaml, vars: { entity: switch.taras, icon: "\U000F1054" } }
          - !include { file: ../../templates/dimmer.yaml, vars: { entity: light.stol, title: STÓŁ } }
```
* Dodanie pozycji: nowa linia w `items:`. Zmiana kolejności: przeniesienie linii (także do innej grupy) albo całego bloku grupy.
* Limity: 16 grup, 12 pozycji w grupie. Przekroczenie: błąd `[xmb]` w logu przy starcie, nadmiarowe pozycje są pomijane.
* Ta sama encja HA w dwóch miejscach: jednej z pozycji dodaj `key: <unikalny_klucz>` (wewnętrzne id liczy się z id encji, np. `light.stol` → `light_stol`).
* Grupy specjalne (zamiast `group.yaml`): `saver_group.yaml` (WYGASZACZ, bez `items`), `calendar.yaml` (KALENDARZ, pozycje = wydarzenia, bez `items`), `waste_group.yaml` (ŚMIECI, `items` = frakcje `waste.yaml`), `energy_group.yaml` (ENERGIA, bez `items`: pozycje SIEĆ, PRODUKCJA, ZUŻYCIE). Opis: [features.md](features.md).
* `saver.yaml` (wygaszacz: encje temperatury) dołącza się raz, poza grupami.
* Ikony: kody Material Design Icons; każdy użyty kod musi być na liście `glyphs` odpowiedniego fontu w `legrandcontrol2/ui_base.yaml` (`f_icon` mała ikona, `f_icon_xl` duża ikona stanu, `f_icon_l` ikona grupy).

## Szablony pozycji
Wspólne pola encji HA: `entity`, opcjonalnie `title`, `room`, `caption`, `key`, `saver_ignore: "1"` (bez alarmu i budzenia na wygaszaczu, np. stale otwarta brama).

| Szablon | Encja HA | Pola | OK na poziomie encji |
|---|---|---|---|
| `toggle.yaml` | `switch.*`, `light.*` | `icon` (w `f_icon_xl`) | przełącz |
| `dimmer.yaml` | `light.*` | – | edycja 0-100%; światło bez ściemniania (wykrywane z `supported_color_modes`) przełącza |
| `shutter.yaml` | `cover.*` z pozycją | – | edycja 0-100% |
| `garage.yaml` | `cover.*` (brama, drzwi) | `style` (`garage`, `gate`, `door`), `obstacle` (binary_sensor przeszkody: pigułka `PRZESZKODA`) | otwórz / zamknij / zatrzymaj |
| `climate.yaml` | `climate.*` | `window` (binary_sensor okna: pigułka `OKNO`) | edycja temperatury zadanej (krok 0,5°, zakres `min_temp`..`max_temp` z HA). Duża wartość i biała kreska = zadana, łuk i podpis `TERAZ` = aktualna |
| `sensor.yaml` | `sensor.*` | `unit`, `dec`, `icon` (w `f_icon`), `warn_lo`, `err_lo` (`"-100000"` = wyłączone) | – (tylko odczyt) |
| `forecast.yaml` | `weather.*` (np. Met.no) | – | trzy kolejne pozycje (tylko odczyt): temperatura i opady 12 h, następne dni |
| `waste.yaml` | `sensor.*` frakcji Waste Collection Schedule | `icon` (w `f_icon`), `color` (0xRRGGBB, `1` = pusty krążek) | „wystawione” (drugie OK cofa) |
| `link_status.yaml` | lokalne API / Wi-Fi | `link: api` lub `wifi`, `title`, `caption` | – (Wi-Fi: siła sygnału, sieć, IP, dBm) |
| `setting.yaml` | lokalna encja `number` | `number` (id), `title`, `caption`, `unit`, `dec`, `icon`, `zero` (opis wartości minimalnej) | edycja, działa bez HA |
| `local_switch.yaml` | lokalna encja `switch` | `switch` (id), `title`, `caption`, `icon`, `on_text`, `off_text` | wybór jednej z 2 opcji, działa bez HA |
| `accent.yaml` | lokalna encja `number` „Kolor akcentu (odcień)” | `title`, `caption` | koło barw (obrót = odcień), zapis OK / BACK |

Grupy:

| Szablon | Pola |
|---|---|
| `group.yaml` | `name`, `icon` (w `f_icon_l`), `role`, `items` |
| `saver_group.yaml` | `name`, `icon` |
| `calendar.yaml` | `name`, `icon`, `entities` (po przecinku), `hours`, `max` (≤ 12), `rel_hours` |
| `waste_group.yaml` | `name`, `icon`, `items`, `today_until` (domyślnie 8), `wake_hour` (domyślnie 18) |
| `energy_group.yaml` | `name`, `icon`, `grid_import`, `grid_export` (moc w kW), opcjonalnie `pv`, `load`, `pv_today` (kWh dziś), `import_max`, `export_max`, `pv_max`, `load_max` (kW na końcu łuku, domyślnie 5 / 5 / 6 / 5), `surplus_kw` (1.5), `import_warn_kw` (2), `hyst_kw` (0.3), `trend_min` (5), `stale_min` (15) |
| `saver.yaml` (nie grupa) | `temp_in_entity`, `temp_in_attribute`, `temp_out_entity` |

## Napisy: nazwa, pomieszczenie, podpis
**Napis nad nazwą** (para z nazwą grupy nad wartością): pomieszczenie; gdy brak albo takie samo jak nazwa: typ urządzenia (ŚWIATŁO, PRZEŁĄCZNIK, ROLETA, BRAMA / GARAŻ / DRZWI, TERMOSTAT, CZUJNIK) albo `caption` z `groups.yaml`; pozycje USTAWIENIA mają kategorię w `caption` (ŁĄCZNOŚĆ, WYGASZACZ, EKRAN, PROGNOZA, PIERŚCIEŃ LED). Podpis pod nazwą jest zawsze: stan słowem (`WŁĄCZONE`, `OTWARTA`), dla czujnika czas od ostatniej zmiany wartości w HA (`TERAZ`, `3 MIN TEMU`, odświeżany co 30 s), dla ustawień znaczenie minimum (`0 = NIGDY`).

**Nazwa i pomieszczenie z HA** (szablony `toggle`, `dimmer`, `shutter`, `garage`, `climate`, `sensor`): `title` i `room` są opcjonalne. Pominięty `title` = `friendly_name` z HA bez nazwy pomieszczenia na początku lub końcu, wielkimi literami („Sypialnia nad garażem Światło” → `ŚWIATŁO`); do czasu odpowiedzi HA ekran pokazuje nazwę z id encji (`light.stol` → `STOL`). Pominięty `room` = obszar encji (albo jej urządzenia) z HA; `room: "-"` = nie pokazuj. Wartość wpisana w `groups.yaml` zawsze wygrywa. Pomieszczenie widać pod nazwą grupy w widoku encji i w edycji (nie na ekranie grupy); nie jest pokazywane, gdy jest takie samo jak nazwa. Wszystko liczy HA: dodaj skrypt `docs/ha/legrandcontrol_meta.yaml` do `scripts.yaml` (id `script.legrandcontrol_meta`). Urządzenie woła go raz po połączeniu (przy błędzie ponawia 3 razy co 30 s) i potem co godzinę; wynik i błędy w logu `[meta]`. Gdy wszystkie encje mają `title` i `room`, skrypt nie jest potrzebny.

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
