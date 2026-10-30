# Roadmapa

Plan pracy na poziomie sesji. Orkiestrator aktualizuje go na koniec każdej sesji. Następna sesja zaczyna się od sekcji
„Następna sesja”. Przebieg prac: raporty w [sessions](sessions/) i [ADR-y](decisions/). Historia sektorów jest
w raportach sesji, nie tutaj.

## Następna sesja (57): G1, mapa kodu i lista wycinków implementacji

Stan po sesji 56 ([raport](sessions/2026-10-30-economy-g1-design.md)): notatki G1 (produkcja, logistyka) po design
review, [ADR-0015](decisions/0015-economy-g1.md) Accepted. Sesja 57: dwie mapy kodu (briefy w raporcie sesji 56),
potem lista wycinków implementacji G1 w tej roadmapie (cel, pliki, szacunek linii, kolejność zależności).

## Kolejka

1. G1: mapa kodu (`researcher`, punkty z [code-inventory.md](design/economy-recon/code-inventory.md)) i lista wycinków
   implementacji w roadmapie (towary i dane domów, stan domu z towarami, pracownik i `FindHome`, cykl pracy drwala
   i tartaku, wycinka drzew, logistyka, zadanie dostawy, magazyn, drogi w trasach cywilów, panel domu).
2. G1: implementacja według ADR-0015 (pipeline mechaniki).
3. Research G2 (budowa, E12–E15), gdy G1 jest w implementacji.

Sesja poboczna, do wstawienia między pozycje kolejki: testy scenariuszowe (sekcja niżej, gotowa do startu).

## Sesja poboczna: testy scenariuszowe

Start: użytkownik mówi „sesja poboczna: testy scenariuszowe”. Wtedy ta sekcja zastępuje „Następną sesję” i raport
sesji 56 (nie czytać briefów G1). Sesja bierze kolejny wolny numer, a „Następna sesja” przesuwa się o jeden.

**Cel.** Testy zachowania na ścieżce gry: scenariusz to mała mapa z misją, świat składa się tak samo jak w grze, potem
N ticków `World` bez okna i asercje wyniku. To ogólne środowisko testów gry. Pierwsze scenariusze dotyczą wojska
z fazy 2 (ruch oddziałów, walka: wręcz, strzelcy, szturm), gospodarka dochodzi po implementacji logistyki G1.
Zastępuje harness ruchu (usunięty 2026-10-30 w `09b13d8`; ostatnia wersja w `f9f3e7d`),
który był poza buildem, omijał ścieżkę gry i miał syntetyczne dane.

**Decyzje (użytkownik, 2026-10-30).**

- Format scenariusza: oryginalne `.map` + `.dat` KaM Remake'a, bo wczytywanie już działa, a mapy testowe robi się
  w edytorze Remake'a. Własny format mapy dopiero razem z edytorem ([#11](design/deviations.md)).
- Granica, która trzyma koszt późniejszej zmiany formatu: środowisko składa `World` ze struktur w pamięci
  (`OriginalMap` z `loadOriginalMap`), nie z plików. Własny format to później drugi loader do tych samych struktur
  i jednorazowa konwersja map testowych; testy zostają.
- Mapy testowe to nasze pliki, nie zasoby Remake'a: trafiają do repo, `tests/data/scenarios/<nazwa>.map` + `.dat`.
- Testy potrzebują danych Remake'a i bez `KR_KAM_REMAKE_DIR` robią `SKIP`, jak `tests/ui/text_layout_test.cpp:128`.

**Wymogi wierności** (harness ich nie spełniał):

- Jedna ścieżka składania świata dla gry i testów: `application.cpp` po zmianie woła tę samą funkcję co testy.
- Prawdziwe `unit.dat` z łatkami i `units.json` (`sim::makeUnitDefinitions`), obiekty mapy z `mapelem.dat`, reguły
  ruchu z `movement.json`.
- Brak danych w teście to błąd lub `SKIP`, nigdy cicha degradacja. Gra dziś po cichu pomija misję bez `mapelem.dat`
  albo reguł obiektów (`application.cpp:505`), a test w takim stanie kłamałby.
- Rozkazy przez kolejkę komend, `World::enqueue(hand, command)` (`kr/sim/world.hpp:74`), nie bezpośrednie
  `orderGroupWalk`.
- Testy w CMake i `ctest`, z asercjami.

**Stan kodu.**

- `application.cpp:162-193` `StartupAssets` miesza dane symulacji (`terrainKinds`, `objectRules`, `houseTypes`,
  `unitTypes`, `unitDat`, `unitDefinitions`, `mapElements`, `transitions`, `tileDefinitions`) z grafiką (sprite'y,
  `render::MapElementTable`). Ładowanie to funkcje `load*Assets` w tym samym pliku do ok. linii 520, a mapa i misja
  to `loadMapFile` z regułami (`application.cpp:500-516`).
- `application.cpp:570-590` `buildWorld`: `PassabilityRules`, konstruktor `World`, `populateWorld`.
- `kr/game/original_map.hpp:130-191`: `loadOriginalMap`, `MissionTerrainRules`, `populateWorld`, `loadMapFile`.
- `game_session.cpp:31-41` `simulateTick`: `enqueue`, `tick`, a potem renderer terenu. Testy go nie używają.
- Zapis i odczyt: `sim::saveWorld`/`loadWorld` (`kr/sim/world_save.hpp:22,27`); hash `World::hashState`.

**Krok użytkownika przed wycinkiem 2.** W edytorze Remake'a r16397 mapa `march_obstacle`: najmniejszy rozmiar
z edytora, płaska trawa, pośrodku blok gór z jednym wąskim przejściem. Jeden oddział gracza 0 (np. 9 mieczników,
3 szeregi) po zachodniej stronie. Zapisać `.map` i `.dat` i podać ścieżkę w sesji. Agent kopiuje je do
`tests/data/scenarios/`. Jeśli mapa z edytora się nie wczyta (np. brak chunka ADDN, `original_map.hpp:125-126`),
zatrzymać się i zapytać użytkownika.

**Wycinki** (pipeline: Build i infrastruktura, `implementer` sonnet → `verifier`):

1. **Składanie świata bez okna.** Publiczne API w `game`, np. `kr/game/scenario.hpp`:
   - ładowanie samych danych symulacji z katalogu Remake'a i `dataDir`, z błędem przy brakach zamiast ostrzeżenia;
   - złożenie `World` z `OriginalMap`: przeniesiony `buildWorld`, z wynikiem `PopulateFailures` i statystykami misji;
   - wygodna funkcja „ścieżka `.map` → `World`”.

   `application.cpp` przechodzi na to API, a grafika ładuje się dalej osobno. Bez wywołań GL.
   - Read: `application.cpp:162-600`, `original_map.hpp:100-193`, `world.hpp:60-80`.
   - Size: ok. 600 linii czytania, peak ok. 60k, do ok. 250 linii zmian.
   - Done: gra z `--map` startuje jak przedtem, build bez ostrzeżeń, szybki zestaw zielony.
2. **Pierwszy test i pomocnicy.**
   - `tests/game/scenario_support.hpp`: wczytanie scenariusza (`SKIP` bez danych), N ticków, porównanie hasha po
     zapisie i wczytaniu w połowie przebiegu oraz przy powtórce.
   - `tests/game/scenario_march_test.cpp` na `march_obstacle`: rozkaz marszu przez przejście kolejką komend; po
     limicie ticków wszyscy członkowie stoją na slotach szyku, rozkaz zakończony, nikt nie utknął; determinizm
     i zapis z wczytaniem w połowie. Limit ticków z pierwszego przebiegu z zapasem, z komentarzem, że to regresja,
     nie liczba z oryginału.
   - Tag `[slow]` powyżej ok. 1 s.
3. **Lista następnych scenariuszy** (orkiestrator z użytkownikiem, do tej sekcji). Kandydaci z Backlogu → Wojsko:
   - czekanie w marszu za kolegami i postoje przy obchodzeniu góry;
   - strzelanie przy odwrocie;
   - koniec rozkazu strzelców po śmierci celu (`followTarget`);
   - szturm i propozycje odstępstw (storm-collision);
   - starcie wręcz dwóch oddziałów.

   Dla każdego: mapa (użytkownik w edytorze), oczekiwany wynik i źródło liczby (research Remake'a albo regresja).

Koniec sesji: wycinki 1–2 scalone, lista z wycinka 3 w tej sekcji, raport sesji.

## Fazy

Kolejność faz to decyzja użytkownika (sesja 53). Fazę kończy i otwiera następną tylko użytkownik, ręcznie; orkiestrator
nie zmienia stanu fazy sam.

| Faza | Cel | Stan |
|---|---|---|
| 0 | Pierwszy obraz z gry: teren z oryginalnej mapy z naszych paczek zasobów | zakończona (sesja 6) |
| 1 | Świat z misji: teren, obiekty mapy, domy, jednostki, zwierzęta, kamera | zakończona (ok. sesje 7–21) |
| 2 | Wojsko: ruch oddziałów, UI w grze i panel oddziału, walka | zakończona (sesja 55); otwarte sprawy w Backlogu → Wojsko |
| 3 | Gospodarka: budowa domów, robotnicy, drogi cywilów, towary i produkcja, magazyn, głód, rynek | w toku (od sesji 55) |
| 4 | Grywalna misja: warunki zwycięstwa, skrypty misji, AI przeciwnika ([#10](design/deviations.md)), mgła wojny | nie zaczęta |
| 5 | Pełna gra: menu, zapis i wczytanie z UI, dźwięk, kampania | nie zaczęta |
| później | Edytor map ([#11](design/deviations.md)), multiplayer | — |

### Faza 3: sektory

Podstawa: inwentaryzacja Remake'a ([remake-inventory.md](design/economy-recon/remake-inventory.md), wycinki E1–E25)
i naszego kodu ([code-inventory.md](design/economy-recon/code-inventory.md)). Każdy sektor idzie pipeline'em
mechaniki: research → notatka → design review → ADR → implementacja.

| Sektor | Zakres | Research | Stan |
|---|---|---|---|
| G1 | Pierwsza pętla: towary, dom z wejściami i wyjściami, pracownik zajmuje dom, cykl drwala i tartaku, wycinka i sadzenie drzew, tragarze (oferty, popyt, koszt, przydział, dostawa), magazyn, drogi w trasach cywilów; domy gotowe z misji; minimalny panel domu z towarami | E1–E11, E17, E18 | [ADR-0015](decisions/0015-economy-g1.md) (sesja 56); następnie mapa kodu i wycinki |
| G2 | Budowa: plan domu, walidacja miejsca, robotnicy, plac budowy, drogi i pola, menu budowy | E12–E15 | — |
| G3 | Pozostałe łańcuchy: pola i winnice, młyn, piekarnia, rzeźnia, kopalnie, kamieniołom, rybak, zbrojownie, domy specjalne | E16, E23 | — |
| G4 | Ludzie: szkoła, głód i karczma, myśli | E19–E21 | — |
| G5 | Rynek, proporcje dystrybucji, statystyki, pełny panel domu | E22, E24, E25 | — |

Kolejność G2–G5 to propozycja orkiestratora według zależności; zmienia ją użytkownik.

## Stan gry

Ostatni przegląd kodu: `c45fb84` (sesja 45; walka C0a–C8a, C12a–C12b; poprawki z przeglądu częściowo otwarte, lista
w [raporcie sesji 45](sessions/2026-10-27-combat-review.md)). Sesja przeglądowa obejmuje `c45fb84..main`
i na końcu przesuwa ten znacznik (kontrakt, Pipeline). Zapis: wersja 18.

| Obszar | Co działa | Dokumenty |
|---|---|---|
| Fundamenty | `core` (Fixed, RNG, hash, archiwa), `data` (czytniki `.rxx`, JSON), `sim` (szkielet encji) | [ADR-0001](decisions/0001-tech-stack.md), [ADR-0002](decisions/0002-simulation-core.md), [ADR-0003](decisions/0003-asset-pipeline.md), [ADR-0005](decisions/0005-json.md); [przegląd rdzenia](design/reviews/simulation-core.md) |
| Teren | model, generator i render terenu z map kampanii; kamera jak w Remake'u | [ADR-0004](decisions/0004-terrain.md), [ADR-0006](decisions/0006-terrain-appearance.md); [przegląd terenu](design/reviews/terrain.md); research: [zasoby terenu](research/kam-remake/terrain-resources.md), [kamera](research/kam-remake/camera.md), [.map](research/kam-remake/map-file.md) |
| Obiekty mapy i skrypt misji | obiekty mapy, nakładki, drogi, pola, czytnik `.dat` misji | research: [obiekty mapy](research/kam-remake/map-objects-render.md), [nakładki](research/kam-remake/tile-overlays.md), [sprite'y obiektów](research/kam-remake/sprites-mapelem.md) |
| Domy | domy z misji (blokady kafli, kolory graczy) | [ADR-0007](decisions/0007-houses.md); [przegląd](design/reviews/houses.md); research: [umieszczenie](research/kam-remake/house-placement.md), [render](research/kam-remake/house-render.md) |
| Jednostki | jednostki, oddziały i zwierzęta z misji | [ADR-0008](decisions/0008-units.md); [przegląd](design/reviews/units.md); research: [rozstawienie](research/kam-remake/unit-placement.md), [render](research/kam-remake/unit-render.md) |
| Ruch | chód, A* z kształtem tras Remake'a (sesja 54), zwierzęta, marsz oddziałów, mijanie, zatory; jedyny tryb `standard2` z zamianą slotów (odstępstwo #28); próby #29-30 cofnięte (sesja 54); `shieldLeader` i `rowDepart` jako wyłączone reguły sekcji `group` w `movement.json` | [ADR-0009](decisions/0009-movement.md), [ADR-0014](decisions/0014-astar-route-shape.md); ADR-0012 i ADR-0013 `Superseded`; [przegląd](design/reviews/movement.md); research: [chód](research/kam-remake/unit-walk.md), [ścieżki](research/kam-remake/pathfinding.md), [rozkazy grupy](research/kam-remake/group-orders.md), [zwierzęta](research/kam-remake/animal-movement.md); zwiad: [std2-recon](design/std2-recon/), [movement-recon](design/movement-recon/README.md) |
| Walka | C0a–C12b (sesje 29–50): HP i śmierć, wręcz, strzelcy i pociski, oddział w walce, atak na jednostkę i dom, szturm, UI i render walki | [ADR-0011](decisions/0011-combat.md); [notatka](design/combat.md); mapy kodu [combat-recon](design/combat-recon/); odstępstwa #17–#24 |
| UI w grze | U0–U7 (sesje 22–27): panel, zakładki, zaznaczanie, panel oddziału, marsz myszą; pasek HP, teksty aktywności i „Owner” z walki | [ADR-0010](decisions/0010-in-game-ui.md); [notatka](design/ui.md); [przegląd](design/reviews/ui.md); research `gui-*` w [kam-remake](research/kam-remake/README.md) |

Ustalenia przekrojowe orkiestratora: [overview.md](architecture/overview.md).

## Kierunki produktu (decyzje użytkownika)

- **AI przeciwnika:** przebudowa, [deviations.md #10](design/deviations.md). Własny ADR przed implementacją.
- **Edytor map:** generatory plus ręczne wykończenie, [#11](design/deviations.md). Wymaga własnego formatu mapy.
- **Mgła wojny:** dynamiczna, [#12](design/deviations.md); bez implementacji. Do tego czasu kod dotykający widoczności
  zostawia na nią miejsce: widoczność per gracz i kafel jako dwa stany (odkryty na zawsze, widoczny teraz), a `render`
  i UI pytają o nią przez widok tylko do odczytu, bez flagi „odkryty” w danych encji.
- **Miękkie reguły rozgrywki** (np. kiedy oddział wchodzi w walkę i czy może z niej wyjść): implementacja jak
  w oryginale, ale każda taka reguła to jedna wymienna funkcja lub parametr danych, bez rozproszenia po kodzie ruchu
  i walki. Kandydat na odstępstwo: wyjście z wymuszonej walki ([deviations.md](design/deviations.md), kandydaci).
- **Ruch jak w Remake'u:** poprawki ruchu szukają najpierw błędu portu lub researchu; żadnych nowych mechanik (pasy,
  mapy kosztów) bez wyraźnej potrzeby (sesja 53). Wyjątek na próbę: #29-30 (sesja 54), bo Remake nie zatrzymuje
  wojska za kolegami tak jak my.
- **Zasoby:** jedyne źródło to instalacja KaM Remake (wersja zamrożona); importer buduje z niej paczki przy buildzie.
  Projekt prywatny, bez publikacji. [ADR-0003](decisions/0003-asset-pipeline.md).
- **Funkcje spoza oryginału:** dom zamknięty dla pracownika, tryby drwala, tryb „zabierz”, flagi magazynu: decyzja
  użytkownika, czy wejdą później i czy są odstępstwem ([ADR-0015](decisions/0015-economy-g1.md), Konsekwencje; Otwarte w
  [raporcie sesji 56](sessions/2026-10-30-economy-g1-design.md)).

## Backlog

### Wojsko: otwarte po fazie 2

Zamknięcie fazy 2 w sesji 55 (decyzja użytkownika); szczegóły w [raporcie sesji 54](sessions/2026-10-30-astar-shape-ranged-facing.md),
„Otwarte”.

- Ruch: wojsko czeka w marszu za kolegami; część żołnierzy stoi chwilę przed ruszeniem przy obchodzeniu góry (próby
  #29-30 cofnięte, `9626f8f`).
- Strzelcy: strzelanie przy odwrocie (raport sesji 53, „Otwarte” pkt 3); koniec rozkazu po śmierci celu
  (`followTarget`) niesprawdzony dla strzelców.
- Decyzja użytkownika o dwóch propozycjach odstępstw szturmu ([storm-collision](design/combat-recon/storm-collision.md)).
- M4: czy włączyć wyłączone reguły `shieldLeader` i `rowDepart` (sekcja `group` w `movement.json`): użytkownik
  włącza po jednej i ocenia w grze, bez pomiaru narzędziem (harness ruchu usunięty 2026-10-30). Wybrane zachowanie
  przypinają później testy scenariuszowe.
- Sesja przeglądowa `c45fb84..main` (walka z sesji 45–50, ruch i szturm z sesji 51–54, luki testów M3), gdy
  użytkownik ją zleci.
- Porządki: komentarze odsyłające do ADR-0012 (lista w [raporcie sesji 52](sessions/2026-10-29-std2-only-projectiles.md)),
  stare worktree w `.claude/worktrees`, scalone gałęzie lokalne.

### Rozgrywka (`sim`)

- Z jednostek: głód, przypisanie obywateli do domów, myśli ([ADR-0008](decisions/0008-units.md), Konsekwencje).
- Z ruchu: drogi cywilów, kolejka tras, wariant hierarchiczny ([ADR-0009](decisions/0009-movement.md), Konsekwencje).
- Z walki ([ADR-0011](decisions/0011-combat.md), Konsekwencje): ruina i ogień zniszczonego domu (ADR domów), wieża
  i kamień z wieży, kolejka zdarzeń dla AI i skryptów, sprawdzenie w r16397 rozkazu wydanego w trakcie szturmu (C72);
  pełny panel domu (C11b dał minimalny: nazwa, Owner, pasek HP); pomysł użytkownika: wzmocnienie friendly fire.
- Z domów: `EnsureWalkable`, śnieg, rynek, stany domu, towary, budowa, uszkodzenia i ogień, „ostatni dom”, właściciel
  kafli, dom jako źródło widzenia ([ADR-0007](decisions/0007-houses.md), Konsekwencje).
- Z sesji 8: bit nakładki w `TerrainDirtyMask`, gdy `sim` zacznie zmieniać nakładki; padające drzewa ze ścinaniem
  ([research](research/kam-remake/map-objects-render.md)).
- Z G1 ([raport sesji 56](sessions/2026-10-30-economy-g1-design.md)): remisy slotów puli (wybór domu W2, pierwszy
  magazyn L25) mogą różnić się od Remake'a — sprawdzić przy G2; kolejność listy tragarzy i remisy kosztu
  niezweryfikowane. Z [raportu sesji 55](sessions/2026-10-30-economy-phase-open.md): liczby z `unit.dat` (E4, E11)
  niepotwierdzone.

### Wygląd

- **Płoty pól i winnic:** odłożone do budowy pól przez robotnika, [fences.md](design/fences.md).
- **Wygładzanie animacji** (jak „HD movements” + „HD animations” Remake'a): propozycja, zmienia ADR-0003 pkt 6,
  [animation-interpolation.md](research/kam-remake/animation-interpolation.md).
- **Skala UI w opcjach** (1–4): czeka na decyzję użytkownika, niski priorytet, [deviations.md #16](design/deviations.md).
- **Tryby okna:** pełny ekran i okno bez ramki, z ograniczeniem kursora do okna w pełnym ekranie jak w Remake'u.

### UI: drobne domknięcia

Z [raportu sesji 26](sessions/2026-10-23-ui-u6b.md), „Otwarte” (pozostałe z sesji 17, 18 i 21: w ich raportach):

- brak `sfxCantPlace` (brak dźwięku); deselect podpowiedzi zakładki bez testu; `\n` w tekstach `ui`; hotspot kursora 9;
- `--hand` bez skutku, dopóki misje nie ustawiają kontrolerów rąk;
- skróty z Ctrl na polskim układzie (AltGr);
- `UiSprite` z `tiled`; `addSprites` na pustej klatce;
- `FewerRows`/`MoreRows` w `ui::ArmyButton` to liczba jednostek w rzędzie, nie rzędów (komentarze poprawione, nazwy
  zostały).
- import ikon towarów 351–378 (panel domu G1, [raport sesji 55](sessions/2026-10-30-economy-phase-open.md)).

### Kamera, infrastruktura, proces

- Kamera: szerokość paska bocznego w widoku kamery w U5 ([ADR-0010](decisions/0010-in-game-ui.md) pkt 5); blokada
  przewijania w pauzie, gdy pojawi się pauza.
- Odłożone do czasu, aż będą potrzebne: importer `tools/asset_import` i `assets_src/` w pełnym zakresie, własny format
  mapy, hash hierarchiczny z chunkami `terrainRoot`, research Q-T4/Q-T5/Q6/Q-C5, nity z review RNG,
  `GenerateAddnData` (edytor i mapy bez ADDN).
- Research `docs/research/kam-remake/`: ujednolicić znaczniki **Observable**/**Internal** i linię wzorca „r16397, checkout
  c24539f” (ok. 30 plików bez linii wzorca albo tylko ze skrótami tagów); `simulation.md:3` i `unit-walk-animation.md:3,79`
  cytują rewizję 16413 — zweryfikować względem r16397.
- Proces, do decyzji orkiestratora: brief recenzenta podaje, że testy przeszły; bez przeglądu małych diffów renderu
  lub danych.
