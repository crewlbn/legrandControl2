# ESPHome Device Builder

Silnik (ekran, nawigacja, czcionki) i komponent `legrandcontrol` pochodzą z repozytorium, przypięte do wersji. W Device Builder jest tylko plik urządzenia, bez kopii repozytorium.

## Nowe urządzenie
1. W Device Builder: *New device* → *Empty configuration* (albo edycja istniejącego pliku), wklej i uzupełnij:
```yaml
substitutions:
  device_name: salon               # nazwa w sieci (małe litery i "-")
  friendly_name: Salon             # nazwa w HA
  display: boe180                  # boe180 | gc9b72
  led_top: "0"                     # pierścień LED (docs/hardware.md)

packages:
  legrandcontrol:
    url: https://gitea.internal/brandon/legrandControl2.git
    ref: v1.1.0                    # wersja; aktualizacja = zmiana ref
    files: [legrandcontrol.yaml]

legrandcontrol:
  saver: { temp_in: climate.salon, temp_in_attribute: current_temperature, temp_out: sensor.temperatura_zewnetrzna }
  groups:
    - type: saver
    - name: OŚWIETLENIE
      icon: mdi:lightbulb-group
      role: light
      items:
        - dimmer: light.stol
          title: STÓŁ
    - type: settings
```
2. `secrets.yaml` Device Buildera musi mieć `wifi_ssid` i `wifi_password`.
3. *Install*. Po pierwszym starcie w integracji ESPHome włącz „Zezwalaj urządzeniu na wykonywanie akcji Home Assistant” ([build.md](build.md#home-assistant-i-ota)).

Pełny opis grup i pozycji: [configuration.md](configuration.md). Wzór z komentarzami: [`devices/example.yaml`](../devices/example.yaml) (zamień `external_components` i `packages: engine` na blok `packages: legrandcontrol` jak wyżej).

## Aktualizacja
Zmień `ref` na nową wersję i zainstaluj ponownie. ESPHome pobiera repozytorium raz dziennie (`refresh: 1d`); żeby od razu pobrać zmiany z gałęzi, dodaj `refresh: 0s`.

## Wymagania
* ESPHome 2026.10 lub nowszy.
* Device Builder musi mieć dostęp do repozytorium (dla Gitei: nazwa `gitea.internal` w sieci HA i zaufany certyfikat).
