# Roadmapa

Plan pracy na poziomie sesji, aktualizowany na koniec każdej sesji. Historia prac: [raporty sesji](sessions/)
i [ADR-y](decisions/).

## Następna sesja (57): G1, mapa kodu i lista wycinków implementacji

Stan po sesji 56 ([raport](sessions/2026-10-30-economy-g1-design.md)): notatki G1 (produkcja, logistyka) po design
review, [ADR-0015](decisions/0015-economy-g1.md) Accepted. Sesja 57: dwie mapy kodu (briefy w raporcie sesji 56),
potem lista wycinków implementacji G1 w tej roadmapie (cel, pliki, szacunek linii, kolejność zależności).

## Kolejka

1. G1: mapy kodu (punkty z [code-inventory.md](design/economy-recon/code-inventory.md)) i lista wycinków: towary i dane
   domów, stan domu z towarami, pracownik i `FindHome`, cykl pracy drwala i tartaku, wycinka drzew, logistyka, zadanie
   dostawy, magazyn, drogi w trasach cywilów, panel domu.
2. G1: implementacja według ADR-0015.
3. Research G2 (budowa, E12–E15), gdy G1 jest w implementacji.

Między pozycje kolejki można wstawić sesję poboczną: testy scenariuszowe.

## Sesja poboczna: testy scenariuszowe

Start: użytkownik mówi „sesja poboczna: testy scenariuszowe”. Ta sekcja zastępuje wtedy „Następną sesję” (briefów G1
nie czytać); sesja bierze kolejny wolny numer.

**Cel.** Testy zachowania na ścieżce gry: scenariusz to mała mapa z misją, `World` złożony tak jak w grze, N ticków bez
okna i asercje wyniku. Najpierw wojsko z fazy 2 (ruch oddziałów, wręcz, strzelcy, szturm), gospodarka po logistyce G1.
Zastępuje usunięty harness ruchu (ostatnia wersja w `f9f3e7d`), który omijał ścieżkę gry i miał syntetyczne dane.

**Decyzje użytkownika (2026-10-30).**

- Scenariusz to oryginalne `.map` + `.dat` Remake'a, robione w jego edytorze; własny format mapy dopiero razem
  z edytorem ([#11](design/deviations.md)).
- Środowisko składa `World` ze struktur w pamięci (`OriginalMap` z `loadOriginalMap`), nie z plików: własny format to
  później tylko drugi loader i jednorazowa konwersja map, testy zostają.
- Mapy testowe są nasze i trafiają do repo: `tests/data/scenarios/<nazwa>.map` + `.dat`.
- Bez `KR_KAM_REMAKE_DIR` testy robią `SKIP`, jak `tests/ui/text_layout_test.cpp:128`.

**Wymogi wierności.**

- Gra i testy składają świat tą samą funkcją; `application.cpp` przechodzi na nią.
- Prawdziwe dane: `unit.dat` z łatkami i `units.json` (`sim::makeUnitDefinitions`), `mapelem.dat`, `movement.json`.
- Brak danych to błąd lub `SKIP`, nigdy cicha degradacja (gra dziś po cichu pomija misję bez `mapelem.dat` albo reguł
  obiektów, `application.cpp:505`).
- Rozkazy przez `World::enqueue(hand, command)` (`kr/sim/world.hpp:74`), nie bezpośrednie `orderGroupWalk`.
- Testy w CMake i `ctest`, z asercjami.

**Punkty w kodzie** (stan z 2026-10-30):

- `application.cpp`: `StartupAssets` (162–193) miesza dane symulacji z grafiką; ładowanie to funkcje `load*Assets` do
  ok. linii 520, mapa i misja to `loadMapFile` (500–516); `buildWorld` (570–590).
- `kr/game/original_map.hpp:130-191`: `loadOriginalMap`, `MissionTerrainRules`, `populateWorld`, `loadMapFile`.
- `game_session.cpp:31-41` `simulateTick` (enqueue, tick, renderer terenu); testy go nie używają.
- Zapis i odczyt: `sim::saveWorld`/`loadWorld` (`kr/sim/world_save.hpp`); hash `World::hashState`.

**Krok użytkownika przed wycinkiem 2.** W edytorze Remake'a r16397 mapa `march_obstacle`: najmniejszy rozmiar, płaska
trawa, pośrodku blok gór z jednym wąskim przejściem, jeden oddział gracza 0 (np. 9 mieczników w 3 szeregach) po
zachodniej stronie. Użytkownik podaje ścieżkę `.map` i `.dat`, agent kopiuje je do `tests/data/scenarios/`. Gdy mapa
się nie wczyta (np. brak chunka ADDN, `original_map.hpp:125-126`): stop i pytanie do użytkownika.

**Wycinki** (pipeline Build i infrastruktura: `implementer` sonnet → `verifier`):

1. **Składanie świata bez okna.** Publiczne API w `game` (np. `kr/game/scenario.hpp`): ładowanie samych danych
   symulacji z katalogu Remake'a i `dataDir`, z błędem przy brakach; złożenie `World` z `OriginalMap` (przeniesiony
   `buildWorld`, wynik z `PopulateFailures` i statystykami misji); funkcja „ścieżka `.map` → `World`”.
   `application.cpp` przechodzi na to API, grafika ładuje się dalej osobno, bez wywołań GL.
   Read: `application.cpp:162-600`, `original_map.hpp:100-193`, `world.hpp:60-80`. Size: ok. 600 linii czytania, peak
   ok. 60k, do ok. 250 linii zmian. Done: gra z `--map` startuje jak przedtem, build bez ostrzeżeń, szybki zestaw
   zielony.
2. **Pierwszy test i pomocnicy.** `tests/game/scenario_support.hpp`: wczytanie scenariusza (`SKIP` bez danych),
   N ticków, porównanie hasha po zapisie i wczytaniu w połowie oraz przy powtórce. `tests/game/scenario_march_test.cpp`
   na `march_obstacle`: marsz przez przejście kolejką komend; po limicie ticków wszyscy na slotach szyku, rozkaz
   zakończony, nikt nie utknął; determinizm i zapis z wczytaniem w połowie. Limit ticków z pierwszego przebiegu
   z zapasem i komentarzem, że to regresja, nie liczba z oryginału. `[slow]` powyżej ok. 1 s.
3. **Lista następnych scenariuszy** (orkiestrator z użytkownikiem, do tej sekcji): pozycje ruchu, strzelców i szturmu
   z Backlogu → Wojsko oraz starcie wręcz dwóch oddziałów. Dla każdego: mapa, oczekiwany wynik, źródło liczby
   (research Remake'a albo regresja).

Koniec sesji: wycinki 1–2 scalone, lista z wycinka 3 w tej sekcji, raport sesji.

## Fazy

Kolejność faz oraz ich zamykanie i otwieranie to decyzja użytkownika; orkiestrator nie zmienia stanu fazy sam.

| Faza | Cel | Stan |
|---|---|---|
| 0 | Pierwszy obraz z gry: teren z oryginalnej mapy z naszych paczek zasobów | zakończona |
| 1 | Świat z misji: teren, obiekty mapy, domy, jednostki, zwierzęta, kamera | zakończona |
| 2 | Wojsko: ruch oddziałów, UI w grze i panel oddziału, walka | zakończona; otwarte sprawy w Backlogu → Wojsko |
| 3 | Gospodarka: budowa domów, robotnicy, drogi cywilów, towary i produkcja, magazyn, głód, rynek | w toku |
| 4 | Grywalna misja: warunki zwycięstwa, skrypty misji, AI przeciwnika ([#10](design/deviations.md)), mgła wojny | nie zaczęta |
| 5 | Pełna gra: menu, zapis i wczytanie z UI, dźwięk, kampania | nie zaczęta |
| później | Edytor map ([#11](design/deviations.md)), multiplayer | — |

### Faza 3: sektory

Podstawa: inwentaryzacja Remake'a ([remake-inventory.md](design/economy-recon/remake-inventory.md), wycinki E1–E25)
i naszego kodu ([code-inventory.md](design/economy-recon/code-inventory.md)). Kolejność G2–G5 to propozycja
orkiestratora według zależności; zmienia ją użytkownik.

| Sektor | Zakres | Research | Stan |
|---|---|---|---|
| G1 | Pierwsza pętla: towary, dom z wejściami i wyjściami, pracownik zajmuje dom, cykl drwala i tartaku, wycinka i sadzenie drzew, tragarze (oferty, popyt, koszt, przydział, dostawa), magazyn, drogi w trasach cywilów; domy gotowe z misji; minimalny panel domu z towarami | E1–E11, E17, E18 | [ADR-0015](decisions/0015-economy-g1.md); mapa kodu i wycinki |
| G2 | Budowa: plan domu, walidacja miejsca, robotnicy, plac budowy, drogi i pola, menu budowy | E12–E15 | — |
| G3 | Pozostałe łańcuchy: pola i winnice, młyn, piekarnia, rzeźnia, kopalnie, kamieniołom, rybak, zbrojownie, domy specjalne | E16, E23 | — |
| G4 | Ludzie: szkoła, głód i karczma, myśli | E19–E21 | — |
| G5 | Rynek, proporcje dystrybucji, statystyki, pełny panel domu | E22, E24, E25 | — |

## Stan gry

Ostatni przegląd kodu: `c45fb84` (sesja 45; część poprawek z przeglądu otwarta, lista
w [raporcie sesji 45](sessions/2026-10-27-combat-review.md)). Zapis: wersja 18.

| Obszar | Co działa | Dokumenty |
|---|---|---|
| Fundamenty | `core` (Fixed, RNG, hash, archiwa), `data` (czytniki `.rxx`, JSON), `sim` (szkielet encji) | [ADR-0001](decisions/0001-tech-stack.md), [ADR-0002](decisions/0002-simulation-core.md), [ADR-0003](decisions/0003-asset-pipeline.md), [ADR-0005](decisions/0005-json.md); [przegląd rdzenia](design/reviews/simulation-core.md) |
| Teren | model, generator i render terenu z map kampanii; kamera jak w Remake'u | [ADR-0004](decisions/0004-terrain.md), [ADR-0006](decisions/0006-terrain-appearance.md); [przegląd terenu](design/reviews/terrain.md); research: [zasoby terenu](research/kam-remake/terrain-resources.md), [kamera](research/kam-remake/camera.md), [.map](research/kam-remake/map-file.md) |
| Obiekty mapy i skrypt misji | obiekty mapy, nakładki, drogi, pola, czytnik `.dat` misji | research: [obiekty mapy](research/kam-remake/map-objects-render.md), [nakładki](research/kam-remake/tile-overlays.md), [sprite'y obiektów](research/kam-remake/sprites-mapelem.md) |
| Domy | domy z misji (blokady kafli, kolory graczy) | [ADR-0007](decisions/0007-houses.md); [przegląd](design/reviews/houses.md); research: [umieszczenie](research/kam-remake/house-placement.md), [render](research/kam-remake/house-render.md) |
| Jednostki | jednostki, oddziały i zwierzęta z misji | [ADR-0008](decisions/0008-units.md); [przegląd](design/reviews/units.md); research: [rozstawienie](research/kam-remake/unit-placement.md), [render](research/kam-remake/unit-render.md) |
| Ruch | chód, A* z kształtem tras Remake'a, zwierzęta, marsz oddziałów, mijanie, zatory; tryb `standard2` z zamianą slotów (odstępstwo #28); wyłączone reguły `shieldLeader` i `rowDepart` (sekcja `group` w `movement.json`) | [ADR-0009](decisions/0009-movement.md), [ADR-0014](decisions/0014-astar-route-shape.md); [przegląd](design/reviews/movement.md); research: [chód](research/kam-remake/unit-walk.md), [ścieżki](research/kam-remake/pathfinding.md), [rozkazy grupy](research/kam-remake/group-orders.md), [zwierzęta](research/kam-remake/animal-movement.md); zwiad: [std2-recon](design/std2-recon/), [movement-recon](design/movement-recon/README.md) |
| Walka | C0a–C12b: HP i śmierć, wręcz, strzelcy i pociski, oddział w walce, atak na jednostkę i dom, szturm, UI i render walki | [ADR-0011](decisions/0011-combat.md); [notatka](design/combat.md); mapy kodu [combat-recon](design/combat-recon/); odstępstwa #17–#24 |
| UI w grze | U0–U7: panel, zakładki, zaznaczanie, panel oddziału, marsz myszą; pasek HP, teksty aktywności i „Owner” z walki | [ADR-0010](decisions/0010-in-game-ui.md); [notatka](design/ui.md); [przegląd](design/reviews/ui.md); research `gui-*` w [kam-remake](research/kam-remake/README.md) |

Ustalenia przekrojowe: [overview.md](architecture/overview.md).

## Kierunki produktu (decyzje użytkownika)

- **AI przeciwnika:** przebudowa, [deviations.md #10](design/deviations.md). Własny ADR przed implementacją.
- **Edytor map:** generatory plus ręczne wykończenie, [#11](design/deviations.md). Wymaga własnego formatu mapy.
- **Mgła wojny:** dynamiczna, [#12](design/deviations.md); bez implementacji. Do tego czasu kod dotykający widoczności
  zostawia na nią miejsce: widoczność per gracz i kafel jako dwa stany (odkryty na zawsze, widoczny teraz), a `render`
  i UI pytają o nią przez widok tylko do odczytu, bez flagi „odkryty” w danych encji.
- **Miękkie reguły rozgrywki** (np. kiedy oddział wchodzi w walkę i czy może z niej wyjść): zachowanie jak
  w oryginale, ale każda taka reguła to jedna wymienna funkcja lub parametr danych, nie rozproszona po kodzie ruchu
  i walki. Kandydat na odstępstwo: wyjście z wymuszonej walki ([deviations.md](design/deviations.md), kandydaci).
- **Ruch jak w Remake'u:** poprawki ruchu szukają najpierw błędu portu lub researchu; żadnych nowych mechanik (pasy,
  mapy kosztów) bez wyraźnej potrzeby.
- **Funkcje spoza oryginału** (dom zamknięty dla pracownika, tryby drwala, tryb „zabierz”, flagi magazynu): czy wejdą
  później i czy są odstępstwem, decyduje użytkownik ([ADR-0015](decisions/0015-economy-g1.md), Konsekwencje).

## Backlog

### Wojsko: otwarte po fazie 2

Szczegóły: [raport sesji 54](sessions/2026-10-30-astar-shape-ranged-facing.md), „Otwarte”.

- Ruch: wojsko czeka w marszu za kolegami; część żołnierzy stoi chwilę przed ruszeniem przy obchodzeniu góry.
- Strzelcy: strzelanie przy odwrocie; koniec rozkazu po śmierci celu (`followTarget`) niesprawdzony dla strzelców.
- Decyzja użytkownika o dwóch propozycjach odstępstw szturmu ([storm-collision](design/combat-recon/storm-collision.md)).
- M4: użytkownik włącza po jednej wyłączone reguły `shieldLeader` i `rowDepart` (sekcja `group` w `movement.json`)
  i ocenia je w grze; wybrane zachowanie przypinają potem testy scenariuszowe.
- Sesja przeglądowa `c45fb84..main` (walka z sesji 45–50, ruch i szturm z sesji 51–54, luki testów M3), gdy
  użytkownik ją zleci.
- Porządki: komentarze odsyłające do ADR-0012 (lista w [raporcie sesji 52](sessions/2026-10-29-std2-only-projectiles.md)),
  stare worktree w `.claude/worktrees`, scalone gałęzie lokalne.

### Rozgrywka (`sim`)

- Z jednostek: głód, przypisanie obywateli do domów, myśli ([ADR-0008](decisions/0008-units.md), Konsekwencje).
- Z ruchu: drogi cywilów, kolejka tras, wariant hierarchiczny ([ADR-0009](decisions/0009-movement.md), Konsekwencje).
- Z walki ([ADR-0011](decisions/0011-combat.md), Konsekwencje): ruina i ogień zniszczonego domu, wieża i kamień
  z wieży, kolejka zdarzeń dla AI i skryptów, sprawdzenie w r16397 rozkazu wydanego w trakcie szturmu (C72); pełny
  panel domu; pomysł użytkownika: wzmocnienie friendly fire.
- Z domów: `EnsureWalkable`, śnieg, rynek, stany domu, towary, budowa, uszkodzenia i ogień, „ostatni dom”, właściciel
  kafli, dom jako źródło widzenia ([ADR-0007](decisions/0007-houses.md), Konsekwencje).
- Bit nakładki w `TerrainDirtyMask`, gdy `sim` zacznie zmieniać nakładki; padające drzewa ze ścinaniem
  ([research](research/kam-remake/map-objects-render.md)).
- Z G1 ([raport sesji 56](sessions/2026-10-30-economy-g1-design.md)): remisy slotów puli (wybór domu W2, pierwszy
  magazyn L25) mogą różnić się od Remake'a — sprawdzić przy G2; kolejność listy tragarzy i remisy kosztu
  niezweryfikowane; liczby z `unit.dat` (E4, E11) niepotwierdzone ([raport sesji 55](sessions/2026-10-30-economy-phase-open.md)).

### Wygląd

- **Płoty pól i winnic:** odłożone do budowy pól przez robotnika, [fences.md](design/fences.md).
- **Wygładzanie animacji** (jak „HD movements” + „HD animations” Remake'a): propozycja, zmienia ADR-0003 pkt 6,
  [animation-interpolation.md](research/kam-remake/animation-interpolation.md).
- **Skala UI w opcjach** (1–4): czeka na decyzję użytkownika, niski priorytet, [deviations.md #16](design/deviations.md).
- **Tryby okna:** pełny ekran i okno bez ramki, z ograniczeniem kursora do okna w pełnym ekranie jak w Remake'u.

### UI: drobne domknięcia

Z [raportu sesji 26](sessions/2026-10-23-ui-u6b.md), „Otwarte” (starsze w raportach sesji 17, 18 i 21):

- brak `sfxCantPlace` (brak dźwięku); deselect podpowiedzi zakładki bez testu; `\n` w tekstach `ui`; hotspot kursora 9;
- `--hand` bez skutku, dopóki misje nie ustawiają kontrolerów rąk;
- skróty z Ctrl na polskim układzie (AltGr);
- `UiSprite` z `tiled`; `addSprites` na pustej klatce;
- mylące nazwy `FewerRows`/`MoreRows` w `ui::ArmyButton` (liczba jednostek w rzędzie, nie rzędów);
- import ikon towarów 351–378 (panel domu G1).

### Kamera, infrastruktura, proces

- Kamera: szerokość paska bocznego w widoku kamery w U5 ([ADR-0010](decisions/0010-in-game-ui.md) pkt 5); blokada
  przewijania w pauzie, gdy pojawi się pauza.
- Odłożone do czasu, aż będą potrzebne: importer `tools/asset_import` i `assets_src/` w pełnym zakresie, własny format
  mapy, hash hierarchiczny z chunkami `terrainRoot`, research Q-T4/Q-T5/Q6/Q-C5, nity z review RNG,
  `GenerateAddnData` (edytor i mapy bez ADDN).
- Research `docs/research/kam-remake/`: ujednolicić znaczniki **Observable**/**Internal** i linię wzorca „r16397,
  checkout c24539f” (ok. 30 plików); `simulation.md:3` i `unit-walk-animation.md:3,79` cytują rewizję 16413 —
  zweryfikować względem r16397.
- Proces, do decyzji orkiestratora: brief recenzenta podaje, że testy przeszły; bez przeglądu małych diffów renderu
  lub danych.
