# Rozwiązywanie problemów

* **Odwrotny kierunek obrotu enkodera:** Zamień miejscami numery pinów `pin_a` i `pin_b` w pliku `legrandcontrol2/hardware.yaml`.
* **Odwrócone lub przekłamane kolory ekranu:** Zmień wartości `invert_colors` (`true` / `false`) lub `color_order` (`bgr` / `rgb`) w odpowiednim pliku `legrandcontrol2/display/*.yaml`.
* **Brak polskich znaków lub ikon (prostokąty):** znak musi być na liście `glyphs` w `legrandcontrol2/ui_base.yaml` (tekst). Ikony z konfiguracji (`mdi:`) są dołączane automatycznie.
* **Enkoder przeskakuje o kilka pozycji na jeden ząbek:** log `[enc]` pokazuje impulsy na zdarzenie. Suma na jeden ząbek powinna wynosić 1; jeśli nie, zmień `resolution` w `hardware.yaml` (1, 2 lub 4) albo `enc_counts_per_step`.
* **OK nie wchodzi w encję:** sprawdź log `[enter]`. Typowe powody: brak połączenia z HA, encja nie istnieje w HA (brak wartości) albo encja jest tylko do odczytu.
* **Stany są widoczne, ale OK nic nie zmienia w HA:** w logu urządzenia po OK jest linia `[ha] wysylam <akcja> -> <encja>`.
  * Jest i nie ma ostrzeżenia `[api] ... dropped`: urządzenie wysłało akcję, a HA ją odrzucił. Włącz „Zezwalaj urządzeniu na wykonywanie akcji Home Assistant” ([build.md](build.md#home-assistant-i-ota)) i sprawdź log HA (*Ustawienia → System → Dzienniki*, wpis z `esphome`).
  * Jest `dropped; client has not subscribed to actions`: HA nie przyjmuje akcji z tego urządzenia (ta sama opcja) albo połączenie dopiero się zestawia.
  * Nie ma linii `[ha]`: problem po stronie ekranu (zgłoś log `[enter]`).
* **Kalendarz pokazuje `BRAK WYDARZEŃ` albo prognoza `WCZYTYWANIE`:** log `[cal]` (`calendar.family: N wydarzen`) i `[fc]` (`prognoza godzinowa: 13 punktow`). Błąd akcji = brak zgody na akcje HA albo zła encja.
* **Animacja szarpie lub widać rozdarcie obrazu:** włącz `zoom_perf: "1"` (log `[zoom]`). Wartości odniesienia są w `docs/ux-oled-stealth.md`. Duże znaczenie mają `data_rate` ekranu (80 MHz dla BOE), `buffer_size` LVGL (25%) i `ring_direct: "1"`. Rozdarcie przy długich klatkach to brak synchronizacji z ekranem (linia TE niepodłączona); im krótsza klatka, tym mniej widoczne.

* **Błąd konfiguracji `legrandcontrol`:** walidacja ESPHome wskazuje miejsce w pliku (np. zły rodzaj encji, nieznana ikona `mdi:`, encja dwa razy na pierścieniu, więcej niż 16 grup / 12 pozycji).
* **Device Builder nie pobiera repozytorium:** sprawdź adres `url`, `ref` (tag lub gałąź) i dostęp HA do serwera git ([device-builder.md](device-builder.md)).
* **Aktualizacja do v1.2:** v1.2 zmienia tablicę partycji (16 MB flash). Aktualizacja przez OTA jej nie zmienia, więc pierwsze wgranie v1.2 musi być przez USB. Po nim HA nie łączy się z urządzeniem (błąd klucza szyfrowania), bo ustawienia urządzenia zostały wyczyszczone: zatwierdź w HA propozycję odnowienia klucza (integracja ESPHome), a jeśli jej nie ma, usuń urządzenie z HA i dodaj je ponownie ([build.md](build.md#pamięć-flash-i-partycje)).
