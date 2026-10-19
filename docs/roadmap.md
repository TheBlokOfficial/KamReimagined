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
| Poprawki po ocenie (sesja 5): nearest, zoom całkowity 1–4, wysokość 0..255 = 4,5 kafla, bardziej górzysty generator | Gotowe na gałęzi `fix/terrain-visuals`, czeka na review i merge |
| ADR-0005 JSON (yyjson), ADR-0006 wygląd terenu (warstwy, animacje, mapy oryginału) | Accepted (sesja 5) |
| Research: [maski](research/kam-remake/terrain-mask-selection.md), [sprite'y masek](research/kam-remake/terrain-mask-sprites.md), [render warstw](research/kam-remake/terrain-render-layers.md), [ADDN](research/kam-remake/terrain-addn-conversion.md), [.map](research/kam-remake/map-file.md) | Gotowe (sesja 5) |
| `data`: czytnik `.map` (oba formaty), test na 148 mapach kampanii | Gotowe na `fix/terrain-visuals` |
| Czytniki `.dat`, importer zasobów, render warstw przejść, wczytanie mapy do gry | Do zrobienia |


## Ustalenia architekta (D1, aktualne)
- Sprite'y jednostek bez referencji w `unit.dat` (~1 022, prawdopodobnie machiny oblężnicze) importer zapisuje jako `units/unreferenced/<id>.png`.
- Sprite'y obiektów mapy współdzielone między gatunkami: aliasy w JSON-ie definicji, bez duplikowania PNG.
- `kam-researcher` nie czyta binariów (brak powłoki). Wartości tabel `.dat` weryfikuje kod: czytniki `.dat` ze zrzutem i asercjami pokrycia.
- glad2 jest wygenerowany raz i dołączony w `third_party/glad/` (generator wymaga Pythona przy configure). Polecenie generatora: `third_party/glad/README.md`.
- Kafel bazowy rodzaju i `TER_KIND_ORDER` są w pliku danych `assets_src/terrain/base_tiles.txt` (tymczasowo, do czasu `terrain_kinds.json` z `tiles.json`).
- Wygląd kafla o mieszanych rogach (do czasu przejść): rodzaj z największą liczbą rogów, remis według `TER_KIND_ORDER`.

## Następna sesja (6): warstwy przejść i mapa kampanii na ekranie

**Stan po sesji 5:** cała praca jest na gałęzi `fix/terrain-visuals` (niescalona z `main`): poprawki po ocenie wizualnej, czytnik `.map`, ADR-0005 i ADR-0006 z przeglądem. Praca nad yyjson, czytnikiem `tiles.json` i `assets_src/terrain/*.json` została przerwana przed testami: niezacommitowane zmiany leżą w worktree `.claude/worktrees/agent-ac85ee9106831e6c9` (gałąź `feat/data-terrain-json`, bez commitów). Na początku sesji: przejrzeć diff w worktree, dokończyć testy wg [ADR-0005](decisions/0005-json.md) i dołączyć do `fix/terrain-visuals` albo zlecić od nowa.

1. **Review i merge:** `code-reviewer` na `fix/terrain-visuals` (z dołączoną `feat/data-terrain-json`), poprawki, merge do `main`. Użytkownik ocenia poprawki wizualnie (ostrość, zoom, wysokie góry).
2. **`data::TileLook`** i tłumaczenie `genInfo` z `MapFile` (ADR-0006 pkt 1). Wszystkie 148 map kampanii ma chunk ADDN (rewizje 11222..16020, max 2 warstwy), więc `GenerateAddnData` odkładamy do edytora i map bez ADDN.
3. **Render warstw i animacji** wg ADR-0006 pkt 5–8: tekstura `RGBA16UI`, tablica tekstur z maskami i klatkami animacji, alfa rogów, animacje z ticku przekazywanego przez `game`, światło wody.
4. **Wygląd wyliczony z rogów** (ADR-0006 pkt 3): `Combo`, potem maski z `GetMaskType`. Zastępuje „rodzaj z największą liczbą rogów”.
5. **Wczytanie mapy kampanii w grze** (ADR-0006 pkt 9): opcja wiersza poleceń, teren `sim` z wysokościami ×17/10, wygląd zapisany i migawka rodzajów dla `render`.

Do sprawdzenia przy mapie oryginału: zaciemnienie brzegu (siatka pliku X×Y to wierzchołki, więc Remake `X=1..MapX` to u nas `0..W`; potwierdzić wizualnie) i interpolacja światła (u nas dwuliniowa per teksel, w Remake'u po trójkątach). Do rejestru odstępstw: rozszerzyć #8 o alfę rogów per teksel (ADR-0006 pkt 6).

Odłożone do czasu, aż będą potrzebne do kolejnego widocznego kroku: czytniki `.dat`, importer `tools/asset_import` i `assets_src/` w pełnym zakresie, szkielet encji w `sim` (`EntityId<T>`, `Archive`, hash hierarchiczny z chunkami `terrainRoot`), research Q-T4/Q-T5/Q6/Q-C5, nity z review RNG. Potem: obiekty mapy (drzewa, kamienie) jako sprite'y; wtedy wracają czytnik `mapelem.dat` i mapa nazw obiektów.

Decyzje użytkownika (D3, nie blokują): odstępstwo #6 (szum na krawędziach masek) w [deviations.md](design/deviations.md), domyślnie bez szumu. Wraca przy przejściach (punkt 3).