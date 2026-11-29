# legrandControl2

Konfiguracja **ESPHome** z interfejsem **LVGL** dla bezdotykowego kontrolera obrotowego: **ESP32-S3-N16R8**, okrągły ekran **360×360 px** (**1.8" BOE ST77916** albo **2.1" GC9B72**), enkoder z przyciskiem i pierścień **8 × WS2812B** pod pokrętłem. Integracja z **Home Assistant** przez API ESPHome. Styl OLED Stealth, nawigacja XMB na pierścieniu (układ zoom).

## Szybki start
```bash
cp devices/example.yaml devices/salon.yaml        # nowe urządzenie (plik poza repozytorium)
# edytuj devices/salon.yaml: nazwy, ekran, grupy i pozycje (legrandcontrol: groups)
esphome run devices/salon.yaml                    # kompilacja i wgranie
esphome -s platform sim run devices/salon.yaml    # symulator (macOS, SDL2)
```
ESPHome Device Builder (bez kopii repozytorium, komponent i silnik z [github.com/crewlbn/legrandControl2](https://github.com/crewlbn/legrandControl2)): [docs/device-builder.md](docs/device-builder.md).

## Dokumentacja
| Plik | Zawartość |
|---|---|
| [docs/configuration.md](docs/configuration.md) | plik urządzenia, grupy i pozycje (`legrandcontrol:`), napisy, parametry układu zoom |
| [docs/device-builder.md](docs/device-builder.md) | ESPHome Device Builder: silnik i komponent z repozytorium |
| [docs/features.md](docs/features.md) | energia, wywóz śmieci, kalendarz, prognoza, kolor akcentu, wygaszacz, alarmy, pierścień LED, ustawienia w HA |
| [docs/ui.md](docs/ui.md) | obsługa interfejsu: poziomy, pierścienie, edycja |
| [docs/hardware.md](docs/hardware.md) | schemat połączeń, kalibracja pierścienia LED |
| [docs/build.md](docs/build.md) | `secrets.yaml`, wgrywanie, Home Assistant, OTA, symulator |
| [docs/troubleshooting.md](docs/troubleshooting.md) | typowe problemy i logi |
| [docs/ux-oled-stealth.md](docs/ux-oled-stealth.md) | uzasadnienie projektu UX, siatka pionowa, wydajność |

## Struktura plików
```text
LegrandControl2/
├── legrandcontrol.yaml             # wejście dla Device Builder: komponent z repozytorium + silnik
├── components/legrandcontrol/      # komponent: schemat grup i pozycji, stany i akcje HA, rejestr pozycji,
│                                   #   kalendarz, prognoza, wywóz śmieci, energia (C++)
├── devices/example.yaml            # wzór urządzenia; inne pliki w devices/ poza repozytorium
├── legrandcontrol2/
│   ├── engine.yaml                 # silnik: wspólne pakiety ekranu i nawigacji
│   ├── platform_esp32.yaml         # ESP32 (Wi-Fi, API, OTA, ekran, enkoder, pierścień LED, nazwy z HA)
│   ├── platform_sim.yaml           # symulator: host, okno SDL, klawiatura, mocki encji
│   ├── secrets.yaml                # Wi-Fi, wspólne dla urządzeń lokalnych (poza repozytorium)
│   ├── display/                    # boe180.yaml, gc9b72.yaml, sdl_sim.yaml
│   ├── nav.yaml                    # nawigacja, render ekranu
│   ├── saver.yaml, settings.yaml   # wygaszacz, ustawienia (kolor akcentu, kolory prognozy)
│   ├── calendar.yaml, forecast.yaml  # pobieranie wydarzeń i prognozy z HA
│   ├── led_ring.yaml               # pierścień LED (led_ring_cfg.yaml: jasność)
│   ├── ring.h, ui_hooks.h, accent.h
│   ├── theme.yaml, grid.yaml       # kolory, siatka pionowa
│   ├── layout_zoom.yaml            # układ zoom (domyślny); layout_dual.yaml, layout_single.yaml: WIP/POC
│   └── ui_base.yaml, ui_xmb.yaml   # czcionki, widżety LVGL
├── fonts/                          # Nunito, Material Design Icons
└── docs/                           # dokumentacja; docs/ha/: skrypt Home Assistant
```
