# Encje Home Assistant

Lista: `devices/<nazwa>/groups.yaml` (wzór: `devices/example/groups.yaml`, z niego korzysta symulator). Encje z prawdziwego HA podane przez użytkownika.

| Grupa | Encja HA | Szablon | Nazwa na ekranie | Do sprawdzenia |
|---|---|---|---|---|
| OŚWIETLENIE | `switch.taras` | toggle | TARAS | |
| OŚWIETLENIE | `light.stol` | dimmer | STÓŁ | ściemnianie wykrywane automatycznie |
| OŚWIETLENIE | `light.sypialnia_nad_garazem` | dimmer | SYPIALNIA 1 | nazwa |
| OŚWIETLENIE | `light.sypialnia_nad_garazem_2` | dimmer | SYPIALNIA 2 | nazwa |
| OGRZEWANIE | `climate.office` | climate | BIURO | zakres z `min_temp`/`max_temp`; brak czujnika okna |
| BRAMY | `cover.merak_600` | garage (`garage`) | BRAMA GARAŻOWA | która brama to która |
| BRAMY | `cover.nice_cover` | garage (`gate`) | BRAMA WJAZDOWA | która brama to która; bez alarmu na wygaszaczu (`saver_ignore`) |
| BRAMY | `cover.nice_cover_2` | garage (`gate`) | BRAMA 2 | nazwa, typ (brama / furtka / drzwi) |
| POGODA | `weather.dom` (Met.no) | forecast | PROGNOZA, NASTĘPNE DNI | |
| POGODA | `sensor.stacja_pogody_..._weather_outdoor_module_temperature` | sensor (°C, 1 miejsce) | NA ZEWNĄTRZ | |
| POGODA | `sensor.stacja_pogody_..._deszczomierz_rain` | sensor (mm, 1 miejsce) | DESZCZ | jednostka (mm czy mm/h) |
| KALENDARZ | `calendar.family` (CalDAV) | calendar (7 dni, max 12) | wydarzenia | |
| WYGASZACZ | `climate.office` (`current_temperature`) | saver: temperatura w domu | | **do wyboru**: właściwa encja temperatury w domu |
| WYGASZACZ | `sensor.stacja_..._weather_outdoor_module_temperature` | saver: temperatura na zewnątrz | | |
| USTAWIENIA | połączenie z HA (lokalnie) | link_status | HOME ASSISTANT | |
| USTAWIENIA | Wi-Fi (lokalnie) | link_status | WI-FI | |

## Używane atrybuty
- `light.*`: stan `on`/`off`, `brightness` (0-255 -> 0-100%), `supported_color_modes` (samo `onoff` = bez ściemniania).
- `cover.*` (brama): stan `open`/`closed`/`opening`/`closing`/`stopped`. Akcje `cover.open_cover`, `cover.close_cover`, `cover.stop_cover`.
- `climate.*`: `current_temperature`, `temperature` (cel), stan (`off` = WYŁ.), `hvac_action` (`heating`/`cooling`/`idle`), `current_humidity` (opcjonalnie), `min_temp`, `max_temp`. Akcja `climate.set_temperature`.
- `sensor.*`: stan liczbowy.
- `weather.*`: stan (warunki), `temperature`; akcja `weather.get_forecasts` (`hourly`, `daily`: `datetime`, `condition`, `temperature`, `templow`, `precipitation`).
- `calendar.*`: akcja `calendar.get_events` (odpowiedź: `start`, `end`, `summary`, `description`, `location`).

## Symulator
`sdl_sim.yaml` wpisuje wartości według rodzaju encji (nie łączy się z HA). Klawisze: `D` offline HA, `N` NAN na bieżącej encji, `A` alarmy (przeszkoda na pierwszej bramie, okno na pierwszym termostacie).
