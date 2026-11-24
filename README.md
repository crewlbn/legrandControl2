# legrandControl2 (POC)

Konfiguracja **ESPHome** (z interfejsem graficznym **LVGL**) dla bezdotykowego kontrolera obrotowego opartego na płytce **ESP32-S3-N16R8**, okrągłym wyświetlaczu **360×360 px** (z możliwością wyboru sterownika **2.1" GC9B72** lub **1.8" BOE ST77916**) oraz enkoderze impulsowym z przyciskiem.

Projekt integruje się natywnie z **Home Assistant** (przez API ESPHome) i wykorzystuje architekturę szablonów wielokrotnego użytku (`templates/`), pozwalającą definiować kolejne grupy i encje po jednej linijce w pliku głównym.

---

## 1. Schemat połączeń (Pinout)

> ⚠️ **Ważne:** Piny **GPIO35, GPIO36, GPIO37** są zarezerwowane przez pamięć Octal PSRAM płytki N16R8, a **GPIO19, GPIO20** to linie natywnego USB (`USB_D-` / `USB_D+`). Nie należy ich używać do enkodera ani wyświetlacza.

### Wariant A: Wyświetlacz 2.1" GC9B72 (magistrala 4-SPI)
*Aktywowany przez `display_driver: "display_gc9b72"` w pliku `legrandcontrol2.yaml`.*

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
*Aktywowany przez `display_driver: "boe180"` (lub `"display_st77916"`) w pliku `legrandcontrol2.yaml`.*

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

*Wskazówka sprzętowa: W przypadku tanich modułów enkoderów (np. KY-040) zaleca się wlutowanie dwóch kondensatorów ceramicznych **100 nF** (oznaczenie **`104`**) pomiędzy `CLK–GND` oraz `DT–GND` w celu sprzętowej filtracji drgań styków.*

---

## 2. Struktura plików projektu

```text
LegrandControl2/
├── fonts/
│   └── Montserrat-Medium.ttf       # Czcionka z zestawem polskich znaków (UTF-8)
├── legrandcontrol2/
│   ├── display/
│   │   ├── display_gc9b72.yaml     # Konfiguracja ekranu 2.1" GC9B72 (SPI)
│   │   └── boe180.yaml             # Konfiguracja ekranu 1.8" BOE ST77916 (QSPI)
│   ├── hardware.yaml               # Obsługa enkodera, przycisku i maszyny stanów nawigacji
│   └── ui_base.yaml                # Bazowe ustawienia LVGL (bufor w PSRAM) i czcionki
├── templates/
│   ├── group_card.yaml             # Szablon ekranu grupy (Poziom 0)
│   ├── status_tile.yaml            # Szablon czujnika tylko do odczytu (Poziom 1)
│   ├── action_toggle.yaml          # Szablon przełącznika ON/OFF typu bool (Poziom 1)
│   └── (toggle, dimmer, shutter, garage, climate, sensor, link_status, group_card)
├── legrandcontrol2.yaml            # Główny plik: wybór ekranu oraz lista grup i encji
├── secrets.yaml                    # Dane dostępowe do sieci Wi-Fi
└── README.md                       # Ten plik
```

---

## 3. Konfiguracja i dodawanie własnych encji

Całą konfigurację wykonujesz wyłącznie w pliku **`legrandcontrol2.yaml`**:

1. **Wybór ekranu i liczby grup (`substitutions:`):**
   ```yaml
   substitutions:
     total_groups: "3"
     display_driver: "boe180" # lub "display_gc9b72"
   ```
2. **Definicja grup i encji (`packages:`):**
   Każda grupa zaczyna się od karty `group_card.yaml` (z numerem `grp` od `0` wzwyż i liczbą elementów `count`), a pod nią wypisujesz kolejne encje (`idx` od `0` wzwyż):
    * `templates/status_tile.yaml` – odczyt sensora (np. temperatura, wilgotność). Wymaga `unit`.
    * `templates/action_toggle.yaml` – przełącznik dwustanowy (`light`, `switch`, `input_boolean`).
    * `templates/arc_slider.yaml` – sterowanie płynne 0–100%. Wymaga `mode: "cover"` (`attr: "current_position"`) lub `mode: "light"` (`attr: "brightness"`).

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
Po pierwszym starcie dodaj urządzenie **legrandControl2** w Home Assistant (*Ustawienia → Urządzenia i usługi → ESPHome*), aby zezwolić na dwukierunkową wymianę stanów encji. Kolejne zmiany w YAML możesz wgrywać bezprzewodowo komendą `esphome run legrandcontrol2.yaml`.

---

## 5. Obsługa interfejsu (XMB, styl OLED Stealth)
Jeden ekran: pierścień encji (jeden segment = jedna encja w grupie) oraz, w układzie `dual`, zewnętrzny pierścień grup. U góry pierścienia encji jest mały segment "powrót do grup" (obrót w lewo z pierwszej encji, OK wraca do wyboru grup). Układ i kolory ról: `layout` w pliku głównym, `role` w `group_card.yaml`. Dalej: łuk wartości, łuk wartości (ściemniacz, roleta, termostat) i środek z ikoną, wartością, nazwą oraz opcjonalną pigułką statusu (`GRZEJE`, `OKNO`, `PRZESZKODA`, `OFFLINE`...).
* **Poziom 0 (oś grup):** obrót = zmiana grupy, krótkie kliknięcie = wejście do encji.
* **Poziom 1 (oś encji):** obrót = zmiana encji, krótkie kliknięcie = przełączenie (światło, gniazdko), start/stop bramy albo wejście w edycję (ściemniacz, roleta, termostat). Długie przytrzymanie = powrót do grup.
* **Poziom 2 (edycja):** obrót zmienia wartość (ściemniacz i roleta 1%, termostat 0,5°), wysyłka do HA po 250 ms. Kliknięcie lub długie przytrzymanie zatwierdza.
* Obrót i nawigacja nigdy nie wysyłają komend do HA. Komenda idzie tylko po kliknięciu na poziomie 1 albo po edycji.
* Offline HA: wartości `--`, segmenty amber, pigułka `OFFLINE`.

**Symulator** (`esphome run sdl_sim.yaml`): `LEFT/RIGHT` grupa, `UP/DOWN` encja (w edycji: wartość), `ENTER` OK, `ESC` BACK, `D` odłącz HA, `N` wartość NAN, `A` scenariusz alarmów. Opis encji: `ENRICHED_ENTITIES.md`, raport UX: `docs/ux-oled-stealth.md`.

---
## 6. Rozwiązywanie problemów

* **Odwrotny kierunek obrotu enkodera:** Zamień miejscami numery pinów `pin_a` i `pin_b` w pliku `legrandcontrol2/hardware.yaml`.
* **Odwrócone lub przekłamane kolory ekranu:** Zmień wartości `invert_colors` (`true` / `false`) lub `color_order` (`bgr` / `rgb`) w odpowiednim pliku `legrandcontrol2/display/*.yaml`.
* **Brak polskich znaków (prostokąty):** Upewnij się, że plik `fonts/Montserrat-Medium.ttf` istnieje i zawiera pełny zestaw znaków UTF-8.
