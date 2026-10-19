# Roadmapa

Plan pracy na poziomie sesji. Architekt aktualizuje go na koniec każdej sesji. Następna sesja zaczyna się od sekcji „Następna sesja”.

## Faza 0: fundamenty (w toku)
Cel: deterministyczny rdzeń, przyjęte decyzje architektoniczne, działający import zasobów i model terenu.
Wyjście z fazy: pierwszy obraz z gry, czyli teren z oryginalnej mapy wyrenderowany z naszych paczek zasobów.
Stan: kryterium („teren z oryginalnej mapy wyrenderowany”) spełnione w sesji 6 z `Tileset.rxx` czytanym bezpośrednio; importer jest odłożony.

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
| Poprawki po ocenie (sesja 5): nearest, zoom całkowity 1–4, wysokość 0..255 = 4,5 kafla, bardziej górzysty generator | Gotowe, scalone do `main` (sesja 6) |
| ADR-0005 JSON (yyjson), ADR-0006 wygląd terenu (warstwy, animacje, mapy oryginału) | Accepted (sesja 5) |
| Research: [maski](research/kam-remake/terrain-mask-selection.md), [sprite'y masek](research/kam-remake/terrain-mask-sprites.md), [render warstw](research/kam-remake/terrain-render-layers.md), [ADDN](research/kam-remake/terrain-addn-conversion.md), [.map](research/kam-remake/map-file.md) | Gotowe (sesja 5) |
| `data`: czytniki JSON (ADR-0005) | Gotowe, scalone do `main` (sesja 6) |
| `data`: czytnik `.map` (oba formaty); 148 map kampanii się wczytuje, warstwy przejść ma 5 z nich | Gotowe, scalone do `main` (sesja 6) |
| Render i wygląd terenu (ADR-0006): `data::TileLook`, tłumaczenie warstw `.map`, render warstw, animacji i światła wody, wygląd z rogów (`Combo`, `RandomTiling`, maski Soft2/8 z pliku danych), opcja `--map` w grze | Gotowe, `feat/terrain-layers` scalone do `main` (sesja 6) |
| Odczyt `Tileset.rxx`: 5449 sprite'ów, tablica tekstur 1066 warstw | Gotowe (sesja 6) |
| Czytniki `.dat`, importer zasobów | Do zrobienia (odłożone) |

## Ustalenia architekta (D1, aktualne)
- Sprite'y jednostek bez referencji w `unit.dat` (~1 022, prawdopodobnie machiny oblężnicze) importer zapisuje jako `units/unreferenced/<id>.png`.
- Sprite'y obiektów mapy współdzielone między gatunkami: aliasy w JSON-ie definicji, bez duplikowania PNG.
- `kam-researcher` nie czyta binariów (brak powłoki). Wartości tabel `.dat` weryfikuje kod: czytniki `.dat` ze zrzutem i asercjami pokrycia.
- glad2 jest wygenerowany raz i dołączony w `third_party/glad/` (generator wymaga Pythona przy configure). Polecenie generatora: `third_party/glad/README.md`.
- Kafel bazowy rodzaju, `TER_KIND_ORDER` i reguły przejść: `assets_src/terrain/terrain_kinds.json` i `terrain_transitions.json` (`computedLayers`).
- Wygląd kafla z rogów: [ADR-0006](decisions/0006-terrain-appearance.md) pkt 3.

## Następna sesja (7): decyzje użytkownika i obiekty mapy

**Stan po sesji 6:** praca sesji 6 jest na `main`. Odstępstwa #6, #8 i #9 w [deviations.md](design/deviations.md). Siatka, rogi i układ współrzędnych: [terrain-grid-notes.md](design/terrain-grid-notes.md).

1. **D3 (użytkownik):** #6 szum na krawędziach masek, domyślnie bez szumu. Do pokazania w grze: przejścia masek na mapie generowanej lub w edytorze.
2. **Przekątna siatki NW–SE (render, picking, testy)** (część a notatki).
3. **Kamera jak w Remake'u** (decyzja D3 z 2026-10-19; reguły w [deviations.md #7](design/deviations.md)):
   - (a) Research `kam-researcher`: `src/gui/KM_Viewport.pas` w `D:\Projekty\kam_remake_ref`. `SetZoom` (l. 114–142) ma trzy warianty minimalnego zoomu, `SetPosition` (l. 201–242) trzy warianty granic, oraz `TopPad`. Krok zoomu kółkiem i klawiszami: l. 469 i `gui/KM_InterfaceGame.pas:583`. Ustalić: który wariant dotyczy zwykłej gry, krok mnożnikowy, limity zoomu i zachowanie klawiszy.
   - (b) Implementacja w `game` (kamera) i `render` (zoom niecałkowity, `visibleTiles`, picking); testy granic i kroków.
   - (c) Ocena wizualna użytkownika: migotanie tekseli przy niecałkowitym zoomie.
4. **Ocena wizualna TSK01** przez użytkownika: `kam_reimagined --map "<KaM>\Campaigns\The Shattered Kingdom\TSK01\TSK01.map"`. Przy okazji sprawdzić zaciemnienie brzegu (#8) i światło wody (#9, do ponownej oceny).
5. **Obiekty mapy** (drzewa, kamienie) jako sprite'y: czytnik `mapelem.dat`, mapa nazw obiektów, warstwa obiektów w `render`. Research: [sprites-mapelem.md](research/kam-remake/sprites-mapelem.md).
6. **Nakładki kafla** (drogi, pola) z overlay w pliku `.map`.
7. **Chore:** test `platform.Clock` raz nie przeszedł przy równoległym uruchomieniu (przechodzi 20 razy osobno). Ustalić przyczynę (zależność od czasu lub obciążenia) i naprawić.
8. **Chore:** `tools/session-metrics/session_metrics.ps1` ma dla każdego subagenta pokazywać typ, maxTurns, flagę przy przekroczeniu limitu tur lub zatrzymaniu oraz sumę wejścia dla całej sesji. Żądanie z przeglądów sesji 3 i 6: [docs/process/session-reviews/](process/session-reviews/).

Odłożone do czasu, aż będą potrzebne do kolejnego widocznego kroku: czytniki `.dat`, importer `tools/asset_import` i `assets_src/` w pełnym zakresie, szkielet encji w `sim` (`EntityId<T>`, `Archive`, hash hierarchiczny z chunkami `terrainRoot`), research Q-T4/Q-T5/Q6/Q-C5, nity z review RNG, `GenerateAddnData` (edytor i mapy bez ADDN).
