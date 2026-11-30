# Kontrakt: detektor kamer AI → Home Assistant → legrandControl2

Dokument dla agenta, który rozwija projekt **On-Demand Camera AI Detector**
(`camera-ai-detector` + `ha-notifier`). Opisuje, co detektor musi wystawić, żeby
kontroler legrandControl2 (ESP32-S3, okrągły ekran 360×360, pokrętło) mógł
pokazywać wykryte obiekty: w grupie „DETEKCJA” i jako ekran alertu.

Obecny push ze zdjęciem do aplikacji mobilnej zostaje bez zmian. Wszystko poniżej to dodatki.

## Problem do rozwiązania

Dziś wynik detekcji trafia tylko do pusha. W HA nie ma żadnej encji kamery, więc ani
kontroler, ani automatyzacje, ani dashboardy nie widzą, co i gdzie wykryto. Kamer jest
wiele i ich liczba rośnie, więc encje muszą powstawać **automatycznie** z konfiguracji
detektora (`CAM{n}_*`), bez ręcznego YAML w HA dla każdej kamery.

Rozwiązanie: **MQTT discovery**. Detektor publikuje encje do HA przez broker MQTT
(dodatek Mosquitto + integracja MQTT w HA). Każda kamera dostaje urządzenie z encjami,
stany są `retain`, więc przeżywają restart HA i detektora.

## Jak to działa po zmianach

1. HA wywołuje `POST /trigger/{camera_id}?reason=...&source=...` (sekcja 0): po ruchu z kamery,
   albo po czujce PIR przypisanej do kamery. Może też ktoś nacisnąć przycisk
   „Analizuj teraz” kamery (MQTT, `reason=manual`).
2. Detektor wykrywa obiekty, a dla **każdego obiektu osobno** tworzy wycinek JPEG (sekcja 1).
3. Wycinki są dostępne przez HTTP: `GET /events/{event_id}/{n}.jpg` (sekcja 2).
4. Detektor publikuje wynik do MQTT: czujnik kamery i kanał „ostatnie detekcje” (sekcja 3).
5. Kontroler czyta te encje z HA i pobiera wycinki bezpośrednio z detektora.
   Kontroler nie zna tokenu HA, haseł kamer ani brokera MQTT.

## 0. Wyzwalanie analizy

Źródłem wyzwolenia jest czujnik w HA: czujnik ruchu samej kamery (np. `binary_sensor.altana_motion`)
albo niezależna czujka (np. PIR pokrywający się z obszarem kamery). Przypisanie czujnika do
kamery jest w HA (sekcja 4), detektor dostaje tylko numer kamery i opis źródła.

`POST /trigger/{camera_id}` przyjmuje parametry zapytania:

| Parametr | Domyślnie | Opis |
|---|---|---|
| `reason` | `motion` | `motion` (ruch z kamery lub czujki), `manual` (przycisk) |
| `source` | `""` | `entity_id` czujnika, który wyzwolił analizę, np. `binary_sensor.pir_altana`; walidacja `^[a-z0-9_]+\.[a-z0-9_]+$`, inaczej pusty |
| `force` | `false` | zdarzenie także bez detekcji (sekcja 1) |

**Tłumienie powtórzeń.** Ruch z kamery i PIR na ten sam obszar przychodzą zwykle w odstępie
sekund. Na jedną kamerę naraz trwa najwyżej jedna analiza. Wyzwolenie w trakcie analizy albo
w ciągu `TRIGGER_COOLDOWN` sekund (nowa zmienna, domyślnie `5`) od jej końca zwraca
`{"status": "skipped"}` i nic nie robi. `force=true` pomija okno tłumienia, ale nie
równoległość: czeka na koniec trwającej analizy i wykonuje własną.

## 1. Wycinki obiektów

Jeden wykryty obiekt = jeden plik. Pokrętło kontrolera przełącza między nimi.

**Format pliku**
- JPEG **baseline** (nie progressive), jakość ok. 80, podpróbkowanie 4:2:0, sRGB, bez EXIF.
- Kwadrat **360×360 px**. Kontroler potrafi przeskalować inny rozmiar, ale wtedy pobiera
  i dekoduje więcej danych niż potrzeba. 360×360 to rozmiar docelowy.
- Cel: ≤ 60 KB na plik.
- Na obrazie **nic nie rysuj** (bez ramek, napisów, znaków wodnych). Etykiety nakłada kontroler.

**Kadrowanie** (ekran jest okrągły, rogi kwadratu są niewidoczne)
1. Ramka obiektu `(x1, y1, x2, y2)` w pikselach klatki źródłowej `W×H`.
2. Ramki **nie wycinaj na sztywno**. Rozszerz ją do kwadratu wokół jej środka, dobierając
   brakujący obszar z tej samej klatki (tło wokół obiektu). Nie rozciągaj obrazu i nie
   dopełniaj go. Bok kwadratu w klatce źródłowej: `side = max(x2 - x1, y2 - y1) / CROP_FILL`,
   gdzie `CROP_FILL` to nowa zmienna, domyślnie `0.65` (jaką część boku kadru zajmuje
   dłuższy bok obiektu).
   Dolne ograniczenie: `side >= 120` (najwyżej 3× powiększenia, mniejsze obiekty dają papkę).
   Górne ograniczenie: `side <= min(W, H)`.
3. Wycinek jest wyśrodkowany na środku ramki. Jeśli wychodzi poza klatkę, przesuń go tak,
   żeby cały leżał w klatce.
4. Skaluj do 360×360: `INTER_AREA` przy zmniejszaniu, `INTER_CUBIC` przy powiększaniu.

Obraz **zawsze wypełnia cały kwadrat** treścią z klatki: bez czarnych pasów i bez dopełniania.
Przy `CROP_FILL = 0.65` obiekt mieści się w okręgu wpisanym w ekran. Większa wartość
daje większy obiekt i mniej tła, ale grozi obcięciem przez okrągły ekran. Gdy obiekt jest
większy niż krótszy bok klatki (ktoś tuż przy kamerze), górne ograniczenie przycina jego
brzegi. To jest akceptowane, bo środek obiektu zostaje w środku kadru.

Zalecenie: wycinaj z klatki o najwyższej dostępnej rozdzielczości. Jeśli procesor pozwala,
pobieraj strumień główny (`/ISAPI/Streaming/channels/101/picture`), a YOLO uruchamiaj na
pomniejszonej kopii. Ramki przeskaluj z powrotem do rozdzielczości oryginału.

**Kolejność i limit**
- Najwyżej 8 obiektów na zdarzenie. **Osoby (klasa 0) zawsze pierwsze**, potem pozostałe;
  w obu grupach malejąco według pewności.
- `n` w adresie liczony od 1.

**Tryb wymuszony** (`force=true`: przycisk „Analizuj teraz”)
- Jeśli YOLO coś wykryje, działa jak zwykle.
- Jeśli nic nie wykryje, zdarzenie i tak powstaje z jednym obrazem: kwadratowy wycinek
  ze środka klatki o boku `min(W, H)` (boki klatki są obcięte), przeskalowany do 360×360,
  `classes = -1`, `labels = kadr`.
- Parametr `reason` (`motion` domyślnie, `manual`) trafia do zdarzenia bez zmian.
- Bez `force` i bez detekcji: żadnego zdarzenia i żadnej publikacji (jak dziś).

## 2. Serwowanie obrazów (`camera-ai-detector`, port 5050)

| Metoda | Ścieżka | Odpowiedź |
|---|---|---|
| GET | `/events/{event_id}/{n}.jpg` | `200 image/jpeg` z nagłówkiem `Content-Length`; `404`, gdy brak |

- **Autoryzacja tokenem.** Każde żądanie `GET /events/...` musi mieć nagłówek
  `Authorization: Bearer <IMAGE_TOKEN>`. Brak albo zły token: `401`, bez treści.
  Porównanie przez `hmac.compare_digest`. Nowa zmienna `IMAGE_TOKEN` (wymagana, co najmniej
  32 znaki, np. `python -c "import secrets;print(secrets.token_urlsafe(32))"`). Bez niej
  endpoint zwraca `503`, a `/health` zgłasza brak konfiguracji.
  Token **nigdy** nie trafia do MQTT, HA ani logów. Adresy obrazów są widoczne w historii
  atrybutów HA i dla każdego klienta MQTT, a token sprawia, że sam adres nie daje dostępu.
  Kontroler ma ten sam token w swoich sekretach ESPHome.
- `event_id`: `secrets.token_hex(16)` (32 znaki hex), druga warstwa ochrony obok tokenu.
- **HTTPS.** Nowe zmienne `TLS_CERT_FILE` i `TLS_KEY_FILE` (pliki PEM zamontowane jako wolumen
  tylko do odczytu). Gdy są ustawione, cały port 5050 działa po HTTPS (uvicorn
  `ssl_certfile`/`ssl_keyfile`), a `PUBLIC_BASE_URL` zaczyna się od `https://`. Wymagania
  certyfikatu:
  - podpisany lokalnym CA, któremu ufa HA (ten sam, co dla Gitea);
  - SAN zawiera host z `PUBLIC_BASE_URL` (adres IP jako `IP:`, nazwa jako `DNS:`) oraz
    `DNS:camera-ai-detector`, bo serwis publikujący woła `/cameras` i `/trigger` po nazwie
    usługi w sieci Docker (z weryfikacją certyfikatu względem tego samego CA);
  - klucz **RSA 2048** (także CA). ESP32-S3 ma sprzętowe RSA, a nie ma ECC: zmierzony uścisk
    TLS na kontrolerze to ok. 230 ms dla RSA 2048 i ok. 660 ms dla ECDSA P-256, a przez ten
    czas ekran kontrolera stoi;
  - serwer wysyła cały łańcuch (certyfikat + pośrednie CA).
  Bez tych zmiennych serwis działa po HTTP jak dziś, a `/health` pokazuje `tls: false`.
  Token jest wymagany w obu trybach: TLS szyfruje i potwierdza tożsamość serwera,
  token decyduje o dostępie.
- Walidacja wejścia: `event_id` musi pasować do `^[0-9a-f]{32}$`, `n` to liczba 1..8.
  Nic innego nie wolno składać w ścieżkę pliku.
- Brak endpointu listującego zdarzenia.
- Przechowywanie na wolumenie Dockera (przeżywa restart kontenera). Zachowaj każde
  zdarzenie, które jest w **ostatnich 3 danej kamery** albo w **ostatnich `RECENT_SLOTS`
  ze wszystkich kamer** (sekcja 3). Pozostałe usuwaj przy zapisie nowego.
- **Sieć:** kontroler sam łączy się z detektorem. Jeśli są w różnych VLAN-ach, zapora musi
  przepuszczać `kontroler → detektor:5050/TCP` (np. MikroTik:
  `add action=accept chain=forward src-address=<kontroler> dst-address=<detektor> protocol=tcp dst-port=5050`
  przed regułami blokującymi).
- Nowa zmienna `PUBLIC_BASE_URL`, np. `https://10.50.0.41:5050`: adres detektora osiągalny
  z sieci kontrolera, używany do budowy `url_base`. Bez niej `/health` zgłasza brak
  konfiguracji, a publikacja do MQTT jest pomijana.

## 3. Encje w HA przez MQTT discovery

### Gdzie w kodzie

MQTT to nowa odpowiedzialność. Detektor nadal nie zna HA: publikacją zajmuje się
`ha-notifier` (albo nowy mały serwis, wybierz sam). Detektor przekazuje mu metadane
zdarzenia (np. pole `event` z JSON w istniejącym `POST /alert`). Przycisk „Analizuj teraz”
przychodzi z MQTT do serwisu publikującego, a on wywołuje
`POST http://camera-ai-detector:5050/trigger/{camera_id}?force=true&reason=manual`.
Push działa niezależnie od MQTT: błąd brokera tylko logujesz.

Biblioteka: `paho-mqtt` 2.x (albo `aiomqtt`). Nowe zmienne:

| Zmienna | Domyślnie | Opis |
|---|---|---|
| `MQTT_HOST` | – | broker (wymagane, bez niego MQTT wyłączone i widoczne w `/health`) |
| `MQTT_PORT` | `1883` | |
| `MQTT_USER`, `MQTT_PASS` | – | |
| `MQTT_PREFIX` | `camai` | prefiks tematów stanu |
| `DISCOVERY_PREFIX` | `homeassistant` | prefiks discovery HA |
| `RECENT_SLOTS` | `5` | liczba slotów „ostatnie detekcje”, 1..10 |
| `CAM{n}_KEY` | slug z `CAM{n}_NAME` | stały klucz kamery w identyfikatorach, `[a-z0-9_]`, np. `podjazd` |
| `CAM{n}_HA_ENTITY` | – | opcjonalnie: encja tej kamery w HA, np. `camera.altana` albo `binary_sensor.altana_motion` (powiązanie, sekcja niżej) |
| `CAM{n}_CLASSES` | `TARGET_CLASSES` | klasy COCO wykrywane na tej kamerze, np. `0,15,16` (osoba, kot, pies) |
| `CAM{n}_CONFIDENCE` | `CONFIDENCE_THRESHOLD` | próg pewności dla tej kamery |
| `CLASS_LABELS` | – | nadpisanie polskich nazw, np. `24:plecak,26:torebka` |

`CAM{n}_KEY` musi być stały, bo z niego powstają `entity_id`. Zmiana nazwy wyświetlanej
(`CAM{n}_NAME`) nie może zmieniać klucza.

### Powiązanie z kamerą w HA

Kamery są już w HA (np. integracja Hikvision przez rejestrator), ale encji z MQTT nie da się
dołączyć do urządzenia innej integracji. Dlatego detektor zawsze tworzy własne urządzenie
**„Detekcja <nazwa>”**, a `CAM{n}_HA_ENTITY` tylko je wiąże z kamerą:

- **Podane `CAM{n}_HA_ENTITY`:** serwis publikujący (ma `HA_TOKEN`) pyta HA o nazwę urządzenia
  i obszar tej encji (`POST /api/template` z `{{ device_attr(device_id('<encja>'), 'name') }}`
  i `{{ area_name('<encja>') }}`). Urządzenie detekcji dostaje nazwę „Detekcja <nazwa urządzenia
  z HA>” i `suggested_area` = obszar z HA, a ładunek zdarzenia pole `ha_entity`. Jeśli HA nie
  zna encji albo nie odpowiada: działa jak bez powiązania, ostrzeżenie w logu i w `/health`.
- **Bez `CAM{n}_HA_ENTITY`:** samodzielne urządzenie „Detekcja <CAM{n}_NAME>”, bez obszaru,
  `ha_entity` puste. Obszar można przypisać ręcznie w HA.

`CAM{n}_KEY` (a więc `entity_id`) nie zależy od powiązania: zmiana `CAM{n}_HA_ENTITY` ani nazwy
w HA nie zmienia identyfikatorów encji detekcji.

### Lista kamer

Jedynym źródłem listy kamer jest konfiguracja `camera-ai-detector` (`CAM{n}_*` w `.env`).
Nic poza nią (HA, MQTT, kontroler) nie utrzymuje własnej listy.

- **Bez limitu 4 kamer.** Detektor wczytuje wszystkie `CAM{n}_PORT` ze środowiska
  Kamerą jest każdy ustawiony `CAM{n}_PORT`; numeracja może mieć przerwy (np. 1, 2, 5).
  `docker-compose.yml` przekazuje `.env` przez `env_file:` zamiast wyliczać zmienne
  w `environment:`, więc dodanie kamery to tylko nowe linie w `.env` i restart stosu.
- **Walidacja przy starcie.** Zdublowany `CAM{n}_KEY`, klucz spoza `[a-z0-9_]` albo port spoza
  1..65535: kamera jest pomijana, błąd w logu i w `/health`. Pozostałe kamery działają.
- **Endpoint dla serwisu publikującego** (tylko sieć Docker, bez tokenu):

  | Metoda | Ścieżka | Odpowiedź |
  |---|---|---|
  | GET | `/cameras` | `[{"id": "1", "key": "podjazd", "name": "Podjazd", "ha_entity": "camera.podjazd", "classes": "0,2,3,5,7"}, ...]` |

  Bez portów, adresów i haseł kamer. Serwis publikujący pobiera listę przy starcie
  i co 5 minut. Nowa kamera: publikuje jej discovery. Kamera usunięta z listy: czyści jej
  tematy (pusty retained ładunek), więc HA usuwa urządzenie.
  Jeśli serwis publikujący jest częścią `camera-ai-detector`, endpoint nie jest potrzebny.

### Ładunek zdarzenia (wspólny dla wszystkich tematów stanu)

JSON, wszystkie pola **płaskie** (napisy albo liczby, bez list i słowników), bo atrybuty
trafiają do ESPHome jako napisy:

| Pole | Typ | Przykład | Opis |
|---|---|---|---|
| `camera_id` | str | `"1"` | jak w `/trigger/{camera_id}` |
| `camera_key` | str | `"podjazd"` | `CAM{n}_KEY` |
| `camera` | str | `"Podjazd"` | `CAM{n}_NAME` |
| `ha_entity` | str | `"camera.podjazd"` | `CAM{n}_HA_ENTITY`; `""`, gdy brak |
| `time` | str | `"2026-11-30T21:14:05+01:00"` | ISO 8601 ze strefą |
| `event_id` | str | `"9f86d081884c7d659a2feaa0c55ad015"` | |
| `reason` | str | `"motion"` | `motion` / `manual` |
| `source` | str | `"binary_sensor.pir_altana"` | czujnik, który wyzwolił analizę; `""`, gdy brak (np. przycisk) |
| `count` | int | `2` | liczba obrazów, 1..8 |
| `classes` | str | `"0\|2"` | klasy COCO rozdzielone `\|`, `-1` = cała klatka |
| `labels` | str | `"osoba\|samochód"` | polskie nazwy, małe litery, w tej samej kolejności |
| `confidences` | str | `"87\|65"` | pewność w procentach (int) |
| `url_base` | str | `"https://10.50.0.41:5050/events/9f86…"` | obraz n: `{url_base}/{n}.jpg` |

Polskie nazwy klas: 0 osoba, 1 rower, 2 samochód, 3 motocykl, 5 autobus, 7 ciężarówka,
15 kot, 16 pies. Inne klasy: nazwa angielska z modelu.

### Tematy

| Temat | Retain | Treść |
|---|---|---|
| `camai/status` | tak | `online` / `offline` (LWT, ustawiony przy połączeniu) |
| `camai/cam/<key>/event` | tak | ładunek ostatniego zdarzenia kamery |
| `camai/recent/<k>/event` | tak | ładunek k-tego najnowszego zdarzenia ze wszystkich kamer, k = 1..`RECENT_SLOTS` |
| `camai/cam/<key>/analyze` | nie | komenda przycisku, treść `PRESS` |

Kolejność publikacji nowego zdarzenia: najpierw zapis plików (sekcja 2), potem
`camai/cam/<key>/event`, potem przesunięcie slotów: slot k dostaje dawny slot k-1,
slot 1 dostaje nowe zdarzenie. Publikuj wszystkie sloty. Stan slotów trzymaj na wolumenie,
żeby po restarcie serwisu przesuwanie zaczynało się od właściwego stanu.

Pusty slot (zaraz po instalacji): ładunek z `count: 0`, `time: ""` i pustymi napisami.

### Discovery

Format „device discovery” (jeden temat konfiguracji na urządzenie, HA 2024.11+).
Używaj `default_entity_id` (nie przestarzałego `object_id`, usuniętego w HA 2026.4).
Konfigurację publikuj z `retain` przy starcie oraz ponownie po komunikacie `online`
na `homeassistant/status` (restart HA).

**Urządzenie per kamera**: temat `homeassistant/device/camai_<key>/config`

```json
{
  "dev": { "ids": ["camai_<key>"], "name": "Detekcja <NAME>", "sa": "<obszar z HA albo pominięte>", "mf": "camera-ai-detector", "via_device": "camai" },
  "o": { "name": "camera-ai-detector" },
  "avty_t": "camai/status",
  "cmps": {
    "detection": {
      "p": "sensor",
      "unique_id": "camai_<key>_detection",
      "default_entity_id": "sensor.detekcja_<key>",
      "name": "Detekcja",
      "device_class": "timestamp",
      "stat_t": "camai/cam/<key>/event",
      "val_tpl": "{{ value_json.time if value_json.time else None }}",
      "json_attr_t": "camai/cam/<key>/event",
      "icon": "mdi:cctv"
    },
    "analyze": {
      "p": "button",
      "unique_id": "camai_<key>_analyze",
      "default_entity_id": "button.detekcja_<key>_analizuj",
      "name": "Analizuj teraz",
      "cmd_t": "camai/cam/<key>/analyze",
      "icon": "mdi:image-search"
    }
  }
}
```

**Urządzenie zbiorcze**: temat `homeassistant/device/camai/config`, z czujnikami
slotów k = 1..`RECENT_SLOTS`:

```json
{
  "dev": { "ids": ["camai"], "name": "Detekcja kamer", "mf": "camera-ai-detector" },
  "o": { "name": "camera-ai-detector" },
  "avty_t": "camai/status",
  "cmps": {
    "recent_1": {
      "p": "sensor",
      "unique_id": "camai_recent_1",
      "default_entity_id": "sensor.detekcja_ostatnia_1",
      "name": "Ostatnia detekcja 1",
      "device_class": "timestamp",
      "stat_t": "camai/recent/1/event",
      "val_tpl": "{{ value_json.time if value_json.time else None }}",
      "json_attr_t": "camai/recent/1/event",
      "icon": "mdi:cctv"
    }
  }
}
```

Usunięcie kamery z konfiguracji: opublikuj pusty retained ładunek na jej temacie
discovery i tematach stanu (HA usuwa wtedy urządzenie). Zmniejszenie `RECENT_SLOTS`:
ponowna publikacja konfiguracji zbiorczej bez nadmiarowych slotów.

### Wynikowe encje (na tym opiera się kontroler)

| Encja | Stan | Atrybuty |
|---|---|---|
| `sensor.detekcja_<key>` | czas ostatniego zdarzenia kamery | pola ładunku |
| `sensor.detekcja_ostatnia_<k>` | czas k-tego najnowszego zdarzenia | pola ładunku (z `camera`) |
| `button.detekcja_<key>_analizuj` | – | – |

Te nazwy encji i atrybutów są **kontraktem**. Kontroler subskrybuje je po nazwie.

## 4. Strona HA (do dokumentacji detektora)

- Integracja MQTT z brokerem (np. dodatek Mosquitto). Encje pojawiają się same.
- Jedna sparametryzowana komenda i jedna automatyzacja dla wszystkich kamer zamiast
  osobnych `rest_command` per kamera. Przypisanie czujników do kamer jest w jednym
  słowniku; nowy czujnik albo kamera to jedna linia.

```yaml
rest_command:
  camai_trigger:
    url: >-
      https://<IP_SERWERA>:5050/trigger/{{ camera_id }}?source={{ source }}
    method: POST

automation:
  - alias: Kamery AI - wyzwalanie analizy
    mode: parallel
    triggers:
      - trigger: state
        entity_id:
          - binary_sensor.altana_motion
          - binary_sensor.pir_altana
          - binary_sensor.podjazd_motion
        to: "on"
    variables:
      cameras:                         # czujnik → numer kamery (CAM{n})
        binary_sensor.altana_motion: 3
        binary_sensor.pir_altana: 3
        binary_sensor.podjazd_motion: 1
    conditions:
      - "{{ trigger.entity_id in cameras }}"
    actions:
      - action: rest_command.camai_trigger
        data:
          camera_id: "{{ cameras[trigger.entity_id] }}"
          source: "{{ trigger.entity_id }}"
```

Jedna czujka może wyzwalać kilka kamer: wtedy wartością w słowniku jest lista, a akcja
to `repeat: for_each` po tej liście. Tłumienie w detektorze sprawia, że ruch z kamery i PIR
w tej samej chwili dają jedną analizę.

Automatyzację alertu na ekranie (uzbrojenie, obecność domowników) opisuje dokumentacja
legrandControl2. Detektor nie musi o niej wiedzieć.

## Kryteria akceptacji

Przy włączonym TLS w poleceniach niżej `http://localhost:5050` zamień na
`https://localhost:5050` z `--cacert <plik CA>` (bez `-k`, weryfikacja certyfikatu jest częścią testu).

```bash
# 0. lista kamer: dopisanie CAM7_PORT/CAM7_NAME w .env i restart stosu (bez zmian
#    w docker-compose.yml) daje kamerę 7 w /cameras i jej urządzenie w HA;
#    usunięcie CAM7_* i restart usuwa urządzenie z HA
docker compose exec ha-notifier python -c "import httpx;print(httpx.get('http://camera-ai-detector:5050/cameras').text)"

# 0a. powiązanie: CAM1_HA_ENTITY=camera.podjazd → urządzenie "Detekcja <nazwa z HA>"
#     w obszarze kamery, ha_entity w atrybutach; nieistniejąca encja → "Detekcja <CAM1_NAME>",
#     ostrzeżenie w /health

# 1. encje po starcie: w HA są urządzenia "Detekcja <NAME>" dla każdego CAM{n}_PORT
#    i "Detekcja kamer" z RECENT_SLOTS czujnikami; stan "nieznany" przed pierwszym zdarzeniem
mosquitto_sub -h <broker> -t 'homeassistant/device/camai#' -v -C 2

# 2. zdarzenie z detekcją
curl -X POST http://localhost:5050/trigger/1
mosquitto_sub -h <broker> -t 'camai/#' -v -W 10
# camai/cam/<key>/event i camai/recent/1/event mają ten sam event_id;
# count == liczba elementów w classes/labels/confidences;
# sensor.detekcja_<key> w HA ma nowy czas i atrybuty

# 3. przesuwanie slotów: po drugim zdarzeniu (inna kamera) recent/2 == poprzedni recent/1

# 4. obraz (z tokenem 200, bez tokenu albo ze złym 401)
curl -s -o /dev/null -w '%{http_code}\n' "<url_base>/1.jpg"                                   # 401
curl -s -o /dev/null -w '%{http_code}\n' -H "Authorization: Bearer zly" "<url_base>/1.jpg"    # 401
curl -sD - -H "Authorization: Bearer $IMAGE_TOKEN" "<url_base>/1.jpg" -o 1.jpg
# 200, Content-Type: image/jpeg, Content-Length obecny
python -c "from PIL import Image;i=Image.open('1.jpg');print(i.size,i.info.get('progressive'))"
# (360, 360) None

# 5. walidacja ścieżki
A="Authorization: Bearer $IMAGE_TOKEN"
curl -s -o /dev/null -w '%{http_code}\n' -H "$A" http://localhost:5050/events/../app.py/1.jpg   # 404
curl -s -o /dev/null -w '%{http_code}\n' -H "$A" "<url_base>/9.jpg"                              # 404

# 6. tryb wymuszony bez obiektów (kamera na pusty kadr)
curl -X POST "http://localhost:5050/trigger/1?force=true&reason=manual"
# zdarzenie z count=1, classes=-1, labels=kadr, reason=manual

# 7. przycisk: naciśnięcie button.detekcja_<key>_analizuj w HA daje zdarzenie z reason=manual, source=""

# 7a. źródło i tłumienie
curl -X POST "http://localhost:5050/trigger/1?source=binary_sensor.pir_altana"     # queued
curl -X POST "http://localhost:5050/trigger/1?source=binary_sensor.altana_motion"  # skipped (< TRIGGER_COOLDOWN)
# jedno zdarzenie, source=binary_sensor.pir_altana
curl -X POST "http://localhost:5050/trigger/1?source=../../x"                      # queued, source=""

# 7b. sortowanie: na kadrze z samochodem (pewność 90%) i osobą (60%) osoba ma n=1
# 7c. klasy per kamera: CAM1_CLASSES=2 → osoba na kamerze 1 nie daje zdarzenia,
#     samochód daje; inne kamery nadal używają TARGET_CLASSES
# 7d. TLS: openssl s_client -connect <host>:5050 -CAfile <CA> -verify_return_error
#     kończy się "Verify return code: 0 (ok)", a certyfikat ma SAN z hostem PUBLIC_BASE_URL

# 8. restart HA: encje wracają z ostatnim stanem (retain), bez nowego zdarzenia
# 9. zatrzymanie detektora: encje "niedostępne" (LWT)
# 10. retencja: obraz zdarzenia nadal w slocie recent zwraca 200; zdarzenie spoza
#     ostatnich 3 kamery i spoza slotów zwraca 404
```

- Push do aplikacji mobilnej działa jak przed zmianą, także przy niedostępnym brokerze.
- Brak `PUBLIC_BASE_URL`, `MQTT_HOST` albo `IMAGE_TOKEN` jest widoczny w `/health`.
- `grep -r "$IMAGE_TOKEN"` po logach kontenerów i `mosquitto_sub -t 'camai/#'` nie znajduje tokenu.
