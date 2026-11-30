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

**Pobieranie obrazów** (zrobione)
- Pierwsza wersja z `online_image` blokowała ekran przy każdym połączeniu (~240 ms HTTPS,
  1,5 s przy niedostępnym detektorze). Obecnie obrazy pobiera i dekoduje osobne zadanie FreeRTOS
  w komponencie (`esp_http_client`, JPEGDEC), do dwóch buforów 360×360 RGB565 w PSRAM; pętla główna
  tylko podmienia bufor. Szybki obrót: pobierany jest tylko ostatni wybrany obiekt.
- Adres obrazu: `{url_base}/{n}.jpg`, nagłówek `Authorization: Bearer <image_token>`.
  Token jest w sekretach ESPHome kontrolera, nigdy w HA.
- HTTPS z lokalnym CA: opcja grupy `image_ca` (plik PEM obok pliku urządzenia, wkompilowany
  w firmware; sprawdza go ESP32, więc magazyn certyfikatów kontenera Device Buildera nie ma znaczenia).
- Obraz, obwódka i segmenty pozycji rysowane jednym zdarzeniem rysowania (`legrandcontrol2/det_view.h`,
  rasteryzator pierścienia) zamiast łuków LVGL; napisy aktualizowane tylko przy zmianie.

**Wygląd podglądu i alertu** (obraz na cały ekran, nakładki nasze)
- Góra: pigułka `ALERT` (tylko alert), pod nią kamera i godzina, np. „PODJAZD · 21:14”.
- Dół: klasa obiektu (22 px), pod nią pewność (16 px), np. „OSOBA” / „87%”. Bez źródła wyzwolenia.
- Kafelek w grupie pokazuje czas względny („3 MIN TEMU”).
- Pozycja obiektu (2 z 3): segmenty pierścienia zewnętrznego, tak jak segmenty grup w menu.
  Przy `count = 1` jeden pełny pierścień.
- Nakładki na półprzezroczystym czarnym tle, żeby były czytelne na jasnym obrazie.
- Pobieranie: mały spinner na środku (ESPHome 2026.10 nie zgłasza postępu pobierania), poprzedni
  obraz zostaje do załadowania następnego, etykiety zdarzenia widoczne od razu.
- Ciemna obwódka pod segmentami od krawędzi ekranu (16 px, 75%): zostaje do decyzji po testach.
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

Konfiguracja i automatyzacja HA: [configuration.md](configuration.md#detekcja-z-kamer). Parametr akcji z czasem
zdarzenia nazywa się `event_time` (`time` jest w ESPHome zarezerwowane); wszystkie parametry akcji są w HA wymagane
(`timeout: 0` = `alert_timeout`).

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

- Detekcja, płynniejsze przełączanie obiektów: przy otwarciu zdarzenia pobierać od razu wszystkie
  obiekty do osobnych buforów (8 × 253 KB PSRAM), obrót tylko przełącza gotowe obrazy.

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
