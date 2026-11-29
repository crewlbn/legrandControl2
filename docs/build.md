# Kompilacja, wgrywanie i symulator

## Dane sieciowe (`legrandcontrol2/secrets.yaml`)
Urządzenia lokalne: jeden plik `legrandcontrol2/secrets.yaml`, wspólny, poza repozytorium (`.gitignore`); ESPHome szuka sekretów obok pliku, który ich używa (`platform_esp32.yaml`), albo obok pliku urządzenia. Device Builder: zwykły `secrets.yaml` Device Buildera.
```yaml
wifi_ssid: "Twoja_Nazwa_WiFi"
wifi_password: "Twoje_Haslo_WiFi"
```

## Pierwsze wgranie przez USB (macOS / Linux)
Sprawdź port płytki (`ls /dev/cu.*`):
```bash
esphome run devices/<nazwa>.yaml --device /dev/cu.usbmodemXXXX
```
*(Jeśli płytka nie reaguje na automatyczny reset, przytrzymaj **BOOT**, kliknij krótko **RESET** i puść **BOOT**).*

## Home Assistant i OTA
Po pierwszym starcie dodaj urządzenie w Home Assistant (*Ustawienia → Urządzenia i usługi → ESPHome*).
**Wymagane:** w opcjach urządzenia w integracji ESPHome (*Konfiguruj*) włącz **„Zezwalaj urządzeniu na wykonywanie akcji Home Assistant”**. Bez tego ekran pokazuje stany encji, ale przełączanie, edycja, bramy, kalendarz i prognoza nie działają. Trzeba to zrobić dla każdego urządzenia osobno. Kolejne zmiany wgrywasz bezprzewodowo: `esphome run devices/<nazwa>.yaml`.
Nazwy i pomieszczenia z HA wymagają skryptu `docs/ha/legrandcontrol_meta.yaml` ([configuration.md](configuration.md#napisy-nazwa-pomieszczenie-podpis)).

## Szyfrowanie API
API jest zawsze szyfrowane (`api: encryption: {}` w `platform_esp32.yaml`), bez klucza w plikach: urządzenie startuje bez klucza, a HA ustawia go przy dodaniu urządzenia (*Ustawienia → Urządzenia i usługi → ESPHome → Dodaj*). Urządzenie dodane wcześniej bez szyfrowania: usuń je z HA i dodaj ponownie. Własny klucz zamiast tego (np. przy innym kliencie API) w pliku urządzenia:
```yaml
api:
  encryption:
    key: !secret salon_api_key   # openssl rand -base64 32
```

## Symulator
```bash
esphome -s platform sim run devices/example.yaml   # wzór
esphome -s platform sim run devices/salon.yaml     # dowolne urządzenie
```
Klawisze: `LEFT/RIGHT` grupa, `UP/DOWN` encja (w edycji: wartość), `ENTER` OK, `ESC` BACK, `D` odłącz HA, `N` wartość NAN, `A` scenariusz alarmów. Wartości encji pochodzą z mocków w `legrandcontrol2/platform_sim.yaml`; wydajność nie odpowiada ESP32.
