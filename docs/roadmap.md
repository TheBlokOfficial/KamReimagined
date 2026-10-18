# Roadmapa

Plan pracy na poziomie sesji. Architekt aktualizuje go na koniec każdej sesji. Następna sesja zaczyna się od sekcji „Następna sesja”.

## Faza 0: fundamenty (w toku)
Cel: deterministyczny rdzeń, przyjęte decyzje architektoniczne, działający import zasobów i model terenu.
Wyjście z fazy: pierwszy obraz z gry, czyli teren z oryginalnej mapy wyrenderowany z naszych paczek zasobów.

| Obszar | Stan |
|---|---|
| ADR-0001 stos, ADR-0003 pipeline zasobów | Accepted (sesja 2; ADR-0003 §4 zmieniony przez ADR-0004) |
| ADR-0002 rdzeń symulacji | Accepted, rewizja 2 po przeglądzie (sesja 3) |
| ADR-0004 teren | Accepted (sesja 3) |
| Przeglądy projektu: [rdzeń](design/reviews/simulation-core.md), [teren](design/reviews/terrain.md) | Gotowe (sesja 3) |
| `core`: Fixed, Philox4x32-10 + `RandomStream`, StateHasher, strumienie binarne | Gotowe (Philox w sesji 3) |
| `data`: czytnik `.rxx` (zlib, limity alokacji), test na prawdziwych danych | Gotowe (sesja 3) |
| Research mapy sprite'ów: [jednostki](research/kam-remake/sprites-units.md), [domy](research/kam-remake/sprites-houses.md), [obiekty](research/kam-remake/sprites-mapelem.md) | Gotowe; układy `.dat` zgodne z rozmiarami plików, wartości tabel niezweryfikowane |
| Research [zasobów terenu](research/kam-remake/terrain-resources.md) (złoża, pola, spłaszczanie) | Gotowe (sesja 3) |
| Prototyp terenu (sesja 4): `platform` (GLFW, GL 4.6), `sim` (teren, generator, komendy, `TerrainDirty`), `render` (tablica kafli, vertex pulling, światło Remake'a, picker, podświetlenie), `game` (pętla 10 Hz, kamera, edycja) | Gotowe, czeka na ocenę wizualną użytkownika |
| Czytniki `.dat`, importer zasobów, konwersja map, przejścia terenu | Do zrobienia |


## Ustalenia architekta (D1, aktualne)
- Sprite'y jednostek bez referencji w `unit.dat` (~1 022, prawdopodobnie machiny oblężnicze) importer zapisuje jako `units/unreferenced/<id>.png`.
- Sprite'y obiektów mapy współdzielone między gatunkami: aliasy w JSON-ie definicji, bez duplikowania PNG.
- `kam-researcher` nie czyta binariów (brak powłoki). Wartości tabel `.dat` weryfikuje kod: czytniki `.dat` ze zrzutem i asercjami pokrycia.
- glad2 jest wygenerowany raz i dołączony w `third_party/glad/` (generator wymaga Pythona przy configure). Polecenie generatora: `third_party/glad/README.md`.
- Kafel bazowy rodzaju i `TER_KIND_ORDER` są w pliku danych `assets_src/terrain/base_tiles.txt` (tymczasowo, do czasu `terrain_kinds.json` z `tiles.json`).
- Wygląd kafla o mieszanych rogach (do czasu przejść): rodzaj z największą liczbą rogów, remis według `TER_KIND_ORDER`.

## Następna sesja (5): przejścia terenu i mapy oryginału

**Stan po sesji 4:** działający prototyp na `main`. `kam_reimagined.exe` pokazuje losowy świat 128×128 z kafli `Tileset.rxx` ze światłem Remake'a, kamerą (przesuwanie, płynny zoom), pickerem z wysokościami i edycją wierzchołków. Sterowanie i opcje: [README](../README.md). 118 testów, w tym test szwów na GPU.

1. **Ocena wizualna użytkownika** (D3): użytkownik uruchamia program i zgłasza uwagi. Poprawki przed resztą sesji.
2. **Czytnik `tiles.json`** w `data` (`<KaM Remake>/data/defines/tiles.json`): `Combo`, `CornersTerKinds`, `AnimLayers`, flagi. Wymaga biblioteki JSON: decyzja D2 przez `tech-scout`.
3. **Przejścia między rodzajami** wg ADR-0004 pkt 6: oryginalny kafel z `Combo`, potem maski Soft1–3/Straight/Gradient według `TER_KIND_ORDER`. Research: [terrain.md](research/kam-remake/terrain.md) §3. `base_tiles.txt` zastąpić danymi z `tiles.json`.
4. **Animowana woda** (ADR-0004 pkt 9) i mnożnik światła wody (`×1.3+0.1`, pominięty w sesji 4 z braku flagi wody).
5. **Czytnik `.map`** i wczytanie mapy kampanii z konwersją wg ADR-0004 pkt 11 (przeniesione z sesji 4).

Do sprawdzenia przy mapie oryginału: zaciemnienie brzegu (u nas wierzchołki 0 i W/H; Remake 1-based `X=1`, `X=MapX`, możliwe przesunięcie o jeden wiersz/kolumnę) i interpolacja światła (u nas dwuliniowa per teksel, w Remake'u po trójkątach).

Odłożone do czasu, aż będą potrzebne do kolejnego widocznego kroku: czytniki `.dat`, importer `tools/asset_import` i `assets_src/` w pełnym zakresie, szkielet encji w `sim` (`EntityId<T>`, `Archive`, hash hierarchiczny z chunkami `terrainRoot`), research Q-T4/Q-T5/Q6/Q-C5, nity z review RNG. Potem: obiekty mapy (drzewa, kamienie) jako sprite'y; wtedy wracają czytnik `mapelem.dat` i mapa nazw obiektów.

Decyzje użytkownika (D3, nie blokują): odstępstwo #6 (szum na krawędziach masek) w [deviations.md](design/deviations.md), domyślnie bez szumu. Wraca przy przejściach (punkt 3).