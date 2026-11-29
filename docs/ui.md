# Obsługa interfejsu (XMB, styl OLED Stealth, układ zoom)
Jeden ekran. Na krawędzi cienki pierścień nawigacji (segmenty z ostrymi końcami), w środku pierścień treści (pełny okrąg), a w centrum ikona, wartość lub duża ikona stanu, nazwa, mały podpis i opcjonalna pigułka (`GRZEJE`, `OKNO`, `PRZESZKODA`, `OFFLINE`, `EDYCJA`...).
* **Pierścień treści = czy encją da się sterować.** Encje tylko do odczytu (czujniki, status połączenia, kalendarz) nie mają okręgu. Wyjątek: prognoza ma własny pierścień z odcinków (łuk temperatur, słupki opadów), wyraźnie inny niż ciągły okrąg sterowania.
  * Wartość (ściemniacz, roleta, termostat): górne 270° to skala z wypełnieniem, dolne 90° jest przyciemnione (poza skalą). Termostat: duża wartość = temperatura zadana, podpis `TERAZ 21.4°`, łuk = temperatura aktualna, biała kreska = zadana (w edycji przesuwa się kreska).
  * Stan on/off (przełącznik, światło bez ściemniania, brama): cały okrąg zapalony = włączone / otwarte, zgaszony = wyłączone / zamknięte, przygaszony = brama w ruchu lub zatrzymana. Zamiast napisu duża ikona stanu, pod nazwą mały podpis (`WŁ.`, `ZAMKNIĘTA`...).
* **Poziom 0 (grupy):** pierścień dzieli się na równe segmenty grup, jasny = bieżąca grupa. Środek: ikona grupy nad środkiem, nazwa grupy na środku (jak wartość encji) i status pod nią (`WŁĄCZONE: 2 / 4`, `OTWARTE: 1 / 3`, `WSZYSTKIE ZAMKNIĘTE`, temperatura termostatu i cel, wartość pierwszego czujnika i nadchodzące opady, `DZIŚ: 3 · 14:30` dla kalendarza, `POŁĄCZONO`). Pigułka: `AWARIA`, `UWAGA`, `OFFLINE` albo `GRZEJE`. Obrót zmienia grupę, kliknięcie wchodzi do grupy.
* **Wejście do grupy:** segment grupy płynnie rośnie na prawie cały obwód i dzieli się na encje, pozostałe grupy zmniejszają się do kropek w luce. Kropki mają kolor alertu swojej grupy (amber / crimson).
* **Poziom 1 (encje):** obrót zmienia encję. Luka z kropkami to ostatnia pozycja cyklu: "powrót do grup" (środek pokazuje `GRUPY`, kliknięcie wraca). Kliknięcie na encji: przełączenie (światło, gniazdko), otwórz/zamknij/zatrzymaj (brama) albo edycja (ściemniacz, roleta, termostat). Długie przytrzymanie = powrót do grup.
* **Poziom 2 (edycja):** grubszy, jaśniejszy łuk wartości i pigułka `EDYCJA`. Obrót zmienia wartość (1% lub 0,5°; ustawienia: o krok, kolor akcentu: kolejny kolor z podglądem), wysyłka do HA 250 ms po zatrzymaniu pokrętła. Kliknięcie lub długie przytrzymanie zatwierdza. W kalendarzu poziom 2 to szczegóły wydarzenia (obrót przewija strony).
* Obrót i nawigacja nigdy nie wysyłają komend do HA.
* Offline HA: wartości `--`, segmenty i kropki amber, pigułka `OFFLINE`, OK ignorowane (poza ustawieniami lokalnymi).
* Brak aktywności: wygaszacz ([features.md](features.md#wygaszacz)); pierwszy obrót lub naciśnięcie tylko budzi ekran.

**Układy `dual` i `single` (WIP/POC):** zostają do porównań, nie są rozwijane ani testowane na sprzęcie. `dual` = osobny zewnętrzny pierścień grup, `single` = jeden pierścień encji i pager grup (max 8 grup). Oba używają widżetów `lv_arc`, więc nie mają optymalizacji z `ring.h`.

**Symulator** ([build.md](build.md#symulator)): `LEFT/RIGHT` grupa, `UP/DOWN` encja (w edycji: wartość), `ENTER` OK, `ESC` BACK, `D` odłącz HA, `N` wartość NAN, `A` scenariusz alarmów. Wydajność w symulatorze nie odpowiada ESP32.

Uzasadnienie projektu, siatka pionowa i wartości wydajności: [ux-oled-stealth.md](ux-oled-stealth.md).
