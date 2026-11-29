# legrandControl2 (POC)

Konfiguracja **ESPHome** z interfejsem **LVGL** dla bezdotykowego kontrolera obrotowego: **ESP32-S3-N16R8**, okrągły ekran **360×360 px** (**1.8" BOE ST77916** albo **2.1" GC9B72**), enkoder z przyciskiem i pierścień **8 × WS2812B** pod pokrętłem. Integracja z **Home Assistant** przez API ESPHome. Styl OLED Stealth, nawigacja XMB na pierścieniu (układ zoom).

## Szybki start
```bash
cp -r devices/example devices/salon               # nowe urządzenie (folder poza repozytorium)
# edytuj devices/salon/device.yaml (nazwy) i devices/salon/groups.yaml (grupy i encje)
esphome run devices/salon/device.yaml             # kompilacja i wgranie
esphome run sdl_sim.yaml                          # symulator (grupy z devices/example)
```

## Dokumentacja
| Plik | Zawartość |
|---|---|
| [docs/configuration.md](docs/configuration.md) | urządzenia, `groups.yaml`, szablony pozycji i grup, napisy, parametry układu zoom |
| [docs/features.md](docs/features.md) | energia, wywóz śmieci, kalendarz, prognoza, kolor akcentu, wygaszacz, alarmy, pierścień LED, ustawienia w HA |
| [docs/ui.md](docs/ui.md) | obsługa interfejsu: poziomy, pierścienie, edycja |
| [docs/hardware.md](docs/hardware.md) | schemat połączeń, kalibracja pierścienia LED |
| [docs/build.md](docs/build.md) | `secrets.yaml`, wgrywanie, Home Assistant, OTA, symulator |
| [docs/troubleshooting.md](docs/troubleshooting.md) | typowe problemy i logi |
| [docs/ux-oled-stealth.md](docs/ux-oled-stealth.md) | uzasadnienie projektu UX, siatka pionowa, wydajność |

## Struktura plików
```text
LegrandControl2/
├── devices/
│   └── example/                    # wzór urządzenia (device.yaml, groups.yaml); inne urządzenia poza repozytorium
├── templates/                      # szablony grup i pozycji (docs/configuration.md)
├── legrandcontrol2/
│   ├── base.yaml                   # wspólna konfiguracja urządzenia (ESP32, Wi-Fi, API, OTA, pakiety UI)
│   ├── secrets.yaml                # Wi-Fi, wspólne dla urządzeń (poza repozytorium)
│   ├── display/                    # ekrany: boe180.yaml, gc9b72.yaml, sdl_sim.yaml (symulator)
│   ├── hardware.yaml               # enkoder, przycisk, Wi-Fi (ESP32); hardware_sdl.yaml: klawiatura symulatora
│   ├── led_ring.yaml               # pierścień LED (led_ring_cfg.yaml: jasność)
│   ├── nav.yaml                    # stan encji, nawigacja, render ekranu
│   ├── ui_hooks.h                  # rejestracja grup i pozycji, haki pakietów, stan UI
│   ├── ring.h                      # pierścienie układu zoom (własne rysowanie i animacja)
│   ├── calendar.h, forecast.h, waste.h, energy.h, accent.h
│   ├── meta.yaml                   # nazwy i pomieszczenia z HA
│   ├── theme.yaml, grid.yaml       # kolory, siatka pionowa
│   ├── layout_zoom.yaml            # układ zoom (domyślny); layout_dual.yaml, layout_single.yaml: WIP/POC
│   ├── ui_base.yaml                # czcionki i ikony
│   └── ui_xmb.yaml                 # widżety LVGL ekranu głównego
├── fonts/                          # Nunito, Material Design Icons
├── docs/                           # dokumentacja; docs/ha/: skrypt Home Assistant
└── sdl_sim.yaml                    # symulator macOS (SDL2) z mockami encji
```
