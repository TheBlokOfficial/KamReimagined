# ADR-0007: Domy: dane, stan w symulacji, wstawienie z misji, render

- **Status:** Accepted (2026-10-20)
- **Data:** 2026-10-20
- **Poziom decyzji:** D2

## Kontekst
Mapy kampanii mają gotowe domy (`SET_HOUSE`, `SET_STOCK`). Pierwszy krok to dom gotowy, bez robotnika, budowy, towarów
i uszkodzeń. Zachowanie i liczby: [house-placement.md](../research/kam-remake/house-placement.md),
[house-render.md](../research/kam-remake/house-render.md), [sprites-houses.md](../research/kam-remake/sprites-houses.md).
Encje: [ADR-0002](0002-simulation-core.md) pkt 6 i 9. Przegląd: [reviews/houses.md](../archive/reviews/houses.md).

## Decyzja

1. **Dane typu domu** (reguła „dane w plikach”):
   - `assets_src/houses/houses.json`: typy z jawnym, stałym `id` (to `sim::HouseType`, zapisywany w stanie), kluczem
     (`sawmill`...), id skryptu KaM (0-based), planem 4×4 (`0` brak, `1` dom, `2` dom i wejście) i rodzajem kopalni
     (`iron`, `gold` albo brak). Plan pochodzi z `PlanYX` Remake'a, którego nie ma w `houses.dat`.
   - `houses.dat` czyta `data::readHouseDat` do neutralnej struktury (29 rekordów). Rynek nie ma rekordu: import i `sim`
     wstawiają go jak każdy dom (plan jest w `houses.json`), render go na razie nie rysuje.
   - Test na prawdziwych danych: kolumna `2` w planie = `EntranceOffsetX` z `houses.dat` dla 28 typów.
2. **Stan w `sim`** (`sim` linkuje `data`):
   - `World` dostaje jawnie definicje typów domów (plan, wejście). `sim::House { HouseType type; std::uint8_t owner;
     TilePos position; }`, gdzie `position` to pozycja Remake'a (dolny wiersz planu, kolumna 3). Wejście i obrys
     liczy `sim` z definicji.
   - `World` trzyma `Pool<House>` i daje widok tylko do odczytu, iterowany po slocie.
   - Teren dostaje per kafel `TileLock` (`None`, `House`; `Fenced` i `Digged` wejdą z budową), w widoku i w hashu.
     Blokada zmiany wysokości wierzchołka jest pochodną blokad 4 kafli wokół, nie osobnym stanem.
   - Jedyna droga dodania gotowego domu: `World::insertBuiltHouse(type, owner, position)`. Ustawia `TileLock::House`
     na kaflach planu i wstawia dom do puli w jednym kroku, więc niezmiennik „kafel `House` ⇔ dom w puli” pilnuje `sim`.
     Nie waliduje miejsca (to robi wywołujący) i nie zmienia wysokości ani nakładek.
   - Właściciel kafla (`TileOwner`, minimapa) wchodzi z minimapą. Stan domu (robotnik, praca) wchodzi z jednostkami.
3. **Wstawienie z misji** należy do ścieżki importu (dziś `game/mission_terrain`, docelowo importer), tak jak drogi
   i pola, bo odtwarza zaokrąglenia Remake'a na wysokościach 0..100. W kolejności komend misji:
   - `SET_HOUSE`: walidacja `CanPlaceHouseFromScript` (house-placement.md §1, §6.2; odrzucenie = ostrzeżenie,
     misja wczytuje się dalej), blokady planu, droga na kaflu `2`, usunięcie wszystkich obiektów spod planu,
     spłaszczanie kafli planu wierszami z blokadą wierzchołków odświeżaną jak w Remake'u (§6.1);
   - `SET_STOCK`: magazyn bez walidacji, pozycja i drogi według house-placement.md §6.6;
   - drogi skryptu po wszystkich komendach; ich spłaszczanie nie rusza wierzchołków stykających się z domem.
   Wynik: teren i lista domów; `game` buduje `World` i woła `insertBuiltHouse` dla każdego domu.
   `EnsureWalkable` (rekurencyjne spłaszczanie sąsiadów) pomijamy do czasu pomiaru: test na mapach kampanii liczy
   kafle, które po imporcie nie spełniają progu wysokości `hpWalking`, a były go spełniały przed nim.
   Reguły stawiania domu przez gracza powstaną w `sim` razem z budową, na wysokościach 0..255.
4. **Render:**
   - Jeden renderer sprite'ów dla wielu archiwów (Trees, Houses): numer sprite'a w instancji jest globalny
     (baza archiwum + slot), więc obiekty mapy i domy są w jednej liście, jednym sortowaniu i jednym przebiegu.
   - Listę domów do narysowania buduje `game` z widoku `World` (tu wejdzie filtr mgły wojny); `render` dostaje `span`
     elementów (typ, właściciel, pozycja) i przycina je zasięgiem z wysokości i rozmiaru sprite'a, jak `mapObjectClip`.
   - Klucz sortowania domu bez wysokości terenu (house-render.md §2); wszystkie warstwy domu dzielą klucz korpusu
     i kolejność dodania; sort stabilny, obiekty mapy przed domami przy remisie.
   - Wysokość domu: jedna próbka z lewego dolnego wierzchołka kafla `position`, bez interpolacji.
   - Animacje gotowego domu bez robotnika: Flagpole, Flag1–3, licznik = globalny tick.
   - Kolor drużyny: maska sprite'a w osobnej teksturze R8 o układzie atlasu, kolory graczy w uniformie, indeks koloru
     w instancji (0 = brak). Jeden przebieg z mieszaniem premultiplied (`ONE, ONE_MINUS_SRC_ALPHA`):
     `rgb = base·a·(1−m) + team·m`, `alpha = 1 − (1−a)(1−m)`, równoważne dwóm quadom Remake'a. Korpus bez koloru.
     Piksele pod maską mają w Remake'u stały kolor (indeksy palety 24..26 `#101010`, 27..30 `#FFFFFF`); test na
     prawdziwych danych potwierdza, że `Houses_a.rxx` już je zawiera.
   - Kolor gracza: `DEFAULT_PLAYERS_COLORS` w pliku danych, `SET_MAP_COLOR` (indeks palety `pal0.bbm`) i
     `SET_RGB_COLOR` z misji (house-placement.md §6.5).
   - Cienie z `Houses_a.rxx`, bez światła terenu na domu.

## Rozważone alternatywy

| Opcja | Dlaczego nie |
|---|---|
| Osobny renderer i przebieg na archiwum | Drzewa i domy muszą się przeplatać w jednej kolejności rysowania. |
| Kolor drużyny jako drugi quad (jak Remake) | Dwa razy więcej instancji i przełączeń blendu; premultiplied daje ten sam wynik w jednym przebiegu. |
| `PlanYX` jako tabela w kodzie (jak Remake) | Dane gry należą do plików danych. |
| Obrys z `BuildArea[10][10]` z `houses.dat` | Remake go ignoruje; nie wiemy, czy zgadza się z `PlanYX`. |
| Cała logika wstawienia z misji w `sim` | Odtwarza zaokrąglenia Remake'a na 0..100, czyli formacie wejściowym; to zadanie importu, jak drogi. W `sim` zostaje tylko atomowe wstawienie. |
| `render` iteruje pulę domów sam | Mgła wojny (deviations #12) musi filtrować domy; filtr należy do `game`, nie do danych encji. |
| Wskaźnik domu per kafel zamiast `TileLock` | Na razie nikt nie pyta „który dom”; hit-test domu wejdzie z UI. |

## Konsekwencje
- Mapy kampanii pokazują domy w kolorach graczy, z drogą pod wejściem i spłaszczonym terenem.
- Luki widoczne dla gracza, do roadmapy: śnieg na domach (dom ze skryptu na śniegu jest od razu ośnieżony), robotnik
  i stany Idle/Work (licznik animacji domu z opóźnieniem 1 ticku, dym), towary, budowa (maska postępu), uszkodzenia
  (`SET_HOUSE_DAMAGE`) i ogień, rynek, `EnsureWalkable` (po pomiarze), właściciel kafli, dom jako źródło widzenia.
- „Ostatni dom” skryptu (`fLastHouse`, cel `SET_HOUSE_DAMAGE` itp.) wejdzie z tymi komendami.
- Pomiar na 148 misjach kampanii: 12749 domów wstawionych, 2 odrzucone przez walidację.
- Bez `EnsureWalkable` 267 kafli kampanii traci próg wysokości `hpWalking`; dotyczy także dróg.
- Drobne: test zapisu domu przy krawędzi mapy.
