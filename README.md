# legrandControl2 (POC)

Konfiguracja **ESPHome** (z interfejsem graficznym **LVGL**) dla bezdotykowego kontrolera obrotowego opartego na płytce **ESP32-S3-N16R8**, okrągłym wyświetlaczu **360×360 px** (z możliwością wyboru sterownika **2.1" GC9B72** lub **1.8" BOE ST77916**) oraz enkoderze impulsowym z przyciskiem.

Projekt integruje się natywnie z **Home Assistant** (przez API ESPHome) i wykorzystuje architekturę szablonów wielokrotnego użytku (`templates/`), pozwalającą definiować kolejne grupy i encje po jednej linijce w pliku głównym.

---

## 1. Schemat połączeń (Pinout)

> ⚠️ **Ważne:** Piny **GPIO35, GPIO36, GPIO37** są zarezerwowane przez pamięć Octal PSRAM płytki N16R8, a **GPIO19, GPIO20** to linie natywnego USB (`USB_D-` / `USB_D+`). Nie należy ich używać do enkodera ani wyświetlacza.

### Wariant A: Wyświetlacz 2.1" GC9B72 (magistrala 4-SPI)
*Aktywowany przez `display: !include legrandcontrol2/display/gc9b72.yaml` w pliku `legrandcontrol2.yaml`.*

| Pin wyświetlacza | Pin ESP32-S3 | Funkcja |
| :--- | :--- | :--- |
| **VCC** | `3V3` | Zasilanie 3.3V |
| **GND** | `GND` | Masa |
| **SCL / SCK** | `GPIO12` | Zegar magistrali SPI (`clk_pin`) |
| **SDA / MOSI** | `GPIO11` | Dane magistrali SPI (`mosi_pin`) |
| **RST** | `GPIO4` | Reset sprzętowy ekranu (`reset_pin`) |
| **DC** | `GPIO5` | Wybór Data / Command (`dc_pin`) |
| **CS** | `GPIO6` | Chip Select (`cs_pin`) |
| **BL / BLK** | `GPIO7` | Podświetlenie PWM (`backlight_pwm`) |
| **TE** | *(niepodłączony)* | Tearing Effect (nieużywany przez LVGL) |

### Wariant B: Wyświetlacz 1.8" BOE ST77916 `TI1LG1` (magistrala Quad SPI / QSPI)
*Aktywowany przez `display: !include legrandcontrol2/display/boe180.yaml` w pliku `legrandcontrol2.yaml` (domyślnie).*

| Pin wyświetlacza | Pin ESP32-S3 | Funkcja |
| :--- | :--- | :--- |
| **VCC** | `3V3` | Zasilanie 3.3V |
| **GND** | `GND` | Masa |
| **SCL** | `GPIO12` | Zegar magistrali QSPI (`clk_pin`) |
| **IO0 (SDA)** | `GPIO15` | Linia danych D0 (`data_pins`) |
| **IO1** | `GPIO16` | Linia danych D1 (`data_pins`) |
| **IO2** | `GPIO17` | Linia danych D2 (`data_pins`) |
| **IO3** | `GPIO18` | Linia danych D3 (`data_pins`) |
| **RST** | `GPIO4` | Reset sprzętowy ekranu (`reset_pin`) |
| **CS** | `GPIO6` | Chip Select (`cs_pin`) |
| **BL** | `GPIO7` | Podświetlenie PWM (`backlight_pwm`) |
| **TE** | *(niepodłączony)* | Tearing Effect (nieużywany przez LVGL) |

### Enkoder obrotowy z przyciskiem (wspólny dla obu wariantów)

| Pin enkodera | Pin ESP32-S3 | Funkcja |
| :--- | :--- | :--- |
| **CLK (A)** | `GPI10` | Kanał A enkodera (`pin_a`) |
| **DT (B)** | `GPI11` | Kanał B enkodera (`pin_b`) |
| **SW** | `GPIO9` | Przycisk enkodera, zwierany do GND |
| **+** | `3V3` | Zasilanie (dla modułów z rezystorami pull-up) |
| **GND** | `GND` | Masa |

### Pierścień LED pod enkoderem (8 x WS2812B)
| Pin pierścienia | Pin ESP32-S3 | Funkcja |
| :--- | :--- | :--- |
| **DIN** | `GPIO13` | Dane (`esp32_rmt_led_strip`, `legrandcontrol2/led_ring.yaml`) |
| **VCC** | `VIN` | Zasilanie |
| **GND** | `GND` | Masa |
Diody stoją co 45° (pionowo, poziomo, po skosach). Kalibracja w `legrandcontrol2.yaml`: `led_calib: "1"` zapala diodę nr 0 na biało i nr 1 na zielono; pozycja białej = `led_top` (0-7 od góry), zielona po prawej stronie białej = `led_cw: "1"`, po lewej = `"0"`. Potem `led_calib: "2"`: góra biała, prawo zielone, dół niebieski oznacza poprawne ustawienia; na koniec `"0"`. Ustawione: `led_top: "2"`, `led_cw: "1"`. **Działanie** (ten sam język co pierścienie na ekranie, kąty od góry zgodnie z ruchem wskazówek zegara):
* tło: wszystkie diody zawsze słabo w kolorze akcentu (w nocy widać pokrętło); wygaszacz ciemniej, zgaszony ekran jeszcze ciemniej, ale nigdy całkiem;
* fokus: jasny punkt pod segmentem z fokusem na ekranie (między diodami dzielony proporcjonalnie, płynny przy obrocie); pozycja „powrót do grup” szara;
* encja włączona / otwarta: cały pierścień jaśniej, w ruchu trochę jaśniej; wybór z 2 opcji: połowa pierścienia;
* edycja: wartość jako wypełnienie 7 diod (lewy dół → góra → prawy dół, jak łuk 270°), termostat: wypełnienie = temperatura aktualna, biała dioda = zadana; kolor akcentu: cały pierścień w wybranym odcieniu;
* alarmy: dioda pod segmentem z alarmem oddycha cały czas (UWAGA amber co 3 s, AWARIA crimson co 1,6 s); na wygaszaczu oddycha cały pierścień (jak pierścień alarmu wygaszacza), także przy zgaszonym ekranie.
Jasność pracy: pozycja JASNOŚĆ LED w grupie USTAWIENIA i encja HA `Jasność pierścienia LED` (domyślnie 70%).
*Wskazówka sprzętowa: W przypadku tanich modułów enkoderów (np. KY-040) zaleca się wlutowanie dwóch kondensatorów ceramicznych **100 nF** (oznaczenie **`104`**) pomiędzy `CLK–GND` oraz `DT–GND` w celu sprzętowej filtracji drgań styków.*

---

## 2. Struktura plików projektu
```text
LegrandControl2/
├── fonts/                          # Nunito (tekst, cyfry tabelaryczne), Material Design Icons (ikony)
├── legrandcontrol2/
│   ├── ui_hooks.h                  # MAX_ITEMS (12 pozycji w grupie) i haki dla pakietów (wygaszacz, kolor akcentu)
│   ├── accent.h                    # Paleta koloru akcentu
│   ├── calendar.h                  # Kalendarz: parsowanie wydarzeń, czas względny i bezwzględny
│   ├── forecast.h                  # Prognoza: dane, ikony i nazwy warunków, podsumowania opadów i trendu
│   ├── display/
│   │   ├── boe180.yaml             # Ekran 1.8" BOE ST77916 (QSPI)
│   │   ├── gc9b72.yaml             # Ekran 2.1" GC9B72 (SPI)
│   │   └── sdl_sim.yaml            # Okno symulatora SDL (macOS)
│   ├── base.yaml                   # Wspólna konfiguracja urządzenia (ESP32, Wi-Fi, API, OTA, pakiety UI)
│   ├── hardware.yaml               # Enkoder, przycisk, status Wi-Fi/API (ESP32)
│   ├── hardware_sdl.yaml           # Klawiatura symulatora
│   ├── meta.yaml                   # Nazwy i pomieszczenia encji z HA (skrypt docs/ha/legrandcontrol_meta.yaml)
│   ├── nav.yaml                    # Stan encji, nawigacja, render ekranu, test wydajności
│   ├── ring.h                      # Pierścień układu zoom (własne rysowanie + animacja)
│   ├── theme.yaml                  # Kolory (OLED Stealth) i kolory ról grup
│   ├── grid.yaml                   # Siatka pionowa sceny centralnej (rzędy, szerokości, wygaszacz)
│   ├── layout_zoom.yaml            # Geometria i parametry układu zoom (domyślny)
│   ├── layout_dual.yaml            # WIP/POC: dwa pierścienie
│   ├── layout_single.yaml          # WIP/POC: jeden pierścień + pager
│   ├── ui_base.yaml                # Czcionki
│   └── ui_xmb.yaml                 # Widżety LVGL ekranu głównego (wygaszacz: templates/saver.yaml)
├── entities/dom.yaml               # Grupy i encje HA (wspólne dla urządzeń i symulatora)
├── templates/                      # Szablony encji (patrz rozdział 3)
├── docs/ux-oled-stealth.md         # Uzasadnienie UX i geometria
├── docs/ha/legrandcontrol_meta.yaml # Skrypt HA: nazwy i pomieszczenia encji
├── ENRICHED_ENTITIES.md            # Audyt encji HA (w tym wymyślone do weryfikacji)
├── legrandcontrol2.yaml            # Urządzenie nr 1: nazwa, układ, wybór listy encji
├── sdl_sim.yaml                    # Symulator macOS z mockami encji
├── secrets.yaml                    # Dane dostępowe do sieci Wi-Fi
└── README.md                       # Ten plik
```
---
## 3. Konfiguracja i dodawanie własnych encji
1. **Urządzenie** (`legrandcontrol2.yaml`): każde urządzenie w domu ma własny plik z unikalnym `device_name` (nazwa hosta, małe litery i `-`) i `friendly_name` (nazwa w HA, przedrostek encji urządzenia). Kolejne urządzenie: skopiuj plik, np. `legrandcontrol2-salon.yaml`, zmień obie nazwy i ewentualnie listę encji.
   ```yaml
   substitutions:
     device_name: legrandcontrol2-salon
     friendly_name: Legrand Salon
     layout: zoom                 # zoom | dual, single (WIP/POC)
   packages:
     base: !include legrandcontrol2/base.yaml
     entities: !include entities/dom.yaml   # albo własna lista, np. entities/salon.yaml
   ```
   Wybór ekranu (BOE / GC9B72) jest w `legrandcontrol2/base.yaml`.
2. **Grupy i encje** (`entities/dom.yaml`): `total_groups` (max 16), a dla każdej grupy `templates/group_card.yaml` z `grp` (od `0`), `name`, `count` (liczba pozycji, max 12), `icon` (kod MDI dużej ikony ekranu grupy; musi być na liście fontu `f_icon_l` w `ui_base.yaml`) i `role` (`light`, `cover`, `heat`, `cool`, `energy`, `system`; kolory ról w `theme.yaml`, używane tylko bez `accent.yaml`). Kolejność grup na pierścieniu = numer `grp`; pierwsza grupa to WYGASZACZ (`templates/saver_group.yaml`), ostatnia USTAWIENIA.
3. **Encje** (`grp`, `idx` od `0`, `title`; encje HA: `title` i `room` opcjonalne, patrz niżej):

| Szablon | Encja HA | Dodatkowe zmienne | OK na poziomie encji |
|---|---|---|---|
| `toggle.yaml` | `switch.*`, `light.*` | `entity`, `icon` (musi być na liście fontu `f_icon_xl` w `ui_base.yaml`) | przełącz |
| `dimmer.yaml` | `light.*` | `entity` | edycja 0-100%; światło bez ściemniania (wykrywane z `supported_color_modes`) przełącza |
| `shutter.yaml` | `cover.*` z pozycją | `entity` | edycja 0-100% |
| `garage.yaml` | `cover.*` (brama, drzwi) | `entity`, `style` (`garage`, `gate`, `door`) | otwórz / zamknij / zatrzymaj |
| `climate.yaml` | `climate.*` | `entity` | edycja temp. docelowej (krok 0,5°, zakres `min_temp`..`max_temp` z HA). Duża wartość i biała kreska = temperatura docelowa, łuk i podpis `TERAZ` = aktualna |
| `sensor.yaml` | `sensor.*` | `entity`, `unit`, `dec`, `icon`, `warn_lo`, `err_lo` | brak (tylko odczyt) |
| `link_status.yaml` | lokalne API / Wi-Fi | `link: api` lub `wifi` | brak (tylko odczyt). Wi-Fi: ikona siły sygnału, nazwa sieci, adres IP i dBm |
| `calendar.yaml` | `calendar.*` (jeden lub kilka, po przecinku) | zamiast `group_card`: `grp`, `name`, `icon`, `entities`, `hours`, `max` (≤ 12), `rel_hours` | szczegóły wydarzenia (godziny, miejsce, opis); OK / BACK / obrót = powrót |
| `setting.yaml` | lokalna encja `number` (np. czasy wygaszacza) | `number` (id encji), `unit`, `dec`, `icon`, `zero` (opis wartości minimalnej) | edycja wartości, działa bez HA |
| `local_switch.yaml` | lokalna encja `switch` (np. `fc_thermal_sw`) | `grp`, `idx`, `title`, `switch`, `icon`, `on_text`, `off_text` | wybór jednej z 2 opcji (pierścień z 2 odcinków: prawy = `off_text`, lewy = `on_text`, wybrany w kolorze akcentu), działa bez HA |
| `accent.yaml` | lokalna encja `select` „Kolor akcentu” | `grp`, `idx`, `title` | wybór koloru (obrót = podgląd na okręgu), zapis OK / BACK |
| `waste_group.yaml` | grupa ŚMIECI (zamiast `group_card`) | `grp`, `name`, `icon`, `count`, `today_until` (domyślnie 8), `wake_hour` (domyślnie 18) | – |
| `waste.yaml` | `sensor.*` frakcji z Waste Collection Schedule (HACS) | `grp`, `idx`, `title`, `entity`, `icon` (w `f_icon`), `color` (0xRRGGBB, `1` = pusty krążek) | „wystawione” (OK, drugie OK cofa) |
| `saver_group.yaml` | grupa-akcja WYGASZACZ (zamiast `group_card`, zwykle `grp: "0"`) | `grp`, `name`, `icon` (w `f_icon_l`) | OK na ekranie grup włącza wygaszacz od razu; po starcie fokus jest na następnej grupie |
| `saver_ignore.yaml` | dodatek do encji (ten sam `grp`/`idx`) | – | encja nie daje alarmu na wygaszaczu (np. stale otwarta brama) |
| `saver.yaml` | wygaszacz (raz na urządzenie, bez `grp`) | `temp_in_entity`, `temp_in_attribute`, `temp_out_entity` | – |
| `forecast.yaml` | `weather.*` (np. Met.no) | `grp`, `idx_h`, `idx_p`, `idx_d`, `entity` | trzy pozycje (tylko odczyt): temperatura i opady 12 h, następne dni |
| `flag.yaml` | `binary_sensor.*` (dodatek do encji o tym samym `grp`/`idx`) | `entity`, `level` (1 amber, 2 crimson) | okno przy termostacie (`OKNO`), przeszkoda przy bramie (`PRZESZKODA`) |

**Napis nad nazwą** (para z nazwą grupy nad wartością): pomieszczenie; gdy brak albo takie samo jak nazwa: typ urządzenia (ŚWIATŁO, PRZEŁĄCZNIK, ROLETA, BRAMA / GARAŻ / DRZWI, TERMOSTAT, CZUJNIK) albo `caption` z `dom.yaml`; pozycje USTAWIENIA mają kategorię w `caption` (ŁĄCZNOŚĆ, WYGASZACZ, EKRAN, PROGNOZA, PIERŚCIEŃ LED). Podpis pod nazwą jest zawsze: stan słowem (`WŁĄCZONE`, `OTWARTA`), dla czujnika czas od ostatniej zmiany wartości w HA (`TERAZ`, `3 MIN TEMU`, odświeżany co 30 s), dla ustawień znaczenie minimum (`0 = NIGDY`).
**Nazwa i pomieszczenie z HA** (szablony `toggle`, `dimmer`, `shutter`, `garage`, `climate`, `sensor`): `title` i `room` są opcjonalne. Pominięty `title` = `friendly_name` z HA bez nazwy pomieszczenia na początku lub końcu, wielkimi literami („Sypialnia nad garażem Światło” → `ŚWIATŁO`); do czasu odpowiedzi HA ekran pokazuje nazwę z id encji (`light.stol` → `STOL`). Pominięty `room` = obszar encji (albo jej urządzenia) z HA; `room: "-"` = nie pokazuj. Wartość wpisana w `dom.yaml` zawsze wygrywa. Pomieszczenie widać pod nazwą grupy w widoku encji i w edycji (nie na ekranie grupy); nie jest pokazywane, gdy jest takie samo jak nazwa. Wszystko liczy HA: dodaj skrypt `docs/ha/legrandcontrol_meta.yaml` do `scripts.yaml` (id `script.legrandcontrol_meta`). Urządzenie woła go raz po połączeniu (przy błędzie ponawia 3 razy co 30 s) i potem co godzinę; wynik i błędy w logu `[meta]`. Gdy wszystkie encje mają `title` i `room`, skrypt nie jest potrzebny.
**Wywóz śmieci** (`templates/waste_group.yaml` + `templates/waste.yaml`, grupa ŚMIECI): każda frakcja to pozycja z datą z sensora integracji Waste Collection Schedule (stan `on Wed, 09.12.2026` albo data ISO). Ekran frakcji: data względna w środku (`DZIŚ`, `JUTRO`, `POJUTRZE`, dzień tygodnia do 6 dni, `ZA 10 DNI`), nazwa, pod nią data (`PT 11.12`). Przypomnienia: `POJUTRZE` i `JUTRO` przez cały dzień, `DZIŚ` do `today_until` (odbiór rano); kilka frakcji tego samego dnia razem (`JUTRO: PAPIER · SZKŁO`, dłuższa lista `ZMIESZANE +2`). Pokazują je wygaszacz (linia informacji w kolorze akcentu, po alarmach, przed wydarzeniami) i status grupy: dzień i kolorowe kropki frakcji (`JUTRO ○ ●`; bez przypomnienia najbliższy wywóz). Kolory (`color` w `waste.yaml`): bio i zielone brąz, metale i tworzywa żółty, szkło zielony, papier niebieski, zmieszane pusty krążek (`1`), pozostałe szare; ta sama kropka stoi przed nazwą na ekranie frakcji. Dzień przed wywozem od `wake_hour` przypomnienie raz budzi ekran i otwiera frakcję. OK na frakcji z przypomnieniem (pigułka `PRZYPOMNIENIE`) = `WYSTAWIONE` dla wszystkich frakcji tego dnia (pamiętane po restarcie), drugie OK cofa.
**Kalendarz** (`templates/calendar.yaml`) to cała grupa: urządzenie co 5 minut wywołuje `calendar.get_events` (zakres `hours` od teraz) i składa wydarzenia ze wszystkich podanych kalendarzy w jedną listę po czasie. Każde wydarzenie to jedna pozycja w grupie (liczba pozycji zmienia się sama, max 12). Ekran wydarzenia: dzień u góry (`DZIŚ` w kolorze akcentu, `JUTRO`, `PN 16.03`), pod nim czas: względny dla najbliższych (`ZA 25 MIN`, do `rel_hours` godzin), dalej godzina (`15:40`), trwające `DO 10:10` z pigułką `TERAZ`, całodniowe `CAŁY DZIEŃ`; niżej tytuł (skrócony). OK = szczegóły: dzień i godziny w napisie nad (akcent), w ramce pełny tytuł, miejsce i opis (4 linie na stronę); obrót przewija strony; wejście sygnalizują jaśniejszy segment pierścienia, przygaszona nazwa grupy i pigułka w akcencie (`SZCZEGÓŁY` albo strona `1 / 3`), jak przy edycji; OK lub BACK zamyka. Brak wydarzeń: `BRAK WYDARZEŃ`. Emoji i znaki spoza czcionek są pomijane. Czas z HA (`time: homeassistant`, Europe/Warsaw). Wymaga zgody na akcje HA (rozdział 4); błąd widać w logu `[cal]`. Obecnie jedna grupa kalendarza na urządzenie.

**Prognoza** (`templates/forecast.yaml`, styl tarczy zegarka): co 30 minut `weather.get_forecasts` (godzinowa i dzienna; HA przycina odpowiedź do 13 godzin i 6 dni). Trzy pozycje, tylko odczyt; środek ekranu jak w innych encjach (ikona, duża wartość, nazwa, podpis), wokół węzły na okręgu i pierścień prognozy (łuk temperatur w kolorze akcentu, cieplej = jaśniej, albo słupki opadów):
* **TEMPERATURA:** 12 kolejnych godzin na pozycjach tarczy zegara (węzeł bieżącej godziny w pigułce), środek: teraz, warunki, `MAX · MIN` dnia.
* **OPADY:** 12 godzin, opad w mm przy godzinach z deszczem i słupki na pierścieniu, środek: suma 12 h, `DESZCZ` / `PADA` / `BEZ OPADÓW` i `OD 14:00` / `DO 16:00`.
* **NASTĘPNE DNI:** dziś (u góry, w pigułce) i 5 kolejnych dni co 60 stopni, środek: dziś max, warunki, min.
Kolory łuku temperatur: kolor akcentu (cieplej = jaśniej) albo skala ciepło-zimno (błękit, szary, koral); przełącznik „Prognoza: kolory ciepło-zimno” w HA i pozycja KOLORY PROGNOZY w grupie USTAWIENIA. Ekran grupy i wygaszacz (gdy nie ma alarmu ani wydarzenia) pokazują nadchodzące opady.

**Kolor akcentu** (`templates/accent.yaml`, pozycja KOLOR AKCENTU w grupie USTAWIENIA i encja `number` „Kolor akcentu (odcień)” w HA, suwak 0-355°): dowolny odcień przy stałym nasyceniu i jasności. Na ekranie pierścień to koło barw (0° = czerwień u góry) ze znacznikiem wybranego odcienia, w środku nazwa najbliższej barwy w tym kolorze i `ODCIEŃ 200°`. OK = edycja, obrót zmienia odcień co 5° (w kółko), UI przyjmuje kolor po chwili bez obrotu, OK / BACK kończy. Zmienia akcent całego UI (pierścienie, fokus, wartości, „DZIŚ”, ikony grup). Odcienie ok. 0-60° (czerwień, pomarańcz, żółć) mylą się z kolorami alarmów. Wybór jest zapamiętywany po restarcie.

**Wygaszacz** (`templates/saver.yaml`, w `entities/dom.yaml`): po `Wygaszacz po` minutach bez obrotu i naciśnięcia (nie w trybie edycji) pokazuje dzień tygodnia i datę, dużą godzinę, temperaturę w domu (`temp_in_entity` + `temp_in_attribute`) i na zewnątrz (`temp_out_entity`) oraz jedną linię: alarm (z pierścieniem w kolorze alarmu) albo najbliższe wydarzenie z kalendarza. Podświetlenie przyciemnia się do `Jasność wygaszacza`, a po `Wyłącz ekran po` minutach gaśnie (0 = nigdy). Pierwszy obrót lub naciśnięcie tylko budzi ekran: powrót do encji z alarmem, bez alarmu do ekranu grup. Nowy alarm, awaria lub ostrzeżenie (np. przeszkoda w bramie, otwarte okno, otwarta brama), budzi ekran sam; encje z `saver_ignore` i brak połączenia z HA nie budzą. Trzy ustawienia to encje `number` w HA (Konfiguracja urządzenia) i pozycje w grupie USTAWIENIA. Treść przesuwa się co minutę o 1-2 px (bez powidoków).

**Encje urządzenia w HA** (Ustawienia → Urządzenia → urządzenie → Konfiguracja): `Display Backlight` (podświetlenie), `Wygaszacz po`, `Jasność wygaszacza`, `Wyłącz ekran po`, `Kolor akcentu (odcień)`, `Jasność pierścienia LED` (number, domyślnie 70%), `Prognoza: kolory ciepło-zimno` (switch). Diagnostyka: `Wi-Fi sygnał`, `Wi-Fi sieć`, `Wi-Fi adres IP`. Te same ustawienia są w grupie USTAWIENIA na ekranie (działają też bez HA) i przetrwają restart.

**Alarmy** są rozpoznawalne bez koloru: pigułka ma znak przed napisem (trójkąt = UWAGA / OKNO / OFFLINE, ośmiokąt = AWARIA / PRZESZKODA), tak samo linia alarmu na wygaszaczu, a segment grupy lub encji z alarmem na pierścieniu nawigacji jest nacięty (odcinki 5°, między nimi ten sam kolor w połowie jasności; kropka grupy jest grubsza). Kolor (amber / crimson) tylko to wzmacnia, więc kolor akcentu może być dowolny.
**Wskaźniki poza ekranem** (przygotowanie pod pierścień LED pod enkoderem): po każdym odświeżeniu ekranu `ui_render` wypełnia `ui_state` (`legrandcontrol2/ui_hooks.h`: poziom, grupa i pozycja, rodzaj i stan encji, wartość 0-100, kolor akcentu, najgorszy alarm i alarm każdej grupy, łączność, wygaszacz) i woła `ui_state_fn`, jeśli pakiet go ustawił.
Encja, której nie ma w HA albo jest niedostępna, pokazuje `--`, a OK jest na niej ignorowane (powód w logu `[enter]`). Długie nazwy są skracane z `...`.

4. **Parametry układu zoom** (`legrandcontrol2/layout_zoom.yaml`):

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

---
## 4. Kompilacja i wgrywanie

### Krok 1: Dane sieciowe (`secrets.yaml`)
Upewnij się, że plik `secrets.yaml` zawiera dane Twojej sieci Wi-Fi 2.4 GHz:
```yaml
wifi_ssid: "Twoja_Nazwa_WiFi"
wifi_password: "Twoje_Haslo_WiFi"
```

### Krok 2: Pierwsze wgranie przez USB (macOS / Linux)
Sprawdź port podłączonej płytki (`ls /dev/cu.*`) i uruchom kompilację:
```bash
esphome run legrandcontrol2.yaml --device /dev/cu.usbmodemXXXX
```
*(Jeśli płytka nie reaguje na automatyczny reset, przytrzymaj **BOOT**, kliknij krótko **RESET** i puść **BOOT**).*

### Krok 3: Integracja z Home Assistant i aktualizacje OTA
Po pierwszym starcie dodaj urządzenie w Home Assistant (*Ustawienia → Urządzenia i usługi → ESPHome*).
**Wymagane:** w opcjach urządzenia w integracji ESPHome (*Konfiguruj*) włącz **„Zezwalaj urządzeniu na wykonywanie akcji Home Assistant”**. Bez tego ekran pokazuje stany encji, ale przełączanie, edycja i bramy nie działają (HA odrzuca akcje). Trzeba to zrobić dla każdego urządzenia osobno. Kolejne zmiany w YAML możesz wgrywać bezprzewodowo komendą `esphome run legrandcontrol2.yaml` (dla innych urządzeń: ich plik).

---

## 5. Obsługa interfejsu (XMB, styl OLED Stealth, układ zoom)
Jeden ekran. Na krawędzi cienki pierścień nawigacji (segmenty z ostrymi końcami), w środku pierścień treści (pełny okrąg), a w centrum ikona, wartość lub duża ikona stanu, nazwa, mały podpis i opcjonalna pigułka (`GRZEJE`, `OKNO`, `PRZESZKODA`, `OFFLINE`, `EDYCJA`...).
* **Pierścień treści = czy encją da się sterować.** Encje tylko do odczytu (czujniki, status połączenia, kalendarz) nie mają okręgu. Wyjątek: prognoza ma własny pierścień z odcinków (łuk temperatur, słupki opadów), wyraźnie inny niż ciągły okrąg sterowania.
  * Wartość (ściemniacz, roleta, termostat): górne 270° to skala z wypełnieniem, dolne 90° jest przyciemnione (poza skalą). Termostat: duża wartość = temperatura zadana, podpis `TERAZ 21.4°`, łuk = temperatura aktualna, biała kreska = zadana (w edycji przesuwa się kreska).
  * Stan on/off (przełącznik, światło bez ściemniania, brama): cały okrąg zapalony = włączone / otwarte, zgaszony = wyłączone / zamknięte, przygaszony = brama w ruchu lub zatrzymana. Zamiast napisu duża ikona stanu, pod nazwą mały podpis (`WŁ.`, `ZAMKNIĘTA`...).
* **Poziom 0 (grupy):** pierścień dzieli się na równe segmenty grup, jasny = bieżąca grupa. Środek: ikona grupy nad środkiem, nazwa grupy na środku (jak wartość encji) i status pod nią (`WŁĄCZONE: 2 / 4`, `OTWARTE: 1 / 3`, `WSZYSTKIE ZAMKNIĘTE`, temperatura termostatu i cel, wartość pierwszego czujnika i nadchodzące opady, `DZIŚ: 3 · 14:30` dla kalendarza, `POŁĄCZONO`). Pigułka: `AWARIA`, `UWAGA`, `OFFLINE` albo `GRZEJE`. Obrót zmienia grupę, kliknięcie wchodzi do grupy.
* **Wejście do grupy:** segment grupy płynnie rośnie na prawie cały obwód i dzieli się na encje, pozostałe grupy zmniejszają się do kropek w luce. Kropki mają kolor alertu swojej grupy (amber / crimson).
* **Poziom 1 (encje):** obrót zmienia encję. Luka z kropkami to ostatnia pozycja cyklu: "powrót do grup" (środek pokazuje `GRUPY`, kliknięcie wraca). Kliknięcie na encji: przełączenie (światło, gniazdko), otwórz/zamknij/zatrzymaj (brama) albo edycja (ściemniacz, roleta, termostat). Długie przytrzymanie = powrót do grup.
* **Poziom 2 (edycja):** grubszy, jaśniejszy łuk wartości i pigułka `EDYCJA`. Obrót zmienia wartość (1% lub 0,5°; ustawienia: o krok, kolor akcentu: kolejny kolor z podglądem), wysyłka do HA 250 ms po zatrzymaniu pokrętła. Kliknięcie lub długie przytrzymanie zatwierdza. W kalendarzu poziom 2 to szczegóły wydarzenia (obrót przewija strony).
* Obrót i nawigacja nigdy nie wysyłają komend do HA.
* Offline HA: wartości `--`, segmenty i kropki amber, pigułka `OFFLINE`, OK ignorowane (poza ustawieniami lokalnymi).
* Brak aktywności: wygaszacz (rozdział 3); pierwszy obrót lub naciśnięcie tylko budzi ekran.

**Układy `dual` i `single` (WIP/POC):** zostają do porównań, nie są rozwijane ani testowane na sprzęcie. `dual` = osobny zewnętrzny pierścień grup, `single` = jeden pierścień encji i pager grup (max 8 grup). Oba używają widżetów `lv_arc`, więc nie mają optymalizacji z `ring.h`.

**Symulator** (`esphome run sdl_sim.yaml`): `LEFT/RIGHT` grupa, `UP/DOWN` encja (w edycji: wartość), `ENTER` OK, `ESC` BACK, `D` odłącz HA, `N` wartość NAN, `A` scenariusz alarmów. Wydajność w symulatorze nie odpowiada ESP32.

---
## 6. Rozwiązywanie problemów

* **Odwrotny kierunek obrotu enkodera:** Zamień miejscami numery pinów `pin_a` i `pin_b` w pliku `legrandcontrol2/hardware.yaml`.
* **Odwrócone lub przekłamane kolory ekranu:** Zmień wartości `invert_colors` (`true` / `false`) lub `color_order` (`bgr` / `rgb`) w odpowiednim pliku `legrandcontrol2/display/*.yaml`.
* **Brak polskich znaków lub ikon (prostokąty):** znak musi być na liście `glyphs` w `legrandcontrol2/ui_base.yaml` (ikony MDI: kod `\U000Fxxxx`).
* **Enkoder przeskakuje o kilka pozycji na jeden ząbek:** log `[enc]` pokazuje impulsy na zdarzenie. Suma na jeden ząbek powinna wynosić 1; jeśli nie, zmień `resolution` w `hardware.yaml` (1, 2 lub 4) albo `enc_counts_per_step`.
* **OK nie wchodzi w encję:** sprawdź log `[enter]`. Typowe powody: brak połączenia z HA, encja nie istnieje w HA (brak wartości) albo encja jest tylko do odczytu.
* **Stany są widoczne, ale OK nic nie zmienia w HA:** w logu urządzenia po OK jest linia `[ha] wysylam <akcja> -> <encja>`.
  * Jest i nie ma ostrzeżenia `[api] ... dropped`: urządzenie wysłało akcję, a HA ją odrzucił. Włącz „Zezwalaj urządzeniu na wykonywanie akcji Home Assistant” (rozdział 4, krok 3) i sprawdź log HA (*Ustawienia → System → Dzienniki*, wpis z `esphome`).
  * Jest `dropped; client has not subscribed to actions`: HA nie przyjmuje akcji z tego urządzenia (ta sama opcja) albo połączenie dopiero się zestawia.
  * Nie ma linii `[ha]`: problem po stronie ekranu (zgłoś log `[enter]`).
* **Kalendarz pokazuje `BRAK WYDARZEŃ` albo prognoza `WCZYTYWANIE`:** log `[cal]` (`calendar.family: N wydarzen`) i `[fc]` (`prognoza godzinowa: 13 punktow`). Błąd akcji = brak zgody na akcje HA albo zła encja.
* **Animacja szarpie lub widać rozdarcie obrazu:** włącz `zoom_perf: "1"` (log `[zoom]`). Wartości odniesienia są w `docs/ux-oled-stealth.md`. Duże znaczenie mają `data_rate` ekranu (80 MHz dla BOE), `buffer_size` LVGL (25%) i `ring_direct: "1"`. Rozdarcie przy długich klatkach to brak synchronizacji z ekranem (linia TE niepodłączona); im krótsza klatka, tym mniej widoczne.
