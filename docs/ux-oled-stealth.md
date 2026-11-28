# OLED Stealth: raport UX (źródło: `.claude/skills/round-ux-design-rules`)

## Obowiązkowe sprawdzenie UX
1. **Styl i paleta:** OLED Stealth (pokój nocą, ramka okrągła). Tło `#000000`. Szarości z chłodnym odcieniem slate: `#1E2736` (segment nieaktywny), `#0F141C` (tor łuku), tekst `#F1F5F9` / `#94A3B8` / `#64748B`. Jedyny akcent `#0EA5E9` (edycja `#7DD3FC`). Ostrzeżenie `#F59E0B`, awaria `#EF4444`. Reguła 90-9-1: akcent jest tylko na fokusowanym segmencie i łuku wartości.
2. **Punkt skupienia (0,5 s):** jedna encja w centrum: ikona MDI, wartość 72 px, nazwa.
3. **Nawigacja i grupowanie:** obrót/LEFT-RIGHT = grupa, UP-DOWN = encja, OK = przełącz lub edycja, BACK = wyjście. Fokus a edycja różnią się: łuk 10 -> 16 px, jaśniejszy akcent, pigułka `EDYCJA`, wygaszony pasek grup.

## Geometria (wyliczona)
- Pierścień zewnętrzny: Ø356 (R=178, margines 2 px od krawędzi 360). N równych segmentów, przerwa 4°, segment fokusu 8 px, pozostałe 4 px. Start u góry (270°). Segment amber/crimson dla alertu.
- Łuk wartości: R_in = R_out - padding = 178 - 20 = 158 -> Ø316, grubość 10 px (edycja 16), zakres 270° (135°->45°).
- Obszar treści: R = 158 - 10 - 6 = 142 px. Wszystkie elementy mieszczą się w tym kole.
- Typografia (skala ~1,3x): 16 (meta, pigułka, pasek) -> 22 (nazwa) -> 28 (jednostka) -> 36 (stany słowne) -> 72 (wartość). Stosunek sąsiednich poziomów >= 1,27. Nunito ma cyfry tabelaryczne (600/1000 em), więc wartości się nie przesuwają.
- Siatka pionowa (`legrandcontrol2/grid.yaml`, środki optyczne, y od środka): T -108 nazwa grupy, R1 -88 napis nad (pomieszczenie, WI-FI), R2 -58 mała ikona / dzień / ikona grupy, **R0 +4 jeden element skupiający** (liczba, słowo, duża ikona, nazwa grupy; środek optyczny całego stosu), R3 +60 nazwa / status grupy (`f_name` 22), R4 +84 podpis (`f_cap` 16), R5 +112 pigułka. Odstępy tuszu: ikona–element skupiający ok. 25 px, element skupiający–nazwa ok. 22 px. Rzędy mają stałe role i czcionki; szerokości z cięciwy koła r = 143 px. Ekran grupy: ikona w R2, nazwa grupy w R0 (`f_word` 36), status w R3 (przy wejściu w grupę środek zmienia się z nazwy grupy na treść encji). Wygaszacz ma własny układ symetryczny wokół godziny (data -66, godzina 0, temperatury +66, alarm +98) w tych samych rolach czcionek.
- Pigułka: `radius: 999`, padding 12 x 3. Negatywna przestrzeń: ok. 60% koła wolne.
- Brak scrollbarów: `scrollable: false`, `scrollbar_mode: OFF`, `pad_all: 0`, `border_width: 0` na stronie i kontenerach.

## Odstępstwa od promptu (do decyzji)
- Pasek grup pokazuje tylko bieżącą grupę z szewronami `‹ ›`. Sąsiednie nazwy nie mieszczą się: przy y=-106 szerokość koła wynosi ok. 170 px.
- Sprzęt ma jeden enkoder. Dlatego zostają trzy poziomy: 0 = oś grup, 1 = oś encji, 2 = edycja. W symulatorze klawisze LEFT/RIGHT i UP/DOWN działają bezpośrednio. UP/DOWN przełącza na poziom 1, a ENTER na poziomie 0 tylko przechodzi do poziomu 1.
- Alert encji jest oznaczony kolorem segmentu i pigułką, bez dodatkowych kropek.

## Aktualizacja: układy pierścieni (`dual`, `single` = WIP/POC), role kolorów, powrót do grup
- **Trzy układy** (`single`, `dual`, `zoom`) wybierane substytucją `layout` (w `sdl_sim.yaml` i `legrandcontrol2.yaml`, albo `esphome -s layout single ...`):
  - `dual`: pierścień zewnętrzny R=178 = grupy (do 16), wewnętrzny R=167 = encje, łuk wartości R=148 (8 px, edycja 14 px). Strefa treści R~134.
  - `single`: jeden pierścień encji (R=178), pager kresek i chip z nazwą grupy na górze (do 8 grup). Strefa treści R~142.
  Geometria jest w `legrandcontrol2/layout_dual.yaml` i `layout_single.yaml`.
- **Poziom przewijania (dual):** poziom 0 = jasny pierścień grup, przygaszony pierścień encji; poziom 1 odwrotnie; edycja = oba przygaszone, łuk wartości jasny.
- **Alert grupy (dual):** segment grupy ma kolor najgorszego alertu w grupie (crimson > amber). Offline HA koloruje wszystkie segmenty amber.
- **Role kolorów:** `role: light|cover|heat|cool|energy|system` w `group_card`, kolory w `theme.yaml` (`c_role_*`). Akcent ekranu = kolor roli bieżącej grupy. Amber i crimson tylko dla alertów.
- **Powrót do grup:** `cur_item = -1`, segment 12° na godzinie 12:00 pierścienia encji (20° zarezerwowane, encje dzielą 340°). Cykl ma N+1 pozycji. OK na nim wraca na poziom 0, nic nie wysyła do HA. Długie przytrzymanie / ESC działają jak wcześniej.

## Układ `zoom` (jeden pierścień, animowany)
- **Poziom 0:** N równych segmentów grup (przerwy 4°), fokus = jasny segment.
- **Wejście w grupę:** segment grupy rośnie na `360° - luka` i dzieli się na encje (animacja `zoom_anim_ms`, domyślnie 240 ms, ease-out). Pozostałe grupy zmniejszają się do kropek w luce. Kropki idą w kolejności cyklicznej: po dużym łuku grupa g+1, g+2, ..., g-1.
- **Luka = ostatni element grupy = powrót do grup.** Obrót na lukę rozjaśnia kropki, środek pokazuje `GRUPY`, OK wraca na poziom 0 (łuk zwija się z powrotem). Przy jednej grupie luka ma marker 12°.
- **Wzrost łuku:** `zoom_anchor: 0` symetrycznie wokół dawnego środka segmentu (luka naprzeciw), `1` luka tuż przed dawnym początkiem segmentu.
- **Wiele grup:** kropka ma `min(zoom_dot_max, 54° / (1,5 * (G-1)))`, nie mniej niż 1,5°. Żadna grupa nie znika.
- **Alerty:** kropki grup mają kolor alertu (amber/crimson), więc alert w innej grupie jest widoczny na poziomie encji.
- **Kolory ról:** domyślnie jeden akcent. Paleta wielokolorowa jest w komentarzach `theme.yaml`.
- Animacja kątów jest w pełnych stopniach (LVGL 9), ok. 3 px na stopień przy R=178.

## Wydajność układu zoom (ESP32-S3, pomiary użytkownika)
- `lv_arc` w LVGL 9 maskuje każdy łuk po całym przecięciu obszaru przerysowania z kwadratem pierścienia, niezależnie od długości łuku. Przy ~23 łukach wejście/wyjście z grupy kosztowało 90-124 ms na klatkę.
- `ring.h` rysuje pierścień jedną funkcją w kubełkach kątowych z przycinaniem i unieważnia tylko kubełki, przez które przesunęły się końce łuków. Najlepszy podział: 6 kubełków (render 50-66 ms na klatkę przy pełnym ekranie, ~40 ms sam pierścień). Więcej kubełków lub prostokątów = więcej narzutu, mniej = za duże prostokąty.
- Łuki pojawiające się i znikające przenikają (krycie 0-255) zamiast zmieniać kolor. Zmiana fokusu encji/grupy ma krótkie przejście koloru i grubości (2/3 czasu animacji).
- Układy `dual` i `single` są WIP/POC i nie mają tej optymalizacji.

## Pierścień treści i spójność łuków
- Wszystkie łuki mają ostre końce (zaokrąglenia wyglądały na przesunięte i źle w animacji). Grubość zostaje hierarchiczna: nawigacja 4/8 px, treść 10/16 px. Aktualna temperatura termostatu to pogrubiona kreska w poprzek łuku, nie kropka.
- Pierścień treści to pełny okrąg Ø316, tylko dla encji ze sterowaniem: wartość = 270° skali + dolne 90° w `c_offscale`, boolean = cały okrąg zapalony (akcent, 80%) lub zgaszony (`c_track`), brama w ruchu = 50%.
- Encje boolean: duża ikona MDI 76 px (R0) zamiast napisu (kolor akcentu = włączone / otwarte), mały podpis 16 px jako sygnał niezależny od koloru.

## Rysowanie pierścieni (przyczyna wolnych klatek i rozwiązanie)
- `lv_draw_sw_arc` liczy maski dla każdego piksela przecięcia obszaru przerysowania z kwadratem łuku. Łuki leżą na obwodzie, więc kwadrat każdego łuku to prawie cały ekran. Pomiar: pierścień treści (3 łuki Ø316) ~30 ms na klatkę wejścia do grupy, sam pierścień nawigacji ~50 ms.
- Kawałki łuków z ciasnym przycięciem nie pomogły (koszt sam pierścień nawigacji bez zmian, ~50 ms), więc narzut jest w samych wywołaniach rysowania LVGL.
- `ring.h` ma własny rasteryzator: piksele pasm łuków liczone są wierszami (tylko w paśmie pierścienia) i zapisywane bezpośrednio do bufora RGB565 w zdarzeniu DRAW_MAIN. Antyaliasowane krawędzie, kąty z dokładnością ułamka stopnia.
- Przenikanie: łuki znikające zostają pełne i są rysowane pierwsze, pojawiające się przenikają na nich.
- Animacja pierścienia nawigacji omija LVGL: strefa r >= 146 px należy wyłącznie do pierścieni, więc ~22 kafelki tej strefy są rysowane do małego bufora w RAM i wysyłane prosto do ekranu (`ring_direct: "1"`). LVGL przerysowuje tylko środek, gdy zmienia się treść. Warunek: teksty LVGL muszą kończyć się przed r ~ 143 px (szerokość etykiet <= 250 px).

## Wyniki (milestone, ESP32-S3 N16R8, BOE ST77916 QSPI 80 MHz, bufor LVGL 25%)
| Etap | Przed optymalizacją | Teraz |
|---|---|---|
| wejście do grupy | ~120 ms/klatkę (8 fps), 2-3 klatki | 1x ~70 ms (nowa treść środka, przed animacją), potem ~10 klatek po ~18 ms (~30 fps) |
| wyjście z grupy | ~60 ms/klatkę | 1x ~62 ms, potem klatki po ~11,5 ms (~38 fps) |
| zmiana fokusu encji / grupy | ~30-40 ms/klatkę | ~5,5 ms/klatkę (~42 fps) |

Kroki, które dały efekt: własny rasteryzator zamiast `lv_draw_arc` (maski LVGL), animacja pierścienia wysyłana kafelkami prosto do ekranu (bez LVGL), start animacji po jednorazowym przerysowaniu środka, `data_rate` 80 MHz, bufor 25% (pamięć wewnętrzna). Bez efektu: liczba prostokątów unieważniania, kawałkowanie łuków LVGL, `clickable: false`.
Pomiar: `zoom_perf: "1"` + `zoom_selftest: "1"` w `layout_zoom.yaml`.

## Grupa kalendarza
- Tylko odczyt (bez pierścienia treści). Pierścień nawigacji: tyle segmentów, ile wydarzeń (do 12; `ring::N` = 29).
- Wydarzenie: dzień (22 px, `DZIŚ` w akcencie) zamiast małej ikony, czas jako główny element (`ZA 25 MIN` / `15:40` / `DO 10:10` / `CAŁY DZIEŃ`), tytuł. Trwające: pigułka `TERAZ`.
- Szczegóły (OK): ramka 210 px x 6 linii (22 px) w kole r < 143: dzień i godziny (akcent), pełny tytuł (jasny), miejsce i opis (przygaszone). Obrót przewija strony po 6 linii, pigułka `1 / N`.
- Ekran grupy: `DZIŚ: 3 · TERAZ` / `DZIŚ: 1 · 15:40` / `JUTRO 9:00` / `BRAK WYDARZEŃ`.

## Wygaszacz
- Osobna strona LVGL (`page_saver`); ekran główny (i bezpośrednie kafelki pierścienia) nie są wtedy odświeżane.
- Hierarchia: godzina 104 px (jedyny duży element) > data 22 px > temperatury 22 px z ikonami > linia informacji 16 px pogrubiona.
- Kolor tylko przy alarmie: linia i cienki pierścień amber (ostrzeżenie, np. brama otwarta, okno, brak HA) albo crimson (awaria, np. przeszkoda). Bez alarmu cały ekran w neutralnych odcieniach.
- Alarmy: przeszkoda w bramie (2), brama otwarta / w ruchu / zatrzymana (1), okno przy termostacie (1), alerty czujników (1/2), brak HA (1). Encje z `saver_ignore` pomijane. Nowy alarm poziomu 2 budzi ekran i prowadzi do encji.

## Prognoza pogody (styl tarczy zegarka)
- Środek jak w innych encjach (siatka: ikona R2, wartość R0, nazwa R3 przy szerokości 180 px, podpis R4), żeby położenie głównych elementów było spójne z resztą systemu.
- Węzły na okręgu r = 124 (godziny) / 114 (dni), w strefie r < 143. Godziny stoją na pozycjach tarczy zegara (14:00 = "2"), bieżąca w pigułce. Nazwa grupy u góry jest ukryta (miejsce na węzeł "12").
- Pierścień prognozy (ring.h, tryb 5) w paśmie pierścienia treści: łuk temperatur w kolorze akcentu (cieplej = jaśniej, 35-80% jasności w zakresie widocznych punktów; teraz = pełny akcent) albo, po włączeniu `fc_thermal_sw`, skala ciepło-zimno (błękit <= 0°, jasny slate ~12°, koral >= 25°; bez amber i crimson) albo słupki opadów (akcent, długość od mm). Odcinki zamiast ciągłego okręgu sterowania, więc nie myli się z encją do edycji.
- "Teraz" (bieżąca godzina / dziś) wyróżnione dwoma sygnałami: pigułka pod węzłem (dopasowana do 1 lub 2 linii tekstu) i odcinek łuku temperatur grubszy (8 px) w pełnym akcencie przy ciemniejszych pozostałych. Słupki opadów poza bieżącą godziną przygaszone do 70%.
- Odpowiedzi weather.get_forecasts są przycinane po stronie HA (`response_template`).
