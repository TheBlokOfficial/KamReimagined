# Design review: jednostki z misji (przed ADR-0008, przyjętym 2026-10-20)

Źródła: [unit-placement.md](../../research/kam-remake/unit-placement.md), [unit-render.md](../../research/kam-remake/unit-render.md),
[terrain.md](../../research/kam-remake/terrain.md) §1 (przechodniość), [ADR-0002](../../decisions/0002-simulation-core.md) pkt 4–9,
[ADR-0004](../../decisions/0004-terrain.md) pkt 3, [ADR-0007](../../decisions/0007-houses.md), [reviews/houses.md](houses.md),
[reviews/terrain.md](terrain.md) 1.5 i 4.5, `world.hpp`, `pool.hpp`, `house.hpp`, `terrain.hpp`, `world_sprite_layer.hpp`,
`sprite_renderer.hpp` (`SpriteInstance`), fakty z czytnika `unit.dat` (gałąź `feat/data-unit-dat`).

Ogólnie: wzorzec ADR-0007 (dane w `assets_src`, import w `game`, atomowe wstawienie w `sim`, lista rysowania budowana
w `game`) pasuje do jednostek prawie bez zmian. Różnią się trzy rzeczy. Po pierwsze, reguły rozstawienia (spirala,
szyk grupy) będą potrzebne w `sim` przy rekrutacji i rozkazach, więc mają być czystymi funkcjami `sim`, a import tylko je
woła. Po drugie, import musi przeplatać jednostki z domami w kolejności pliku, bo jednostka blokuje późniejszy dom.
Po trzecie, klucz sortowania w całych pikselach nie wyrazi przesunięcia flagi o ±0,01 kafla (0,4 px).
Remake'owe elementy wnętrza do wymiany: Park-Miller, `PositionF` we floatach, trygonometria szyku, licznik flagi
inkrementowany co tick i wskaźnik `IsUnit` w kaflu.

Skróty: **O** obserwowalne, **I** wewnętrzne. Współrzędne u nas 0-based (kafel Remake'a `(X,Y)` = nasz `(X−1,Y−1)`).

## 1. Werdykty per element

| # | Element | Klasa | Remake | Werdykt | Uzasadnienie |
|---|---|---|---|---|---|
| 1.1 | `assets_src/units/units.json`: stałe `id` (= `sim::UnitType`), `key`, `kind` (`citizen`, `warrior`, `animal`), `datRecord` | I | enum `TKMUnitType` + tabele w kodzie | **keep** (wzorzec ADR-0007/P6) | Jawne `id` nie zależy od kolejności tablicy, więc zapisy i replaye są odporne na zmiany pliku. `datRecord` jawnie, bo kolejność 41 rekordów `unit.dat` nie jest kolejnością typów. |
| 1.2 | Dwie tabele id skryptu: `scriptUnitId` (`SET_UNIT`, 0..31) i `scriptGroupId` (`SET_GROUP`, 0..37), oba opcjonalne | O | `UNIT_OLD_ID_TO_TYPE`, `UNIT_ID_TO_TYPE` | **keep** | Dwa pola per typ zamiast dwóch tablic. Czytelne, a test T1 pilnuje obu odwzorowań. Wojsko TPR ma tylko `scriptGroupId`, zwierzęta `scriptUnitId` 24..31 i `scriptGroupId` 30..37 (to drugie nic nie tworzy, §1 researchu). |
| 1.3 | Przechodniość typu (`walk`, `wolf`, `fish`, `crab`) w `units.json` | O | `AllowedPassability` w kodzie | **keep** (jako dane) | Kaczka ma `fish`, a nie `walk`. To liczba z oryginału, test T1. |
| 1.4 | `PatchUnitSpec` jako `statPatches: [{unit, field, from, to}]`, stosowane, gdy wartość z `.dat` = `from` | O | warunkowe nadpisania w kodzie | **keep** (jako dane) | Zachowuje regułę Remake'a („tylko gdy plik ma wartość oryginału”), więc zmodowany `unit.dat` działa jak w Remake'u. Niepasujące `from` daje ostrzeżenie. Wartości końcowe pinuje test T2. |
| 1.5 | Tabele z kodu Remake'a: `UNIT_STILL_FRAMES`, `UNIT_TO_GROUP_TYPE`, `FlagX/YOffset[4][9]`, progi stadium ryby, `UNIT_OFF_X/Y`, `FLAG_X_OFFSET` | O (liczby) | stałe w kodzie | **replace** (do danych) | Reguła „dane w plikach”. Liczby jak w Remake'u. Tabele renderu idą do sekcji `render` w `units.json`, a nie do `sim`. |
| 1.6 | `unit.dat`: statystyki `TKMUnitSpecLegacy` + `[14][8]` pętli akcji + `serfCarry` | O | ten sam plik | **keep** | Czytnik jest gotowy. `sim` dostaje tylko statystyki, a pętle zostają w renderze (`sim` nie potrzebuje `Step[]`, dopóki akcje nie liczą czasu z `Count`). |
| 1.7 | Sloty 28–29 (machiny oblężnicze) | O | nieużywane | **keep** (ignorować) | Brak id skryptu i zachowania. Użycie byłoby nową treścią. Czytnik je czyta, a `units.json` ich nie wymienia. |
| 1.8 | Braki animacji (`count=1`, `Step[0]=-1`) i dziury `-1` w `walk` | O | `Step+1 = 0` | **open** (O3) | Trzeba sprawdzić, czy klatka stojąca `Step[UNIT_STILL_FRAMES[d] mod Count]` któregoś typu i kierunku trafia w `-1` i co wtedy rysuje Remake. |
| 2.1 | Rekord `sim::Unit` w jednej `Pool<Unit>` (ludzie i zwierzęta) | I | hierarchia klas `TKMUnit*` na stercie | **replace** | ADR-0002 pkt 6–7. Jedna pula oznacza jeden snapshot SoA, jedną siatkę zajętości i jeden `EntityId<Unit>` (np. cel rybaka). Fazy 4 i 5 ticku filtrują po `kind`. Pola w §2. |
| 2.2 | Pozycja: `tile` + `next` + `step` (int), bez `Fixed` w stanie | I (wynik O) | `fPositionF` (float) + `Round/Prev/Next` | **replace** | ADR-0002 pkt 4. Postój to `next = tile`, `step = 0`. `Fixed` wyprowadza tylko snapshot. Remake'owe sumowanie floatów odtworzy ADR ruchu na licznikach. |
| 2.3 | Kierunek `N..NW` (0..7) + klatka stojąca z tabeli | O | `TKMDirection` z `dirNA` | **keep** | `dirNA` nie jest stanem jednostki, więc w `sim` go nie ma. Indeks tabeli w danych przesuwa się o 1. |
| 2.4 | `animStep` w `sim` (u32), start `stillFrames[dir]` | I (wynik O) | `AnimStep` w jednostce, zapisywany | **keep** | Zależy od historii akcji (marsz go zachowuje, zwierzę zablokowane go nie zwiększa), więc render go nie wyliczy. Jest już w snapshocie ADR-0002 pkt 8. Wariant „wyprowadzany z `tick − actionStart`” odrzucam: zysk znikomy, a wyjątki (zablokowane zwierzę, `AbandonWalk`) go psują. |
| 2.5 | Właściciel: `u8`, gracze 0..26, `kNatureOwner` dla zwierząt | O | `HAND_ANIMAL = −2` | **keep** | Wartość wartownicza w tym samym polu. Zwierzęta są sojusznikami wszystkich i nie mają koloru (8.6). |
| 2.6 | `condition` (i16, 0..2700), `hitPoints` (u8, z `unit.dat`) | O | `fCondition`, `fHitPoints` | **keep** | Kondycja wspólna dla grupy (4.3). |
| 2.7 | `action`, `task` jako `std::variant` POD od razu (`Stay{ticksLeft, locked}`, `task = std::monostate`) | I | obiekty akcji i zadań | **replace** | Format zapisu i `visit` są gotowe na ADR-0002 pkt 7 bez przebudowy. `SetActionStay(10)` i `LockedStay` zwierząt dają się opisać jednym polem. |
| 2.8 | `fishCount` (u8, domyślnie 10, z P3 `SET_UNIT` 1..255) | O | `fFishCount` | **keep**, teraz | **Widoczne od razu:** stadium >8 rysuje `uaWork1`, a nie `uaWalk` (unit-render §4). Bez tego pola ryby wyglądają inaczej niż w Remake'u. |
| 3.1 | Zajętość: per kafel `u32` = slot jednostki + 1 (0 = wolny), cache pochodny | I | `Land.IsUnit` (wskaźnik) | **replace** | §3. Bit nie wystarczy: ruch, wymiana miejsc i walka pytają „kto”. Bez zapisu i hasha, odbudowywana z puli (ADR-0002 pkt 9, wariant „dowodnie odbudowywalny”). |
| 3.2 | Jedna jednostka na kafel, zwierzęta i ryby też | O | jak obok | **keep** | Zwierzę blokuje autoplace i dom. Wyjątki przy mijaniu (`UnitSwap`) należą do ADR ruchu. |
| 4.1 | `Pool<Group>`: `members` = `std::vector<EntityId<Unit>>`, chorąży = `members[0]`, `Unit::group` | O (chorąży) / I | `TKMUnitGroup` + lista wskaźników | **keep** (semantyka) | Chorąży to pierwszy *postawiony* członek. Gdy zginie, zostaje nim następny. Lista ma kolejność, którą trzeba zachować. |
| 4.2 | Licznik flagi: `bornTick` w grupie, klatka `tick − bornTick` | I (wynik O) | `fTicker`, `Inc` co tick w `UpdateState` | **replace** | Ta sama faza bez zapisu co tick. Globalny tick odpada: grupy utworzone później (podział, rekrutacja) machają w innej fazie niż w Remake'u. |
| 4.3 | `orderTile`, `orderDir`, `unitsPerRow` przycięte do `1..Count`, wspólna kondycja | O | jak obok | **keep** | `orderTile/Dir` jest potrzebne dopiero przy rozkazach, ale kosztuje 6 B i zamyka format. |
| 5.1 | `PassabilityCache` (`u16`/kafel) w `sim`, na razie bity `walk`, `wolf`, `fish`, `crab` | I | `UpdatePassability(rect)` | **keep** (ADR-0004 pkt 3) | Czysta funkcja `computeTileFlags`, cache pochodny bez zapisu. Import woła tę samą funkcję (§4). |
| 5.2 | Dokładne warunki `tpWolf`, `tpFish`, `tpCrab` | O | `KM_Terrain.pas:3752-3863` | **open** (O1) | terrain.md opisuje je tylko jako „analogiczne”. Od nich zależy, gdzie staną zwierzęta. |
| 5.3 | `WalkConnect` (ID obszaru `walk`) liczony teraz flood fillem | I (wynik O) | globalny flood fill | **keep**, teraz | Odłożenie ma widoczne skutki (§5). Koszt to jeden przebieg O(W·H) (1024² poniżej 10 ms). Pathfinding i tak go potrzebuje (terrain 4.5). |
| 5.4 | Reguła sąsiedztwa `WalkConnect` (4 czy 8, przekątne z `CanWalkDiagonally`?) | O | ? | **open** (O2) | Bez tego wyspy mogą się łączyć po przekątnej inaczej niż w Remake'u. |
| 6.1 | Spirala `GetPositionFromIndex` 0..50 jako `constexpr` tablica 51 offsetów | O | wzór z pierścieniami | **keep** (kolejność) | Tablica jest prostsza i testowalna wprost (T4). |
| 6.2 | Szyk `GetPositionInGroup2` | O (wynik) / I (float) | `sin/cos`, `Round` banker's | **replace** | Całkowita macierz obrotu (§6). Dla przekątnych `Round(0.99702·m) = m` przy `|m| ≤ 167`, a wyżej w Q32. Test T5 na wszystkich kombinacjach. |
| 6.3 | Reguły rozstawienia jako czyste funkcje w `sim` (`placement.hpp`), wołane przez import | I | metody `TKMHand*`/`TKMUnitGroup` | **replace** | Ta sama funkcja posłuży rekrutacji, wyjściu z domu i rozkazom szyku. Import dostarcza im swoją siatkę roboczą (§4). |
| 6.4 | `World::insertUnit`, `World::insertGroup` atomowo, bez walidacji miejsca | I | konstruktor + `UnitAdd` z asercją | **keep** (wzorzec ADR-0007) | Niezmiennik „zajętość ⇔ pula” i „`unit.group` ⇔ `group.members`” pilnuje `sim`. |
| 6.5 | Kolejność pliku: jednostka przed domem blokuje dom, dom przed jednostką ją odsuwa | O | jeden przebieg | **keep** → wymaga zmiany importu (P1) | Dziś import domów nie zna jednostek. |
| 6.6 | Błędne komendy (brak kierunku → `Assert`, `naRząd = 0`, typ spoza 0..31) | O (brzeg) | asercja lub śmieci | **replace** | Ostrzeżenie i pominięcie komendy. Crash nie jest zachowaniem do odtworzenia, więc to nie D3. |
| 6.7 | `SET_UNIT` z typem wojska 14..23: wojownik bez grupy, bez flagi | O | jak obok | **keep** | Tworzyć tak samo. Dalsze zachowanie ustali ADR wojska. |
| 6.8 | `SET_UNIT_BY_STOCK`, `SET_UNIT_FOOD`, `SET_GROUP_FOOD` od razu | O | jak obok | **keep** | Koszt bliski zera: import zna już magazyny i „ostatnią jednostkę”. Kondycja z misji jest wtedy wierna od początku. |
| 7.1 | Losowanie kondycji: `RandomStream(MapInit, subject = numer komendy jednostki)` | I | Park-Miller, ziarno 4, 1 wywołanie na jednostkę + 1 na grupę | **replace** | ADR-0002 pkt 5: sekwencja nie jest obserwowalna. Odtworzenie seed=4 wymaga nieznanych wcześniejszych wywołań (unverified). Klucz z numeru komendy nie zależy od slotów ani od zwierząt. |
| 7.2 | Rozkład: `n = below(2001)`, `condition = 1350 + (27·n + 50) / 100` | O | `Round(2700·(0.5 + n/10000))` | **keep** (całkowicie) | Zakres 1350..1890 i krok 0,27 jak w Remake'u, bez floatów. Remisy `.5` Remake'a na `Single` są nieokreślone, my zaokrąglamy w górę (±1 tick głodu). |
| 8.1 | Lista rysowania jednostek i flag budowana w `game` z widoku `World` i snapshotu | I | render czyta żywe obiekty | **keep** (ADR-0007, deviation #12) | Tu wejdzie filtr dynamicznej mgły. |
| 8.2 | Klucz z klatki stojącej bieżącej akcji (`idStill`), bez wysokości terenu | O | `RP:1054` | **keep** | Klucz `40·y + 24 + pivotY + sizeY` px (0-based, stopy `y + 0,6`). |
| 8.3 | Rozdzielczość klucza: `sortKey` w 1/5 px sprite'a (= 1/200 kafla) | I (wynik O) | float | **replace** | 0,01 kafla = 0,4 px, czyli w całych pikselach flaga dostałaby remis zamiast ±. 1/5 px jest dokładne dla 1 px i 0,01 kafla, a zakres 1024·200 mieści się w `int32`. §7. |
| 8.4 | Kolejność przy remisie = kolejność dodania: obiekty mapy; potem dla każdej ręki: jednostki, flagi, domy; zwierzęta na końcu | O | `gHands.Paint` | **keep** | Jeden stabilny sort po wszystkich dopisaniach. Dziś `collectHouses` sortuje swój fragment, a musi powstać jeden sort końcowy. |
| 8.5 | Wysokość: dwuliniowa z 4 wierzchołków w punkcie stóp | O | `RenderFlatToHeight` | **keep** | Jest inna niż w domach (jedna próbka). Ma znaczenie już dla stojących (stopy w `(x+0,5, y+0,6)`). Test T13. |
| 8.6 | Kolor drużyny z maski, w `Units` **bez** limitu `id > 400`; zwierzęta bez koloru | O | `TeamColors` | **keep** + open (O4) | Importer maski działa per archiwum. Jeśli sprite'y zwierząt mają piksele 24..30, Remake malował je na biało, więc trzeba zarezerwować indeks „biały”. |
| 8.7 | Cień z `Units_a.rxx` w quadzie sprite'a | O | jak obok | **keep** | Bez osobnego przebiegu. |
| 8.8 | Flaga: `uaWalkArm` typu i kierunku chorążego, offsety grupy, klucz ∓0,01, kolor właściciela | O | `RP:1140-1181` | **keep** | `pY` przesunięte o ∓0,01 wchodzi też do wysokości dwuliniowej flagi. Odtworzyć dosłownie. |
| 8.9 | `SpriteInstance` bez nowych pól (24 bity sprite'a + 8 bitów koloru, `x`, `y`, `sortKey`) | I | — | **keep** | Interpolacja i cień są przed instancją albo w sprite'cie. Potrzebne tylko zarezerwowane indeksy kolorów (8.6, przyszłe zaznaczenie). |
| 8.10 | Przycinanie z zasięgu sprite'ów archiwum `Units` (jak `houseClip`) | I | margines 2 kafli | **replace** | Margines Remake'a może uciąć wysokie sprite'y (jeździec na wzgórzu) przy krawędzi ekranu. Zasięg z geometrii jest konserwatywny. |
| 8.11 | Snapshot `prev/curr` z `kNoInterpolate` przy wstawieniu | I | `TKMUnitVisual` | **keep** (ADR-0002 pkt 8) | Stojący: `prev = curr`. |

Liczby: **keep 31, replace 12, open 3** (razem 46; wiersz 8.6 ma dodatkowo otwarte O4).

## 2. Rekomendacje per pytanie briefu

| Q | Rekomendacja | Kryterium |
|---|---|---|
| 1 | `units.json`: `id`, `key`, `kind`, `datRecord`, `scriptUnitId`, `scriptGroupId`, `passability`, `groupType` (wojsko), `statPatches`; sekcja `render`: `stillFrames[8]`, `flagOffsets[groupType][8]` (x, y), `fishStages`, offsety stóp i flagi. Z `unit.dat`: HP, Attack, AttackHorse, Defence, Speed, Sight, pętle akcji, `serfCarry`. Sloty 28–29 ignorujemy. | dane w plikach, stabilność zapisów |
| 2 | `Unit { u8 type; u8 owner; u8 dir; u8 fishCount; i16 condition; u8 hitPoints; TilePos tile, next; u16 step; u32 animStep; EntityId<Group> group; UnitAction action; UnitTask task; }`. `animStep` w `sim`. Ruch dopisuje tylko wartości `next`, `step` i alternatywy wariantów. | poprawność, ADR-0002 pkt 4, 7, 8 |
| 3 | `UnitGrid`: `u32` per kafel (slot+1), cache pochodny bez zapisu i hasha, odbudowa przy `load`, w debug sprawdzenie zgodności z pulą po każdym ticku. | wydajność (4 MB przy 1024²), poprawność |
| 4 | `Group { u8 owner; TilePos orderTile; u8 orderDir; u16 unitsPerRow; u32 bornTick; std::vector<EntityId<Unit>> members; }`. Flaga liczy `tick − bornTick`, a nie ma własnego licznika. | koszt utrzymania |
| 5 | `computeTileFlags` (podzbiór `walk/wolf/fish/crab`) i `WalkConnect` w `sim` jako czyste funkcje i cache pochodne. Import woła te same funkcje na swoim terenie roboczym. `WalkConnect` teraz, nie później. | poprawność, modułowość |
| 6 | Spirala, szyk i `findPlaceForUnit` jako czyste funkcje `sim` nad interfejsem `PlacementGrid`. Import przechodzi komendy w kolejności pliku i woła je. Wynik trafia do `game`, który woła `World::insertUnit/insertGroup`. | modułowość: jedna implementacja dla misji i gry |
| 7 | Nasz `RandomStream` (`MapInit`, `subject` = numer porządkowy komendy jednostki lub grupy, `salt` = indeks członka), ten sam rozkład. Nie jest to D3. | ADR-0002 pkt 5 |
| 8 | Lista jednostek i flag w `game` (`UnitDrawItem`, `FlagDrawItem`). Render liczy klucz, pozycję i klatkę. Klucz w 1/5 px. Kolejność dodania jak w Remake'u. Instancja bez zmian. | wierność obrazu |
| 9 | Jeden przebieg importu w kolejności pliku z roboczą siatką zajętości. `CanPlaceHouseFromScript` dostaje test „kafel zajęty przez jednostkę”. | wierność |
| 10 | Testy T1–T14 (§8). | — |

## 3. Zajętość, zapis i hash

- Remake trzyma wskaźnik w kaflu. My trzymamy indeks slotu, a nie `EntityId` (8 B): siatkę zmienia tylko `World` atomowo z pulą,
  więc generacja nic nie wnosi. Bit odpada, bo ruch (mijanie, `UnitSwap`, odpychanie stojących), walka i wybór myszą pytają „kto”.
- Siatka jest funkcją pozycji jednostek (`next`), więc nie wchodzi do zapisu ani hasha. Hash puli wystarcza: rozjazd siatki
  bez rozjazdu puli to błąd kodu, który łapie asercja debug „siatka = przebudowa z puli”.
- Wyjątki z mijaniem (dwie jednostki chwilowo na jednym kaflu) rozstrzygnie ADR ruchu. Reguła „siatka jest funkcją stanu
  jednostek” musi wtedy zostać zachowana, np. przez pole `swapPartner` w akcji, a nie przez drugi stan w siatce.

## 4. Wstawienie z misji i kolejność względem domów (Q6, Q9)

Remake robi wszystko w jednym przebiegu w kolejności pliku. Mamy dwie zależności obserwowalne:
(a) jednostka postawiona wcześniej odrzuca późniejszy dom (`IsUnit ≠ nil` w walidacji);
(b) jednostka postawiona po domu widzi jego blokadę i spłaszczony teren (przechodniość i `WalkConnect` na bieżąco).

| Wariant | (a) | (b) | Koszt |
|---|---|---|---|
| Jednostki po imporcie, w `sim` na gotowym `World` | nie | tylko dla jednostek po wszystkich domach | najmniejszy |
| **Jeden przebieg importu z roboczą siatką** (rekomendacja) | tak | tak | średni |

Rekomendowany przebieg:
1. Import trzyma `PlacementScratch`: siatkę zajętości (bit wystarczy, bo import nie pyta „kto”), flagi `computeTileFlags`
   liczone leniwie dla prostokątów zmienionych przez dom oraz `WalkConnect` przeliczany leniwie (flaga `dirty` po domu,
   przeliczenie przy pierwszej następnej komendzie jednostki; typowo kilka przeliczeń na misję, bo pliki grupują komendy per gracz).
2. `SET_UNIT`, `SET_GROUP` i `SET_UNIT_BY_STOCK` wołają `sim::findPlaceForUnit` i `sim::formationOffset`, zapisują wynik
   (`MissionUnit{type, owner, tile, dir, condition, fishCount}`, `MissionGroup{owner, orderTile, orderDir, unitsPerRow,
   condition, members}`) i zaznaczają kafel.
3. `SET_HOUSE` sprawdza także siatkę jednostek.
4. `game` buduje `World` z terenem końcowym, wstawia domy, potem jednostki i grupy w kolejności pliku. `World` w debug
   sprawdza, że kafel jednostki spełnia własny `PassabilityCache` jej typu. To łapie rozjazd importu z `sim`, np. przez
   skalę wysokości 0..100 ↔ 0..255 (ADR-0004 pkt 10) albo drogi spłaszczane po wszystkich komendach.

Kolejność `insertUnit` w `World` = kolejność pliku, więc slot = kolejność utworzenia przy wczytaniu. To ma znaczenie dla remisów
rysowania (§7).

## 5. `WalkConnect`: skutki odłożenia

| Przypadek | Remake | Bez `WalkConnect` |
|---|---|---|
| Członek grupy na zajętym kaflu przy rzece lub murze ze skał | szuka tylko na „wyspie” dowódcy | może stanąć po drugiej stronie przeszkody |
| `SET_UNIT` na zajętym kaflu przy przeszkodzie | ta sama wyspa co kafel żądany | inna wyspa w promieniu 4 |
| Ryba lub wąż postawione na kaflu lądowym | nie powstają (wymagany ID ≠ 0, woda ma 0) | powstają w najbliższej wodzie, czyli ryby, których w Remake'u nie ma |

Trzeci przypadek wynika z kodu (unverified w grze), ale jest typowym błędem map. Koszt flood filla jest mały, więc
odkładanie nie ma uzasadnienia.

## 6. Szyk grupy bez trygonometrii

`GetPositionInGroup2`: `(px, py)` jak w researchu. Obrót o `a ∈ {0, 45, …, 315}` ze współczynnikiem `k = 1,41` dla przekątnych:

| `dir` | `rx` | `ry` |
|---|---|---|
| N | `px` | `py` |
| NE | `D(px − py)` | `D(px + py)` |
| E | `−py` | `px` |
| SE | `D(−px − py)` | `D(px − py)` |
| S | `−px` | `−py` |
| SW | `D(−px + py)` | `D(−px − py)` |
| W | `py` | `−px` |
| NW | `D(px + py)` | `D(−px + py)` |

`D(m) = Round(m · 1,41 · cos 45°) = Round(0,997021·m)`, czyli `m` dla `|m| ≤ 167` i `m ∓ 1` od 168. W `sim`: `D(m) = m − sign(m)·((|m|·kDiagLoss + 2³¹) >> 32)`
z `kDiagLoss = round(0,00297944·2³²)`. Znaki w tabeli wyprowadziłem z wzoru `rx = px·k·cos a − py·k·sin a`,
`ry = px·k·sin a + py·k·cos a` (Y w dół), a pinuje je test T5 z referencją `double` w kodzie testu.
Remisy `.5` nie występują dla `|m| < 10⁴` (unverified w Delphi `Single`, a wcześniej i tak działa przycięcie do mapy).

## 7. Render

- **Klucz:** `sortKey` w jednostkach 1/5 px (`kSortScale = 5`). Obiekty mapy i domy: dotychczasowy klucz × 5. Jednostka:
  `5·(40·y + 24 + pivotY + sizeY)` dla stojącej. Dla idącej klucz pochodzi z pozycji interpolowanej (float w renderze),
  zaokrąglonej w dół do 1/5 px. Flaga: klucz chorążego `∓ 2`, a dymek myśli później `+ 4`. Przy całych pikselach flaga
  remisowałaby z korpusem i trafiałaby zawsze przed albo zawsze po nim, zależnie od kolejności dodania. Dla kierunków
  N, NE, E, NW to odwrotność Remake'a.
- **Kolejność dodania** (remis klucza): obiekty mapy, potem dla rąk 0..26: jednostki (po slocie), flagi (po slocie grupy),
  domy (po slocie), na końcu zwierzęta. Remake dodaje jednostki w kolejności listy (= kolejność utworzenia). Po
  ponownym użyciu slotów (LIFO) nasz slot się od niej różni, ale tylko dla jednostek o identycznym kluczu, w jednym
  wierszu i nachodzących sprite'ach (jeźdźcy obok siebie). Wpływ jest znikomy. Jeśli testy wizualne to pokażą, dochodzi pole
  `spawnOrder` (u32).
- **Pozycja:** `x = 40·x + 20 + pivotX`, `y = 40·y + 24 + pivotY − lift`, gdzie `lift = Round(40·hBilinear/33,333)`
  w punkcie `(x+0,5, y+0,6)`, z wagami `Mix` Remake'a. Float tylko w renderze. Wysokości wewnętrzne 0..255 przeliczyć jak w T9 domów.
- **Klatka:** `Step[animStep mod Count]` (0-based) akcji z `animId`. Ryba: akcja ze stadium `fishCount`. Flaga: `uaWalkArm`
  chorążego, `Step[(tick − bornTick) mod Count]`.
- **Archiwa:** `WorldSpriteLayer` przyjmuje dziś dokładnie dwa archiwa. Ma przyjmować listę (Trees, Houses, Units).
  `Units_a.rxx` jest duże, więc trzeba sprawdzić liczbę stron atlasu względem `GL_MAX_ARRAY_TEXTURE_LAYERS` (ryzyko R3).
- **Pozycje do rysowania:** `UnitDrawItem{type, team, animId, dir, animStep, posX, posY (już zinterpolowane, Fixed raw)}`
  i `FlagDrawItem{bearer item index, team, frameCounter}`. `game` filtruje oba mgłą (deviation #12).

## 8. Testy przypinające liczby oryginału

| # | Test |
|---|---|
| T1 | `units.json`: obie tabele id → typ (§1 researchu, w tym 24..27 `SET_UNIT` = zwierzęta, a `SET_GROUP` = TPR), przechodniość (kaczka `fish`, krab `crab`, wilk `wolf`), `groupType` 14 typów wojska. |
| T2 | Na prawdziwym `unit.dat` po `statPatches`: Scout Sight 13, Vagabond Attack 35, Rebel AttackHorse 50, LanceCarrier AttackHorse 60, Speed 40 dla Scout/Knight/Vagabond. `from` niezgodne → ostrzeżenie, wartość z pliku. |
| T3 | `unit.dat`: `walk` Count 8/6/4/1 jak w briefie; klatka stojąca `Step[stillFrames[d] mod Count]` dla każdego typu i kierunku ≠ −1 (albo lista wyjątków, O3). |
| T4 | Spirala: indeksy 0..8 = `(0,0),(0,−1),(1,−1),(1,0),(1,1),(0,1),(−1,1),(−1,0),(−1,−1)`, 9 = `(0,−2)`, 24 = `(−1,−2)`, 25 = `(0,−3)`, 49 = `(0,−4)`, 50 = `(1,−4)`. Kandydat poza mapą pomijany bez cofania indeksu. |
| T5 | Szyk: N, `n = 5`: indeksy 0..9 → x `0,−2,−1,1,2,−2,−1,0,1,2`, y `0,0,0,0,0,1,1,1,1,1`; wszystkie 8 kierunków × `n ∈ 1..20` × `i < 200` zgodne z referencją `double` + banker's `Round`; NE, `n = 3`, 6 członków ręcznie. `doesFit` i przycięcie do kafli `1..MapX−1` (u nas `0..W−2`). |
| T6 | Autoplace: zajęty kafel → następny wolny w spirali; drugi oddział z tym samym origin omija pierwszy; `WalkConnect` blokuje drugą stronę rzeki; ryba na lądzie nie powstaje; 51 zajętych → brak jednostki, misja ładuje się dalej. |
| T7 | Kolejność pliku: `SET_UNIT` na planie późniejszego `SET_HOUSE` → dom odrzucony; `SET_UNIT` po domu na jego kaflu → jednostka odsunięta poza plan. Zwierzę blokuje dom tak samo. |
| T8 | Grupa: chorąży = pierwszy postawiony (członek 0 na kaflu poza `walk` → chorążym jest 1); `unitsPerRow` przycięte do liczby postawionych; 0 postawionych → brak grupy i `SET_GROUP_FOOD` po niej daje ostrzeżenie; wszyscy mają kierunek i kondycję grupy; cywile z `SET_GROUP` mają `S` i własne kondycje. |
| T9 | Kondycja: rozkład `1350 + (27n+50)/100`, `n ∈ 0..2000` (min 1350, max 1890); `SET_UNIT_FOOD`/`SET_GROUP_FOOD` przycinają do 0..2700, a `−1` zostawia wartość losową; ta sama misja i to samo ziarno → te same wartości. |
| T10 | Stan startowy: `animStep = stillFrames[dir]` (`S` → 6, `N` → 3, `E` → 2), `SET_UNIT` i zwierzęta z kierunkiem `S`, HP = `unit.dat`, `fishCount` 10 lub P3 1..255. |
| T11 | Klucz: stojąca jednostka `5·(40y + 24 + pivotY + sizeY)` z prawdziwego `Units.rxx`; flaga `−2` dla SE, S, SW, W i `+2` dla N, NE, E, NW; obiekt i dom w tym samym wierszu po obu stronach progu. |
| T12 | Pozycja flagi: dla każdej grupy flag i kierunku wzór z unit-render §5 (offsety z tabeli, `−0,5`, `−2,25`) na prawdziwych `Pivot/Size`. |
| T13 | Wysokość dwuliniowa: dla stojących jednostek kampanii `lift` z naszych wysokości = `Round(40·h/33,333)` z wysokości Remake'a 0..100; tolerancja 0, rozbieżności tylko w remisach `.5` (lista). |
| T14 | Maska: `Units` bez limitu `id > 400`; liczba pikseli 24..30 w sprite'ach zwierząt (O4). |

## 9. Ukryte sprzężenia

| Sprzężenie wnętrza z obserwowalnym | Ochrona |
|---|---|
| Kolejność tworzenia (plik) decyduje o autoplace i o tym, kto jest chorążym | Import w kolejności pliku, członkowie w kolejności indeksu (T6, T8). |
| W Remake'u kolejność tworzenia przesuwa też RNG kondycji (zwierzęta zużywają wywołania) | Klucz strumienia = numer komendy, więc zwierzęta niczego nie przesuwają. Rozkład jak w Remake'u (T9). |
| Klucz w całych pikselach łamie warstwę flagi ∓0,01 | Skala 1/5 px (T11). |
| Kolejność listy Remake'a (ręka → jednostki, flagi, domy; zwierzęta) rozstrzyga remisy | Kolejność dodania w `game` + jeden stabilny sort. |
| `fTicker` grupy liczony od utworzenia daje fazę flagi | `bornTick` (T12 z fazą). Start 0 vs 1 unverified (O6), różnica 1 klatki. |
| `fTicker = UID` jednostki rozkłada w Remake'u aktualizacje, a UID rośnie z kolejnością tworzenia | Nieistotne teraz. ADR zachowań musi ustalić, czy kadencja zależna od UID jest widoczna (np. moment głodu). Ewentualnie dojdzie `spawnOrder` (§7). |
| Import liczy przechodniość na wysokościach 0..100, `sim` na 0..255 | ADR-0004 pkt 10 (dokładne porównanie po przeliczeniu) + asercja debug w `insertUnit` (§4 pkt 4). |
| `fishCount` decyduje o wyglądzie ryby | Pole w stanie od razu (2.8). |
| `animStep` startuje od klatki stojącej, a nie od 0 (inaczej jednostki zmieniałyby klatkę równocześnie) | T10. |

## 10. Propozycje (wg wpływu)

| # | Zmiana | Koszt | Ryzyko bez zmiany |
|---|---|---|---|
| P1 | Jeden przebieg importu w kolejności pliku z `PlacementScratch`; reguły rozstawienia jako czyste funkcje `sim`; `World::insertUnit/insertGroup` atomowo. | średni | Domy, które w Remake'u są odrzucane, u nas stoją. Jednostki odsunięte inaczej. Druga implementacja rozstawienia przy rekrutacji. |
| P2 | `computeTileFlags` (walk, wolf, fish, crab) i `WalkConnect` teraz, jako cache pochodne w `sim`; import używa tych samych funkcji. | średni | Jednostki po złej stronie przeszkód, ryby na lądowych żądaniach. Przechodniość odkładana tylko przesuwa ten sam koszt. |
| P3 | `sortKey` w 1/5 px + kolejność dodania Remake'a + jeden sort końcowy. | mały | Flaga na złej warstwie w połowie kierunków. Remisy jednostek z domami w złej kolejności. |
| P4 | Model: jedna `Pool<Unit>` z wariantami akcji i zadania od razu, pozycja na licznikach, `UnitGrid` jako cache, `Pool<Group>` z `bornTick`, `fishCount`. | mały | Przebudowa formatu zapisu przy ruchu. Ryby wyglądają inaczej. |
| P5 | Szyk przez całkowitą macierz obrotu + test referencyjny. | mały | Float w `sim` albo rozjazd pozycji przy przekątnych. |
| P6 | Tabele z kodu Remake'a (`stillFrames`, flagi, stadia ryby, `statPatches`) do `units.json`. | mały | Liczby w kodzie wbrew regule danych. |
| P7 | Kondycja z `RandomStream(MapInit)`, rozkład całkowity. | zerowy | — (Park-Miller jest odrzucony w ADR-0002). |
| P8 | `WorldSpriteLayer` na listę archiwów + budżet atlasu dla `Units_a.rxx`. | mały | Brak miejsca na sprite'y jednostek. |

## 11. Punkty D3

Nowych odstępstw nie ma. Uwagi:

| Sprawa | Status |
|---|---|
| Inne wartości kondycji per jednostka niż w Remake'u przy tym samym rozkładzie | nie D3: sekwencja RNG jest wewnętrzna (ADR-0002 pkt 5, alternatywy) |
| Błędne komendy skryptu: ostrzeżenie zamiast asercji lub śmieci | nie D3: obsługa błędów, zapis w ADR |
| Brak `SEND_GROUP` (grupy nie ruszają po starcie), zwierzęta stoją, brak głodu | luki pierwszego kroku do roadmapy (jak śnieg w ADR-0007). D3 tylko, jeśli miałyby zostać na stałe |
| Jednostki wroga ukryte poza zasięgiem widzenia | już deviation #12 |

## 12. Pytania otwarte (dla `kam-researcher` lub testu na danych)

| ID | Pytanie | Wejście |
|---|---|---|
| O1 | Dokładne warunki `tpWolf`, `tpFish`, `tpCrab` w `UpdatePassability`: czy sprawdzają `AllBlocked` obiektu, `CheckHeightPass`, `TileLock`, regułę rogów? | `KM_Terrain.pas:3752-3863` |
| O2 | `UpdateWalkConnect`: sąsiedztwo 4 czy 8, czy przekątna wymaga `CanWalkDiagonally`; czy w trakcie wczytywania misji jest przeliczany po każdym `SET_HOUSE` (czyli czy jednostka po domu widzi nowe wyspy)? | `KM_Terrain.pas` (`UpdateWalkConnect`, `SetHouse`) |
| O3 | Czy jakaś klatka stojąca trafia w `Step = −1` i co wtedy rysuje Remake (nic czy sprite 0)? | czytnik `unit.dat` (T3), `KM_RenderPool.AddUnit` |
| O4 | Czy sprite'y zwierząt w `Units.rxx` mają piksele palety 24..30? | czytnik RXX (T14) |
| O5 | Czy `SET_GROUP` z `naRząd = 0` lub `P5 = −1` w Remake'u (release) dzieli przez zero lub tworzy 65535 członków? Rekomendacja i tak: ostrzeżenie. | `Standard.pas:597-612` |
| O6 | Wartość `fTicker` grupy z misji w ticku 1 (0 czy 1). | `KM_UnitGroup.pas` konstruktor, `UpdateState` |
