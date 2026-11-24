# Audyt kompletności encji

Stan wyjściowy (`main`): tylko `light.swiatlo_salon`, `light.sciemniacz_salon` (brightness), `cover.rolety_salon` (position), `sensor.temperatura_salon/sypialnia`. Brakowało: stanu `opening/closing`, garażu, termostatu, systemu.
Encje oznaczone **extrapolated** są wymyślone i trzeba je podmienić na prawdziwe (`# TODO: verify HA entity_id` w `legrandcontrol2.yaml`).

| Grupa | Encja HA | Szablon | Atrybuty użyte | Status |
|---|---|---|---|---|
| ŚWIATŁO | `light.swiatlo_salon` | toggle | state | istniejąca |
| ŚWIATŁO | `light.sciemniacz_salon` | dimmer | state, brightness 0-255 -> 0-100%; off/NAN -> 0% | istniejąca |
| ŚWIATŁO | `switch.gniazdko_biuro` | toggle | state | extrapolated |
| ROLETY | `cover.rolety_salon` | shutter | current_position, state opening/closing | istniejąca |
| ROLETY | `cover.brama_garazowa` | garage | state open/closed/opening/closing/stopped | extrapolated |
| ROLETY | `binary_sensor.brama_przeszkoda` | garage | on = przeszkoda (alert crimson) | extrapolated |
| OGRZEWANIE | `climate.salon` | climate | current_temperature, temperature (krok 0.5), state (hvac_mode), hvac_action, current_humidity | extrapolated |
| OGRZEWANIE | `binary_sensor.okno_salon` | climate | on = okno otwarte (alert amber) | extrapolated |
| OGRZEWANIE | `sensor.temperatura_sypialnia` | sensor | state | istniejąca |
| SYSTEM | (lokalnie) połączenie API | link_status | `api::is_connected` | lokalna |
| SYSTEM | (lokalnie) Wi-Fi | link_status | `wifi::is_connected` | lokalna |
| SYSTEM | `sensor.gniazdko_biuro_moc` | sensor | W | extrapolated |
| SYSTEM | `sensor.pilot_bateria` | sensor | %, <20 amber, <10 crimson | extrapolated |

## Mocki w symulatorze
Symulator nie łączy się z HA, więc `sdl_sim.yaml` (skrypt `sim_mock`) wpisuje wartości bezpośrednio do tablic `ent_*`. Klawisze: `D` offline HA, `N` NAN na bieżącej encji, `A` scenariusz alarmów (przeszkoda w bramie, okno otwarte, bateria 8%).
