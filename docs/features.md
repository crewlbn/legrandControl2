# Funkcje

Grupy specjalne i funkcje urządzenia. Jak je dodać do urządzenia: [configuration.md](configuration.md).


## Wywóz śmieci
(grupa `type: waste`): każda frakcja to pozycja z datą z sensora integracji Waste Collection Schedule (stan `on Wed, 09.12.2026` albo data ISO). Ekran frakcji: data względna w środku (`DZIŚ`, `JUTRO`, `POJUTRZE`, dzień tygodnia do 6 dni, `ZA 10 DNI`), nazwa, pod nią data (`PT 11.12`). Przypomnienia: `POJUTRZE` i `JUTRO` przez cały dzień, `DZIŚ` do `today_until` (odbiór rano); kilka frakcji tego samego dnia razem (`JUTRO: PAPIER · SZKŁO`, dłuższa lista `ZMIESZANE +2`). Pokazują je wygaszacz (linia informacji w kolorze akcentu, po alarmach, przed wydarzeniami) i status grupy: dzień i kolorowe kropki frakcji (`JUTRO ○ ●`; bez przypomnienia najbliższy wywóz). Kolory (`color` frakcji): bio i zielone brąz, metale i tworzywa żółty, szkło zielony, papier niebieski, zmieszane pusty krążek (`empty`), pozostałe szare; ta sama kropka stoi przed nazwą na ekranie frakcji. Dzień przed wywozem od `wake_hour` przypomnienie raz budzi ekran i otwiera frakcję. OK na frakcji z przypomnieniem (pigułka `PRZYPOMNIENIE`) = `WYSTAWIONE` dla wszystkich frakcji tego dnia (pamiętane po restarcie), drugie OK cofa.


## Energia
Grupa ENERGIA (`type: energy`) pokazuje stan bieżący z sensorów mocy w HA (kW), np. FoxESS: `grid_consumption_power` (pobór), `feedin_power` (oddawanie), `pv_power`, `load_power`, `energy_generated` (kWh dziś). Ten sam model działa z innym źródłem (Modbus, licznik Shelly), wystarczy zmienić id encji.
* **SIEĆ:** łuk dwukierunkowy na skali 270°, zero u góry: pobór rośnie w lewo (koral, nie czerwień alarmu), oddawanie w prawo (kolor akcentu). Skala pierwiastkowa (małe moce widoczne), koniec łuku = `import_max` / `export_max`. Szara kreska = bilans sprzed `trend_min` minut (urządzenie trzyma bufor próbek), więc trend widać po położeniu łuku względem kreski. Środek: moc bez znaku, `POBÓR` / `ODDAWANIE` / `BILANS ZEROWY`, podpis `PV · DOM`.
* **Podpowiedź:** `NADWYŻKA` przy oddawaniu od `surplus_kw` (dobry moment na pranie), `DUŻY POBÓR` od `import_warn_kw` (wstrzymaj duże odbiorniki), histereza `hyst_kw`. Widać ją w pigułce SIECI, w statusie grupy, na wygaszaczu (po alarmach i śmieciach) i w tle pierścienia LED (nadwyżka: akcent jaśniej, duży pobór: koral). Nie budzi ekranu.
* **PRODUKCJA** (gdy `pv`): łuk liniowy 0..`pv_max`, podpis `DZIŚ 11.4 kWh`.
* **ZUŻYCIE** (gdy `load`): łuk liniowy 0..`load_max` z dwóch odcinków: najpierw część pokrywana przez panele (akcent), dalej część z sieci (koral); podpis `PANELE 0.4 · SIEĆ 1.8 kW` (albo `PANELE 100 %`).
* **Brak danych:** brak nowej wartości przez `stale_min` minut albo encja niedostępna (np. inwerter wyłączony w nocy, dane z chmury): łuk znika, `--`, `BRAK DANYCH`, `DANE Z 22:10`; podpowiedź znika. To nie jest alarm.
* **Magazyn energii:** planowany (`battery_power`, `battery_soc`), jeszcze bez obsługi.


## Detekcja z kamer
Grupa DETEKCJA ([konfiguracja](configuration.md#detekcja-z-kamer)): pozycja pokazuje ikonę klasy pierwszego obiektu, kamerę, etykiety (`osoba, samochód`), czas względny i liczbę obiektów. OK otwiera podgląd na osobnej stronie: wycinek obiektu na cały ekran, u góry kamera i godzina, u dołu klasa i pewność, segmenty pierścienia = pozycja obiektu (na ciemnej obwódce od krawędzi ekranu).
* Alert (akcja HA `show_detection`): pigułka ALERT, bieżący segment, pigułka i pierścień LED (oddech) w kolorze klasy bieżącego obiektu; zamyka się po `alert_timeout`, OK albo powrotem.
* Obrazy pobiera i dekoduje osobne zadanie (ESP-IDF `esp_http_client`, JPEGDEC; dwa bufory 360 x 360 w PSRAM): sieć i niedostępny detektor nie blokują ekranu. Przy szybkim obrocie pobierany jest tylko ostatni wybrany obiekt, poprzedni obraz zostaje do załadowania następnego (mały spinner na środku).
* Błąd (401, 404, brak połączenia, błąd TLS): `OBRAZ NIEDOSTĘPNY`, etykiety zostają; przyczyna w logu `[det]`.

## Kalendarz
(`type: calendar`) to cała grupa: urządzenie co 5 minut wywołuje `calendar.get_events` (zakres `hours` od teraz) i składa wydarzenia ze wszystkich podanych kalendarzy w jedną listę po czasie. Każde wydarzenie to jedna pozycja w grupie (liczba pozycji zmienia się sama, max 12). Ekran wydarzenia: dzień u góry (`DZIŚ` w kolorze akcentu, `JUTRO`, `PN 16.03`), pod nim czas: względny dla najbliższych (`ZA 25 MIN`, do `rel_hours` godzin), dalej godzina (`15:40`), trwające `DO 10:10` z pigułką `TERAZ`, całodniowe `CAŁY DZIEŃ`; niżej tytuł (skrócony). OK = szczegóły: dzień i godziny w napisie nad (akcent), w ramce pełny tytuł, miejsce i opis (4 linie na stronę); obrót przewija strony; wejście sygnalizują jaśniejszy segment pierścienia, przygaszona nazwa grupy i pigułka w akcencie (`SZCZEGÓŁY` albo strona `1 / 3`), jak przy edycji; OK lub BACK zamyka. Brak wydarzeń: `BRAK WYDARZEŃ`. Emoji i znaki spoza czcionek są pomijane. Czas z HA (`time: homeassistant`, Europe/Warsaw). Wymaga zgody na akcje HA ([build.md](build.md)); błąd widać w logu `[cal]`. Obecnie jedna grupa kalendarza na urządzenie.


## Prognoza
(pozycja `forecast: weather.*`, styl tarczy zegarka): co 30 minut `weather.get_forecasts` (godzinowa i dzienna; HA przycina odpowiedź do 13 godzin i 6 dni). Trzy pozycje, tylko odczyt; środek ekranu jak w innych encjach (ikona, duża wartość, nazwa, podpis), wokół węzły na okręgu i pierścień prognozy (łuk temperatur w kolorze akcentu, cieplej = jaśniej, albo słupki opadów):
* **TEMPERATURA:** 12 kolejnych godzin na pozycjach tarczy zegara (węzeł bieżącej godziny w pigułce), środek: teraz, warunki, `MAX · MIN` dnia.
* **OPADY:** 12 godzin, opad w mm przy godzinach z deszczem i słupki na pierścieniu, środek: suma 12 h, `DESZCZ` / `PADA` / `BEZ OPADÓW` i `OD 14:00` / `DO 16:00`.
* **NASTĘPNE DNI:** dziś (u góry, w pigułce) i 5 kolejnych dni co 60 stopni, środek: dziś max, warunki, min.
Kolory łuku temperatur: kolor akcentu (cieplej = jaśniej) albo skala ciepło-zimno (błękit, szary, koral); przełącznik „Prognoza: kolory ciepło-zimno” w HA i pozycja KOLORY (kategoria PROGNOZA) w grupie USTAWIENIA. Ekran grupy i wygaszacz (gdy nie ma alarmu ani wydarzenia) pokazują nadchodzące opady.


## Kolor akcentu
(pozycja KOLOR AKCENTU w grupie USTAWIENIA i encja `number` „Kolor akcentu (odcień)” w HA, suwak 0-355°): dowolny odcień przy stałym nasyceniu i jasności. Na ekranie pierścień to koło barw (0° = czerwień u góry) ze znacznikiem wybranego odcienia, w środku nazwa najbliższej barwy w tym kolorze i `ODCIEŃ 200°`. OK = edycja, obrót zmienia odcień co 5° (w kółko), UI przyjmuje kolor po chwili bez obrotu, OK / BACK kończy. Zmienia akcent całego UI (pierścienie, fokus, wartości, „DZIŚ”, ikony grup). Odcienie ok. 0-60° (czerwień, pomarańcz, żółć) mylą się z kolorami alarmów. Wybór jest zapamiętywany po restarcie.


## Wygaszacz
(`legrandcontrol: saver:` i grupa `type: saver`): po `Wygaszacz po` minutach bez obrotu i naciśnięcia (nie w trybie edycji) pokazuje dzień tygodnia i datę, dużą godzinę, temperaturę w domu (`temp_in` + `temp_in_attribute`) i na zewnątrz (`temp_out`) oraz jedną linię: alarm (z pierścieniem w kolorze alarmu) albo najbliższe wydarzenie z kalendarza. Podświetlenie przyciemnia się do `Jasność wygaszacza`, a po `Wyłącz ekran po` minutach gaśnie (0 = nigdy). Pierwszy obrót lub naciśnięcie tylko budzi ekran: powrót do encji z alarmem, bez alarmu do ekranu grup. Nowy alarm, awaria lub ostrzeżenie (np. przeszkoda w bramie, otwarte okno, otwarta brama), budzi ekran sam; pozycje z `saver_ignore: true` i brak połączenia z HA nie budzą. Trzy ustawienia to encje `number` w HA (Konfiguracja urządzenia) i pozycje w grupie USTAWIENIA. Treść przesuwa się co minutę o 1-2 px (bez powidoków).


## Ustawienia urządzenia w HA
(Ustawienia → Urządzenia → urządzenie → Konfiguracja): `Display Backlight` (podświetlenie), `Wygaszacz po`, `Jasność wygaszacza`, `Wyłącz ekran po`, `Kolor akcentu (odcień)`, `Jasność pierścienia LED` (number, domyślnie 70%), `Prognoza: kolory ciepło-zimno` (switch). Diagnostyka: `Wi-Fi sygnał`, `Wi-Fi sieć`, `Wi-Fi adres IP`. Te same ustawienia są w grupie USTAWIENIA na ekranie (działają też bez HA) i przetrwają restart.


## Alarmy
są rozpoznawalne bez koloru: pigułka ma znak przed napisem (trójkąt = UWAGA / OKNO / OFFLINE, ośmiokąt = AWARIA / PRZESZKODA), tak samo linia alarmu na wygaszaczu, a segment grupy lub encji z alarmem na pierścieniu nawigacji jest nacięty (odcinki 5°, między nimi ten sam kolor w połowie jasności; kropka grupy jest grubsza). Kolor (amber / crimson) tylko to wzmacnia, więc kolor akcentu może być dowolny.


## Stan UI dla wskaźników poza ekranem
(przygotowanie pod pierścień LED pod enkoderem): po każdym odświeżeniu ekranu `ui_render` wypełnia `ui_state` (`legrandcontrol2/ui_hooks.h`: poziom, grupa i pozycja, rodzaj i stan encji, wartość 0-100, kolor akcentu, najgorszy alarm i alarm każdej grupy, łączność, wygaszacz) i woła `ui_state_fn`, jeśli pakiet go ustawił.
Encja, której nie ma w HA albo jest niedostępna, pokazuje `--`, a OK jest na niej ignorowane (powód w logu `[enter]`). Długie nazwy są skracane z `...`.


## Pierścień LED
Ten sam język co pierścienie na ekranie (ten sam język co pierścienie na ekranie, kąty od góry zgodnie z ruchem wskazówek zegara):
* tło: wszystkie diody zawsze słabo w kolorze akcentu (w nocy widać pokrętło); wygaszacz ciemniej, zgaszony ekran jeszcze ciemniej, ale nigdy całkiem;
* fokus: jasny punkt pod segmentem z fokusem na ekranie (między diodami dzielony proporcjonalnie, płynny przy obrocie); pozycja „powrót do grup” szara;
* encja włączona / otwarta: cały pierścień jaśniej, w ruchu trochę jaśniej; wybór z 2 opcji: połowa pierścienia;
* energia (SIEĆ): diody od góry w lewo (pobór, koral) albo w prawo (oddawanie, akcent); tło przy nadwyżce jaśniej, przy dużym poborze koral;
* edycja: wartość jako wypełnienie 7 diod (lewy dół → góra → prawy dół, jak łuk 270°), termostat: wypełnienie = temperatura aktualna, biała dioda = zadana; kolor akcentu: cały pierścień w wybranym odcieniu;
* alarmy: dioda pod segmentem z alarmem oddycha cały czas (UWAGA amber co 3 s, AWARIA crimson co 1,6 s); na wygaszaczu oddycha cały pierścień (jak pierścień alarmu wygaszacza), także przy zgaszonym ekranie.

Jasność pracy: pozycja JASNOŚĆ w grupie USTAWIENIA (kategoria PIERŚCIEŃ LED) i encja HA `Jasność pierścienia LED` (domyślnie 70%).
Połączenie i kalibracja: [hardware.md](hardware.md).
