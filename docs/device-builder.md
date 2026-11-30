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

external_components:               # komponent legrandcontrol z repozytorium
  - source: github://crewlbn/legrandControl2@v1.1.0
    components: [legrandcontrol]
packages:                          # silnik z tego samego repozytorium i wersji
  legrandcontrol: github://crewlbn/legrandControl2/legrandcontrol.yaml@v1.1.0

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
Repozytorium nie zawiera własnego adresu: komponent i silnik wskazuje plik urządzenia, zawsze w tej samej wersji (`@v1.1.0`). Repozytorium: [github.com/crewlbn/legrandControl2](https://github.com/crewlbn/legrandControl2). Fork albo inny serwer git (np. Gitea): zamiast skrótu `github://` pełna forma
```yaml
external_components:
  - source: { type: git, url: https://<serwer>/<konto>/<repo>.git, ref: v1.1.0 }
    components: [legrandcontrol]
packages:
  legrandcontrol: { url: https://<serwer>/<konto>/<repo>.git, ref: v1.1.0, files: [legrandcontrol.yaml] }
```
2. `secrets.yaml` Device Buildera musi mieć `wifi_ssid` i `wifi_password`. API jest szyfrowane, klucz ustawia HA przy dodaniu urządzenia ([build.md](build.md#szyfrowanie-api)).
3. *Install*. Po pierwszym starcie w integracji ESPHome włącz „Zezwalaj urządzeniu na wykonywanie akcji Home Assistant” ([build.md](build.md#home-assistant-i-ota)).

Pełny opis grup i pozycji: [configuration.md](configuration.md). Wzór z komentarzami: [`devices/example.yaml`](../devices/example.yaml) (zamień `external_components` i `packages` na wersję z repozytorium jak wyżej).

## Aktualizacja
Zmień wersję w obu miejscach (`@v1.1.0`) i zainstaluj ponownie. **Z v1.1 na v1.2:** pierwsza instalacja tylko przez USB (*Install* z opcją przez USB), bo zmienia się tablica partycji (pełne 16 MB flash); potem zatwierdź w HA odnowienie klucza szyfrowania ([build.md](build.md#pamięć-flash-i-partycje)). ESPHome pobiera repozytorium raz dziennie (`refresh: 1d`); żeby od razu pobrać zmiany z gałęzi, dodaj `refresh: 0s` (w pełnej formie obu wpisów).

## Detekcja z kamer
`detection: enabled` w substytucjach i grupa `type: detection` ([configuration.md](configuration.md#detekcja-z-kamer)). Plik CA detektora (`image_ca`) i token (`image_token: !secret ...`) leżą w katalogu konfiguracji Device Buildera obok pliku urządzenia.

## Wymagania
* ESPHome 2026.10 lub nowszy (sprawdzone: 2026.10.2, 2026.11.1).
* Device Builder musi mieć dostęp do repozytorium (serwer git z certyfikatem, któremu ufa HA).
