# Przegląd projektu: teren (przed ADR-0004)

> Recenzent: `design-reviewer`. Data: 2026-10-18.
> Wejście: [docs/design/terrain.md](../../design/terrain.md) (szkic), [research/kam-remake/terrain.md](../../research/kam-remake/terrain.md), [ADR-0003](../../decisions/0003-asset-pipeline.md) §4, [deviations.md](../../design/deviations.md), [data-formats.md](../../research/kam-remake/data-formats.md) §4–5.
> Reguła oceny: wierne jest to, co gracz widzi i czuje. Wnętrze ma być najlepsze dostępne, a nie podobne do Remake'a.

## 0. Najważniejsze wnioski

1. **Szkic ma błąd w fundamencie.** Zakłada, że komórka logiczna to wierzchołek. Research pokazuje, że w Remake'u logika żyje na kaflach N×N. Na wierzchołkach (N+1)² leżą tylko wysokość, światło i blokada przekątnych. Przeniesienie jednostek, domów i obiektów na wierzchołki przesunęłoby wszystko o pół kafla. Zmieniłoby też znaczenie współrzędnych w skryptach misji (`SET_HOUSE x y`) i obrysów domów. To byłaby zmiana obserwowalna bez żadnego zysku.
   **Poprawny model to hybryda:** logika na kaflach, a **rodzaj terenu i wysokość na wierzchołkach** (dual grid tylko dla danych terenu). Flagi kafla są wyprowadzane z 4 rogów i trzymane w cache'u.
2. **ADR-0003 §4 przeczy szkicowi.** ADR mówi „nie kopiujemy gotowych kafli przejść”, a szkic mówi „oryginalna grafika ma pierwszeństwo”. Rację ma szkic. Brzegi wody to animowane kafle przejść (8 klatek z linią brzegu), a krawędzie gór i wodospady są rysowane ręcznie. Maska nałożona na tekstury bazowe tego nie odtworzy. ADR-0004 musi zrewidować ADR-0003 §4.
3. **Konwersja map musi być bezstratna wizualnie i logicznie.** Proponujemy algorytm „dokładności” z Remake'a (zamiast głosowania), ewentualnie gotowy chunk `ADDN`. Do tego dochodzi weryfikacja round-trip i nadpisanie per kafel tam, gdzie wynik z rogów różni się od oryginału.
4. **Skala 1024² jest tania w pamięci (~20–25 MB terenu).** Problemem są algorytmy O(N) na tick: mgła wojny, globalny flood fill i płaski A*. Teren musi dawać jeden kanał „brudnych prostokątów”, z którego korzystają render, pathfinding i minimapa.

## 1. Tabela werdyktów

Klasa: **O** = obserwowalne, **I** = wewnętrzne, **O/I** = wewnętrzne z przeciekiem do obserwowalnego.

| # | Element | Klasa | Szkic / ADR-0003 / Remake | Werdykt | Uzasadnienie (skrót) |
|---|---|---|---|---|---|
| 1.1 | Komórka logiczna symulacji | O/I | szkic: wierzchołek; Remake: kafel | **replace** | Kafel N×N. Pozycje jednostek, obrysy domów i współrzędne misji są obserwowalne. |
| 1.2 | Rodzaj terenu: jeden na wierzchołek | I | szkic i edytor Remake'a | **keep** | Jedno źródło prawdy, brak niezgodnych rogów, tani generator i edytor. |
| 1.3 | Wysokość `u8` na wierzchołku (N+1)² | O | szkic = Remake | **keep** | Zgodne z oryginałem; zakres 0..100 (max 150). |
| 1.4 | Flagi kafla z rodzajów terenu | O/I | szkic: „z rodzaju wierzchołka”; Remake: z ID kafla, a dla kafli z warstwami z reguły rogów | **replace** | Reguła rogów Remake'a jako funkcja 4 rogów, z nadpisaniem flag dla kafli specjalnych (p. 3.3). |
| 1.5 | Przechodniość jako cache flag per kafel, przeliczana dla prostokąta | I | Remake `UpdatePassability(rect)` | **keep** | Prawidłowy wzorzec. U nas `u16` bitset w SoA, przeliczany z brudnych prostokątów. |
| 1.6 | Zajętość wierzchołka (blokada przekątnej NW-SE/NE-SW) | O | Remake `IsVertexUnit` | **keep** | Widoczne: jednostki nie mijają się po przekątnej. 1 bajt na wierzchołek. |
| 1.7 | Złoża (kamień, węgiel, żelazo, złoto), pola, winnice, drogi, wykopy | O | szkic: „zasoby z rodzaju terenu”; Remake: ilości w `tiles.json` per ID kafla, nakładki | **open** | Ilość zasobu jest stanem, a nie rodzajem. Nie wiemy, jak wizualnie maleje złoże (pytanie Q1, Q2). |
| 2.1 | Pierwszeństwo oryginalnych kafli przejść | O | szkic: tak; ADR-0003: nie | **keep** (szkic) | Animowane brzegi, krawędzie gór i wodospady są nie do odtworzenia maską. ADR-0003 §4 do korekty. |
| 2.2 | Fallback: maski Soft1–3/Straight/Gradient | O/I | Remake generuje sprite'y (rodzaj × maska × typ × podtyp) przy ładowaniu | **replace** (wnętrze) | Kompozycja `base × mask` w shaderze daje ten sam piksel. Odpada pre-generacja tysięcy sprite'ów. |
| 2.3 | Szum w shaderze przy blendowaniu | O | ADR-0003 | **replace** | Domyślnie bez szumu, bo zmienia wygląd. Tylko jako propozycja odstępstwa dla nowych map (D-4). |
| 2.4 | Wariant kafla jednolitego z hasha pozycji | O/I | szkic: hash; Remake: RNG przy edycji, zapis w mapie | **replace** | Mapy oryginalne zachowują zapisany wariant i rotację (nadpisanie). Hash tylko dla nowych i zmienionych kafli, ze stałym algorytmem przypiętym testem. |
| 2.5 | Graf dozwolonych przejść, eliminacja 3+ rodzajów u źródła | O | szkic | **replace** | Twarda blokada zmienia edytor względem Remake'a. Proponujemy miękką preferencję generatora; edytor dopuszcza wszystko z fallbackiem masek. |
| 2.6 | Animacje wody, lodu, bagna: globalna faza z licznika ticków | O | Remake `AnimStep` +1/tick | **keep** | Widoczne: fale synchroniczne, zamrożone na pauzie, szybsze przy przyspieszeniu. Render czyta numer ticku. |
| 2.7 | `BlendingLvl` per kafel (alfa rogów obcych `1 - lvl/15`) | O | Remake | **keep** | Dane renderu w mapie; domyślnie 8. |
| 2.8 | Tekstury terenu jako `GL_TEXTURE_2D_ARRAY` | I | ADR-0003 | **keep** | Mipmapy per warstwa bez przecieków, jeden bind, ~1000 warstw 32×32 mieści się w limicie GL. |
| 3.1 | Wyznaczenie rodzaju wierzchołka przy konwersji | I | szkic: głosowanie; Remake: priorytet „dokładności” | **replace** | Dokładność + deterministyczny tie-break; chunk `ADDN`, jeśli jest w pliku. |
| 3.2 | Raport konwersji | I | szkic: raport niejednoznaczności | **replace** (rozszerzenie) | Round-trip: rozwiąż wygląd i flagi z rogów i porównaj z oryginałem. Różnica daje nadpisanie, a nie tylko wpis w raporcie. |
| 3.3 | Kafle specjalne (wodospady, mosty, `tkCustom`, `IsCustom`) | O | Remake: dokładność 5, flagi z ID | **replace** | `TileOverride{tileId, rot}` per kafel: wygląd i flagi z `tiles.json` dla tego ID (dokładnie semantyka Remake'a). |
| 3.4 | Konwencja rozmiaru (wierzchołki `1..MapX`, kafle `1..MapX-1`, ostatni wiersz nieużywany, misje 0-based +1) | O | Remake | **keep** | Przypiąć testem mapowania współrzędnych. |
| 4.1 | Dane terenu w SoA | I | szkic | **keep** | Row-major, rozmiar z mapy w runtime (żadnych tablic `MAX_MAP_SIZE`). |
| 4.2 | Render w chunkach z osobnymi VBO | I | szkic; Remake: VBO wycinka co tick | **replace** | Tekstury danych + vertex pulling (`gl_VertexID`); aktualizacja `glTexSubImage2D` brudnych prostokątów. |
| 4.3 | Wzrost „co N-ty kafel” (`TERRAIN_PACE=200`) | O/I | Remake | **keep** | Skan stridowany: każdy kafel co 200 ticków, niezależnie od mapy. Przy 1024² to ~5,2 tys. kafli na tick, czyli tanio. |
| 4.4 | Powiadamianie o zmianach terenu | I | Remake: bezpośrednie wywołania | **replace** | Jeden kanał `TerrainDirty{rect, mask}` scalany per tick; konsumenci mają własne chunkowanie. |
| 4.5 | Pathfinding (HPA*, flow fields, WalkConnect) | O/I | szkic: HPA*; Remake: płaski A*, globalny flood fill | **open** | Osobny ADR. Pytanie: czy trasy długie mogą się różnić od A* (Q5). Teren dostarcza tylko flagi i brudne prostokąty. |
| 4.6 | Mgła wojny przy 1024² | O/I | Remake: pełna pętla na tick na gracza | **open** | Poza zakresem terenu. Kierunek: znaczniki `lastSeenTick` zamiast dekrementacji całej mapy (Q6). |
| 4.7 | Współrzędne `u16`, pozycje fixed-point | I | szkic | **keep** | 1024 × 2^16 mieści się w `i32` z zapasem. |
| 5.1 | Przesunięcie Y o wysokość w vertex shaderze | O | szkic = Remake | **keep** | `y = tileY - H/33.333` (w jednostkach kafla), przypiąć testem. |
| 5.2 | Oświetlenie i cienie wzgórz | O/I | Remake: 2 przebiegi blendowania z teksturą gradientu | **replace** (wnętrze) | Jeden przebieg: mnożnik analitycznie w fragment shaderze, liczony w przestrzeni gamma. Formuła bez zmian. |
| 5.3 | Interpolacja wysokości dla sprite'ów | O | Remake `RenderHeightAt` dwuliniowo | **keep** | Tylko render, float dozwolony. |
| 5.4 | Próg wysokości dla przechodniości (`CheckHeightPass`) | O | Remake | **keep** | Progi 25/18/25, ×2 na krawędzi prawej i przekątnej; asymetria do zachowania. |

**Liczniki:** keep 15, replace 12, open 3.

## 2. Element 1: siatka logiczna i podział sim/render

### 2.1 Model docelowy

| Warstwa | Siatka | Pola (typ) | Właściciel | Uwagi |
|---|---|---|---|---|
| `TerrainVertices` | (W+1)×(H+1) | `kind: u8`, `height: u8`, `vertexOccupant: u8` (flagi przekątnych) | `sim` | Jedno źródło prawdy dla rodzaju i wysokości. |
| `TerrainTiles` (statyczne) | W×H | `override: u16` (0 = brak, inaczej ID kafla `tiles.json`), `overrideRot: u8`, `overlay: u8` (Road, Dig1..4), `deposit: u8` (ilość), `fieldStage: u8` | `sim` | Stan zmieniany rzadko, przez komendy lub pracę jednostek. |
| `TerrainTiles` (dynamiczne) | W×H | `object: u16`, `objectAge: u16`, `tileLock: u8`, `owner: u8`, `occupant: u32` (indeks encji) | `sim` | Wiek drzew i pól tutaj albo w puli obiektów (decyzja w ADR obiektów). |
| `PassabilityCache` | W×H | `flags: u16` (`tpWalk`, `tpWalkRoad`, `tpBuild`, `tpBuildNoObj`, `tpMakeRoads`, `tpFish`, `tpCrab`, `tpWolf`, `tpWorker`…) | `sim` | Wynik czystej funkcji `computeTileFlags(4 rogi, wysokości, override, overlay, object, lock, 3×3 domów)`. |
| `VertexFlagsCache` | (W+1)×(H+1) | `tpFactor`, `tpElevate` | `sim` | Jak wyżej, z 4 kafli wokół wierzchołka. |
| `TerrainAppearance` | W×H | `kind: {OriginalTile, Layered}`, `tileId/rot` albo `base + ≤3 warstwy {kind, maskKind, maskType, rot}`, `blendLvl: u4`, `variantSeed` | **`render`** (+ zapis w pliku mapy) | Liczone z rogów, override i hasha. Symulacja tego nie czyta. |
| `Lighting` | (W+1)×(H+1) | brak przechowywania, wyliczane w shaderze z wysokości | `render` | Czysta funkcja wysokości i flagi Water. |

**Właściwości rodzajów** (`Walkable`, `Roadable`, `Water`, `Sand`, `Soil`, `Snow`, `Ice`, `IronMinable`, `GoldMinable`…) trafiają do pliku danych `terrain_kinds.json`. Generuje go importer z flag kafli `BASE_TERRAIN[kind]` w `tiles.json`, zgodnie z regułą „dane w plikach, nie w enumach”.

### 2.2 Ukryte sprzężenia (element 1)

| Sprzężenie | Skutek widoczny | Jak zachować bez sprzężenia |
|---|---|---|
| Remake bierze flagi kafla bez warstw z **ID kafla**, a nie z rogów. Wszystkie kafle oryginalnych map są bez warstw. | Inna przechodniość lub możliwość budowy na niektórych kaflach przejść, jeśli reguła rogów da inny wynik niż flagi ID. | Test round-trip na wszystkich mapach oryginału: `computeTileFlags(rogi) == flagsOf(tileId)`. Każda różnica daje `override`, który niesie flagi ID (p. 3.3). |
| Reguła rogów jest asymetryczna: ≥3 rogi; `Walkable` przy 2 rogach, jeśli warstwa bazowa ma flagę; Lava/Abyss wetują; `Roadable` odrzuca GrassyWater/Swamp/Ice/Water/FastWater. | Granice, po których chodzą jednostki i stawia się domy. | „Warstwa bazowa” w naszym modelu musi być jednoznaczna. Definiujemy ją jako rodzaj o najniższej pozycji w `TER_KIND_ORDER` wśród rogów, czyli ten sam porządek co w renderze. Przypiąć tabelą testów. |
| `CheckHeightPass`: próg ×2 na prawej krawędzi i przekątnej 3↔2. Wynika z rzutu kamery (wysokość przesuwa Y). | Gdzie da się wejść i budować na zboczach. | Skopiować regułę jako dane (`HeightPassRule`), nie „poprawiać” symetrii. |
| `tpBuild` zależy od domów w sąsiedztwie 3×3. | Odstęp między domami. | Brudny prostokąt rozszerzany o 1 przy przeliczaniu flag. |
| `tpBuildNoObj` zabrania budowy na kaflach brzegowych, a światło na brzegu = -1. | Czarna ramka mapy, brak budowy przy krawędzi. | Reguła danych (margines = 1) i test. |
| Obiekty wyglądają na „postawione na wierzchołkach”, bo pivot sprite'a kotwiczy do lewego górnego rogu kafla. | Położenie drzew i kamieni. | To wyłącznie sprawa renderu: pivot z RX przy imporcie. Logika zostaje na kaflu (pytanie Q4). |

## 3. Element 2: blendowanie

### 3.1 Co jest obserwowalne

| Sytuacja | Czy gracz musi widzieć to samo co w oryginale? | Decyzja |
|---|---|---|
| Mapy i kampanie oryginału | **Tak.** To „wygląd” w rozumieniu reguły wierności: brzegi, góry, warianty trawy, rotacje. | Oryginalny kafel z mapy (przez override lub tabelę `Combo`), piksel w piksel. |
| Mapy Remake'a z warstwami | Tak, w granicach Remake'a. | Te same maski, `BlendingLvl`, `TER_KIND_ORDER`. |
| Pary bez oryginalnego kafla (nowe mapy, generator) | Nie ma oryginału. Referencją jest wygląd warstw Remake'a. | Maski Soft1–3/Straight/Gradient jak w Remake'u. Szum tylko jako odstępstwo D-4. |
| Układy przekątne (A=D, B=C), które edytor Remake'a spłaszcza do „3 rogi” | Remake traci róg, więc wygląd jest inny niż dane. | Rysujemy maską 2Diagonal/2Opposite. Widoczne tylko na nowych mapach (odstępstwo D-2). |

### 3.2 Proponowany pipeline renderu terenu (wnętrze)

1. **Rozwiązanie wyglądu** (`TerrainAppearanceResolver`, CPU, czysta funkcja i test jednostkowy) dla kafla:
   override → `Combo[wyższy, niższy, układ]` → warstwy masek. Wynik to rekord 8–16 B per kafel.
2. **Tekstury danych na GPU:** `R8UI` wysokości (W+1)×(H+1), `RGBA32UI` rekordów wyglądu W×H, tablica tekstur kafli i animacji oraz tablica masek.
3. **Vertex pulling:** jedno wywołanie `glDrawArraysInstanced` na widoczny prostokąt chunków. Pozycja z `gl_InstanceID`/`gl_VertexID`, przesunięcie Y z tekstury wysokości.
4. **Fragment shader:** baza (z rotacją) → ≤3 warstwy `texel × mask` z alfą rogów wg `BlendingLvl` → animacja jako nakładka (klatka z `tick`) → nakładki (droga, wykopy) → mnożnik światła.
5. **Aktualizacja:** sim publikuje `TerrainDirty{rect, mask}`, resolver przelicza prostokąt +1, a render robi `glTexSubImage2D` tylko dla tego wycinka.

Kolejność warstw i nakładek musi odpowiadać Remake'owi: kafle → animacje → warstwy → nakładki → światło → cień. Woda zawsze w warstwie bazowej. Sprawdzamy to golden image'ami.

### 3.3 Ukryte sprzężenia (element 2)

| Sprzężenie | Skutek | Rozwiązanie |
|---|---|---|
| `AnimStep` to licznik ticków symulacji. | Woda stoi na pauzie i przyspiesza przy ×3. | Render liczy klatkę z `sim.tick()` (odczyt). Nie wolno użyć czasu ściennego bez wpisu w deviations. |
| Wariant trawy losował edytor RNG i zapisał go w mapie. | Hash pozycji zmieniłby wzór trawy na mapach oryginału. | Konwersja zapisuje wariant jako override, jeśli różni się od wyniku hasha. Hash (np. `pcgHash(x, y, mapSeed)`) jest przypięty testem, żeby aktualizacja gry nie zmieniała wyglądu zapisanych map. |
| Zmiana rodzaju w runtime (wyczerpane złoże, pole) unieważnia override sąsiadów. | Pozostały kafel przejścia niepasujący do nowych rogów. | Zmiana rodzaju wierzchołka czyści override 4 kafli wokół niego i oznacza je jako brudne. |

## 4. Element 3: konwersja oryginalnych map

### 4.1 Algorytm

| Krok | Opis |
|---|---|
| 1 | Jeśli plik ma chunk `ADDN/TILE` (X·Y bajtów `TerKind`), bierzemy rodzaje wierzchołków z niego i przechodzimy do kroku 4. |
| 2 | W przeciwnym razie każdy kafel zgłasza 4 rogi z `CornersTerKinds` (z rotacją `(róg+4-rot) mod 4`) i dokładnością 1..5 (tabela z researchu §3). |
| 3 | Wierzchołek dostaje kandydata o najwyższej dokładności. **Tie-break deterministyczny:** większość głosów przy tej samej dokładności, potem `TER_KIND_ORDER`. Do tego wyjątki Remake'a (Stone nienadpisywany przez Grass, Grass+Stone = 5). Nie zależy to od kolejności pętli. |
| 4 | **Round-trip:** dla każdego kafla `resolve(rogi)` porównujemy z oryginalnym `(tileId, rot)` (wygląd) i `flagsOf(tileId)` z `computeTileFlags(rogi)` (logika). |
| 5 | Różnica wyglądu daje `override = (tileId, rot)` tylko w danych wyglądu. Różnica flag albo kafel specjalny daje `override` w `sim`, z flagami z ID. |
| 6 | Raport: liczba override'ów per mapa, lista kafli `tkCustom` i konfliktów rogów. Cel: zero różnic wizualnych i logicznych po konwersji. |

### 4.2 Przypadki szczególne

| Przypadek | Postępowanie | Co tracimy |
|---|---|---|
| Wodospady, mosty (dokładność 5, `tkCustom`) | Override z flagami z ID. Rodzaj wierzchołków z sąsiadów (najbliższy niespecjalny). | Nic. Tych kafli nie da się malować pędzlem rodzaju, tak samo jak w Remake'u. |
| Woda / FastWater / brzegi | Wierzchołki Water/FastWater (para równoważna), kafle brzegu z `Combo` z własną animacją. | Nic. |
| Drogi, wykopy | `overlay` (254, 249..255) zamiast ID kafla. | Nic. |
| Pola zboża i winnice | `fieldStage` + rodzaj pod spodem (Q2). | Do ustalenia. |
| Złoża kamienia i rud | `deposit` z `tiles.json` (`Stone`/`Coal`/`Iron`/`Gold`), wygląd etapu z tabeli `deposit → tileId` (Q1). | Do ustalenia. |
| Kafle „C” (`IsCustom`) | Override, chyba że round-trip daje ten sam kafel. | Nic. |
| Blok 357..596 (góra + 2 rodzaje) | Dostępny dla resolvera jako kafle 3-rodzajowe, jeśli mają `CornersTerKinds` (Q3). | Bez nich zostaje fallback masek. |
| Ostatni wiersz i kolumna `.map` | Mapa KaM `MapX×MapY` daje `(MapX-1)×(MapY-1)` kafli i `MapX×MapY` wierzchołków. | Nic (dane i tak nieużywane). |

## 5. Element 4: skalowanie do 1024²

### 5.1 Pamięć (1024² kafli)

| Dane | B/kafel lub wierzchołek | Razem |
|---|---|---|
| Wierzchołki (`kind`, `height`, `vertexOccupant`, `vertexFlags`) | 4 | ~4 MB |
| Kafle statyczne (`override`, `overrideRot`, `overlay`, `deposit`, `fieldStage`) | 6 | ~6 MB |
| Kafle dynamiczne (`object`, `objectAge`, `tileLock`, `owner`, `occupant`) | 10 | ~10 MB |
| `PassabilityCache` | 2 | ~2 MB |
| Render: rekordy wyglądu na GPU | 8–16 | 8–16 MB VRAM |
| Mgła wojny, 1 B/kafel/gracz | 1 × gracze | ~1 MB na gracza |

Całość terenu w `sim` to ~22 MB. Wniosek: układ row-major SoA wystarcza. Kafelkowanie Morton/blokowe nie jest potrzebne; można je rozważyć dopiero po profilowaniu pathfindingu.

### 5.2 Koszty na tick

| System | Remake | Proponowane | Skala |
|---|---|---|---|
| Wzrost roślin i pól | skan co 200. kafla | **bez zmian** (faza = `index mod 200`, row-major) | N/200 na tick |
| Przechodniość | `UpdatePassability(rect)` | bez zmian, z kanału brudnych prostokątów | O(zmiany) |
| Spójność obszarów | lokalny flood fill albo globalny | komponenty per klaster + graf klastrów (razem z HPA*, Q5) | O(klaster) |
| Mgła wojny | pętla po całej mapie na gracza | `lastSeenTick` + odsłanianie przy ruchu (Q6) | O(ruchy) |
| Render terenu | przebudowa VBO wycinka co tick | tekstury danych + `glTexSubImage2D` brudnych prostokątów | O(zmiany) |
| Minimapa | pełny przebieg | tekstura W×H, aktualizowana z brudnych prostokątów | O(zmiany) |

### 5.3 Kanał zmian

`TerrainDirty{ Rect rect; u8 mask /* Kind|Height|Overlay|Object|Flags|Owner */ }`. Prostokąty są scalane w obrębie ticku i publikowane jako zdarzenie symulacji. Kolejność jest deterministyczna, ale konsumenci (render, minimapa) i tak nie wpływają na stan. Pathfinding jest w `sim` i czyta ten sam kanał synchronicznie na końcu fazy terenu. Rozmiar chunka nie jest częścią kontraktu: render może używać 64×64, a pathfinding 32×32.

## 6. Element 5: wysokość i oświetlenie

| Wielkość | Wartość z oryginału (przypiąć testem) | Implementacja |
|---|---|---|
| Przesunięcie ekranowe | `H / 33.333` kafla (1,2 px przy kaflu 40 px) | vertex shader, z tekstury wysokości |
| Światło wierzchołka | `s = clamp((H[y][x] - (H[y+1][x] + H[y][x-1]) / 2) / 22, -1, 1)`; woda: `clamp(s*1.3 + 0.1)`; brzeg mapy: `-1` | fragment/vertex shader z tekstury wysokości i rodzaju; interpolacja liniowa po kwadracie jak w Remake'u |
| Mnożnik | `L>0: 1 + G(L)`, `L<0: 1 - G(-L)`, `G(i) = clamp(round(i*1.0625 - 16), 0, 255)/255` | analitycznie, jeden przebieg zamiast dwóch blendów |
| Przestrzeń koloru | Remake mnoży w gamma (bez sRGB) | **liczyć w gamma**, przed ewentualną konwersją sRGB; inaczej zbocza zmienią jasność |
| Nasycenie | `dst * (1 + G)` obcinane do 1 w 8-bitowym buforze | `clamp` w shaderze |
| Próg przechodniości | chód 25, dom 18, kopalnia 25; ×2 krawędź prawa i przekątna 3↔2 | `sim`, `computeTileFlags` |
| Wysokość sprite'ów | dwuliniowo z 4 rogów | `render` (float) |

Ukryte sprzężenie: zmiana wysokości w `sim` (spłaszczanie terenu pod budowę, jeśli występuje, Q7) musi oznaczać brudny prostokąt +1. Światło zależy od sąsiadów S i W.

## 7. Propozycje według wpływu

| # | Propozycja | Wpływ | Koszt | Ryzyko |
|---|---|---|---|---|
| P1 | Komórka logiczna = kafel; rodzaj i wysokość na wierzchołkach; flagi kafla jako cache z reguły rogów Remake'a. | Bardzo wysoki: ratuje współrzędne misji, obrysy domów i pozycje jednostek. | Niski (zmiana dokumentów, przed kodem). | Niskie |
| P2 | Hybrydowy render: oryginalne kafle (z animowanymi brzegami) mają pierwszeństwo, maski Remake'a jako fallback, kompozycja w shaderze. Korekta ADR-0003 §4 (importer zachowuje kafle przejść i maski). | Wysoki: wierny wygląd map oryginału. | Średni (resolver + `Combo` jako dane). | Niskie |
| P3 | Konwersja bezstratna: `ADDN` albo dokładność z deterministycznym tie-breakiem, round-trip wygląd+flagi, `TileOverride` w sim i w danych wyglądu. | Wysoki: zero regresji na kampaniach. | Średni (narzędzie + testy na wszystkich mapach). | Średnie: liczba override'ów nieznana (Q3) |
| P4 | Jeden kanał `TerrainDirty{rect, mask}` dla renderu, minimapy i pathfindingu; tablice z rozmiarem z runtime. | Średni–wysoki: warunek skali 1024². | Niski | Niskie |
| P5 | Render przez tekstury danych + vertex pulling + `glTexSubImage2D` zamiast VBO per chunk. | Średni: prostszy kod, brak przebudowy buforów. | Średni | Niskie (GL 4.6) |
| P6 | Oświetlenie analitycznie w jednym przebiegu, w gamma, formuła 1:1. | Średni: mniej przebiegów, łatwy test. | Niski | Niskie, jeśli przypięte golden image |
| P7 | Złoża i pola jako jawny stan per kafel (`deposit`, `fieldStage`), wygląd etapu z tabeli danych. | Średni | Niski | Zależy od Q1/Q2 |
| P8 | Graf przejść jako miękka preferencja generatora, bez blokady w edytorze. | Niski–średni | Niski | Niskie |

## 8. Testy przypinające oryginalne liczby

| Test | Źródło liczb |
|---|---|
| `computeTileFlags`: tabela przypadków (≥3 rogi, 2 rogi + baza, weto Lava/Abyss, wykluczenia `Roadable`, brzeg mapy, 3×3 domów) | research §1 |
| `CheckHeightPass`: progi 25/18/25 i ×2 | research §1 |
| Round-trip konwersji wszystkich map kampanii: 0 różnic flag, 0 różnic wyglądu | narzędzie konwersji |
| Światło: wartości dla siatek wysokości (płaska, stok S, stok W, woda, brzeg) i krzywa `G` | research §4 |
| Przesunięcie Y `H/33.333` | research §4 |
| Animacje: woda 8×1, bagno 3×8, wodospad 5×1, faza globalna z ticku | research §5 |
| Alfa `BlendingLvl`: `1 - lvl/15`, domyślnie 8 | research §2 |
| Wzrost: każdy kafel dokładnie co 200 ticków przy 64², 256² i 1024² | research §6 |
| Mapowanie współrzędnych misji (0-based +1) i rozmiar mapy (`MapX-1` kafli) | data-formats §5 |
| Golden image: 3 mapy oryginału (brzeg, góry, śnieg) porównane ze zrzutami Remake'a | zrzuty Remake'a |
| Stabilność hasha wariantu (stałe wartości dla znanych `(x, y, seed)`) | nasz algorytm |

## 9. Odstępstwa widoczne dla gracza (kandydaci do deviations.md)

| # | Odstępstwo | Gdzie widoczne | Rekomendacja |
|---|---|---|---|
| D-1 | **Korekta istniejącego wpisu #1:** nie „blendowanie zamiast kafli przejść”, tylko „oryginalne kafle przejść + maski Remake'a tam, gdzie kafla brak”. Mapy oryginału wyglądają identycznie. | Brak zmiany na mapach oryginału | Przepisać wpis #1 |
| D-2 | Układy przekątne rogów rysowane maską zamiast spłaszczania do „3 rogi” | Edytor, nowe mapy | Przyjąć |
| D-3 | **Korekta wpisu #4:** dual grid dotyczy tylko rodzaju i wysokości; logika zostaje na kaflach. Odczuwalne tylko w edytorze (malowanie rogów zamiast wybierania kafli). | Edytor | Przepisać wpis #4 |
| D-4 | Opcjonalny szum na krawędziach masek dla par bez oryginalnego kafla | Nowe i generowane mapy | Propozycja, decyzja użytkownika (gust) |
| D-5 | Filtrowanie i skalowanie tekstur terenu przy natywnych rozdzielczościach (nearest vs wygładzanie) | Wszędzie | Decyzja użytkownika (gust); domyślnie jak Remake |
| D-6 | Inne trasy długie przy HPA* (jeśli bez pełnego wygładzania) | Ruch jednostek | Rozstrzygnąć w ADR pathfindingu (Q5) |
| D-7 | Mapy większe niż 256² (istniejący wpis #3) | Wybór mapy | Bez zmian |

## 10. Pytania otwarte

| # | Pytanie (dokładne) | Do kogo | Blokuje |
|---|---|---|---|
| Q1 | Jak Remake reprezentuje wyczerpywanie złóż kamienia i rud: czy kamieniarz lub kopalnia zmienia ID kafla etapami (jakie sekwencje ID, przy jakich ilościach), i w co zamienia się kafel po wyczerpaniu (rodzaj rogów)? | `kam-researcher` | P7, model `deposit` |
| Q2 | Czy pola zboża i winnice to zmiana ID kafla (flagi `Corn`/`Wine`) czy nakładka? Jakie ID i etapy, i co zostaje po usunięciu pola? | `kam-researcher` | P7 |
| Q3 | Ile kafli na mapach kampanii i misji oryginału nie przechodzi round-tripu (wygląd i flagi) przy algorytmie dokładności? Czy blok 357..596 ma `CornersTerKinds` i gdzie jest używany? | narzędzie konwersji (prototyp) | P3, rozmiar override |
| Q4 | Pivoty sprite'ów obiektów w RX: czy wizualnie stoją na wierzchołku czy na środku kafla? | importer zasobów | tylko render |
| Q5 | Czy akceptujemy trasy długie różne od A* Remake'a? Jeśli nie: HPA* z rafinacją A* w korytarzu klastrów (optymalność lokalna) albo A* z ograniczeniem i cache'em. | ADR pathfindingu | D-6 |
| Q6 | Dokładne czasy odsłaniania i zanikania mgły w Remake'u (żeby `lastSeenTick` dał identyczny efekt) | `kam-researcher` | ADR mgły wojny |
| Q7 | Czy budowa domu zmienia wysokości wierzchołków (spłaszczanie), kiedy i o ile? | `kam-researcher` | zdarzenia `Height` |

## 11. Szkic decyzji do ADR-0004

1. **Siatka:** mapa ma W×H kafli i (W+1)×(H+1) wierzchołków. Komórka logiczna symulacji (jednostki, domy, obiekty, drogi, pola, właściciel, mgła) to **kafel**. Wierzchołek przechowuje `kind: u8`, `height: u8` i zajętość przekątnej.
2. **Jedno źródło prawdy rodzaju:** rodzaj terenu żyje wyłącznie na wierzchołkach. ID kafla nie jest stanem symulacji, z wyjątkiem `TileOverride` dla kafli specjalnych.
3. **Flagi kafla** liczy czysta funkcja `computeTileFlags` z 4 rogów (reguła rogów Remake'a), wysokości (`CheckHeightPass` 25/18/25, ×2), override'u, nakładki, obiektu, blokady i sąsiedztwa 3×3. Wynik jest cache'owany w `u16` per kafel i przeliczany z brudnych prostokątów. Właściwości rodzajów są w `terrain_kinds.json` generowanym z `tiles.json`.
4. **Stan zasobów:** `deposit: u8` i `fieldStage: u8` per kafel to stan symulacji; wygląd etapu daje tabela danych (szczegóły po Q1/Q2).
5. **Podział modułów:** `sim` zna rodzaje, wysokości, flagi i nakładki. `render` posiada `TerrainAppearance` (wariant, rotacja, warstwy, `BlendingLvl`), oświetlenie i animacje. Symulacja nie czyta niczego z warstwy wyglądu.
6. **Render:** oryginalny kafel ma pierwszeństwo (override → `Combo` jako dane → warstwy masek Soft1–3/Straight/Gradient z `TER_KIND_ORDER`, woda w bazie). Kompozycja odbywa się w shaderze z tablicy tekstur kafli i masek. Bez szumu (szum to osobne odstępstwo).
7. **Rewizja ADR-0003 §4:** importer zachowuje oryginalne kafle (w tym przejścia i klatki animacji) oraz maski; „tekstury bazowe” to kafle `BASE_TERRAIN`.
8. **Warianty:** mapy oryginału zachowują zapisany wariant i rotację. Nowe i zmienione kafle dostają wariant ze stałego, przypiętego testem hasha `(x, y, mapSeed)`. Zmiana rodzaju wierzchołka czyści override 4 sąsiednich kafli.
9. **Animacje** terenu: klatka z numeru ticku symulacji (faza globalna), parametry z `AnimLayers`.
10. **Wysokość i światło:** przesunięcie `H/33.333` kafla; światło wg formuły Remake'a (S/W, `/22`, woda `×1.3+0.1`, brzeg `-1`, krzywa `G`), liczone w jednym przebiegu w przestrzeni gamma.
11. **Konwersja:** `ADDN`, jeśli jest; inaczej algorytm dokładności z deterministycznym tie-breakiem. Round-trip wyglądu i flag, różnice zapisywane jako override. Kryterium akceptacji: 0 różnic na mapach kampanii.
12. **Skala:** rozmiar z mapy w runtime, do 1024². SoA row-major, ~22 MB terenu w `sim`. Brak tablic `MAX_MAP_SIZE`.
13. **Zmiany terenu** publikuje `TerrainDirty{rect, mask}`, scalany per tick. Render, minimapa i pathfinding chunkują niezależnie.
14. **Wzrost:** skan co 200. kafla (`TERRAIN_PACE=200`), faza `index mod 200`, tempo niezależne od rozmiaru mapy.
15. **Poza zakresem ADR-0004:** pathfinding (HPA*, spójność obszarów) i mgła wojny dostają osobne ADR-y. Teren daje im tylko flagi i kanał zmian.
16. **Testy wymagane przed `Accepted`:** lista z §8.
