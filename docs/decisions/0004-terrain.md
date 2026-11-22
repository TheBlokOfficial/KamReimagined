# ADR-0004: Teren: siatka, rodzaje, blendowanie i konwersja map

- **Status:** Accepted (2026-10-18)
- **Data:** 2026-10-18
- **Poziom decyzji:** D2

## Kontekst
- **Remake** rysuje teren z gotowych kafli przejść (`Combo`, 597 ID, w tym 256..596 dodane przez Remake). Logika (jednostki, domy, obiekty, przechodniość) żyje na kaflach N×N. Na wierzchołkach (N+1)² są tylko wysokość, światło i blokada przekątnych. Research: [kam-remake/terrain.md](../research/kam-remake/terrain.md).
- **Szkic** ([design/terrain.md](../design/terrain.md)) zakładał logikę na wierzchołkach. Przegląd ([design/reviews/terrain.md](../archive/reviews/terrain.md) §0) pokazał, że przesunęłoby to jednostki, domy i obiekty o pół kafla i zmieniło współrzędne misji.
- **ADR-0003 §4** zakładał blendowanie wyłącznie z masek. Maska tego nie odtworzy: brzegi wody to animowane kafle przejść, a krawędzie gór i wodospady są rysowane ręcznie.
- **Skala:** cel do 1024×1024 bez stałych `MAX_MAP_SIZE`. Mapy oryginału (kampanie, misje) muszą wyglądać i działać identycznie.

## Decyzja

| # | Obszar | Decyzja |
|---|---|---|
| 1 | Siatka | Mapa ma W×H kafli i (W+1)×(H+1) wierzchołków. Komórka logiczna symulacji (jednostki, domy, obiekty, drogi, pola, właściciel, mgła) to **kafel**. Wierzchołek przechowuje `kind: u8`, `height: u8` i zajętość przekątnej. |
| 2 | Rodzaj terenu | Rodzaj żyje wyłącznie na wierzchołkach (jedno źródło prawdy). ID kafla nie jest stanem symulacji, z wyjątkiem `TileOverride` dla kafli specjalnych. |
| 3 | Flagi kafla | Czysta funkcja `computeTileFlags` liczy flagi z 4 rogów (reguła rogów Remake'a), wysokości (`CheckHeightPass`: progi 25/18/25 w jednostkach Remake'a, ×2, porównywane dokładnie po przeliczeniu z pkt 10), override'u, nakładki, obiektu, blokady i sąsiedztwa 3×3. Wynik to cache `u16` per kafel, przeliczany z brudnych prostokątów. Właściwości rodzajów są w `terrain_kinds.json`, generowanym z `tiles.json`. |
| 4 | Zasoby | `deposit: u8` i `fieldStage: u8` per kafel to stan symulacji. Wygląd etapu daje tabela danych (szczegóły po Q1 i Q2). |
| 5 | Moduły | `sim` zna rodzaje, wysokości, flagi i nakładki. `render` posiada `TerrainAppearance` (wariant, rotacja, warstwy, `BlendingLvl`), oświetlenie i animacje. Symulacja nie czyta danych wyglądu. |
| 6 | Render | Oryginalny kafel ma pierwszeństwo: override, potem `Combo` jako dane, potem warstwy masek Soft1–3/Straight/Gradient wg `TER_KIND_ORDER`; woda w bazie. Kompozycja działa w shaderze z tablicy tekstur kafli i masek. Bez szumu (szum to odstępstwo D-4). |
| 7 | Rewizja ADR-0003 §4 | Importer zachowuje oryginalne kafle (w tym przejścia i klatki animacji) oraz maski. Tekstury bazowe to kafle `BASE_TERRAIN`. Źródło kafli bez zmian: `Tileset.rxx` (kanoniczny, PNG jako skrót). |
| 8 | Warianty | Mapy oryginału zachowują zapisany wariant i rotację. Nowe i zmienione kafle dostają wariant z hasha `(x, y, mapSeed)`, stałego i przypiętego testem. Zmiana rodzaju wierzchołka czyści override 4 sąsiednich kafli. |
| 9 | Animacje | Klatka wynika z numeru ticku symulacji (faza globalna), parametry z `AnimLayers`. |
| 10 | Wysokość i światło | `height: u8` w pełnym zakresie 0..255 odpowiada zakresowi Remake'a 0..150 (`HEIGHT_MAX`): wierzchołek 255 jest uniesiony o 4,5 kafla (decyzja użytkownika, sesja 5). Przesunięcie Y o `H·4,5/255 = H·3/170` kafla. Jednostka Remake'a `h_R` to `h_R·17/10` naszych; każda stała wysokości z Remake'a jest przeliczana tym współczynnikiem. Progi przechodniości porównujemy w jednostkach Remake'a po odwrotnym przeliczeniu wierzchołka `h_R = (10·h + 8) div 17`, dokładnym dla wysokości z konwersji (pkt 11), bo różnica zaokrąglonych wysokości nie odtwarza progów Remake'a. Światło wg formuły Remake'a (S/W, `/22` w jednostkach Remake'a, czyli `/37,4` w naszych, woda `×1.3+0.1`, brzeg `-1`, krzywa `G`), liczone w jednym przebiegu w przestrzeni gamma. Światło i zaciemnienie krawędzi mapy kwantyzowane per teksel kafla (wartość w środku teksela 32×32), nie per piksel ekranu ([deviations.md](../design/deviations.md) #8). Próbkowanie tekstur: nearest przy całkowitym zoomie (#7). |
| 11 | Konwersja map | Wysokość: `h = round(h_R·17/10)`, monotoniczna i bez kolizji (pkt 10). Jeśli plik ma chunk `ADDN/TILE`, bierzemy z niego rodzaje wierzchołków. Inaczej algorytm dokładności (1..5 wg `CornersTerKinds`) z deterministycznym tie-breakiem: większość głosów przy tej samej dokładności, potem `TER_KIND_ORDER`, wyjątki Remake'a. Wynik nie zależy od kolejności pętli. Round-trip sprawdza wygląd i flagi; różnice zapisujemy jako override. Kryterium: 0 różnic na mapach kampanii. |
| 12 | Skala | Rozmiar z mapy w runtime, do 1024². SoA row-major, ok. 22 MB terenu w `sim`. Bez tablic `MAX_MAP_SIZE`. |
| 13 | Zmiany terenu | Zmiany publikuje `TerrainDirty{rect, mask}`, scalany per tick. Render, minimapa i pathfinding chunkują niezależnie. |
| 14 | Wzrost | Obserwowalne: każdy kafel aktywny co 200 ticków (`TERRAIN_PACE=200`) w fazie `f(tileIndex)` (dokładna funkcja: Q-T5 w ADR-0002). Tempo niezależne od rozmiaru mapy. Mechanizm (skan albo harmonogram zdarzeń, preferowany wg [przeglądu rdzenia](../archive/reviews/simulation-core.md)) to szczegół implementacji `sim`. |
| 15 | Zakres | Poza ADR-0004 są pathfinding (HPA*, spójność obszarów) i mgła wojny, z osobnymi ADR-ami. Teren daje im flagi i kanał zmian. |
| 16 | Definicja ukończenia | Testy z [przeglądu §8](../archive/reviews/terrain.md) są częścią definicji ukończenia implementacji terenu. Nie są warunkiem statusu tego ADR-a. |

Odstępstwa widoczne dla gracza: [deviations.md](../design/deviations.md) (wpisy #1, #4, #5, #7, #8 przyjęte; #6 czeka na decyzję użytkownika).

## Rozważone alternatywy

| Opcja | Dlaczego nie |
|---|---|
| Logika na wierzchołkach (jednostki, domy, obiekty) | Przesunięcie o pół kafla i zmiana współrzędnych misji (`SET_HOUSE x y`, obrysy domów). Zmiana widoczna bez zysku. Dual grid zostaje tylko dla rodzaju i wysokości. |
| Czyste blendowanie maskami, bez oryginalnych kafli | Brzegi wody, krawędzie gór i wodospady nie do odtworzenia maską. Maski zostają jako fallback dla par bez oryginalnego kafla. |
| Pre-generacja sprite'ów przejść jak w Remake'u (rodzaj × maska × typ × podtyp) | Tysiące sprite'ów przy ładowaniu. Kompozycja `base × mask` w shaderze daje ten sam piksel. |
| Głosowanie przy konwersji (rodzaj wierzchołka z większości 4 kafli) | Gubi dokładność wyglądu. Głosowanie zostaje tylko jako tie-break algorytmu dokładności. |

## Konsekwencje
- **Zyskujemy:** wierny wygląd map oryginału (w tym animowane brzegi), dowolne połączenia rodzajów w nowych mapach, jeden kanał zmian dla renderu, minimapy i pathfindingu, skalę 1024² bez stałych tablic.
- **Tracimy / koszty:**
  - konwersja wymaga narzędzia z round-tripem i testów na wszystkich mapach,
  - liczba override'ów jest nieznana (Q3),
  - w edytorze maluje się rogi zamiast wybierać kafle (odstępstwo D-3, widoczne tylko w edytorze).
- **Do zrobienia po przyjęciu:**
  - zmiana ADR-0003 §4 (wykonana razem z tym ADR-em),
  - generator `terrain_kinds.json` z `tiles.json`,
  - narzędzie konwersji z round-tripem,
  - implementacja `TerrainAppearance` i shadera,
  - testy z §8 przeglądu jako definicja ukończenia.
- **Graf przejść** (miękka preferencja generatora zamiast blokady, P8 w przeglądzie): nie wchodzi do tego ADR-a. TODO: osobna decyzja.

## Otwarte

Pytania z [przeglądu §10](../archive/reviews/terrain.md). Pełne brzmienie tam.

| # | Pytanie (skrót) | Adresat | Blokuje |
|---|---|---|---|
| Q1 | ~~Wyczerpywanie złóż~~ Rozstrzygnięte: [terrain-resources.md](../research/kam-remake/terrain-resources.md) §Q1. Remake koduje etap w ID kafla; u nas `deposit` w stanie, ID etapu z tabeli danych (pkt 4). Otwarte: `ResProductionX` z `houses.dat` (importer). | — | — |
| Q2 | ~~Pola i winnice~~ Rozstrzygnięte: tamże §Q2 (kafel + obiekt + `FieldAge`); u nas `fieldStage` + tabela wyglądu. | — | — |
| Q3 | Ile kafli kampanii i misji nie przechodzi round-tripu; czy blok 357..596 ma `CornersTerKinds` | narzędzie konwersji (prototyp) | P3, rozmiar override |
| Q4 | Pivoty sprite'ów obiektów: na wierzchołku czy na środku kafla | importer zasobów | tylko render |
| Q5 | Czy akceptujemy trasy długie różne od A* Remake'a | ADR pathfindingu | D-6 |
| Q6 | Dokładne czasy odsłaniania i zanikania mgły | `kam-researcher` | ADR mgły wojny |
| Q7 | ~~Spłaszczanie pod dom~~ Rozstrzygnięte: tamże §Q7 (tylko przy kopaniu placu, `h' = Round((avg+h)/2)`; Delphi `Round` zaokrągla bankiersko, u nas odpowiednik całkowity z testem); wynik zmiany wysokości idzie przez `TerrainDirty`. | — | — |

Decyzje użytkownika (gust), nie blokują tego ADR-a:

| # | Pytanie | Domyślnie |
|---|---|---|
| D-4 | Opcjonalny szum na krawędziach masek dla par bez oryginalnego kafla | Bez szumu |
| D-5 | Filtrowanie i skalowanie tekstur terenu przy natywnych rozdzielczościach | Jak w Remake (tryb filtrowania do potwierdzenia: TODO) |
