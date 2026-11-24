# Zasady edycji ESPHome + LVGL
- Używaj wyłącznie poprawnej składni natywnego komponentu `lvgl:` w ESPHome:
  - Struktura: `lvgl: -> pages: -> - id: ... -> widgets: -> - button: / - label: / - obj: / - arc: / - slider:` (NIGDY `- lvgl.button:`).
  - Aktualizacja widżetu w akcjach: `- lvgl.widget.update:` lub `- lvgl.label.update:` (NIGDY `lvgl.button.press`).
  - Pozycjonowanie i rozmiar to klucze `x:`, `y:`, `width:`, `height:` bezpośrednio pod widżetem (nie zagnieżdżone pod `position:` czy `size:`).
- Przed każdą edycją przeczytaj plik (`Read`), zmieniaj tylko mały fragment (max 30 linii) i nie przepisuj całego pliku.
- Po każdej zmianie w YAML uruchom w terminalu `esphome config <nazwa_pliku>.yaml`, aby zweryfikować poprawność schematu przed zakończeniem zadania.
