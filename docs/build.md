# Kompilacja, wgrywanie i symulator

## Dane sieciowe (`legrandcontrol2/secrets.yaml`)
Jeden plik, wspólny dla wszystkich urządzeń, poza repozytorium (`.gitignore`). Leży obok `legrandcontrol2/base.yaml`, bo ESPHome szuka sekretów obok pliku, który ich używa, albo obok pliku urządzenia (bez dowiązań, działa też w Windows).
```yaml
wifi_ssid: "Twoja_Nazwa_WiFi"
wifi_password: "Twoje_Haslo_WiFi"
```

## Pierwsze wgranie przez USB (macOS / Linux)
Sprawdź port płytki (`ls /dev/cu.*`):
```bash
esphome run devices/<nazwa>/device.yaml --device /dev/cu.usbmodemXXXX
```
*(Jeśli płytka nie reaguje na automatyczny reset, przytrzymaj **BOOT**, kliknij krótko **RESET** i puść **BOOT**).*

## Home Assistant i OTA
Po pierwszym starcie dodaj urządzenie w Home Assistant (*Ustawienia → Urządzenia i usługi → ESPHome*).
**Wymagane:** w opcjach urządzenia w integracji ESPHome (*Konfiguruj*) włącz **„Zezwalaj urządzeniu na wykonywanie akcji Home Assistant”**. Bez tego ekran pokazuje stany encji, ale przełączanie, edycja, bramy, kalendarz i prognoza nie działają. Trzeba to zrobić dla każdego urządzenia osobno. Kolejne zmiany wgrywasz bezprzewodowo: `esphome run devices/<nazwa>/device.yaml`.
Nazwy i pomieszczenia z HA wymagają skryptu `docs/ha/legrandcontrol_meta.yaml` ([configuration.md](configuration.md#napisy-nazwa-pomieszczenie-podpis)).

## Symulator
```bash
esphome run sdl_sim.yaml                          # grupy z devices/example
esphome -s device salon run sdl_sim.yaml          # grupy z devices/salon
```
Klawisze: `LEFT/RIGHT` grupa, `UP/DOWN` encja (w edycji: wartość), `ENTER` OK, `ESC` BACK, `D` odłącz HA, `N` wartość NAN, `A` scenariusz alarmów. Wartości encji pochodzą z mocków w `sdl_sim.yaml`; wydajność nie odpowiada ESP32.
