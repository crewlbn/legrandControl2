# legrandControl2 (POC)

Konfiguracja ESPHome (z interfejsem graficznym LVGL) dla kontrolera obrotowego opartego na układzie **ESP32-S3-N16R8**, okrągłym wyświetlaczu **2.1" GC9B72 (360×360 px)** oraz enkoderze impulsowym z przyciskiem.

Projekt bazuje na architekturze repozytorium [KrX3D/WaveShare-Knob-Esp32S3](https://github.com), zaadaptowanej pod zewnętrzny sterownik ekranu GC9B72 oraz nawigację bezdotykową (obsługiwaną wyłącznie pokrętłem i przyciskiem).

---

## 1. Schemat połączeń (Pinout)

### Wyświetlacz 2.1" GC9B72 (magistrala 4-SPI)

| Pin wyświetlacza | Pin ESP32-S3 | Funkcja |
| :--- | :--- | :--- |
| **VCC** | `3V3` | Zasilanie 3.3V |
| **GND** | `GND` | Masa |
| **SCL / SCK** | `GPIO12` | Zegar magistrali SPI (`PIN_SCL`) |
| **SDA / MOSI** | `GPIO11` | Dane magistrali SPI (`PIN_SDA`) |
| **RST** | `GPIO4` | Reset sprzętowy ekranu (`PIN_RST`) |
| **DC** | `GPIO5` | Wybór Data / Command (`PIN_DC`) |
| **CS** | `GPIO6` | Chip Select (`PIN_CS`) |
| **BL / BLK** | `GPIO7` | Podświetlenie PWM (`PIN_BL`) |
| **TE** | `GPIO8` | Tearing Effect (obecnie nieużywany przez LVGL) |

### Enkoder obrotowy z przyciskiem

| Pin enkodera | Pin ESP32-S3 | Funkcja |
| :--- | :--- | :--- |
| **CLK (A)** | `GPIO19` | Kanał A enkodera (`PIN_ENC_CLK`) |
| **DT (B)** | `GPIO20` | Kanał B enkodera (`PIN_ENC_DT`) |
| **SW** | `GPIO21` | Przycisk enkodera, zwierany do GND (`PIN_ENC_SW`) |
| **+** | `3V3` | Zasilanie (jeśli moduł posiada rezystory podciągające) |
| **GND** | `GND` | Masa |

---

## 2. Struktura plików projektu

Aby kompilacja przebiegła poprawnie, zachowaj następującą strukturę katalogów:

```text
legrandcontrol2_poc/
├── components/
│   └── rotary_encoder_custom/   # Skopiowany z repozytorium bazowego
├── legrandcontrol2/
│   ├── hardware.yaml            # Konfiguracja SPI, ekranu GC9B72, podświetlenia i enkodera
│   └── ui.yaml                  # Interfejs graficzny LVGL (ekrany i widżety)
├── legrandcontrol2.yaml         # Główny plik konfiguracyjny urządzenia
├── secrets.yaml                 # Dane dostępowe do sieci Wi-Fi
└── README.md                    # Ten plik
```

---

## 3. Przygotowanie i uruchomienie

### Krok 1: Konfiguracja Wi-Fi (`secrets.yaml`)
Upewnij się, że plik `secrets.yaml` zawiera poprawne dane Twojej sieci 2.4 GHz:
```yaml
wifi_ssid: "Twoja_Nazwa_WiFi"
wifi_password: "Twoje_Haslo_WiFi"
```

### Krok 2: Pierwsze wgranie przez USB
Podłącz płytkę ESP32-S3-N16R8 do komputera (port USB-UART lub natywny USB-OTG) i uruchom kompilację w terminalu:

```bash
esphome run legrandcontrol2.yaml
```
*Pierwsza kompilacja z frameworkiem `esp-idf` oraz biblioteką `lvgl` może potrwać kilka minut.*

### Krok 3: Kolejne aktualizacje (OTA)
Po pierwszym uruchomieniu urządzenie połączy się z Wi-Fi. Kolejne zmiany w kodzie możesz wgrywać bezprzewodowo (Over-The-Air) za pomocą tej samej komendy.

---

## 4. Obsługa interfejsu (POC)
* **Obrót w prawo / lewo:** Zmienia wartość na okrągłym wskaźniku (`0% – 100%`).
* **Krótkie kliknięcie przycisku:** Przełącza widok pomiędzy głównym ekranem sterowania a ekranem informacyjnym.

## 5. Rozwiązywanie problemów
* **Odwrócone lub przekłamane kolory na ekranie:** W pliku `legrandcontrol2/hardware.yaml` zmień wartość `invert_colors` (`true` / `false`) lub `color_order` (`bgr` / `rgb`).
* **Odwrotny kierunek zliczania enkodera:** Zamień miejscami numery pinów `pin_a` (`GPIO19`) i `pin_b` (`GPIO20`) w pliku `hardware.yaml`.
