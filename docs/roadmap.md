# Roadmapa

Kolejność wersji to propozycja. Wydana: **v1.1.0** (komponent zewnętrzny, ESPHome Device Builder, ESPHome 2026.11).

## v1.1.x: poprawki

- Panel energii: test na sprzęcie przy pracującym falowniku, ewentualne poprawki.

## v1.2: detekcja z kamer

Kontrakt z detektorem: [detector-contract.md](detector-contract.md). Detektor publikuje
encje przez MQTT discovery, więc każda kamera pojawia się w HA sama:
`sensor.detekcja_<kamera>` (ostatnie zdarzenie kamery), `sensor.detekcja_ostatnia_1..N`
(N najnowszych zdarzeń ze wszystkich kamer), `button.detekcja_<kamera>_analizuj`.
Atrybuty zdarzenia: `camera`, `camera_key`, `time`, `reason`, `count`, `classes`, `labels`,
`confidences`, `url_base` (obraz n: `{url_base}/{n}.jpg`).

**Spike przed implementacją** (na sprzęcie): `image: platform: online_image` (dostępne w 2026.10
i 2026.11; stary klucz `online_image:` znika w 2027.1) + JPEG 360×360 z detektora w LVGL, z nagłówkiem
`Authorization`, obok obecnych buforów i fontów w PSRAM. Mierzymy: wolną pamięć, czas pobrania
i dekodowania, brak konfliktu z wypychaniem kafelków ringu, przyrost flash po dodaniu `http_request`.

**Wyniki spike'a** (ESP32-S3 N16R8, ESPHome 2026.11.1, serwer w innym VLAN-ie, 30.11.2026)

| Wariant | Blokada pętli przy połączeniu | 18 KB | 55 KB |
|---|---|---|---|
| HTTP | ~25 ms | 225–280 ms | 410–500 ms |
| HTTPS, ECDSA P-256 | ~660 ms | ~885 ms | ~1035 ms |
| HTTPS, RSA 2048 | ~231 ms | ~452 ms | ~615 ms |

- Czas obejmuje połączenie, pobranie i dekodowanie do bufora 360×360 RGB565. Samo pobieranie
  i dekodowanie nie blokuje pętli; blokuje nawiązanie połączenia (i uścisk TLS).
- Pamięć: bufor obrazu ok. 280 KB PSRAM, wraca po `online_image.release`. TLS chwilowo zajmuje
  ok. 31 KB pamięci wewnętrznej (wolne ok. 47 KB w trakcie). Bez wycieków po 40+ pobraniach.
- Flash: +165 KB (`http_request`, mbedTLS, JPEGDEC). Przy domyślnych partycjach 4 MB zajętość
  rosła do 82%; v1.2 ustawia `flash_size: 16MB` (partycje po ok. 7,9 MB, jednorazowo wgranie przez USB).
- Detektor niedostępny: każda próba blokuje pętlę na `http_request.timeout` (domyślnie 4,5 s).
- Wnioski do implementacji:
  - certyfikat detektora RSA 2048 (kontrakt zaktualizowany);
  - `http_request: timeout` krótki (ok. 1,5 s w LAN), żeby awaria detektora nie zamrażała UI;
  - połączenie startuje, gdy ekran pokazuje już stan pobierania (alert/podgląd narysowany),
    więc ~230 ms blokady przypada na moment bez animacji;
  - jeśli to nie wystarczy: własny pobierający task FreeRTOS w komponencie zamiast `online_image`.
- Potwierdzone wzrokowo (plansza testowa): kolory i rampa szarości poprawne, obraz wyśrodkowany,
  brak artefaktów po ukryciu obrazu.

**Pobieranie obrazów**
- Jeden bufor obrazu 360×360 RGB565 (ok. 253 KB PSRAM), wspólny dla podglądu w grupie i alertu.
  Bufor jest zwalniany (`online_image.release`) po zamknięciu podglądu.
- Adres obrazu: `{url_base}/{n}.jpg`, nagłówek `Authorization: Bearer <token>`.
  Token jest w sekretach ESPHome kontrolera, nigdy w HA.
- HTTPS z lokalnym CA: `http_request` w pliku urządzenia z `verify_ssl: true` i
  `ca_certificate_path` (plik PEM obok pliku urządzenia w katalogu Device Buildera).
  Certyfikat CA jest wkompilowany w firmware i sprawdza go ESP32, więc magazyn certyfikatów
  kontenera Device Buildera nie ma tu znaczenia. Spike sprawdza: zużycie RAM przez mbedTLS,
  czas uścisku TLS i to, czy weryfikacja dat certyfikatu działa dopiero po synchronizacji
  czasu z HA (przed nią alert nie powinien się pojawić, bo nie ma połączenia z HA).
- Obraz n+1 jest pobierany dopiero po obrocie pokrętła (bez wstępnego pobierania). Jeśli spike
  pokaże, że przełączanie jest za wolne, włączamy `double_buffer`.
- Stany: ładowanie (pierścień postępu z `on_download_progress`), błąd (401/404/timeout:
  ikona i „obraz niedostępny”, etykiety zdarzenia nadal widoczne).

**Wygląd podglądu i alertu** (obraz na cały ekran, nakładki nasze)
- Góra: pigułka `ALERT` (tylko alert), pod nią kamera i godzina, np. „PODJAZD · 21:14”.
- Dół: klasa obiektu (22 px), pod nią pewność (16 px), np. „OSOBA” / „87%”. Bez źródła wyzwolenia.
- Kafelek w grupie pokazuje czas względny („3 MIN TEMU”).
- Pozycja obiektu (2 z 3): segmenty pierścienia zewnętrznego, tak jak segmenty grup w menu.
  Przy `count = 1` jeden pełny pierścień.
- Nakładki na półprzezroczystym czarnym tle, żeby były czytelne na jasnym obrazie.
- Pobieranie: łuk wartości (R 158) jako postęp, etykiety zdarzenia widoczne od razu.
- Błąd: ikona „brak obrazu”, napis `OBRAZ NIEDOSTĘPNY`, etykiety zostają; przyczyna w logu.

**Grupa `detection`**
- Domyślnie elementy to sloty „ostatnie detekcje” (`sensor.detekcja_ostatnia_1..N`):
  najnowsze zdarzenia niezależnie od kamery. Dodanie kamery w detektorze nie wymaga
  zmian w kontrolerze.
- Opcjonalnie `cameras:` przypina kamery na stałe (`sensor.detekcja_<kamera>`): element zawsze
  pokazuje ostatnie zdarzenie tej kamery, także gdy wypadło już ze slotów. Elementy przypięte
  są po slotach. `recent: 0` daje grupę złożoną tylko z przypiętych kamer.
- Przypięta kamera bez żadnej detekcji pokazuje „BRAK DETEKCJI” (nie jest ukrywana, w przeciwieństwie
  do pustego slotu).
- Kafelek: nazwa kamery, czas („2 min temu”), etykiety („osoba, samochód”). Pusty slot jest ukryty.
- Klik otwiera podgląd zdarzenia: obrót przełącza obiekty (osobne obrazy), klik albo
  przytrzymanie wraca do grupy. Podgląd trzyma `event_id` z chwili otwarcia, więc nowe
  zdarzenie nie podmienia obrazów w trakcie oglądania.

**Ekran alertu**
- Akcja urządzenia `show_detection` (z `api: actions:` w silniku) z danymi zdarzenia
  w parametrach (kamera, czas, liczba, klasy, etykiety, pewności, `url_base`). Kontroler nie
  musi subskrybować encji tej kamery, więc alert działa dla każdej kamery.
- Wyświetla się nad wszystkim (wygaszacz, menu, panele) i wybudza ekran.
- Segment pozycji na pierścieniu ekranu, pigułka `ALERT` i ring LED mają kolor klasy
  **bieżącego** obiektu i zmieniają go po obrocie. Kolory są konfigurowalne per klasa COCO
  (`colors:`). Domyślnie: osoba `#EF4444`, pojazdy (2, 3, 5, 7) `#F59E0B`, pozostałe
  i „kadr” kolor akcentu.
- Podgląd z grupy wygląda jak alert, ale bez pigułki `ALERT`, a segmenty mają kolor akcentu.
- Obrót przełącza obiekty, klik albo przytrzymanie zamyka alert i wraca do poprzedniego
  ekranu. Zamyka się też sam po `alert_timeout` (`0s` = tylko ręcznie). Automatyzacja HA może
  nadpisać czas dla pojedynczego alertu parametrem `timeout` (w sekundach).
  Nowy alert zastępuje bieżący.
- Kolejność obiektów ustala detektor: osoby zawsze pierwsze. Które klasy są wykrywane, ustawia
  się w detektorze, globalnie i per kamera (`TARGET_CLASSES`, `CAM{n}_CLASSES`).
- Warunki (uzbrojenie „na zewnątrz”, ktoś w domu, które kamery, które klasy) są w automatyzacji HA,
  nie w urządzeniu. Kontroler nie ma własnego filtra klas. Przełącznik uzbrojenia może być zwykłym `toggle` na `input_boolean`.

Szkic konfiguracji:

```yaml
http_request:                         # HTTPS do detektora, CA z lokalnej sieci
  verify_ssl: true
  ca_certificate_path: lokalne-ca.pem

legrandcontrol:
  groups:
    - detection:
        name: DETEKCJA
        icon: mdi:cctv
        image_token: !secret camai_image_token
        recent: 5                     # sensor.detekcja_ostatnia_1..5 (0 = bez slotów)
        cameras:                      # opcjonalnie: kamery przypięte na stałe, po slotach
          - sensor.detekcja_podjazd
          - sensor.detekcja_altana
        alert_timeout: 60s            # 0s = do zamknięcia ręcznego
        colors:                       # opcjonalnie, klasa COCO → kolor ringu
          0: "#EF4444"                # osoba
          2: "#F59E0B"                # samochód
          16: "#10B981"               # pies
```

Automatyzacja HA (jedna dla wszystkich kamer):

```yaml
- alias: Detekcja na ekran kontrolera
  mode: queued
  triggers:
    - trigger: state
      entity_id: sensor.detekcja_ostatnia_1
  conditions:
    - "{{ trigger.from_state is not none and trigger.to_state.attributes.event_id != trigger.from_state.attributes.event_id }}"
    - "{{ trigger.to_state.attributes.camera_key in ['podjazd', 'taras', 'altana'] }}"
    - "{{ trigger.to_state.attributes.classes.split('|') | select('in', ['0', '2']) | list | count > 0 }}"
    - condition: state
      entity_id: input_boolean.uzbroj_zewnatrz
      state: "on"
    - condition: numeric_state
      entity_id: zone.home
      above: 0
  actions:
    - action: esphome.legrandcontrol2_show_detection
      data:
        camera: "{{ trigger.to_state.attributes.camera }}"
        time: "{{ trigger.to_state.attributes.time }}"
        count: "{{ trigger.to_state.attributes.count }}"
        classes: "{{ trigger.to_state.attributes.classes }}"
        labels: "{{ trigger.to_state.attributes.labels }}"
        confidences: "{{ trigger.to_state.attributes.confidences }}"
        url_base: "{{ trigger.to_state.attributes.url_base }}"
        timeout: 120                  # opcjonalnie, nadpisuje alert_timeout
```

## v1.3: proste typy elementów

Oparte na istniejących widżetach.

| Typ | Domeny | Zachowanie |
|---|---|---|
| `action` | scene, script, button, input_button | klik wywołuje, błysk ringu |
| `binary` | binary_sensor | stan ikoną i tekstem; opcjonalnie alarm ringu |
| `number` | number, input_number | łuk jak `dimmer`, min/max/step z HA |
| `fan` | fan | prędkość w % jak `dimmer` |
| `valve` | valve | pozycja jak `shutter` |
| `humidifier`, `water_heater` | humidifier, water_heater | wartość zadana jak `climate` |

Przekrojowo: jednolity stan „niedostępne” dla wszystkich typów.

## Później

- Przypięta kamera w grupie DETEKCJA: świeży kadr na żądanie (`button.detekcja_<kamera>_analizuj`).
  Wymaga osobnego gestu.
- **Propozycja: dzwonek.** Naciśnięcie dzwonka wymusza kadr z kamery przy drzwiach (także bez
  detekcji, wtedy obraz to środek klatki) i pokazuje alert, gdy ktoś jest w domu, niezależnie
  od uzbrojenia. Wymaga w detektorze `reason=doorbell` z `force=true`.
- `media` (media_player): pokrętło = głośność, klik = play/pauza, tytuł i wykonawca.
- `timer`: odliczanie na łuku ekranu i ringu, obrót ustawia czas.
- `select` (select, input_select): lista opcji pokrętłem.
- `lock`: zamykanie klikiem, otwieranie z potwierdzeniem. Wspólna opcja `confirm: true`
  dla akcji ryzykownych (lock, garage, alarm).
- Kolor i temperatura barwowa światła.
- `vacuum`, obecność domowników (person), lista `todo`, agregat słabych baterii.
- alarm_control_panel: rozbrajanie wymaga kodu; do przemyślenia.
