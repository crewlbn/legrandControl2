# Sprzęt: schemat połączeń

> ⚠️ **Ważne:** Piny **GPIO35, GPIO36, GPIO37** są zarezerwowane przez pamięć Octal PSRAM płytki N16R8, a **GPIO19, GPIO20** to linie natywnego USB (`USB_D-` / `USB_D+`). Nie należy ich używać do enkodera ani wyświetlacza.

### Wariant A: Wyświetlacz 2.1" GC9B72 (magistrala 4-SPI)
*Wybór: `display: gc9b72` w `devices/<nazwa>.yaml` (substytucja).*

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
*Wybór: `display: boe180` w `devices/<nazwa>.yaml` (substytucja) (domyślnie).*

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
Diody stoją co 45° (pionowo, poziomo, po skosach). Kalibracja w `devices/<nazwa>.yaml` (substytucja): `led_calib: "1"` zapala diodę nr 0 na biało i nr 1 na zielono; pozycja białej = `led_top` (0-7 od góry), zielona po prawej stronie białej = `led_cw: "1"`, po lewej = `"0"`. Potem `led_calib: "2"`: góra biała, prawo zielone, dół niebieski oznacza poprawne ustawienia; na koniec `"0"`.
*Wskazówka sprzętowa: W przypadku tanich modułów enkoderów (np. KY-040) zaleca się wlutowanie dwóch kondensatorów ceramicznych **100 nF** (oznaczenie **`104`**) pomiędzy `CLK–GND` oraz `DT–GND` w celu sprzętowej filtracji drgań styków.*

Zachowanie pierścienia LED: [features.md](features.md#pierścień-led).
