# Roadmapa

Plan pracy, aktualizowany na koniec każdej sesji. Historia: [raporty sesji](sessions/), [ADR-y](decisions/).

## Następna sesja (57): G1, mapy kodu i lista wycinków

Po sesji 56 ([raport](sessions/2026-10-30-economy-g1-design.md)) [ADR-0015](decisions/0015-economy-g1.md) jest
Accepted. Sesja 57: dwie mapy kodu (briefy w raporcie sesji 56), potem lista wycinków implementacji G1 w tej roadmapie
(cel, pliki, szacunek linii, kolejność).

## Kolejka

1. G1: mapy kodu i lista wycinków (punkty w [code-inventory.md](design/economy-recon/code-inventory.md)).
2. G1: implementacja według ADR-0015.
3. Research G2 (budowa, E12–E15), gdy G1 jest w implementacji.

Do wstawienia w dowolnym momencie: sesja poboczna „testy scenariuszowe”.

## Sesja poboczna: testy scenariuszowe

Start na hasło „sesja poboczna: testy scenariuszowe”; ta sekcja zastępuje wtedy „Następną sesję”.

**Cel:** testy zachowania na ścieżce gry: mała mapa z misją, `World` złożony jak w grze, N ticków bez okna, asercje.
Najpierw wojsko (ruch, walka), gospodarka po logistyce G1.

**Decyzje użytkownika (2026-10-30):** scenariusz to `.map` + `.dat` z edytora Remake'a, w repo
w `tests/data/scenarios/`; `World` składany ze struktur w pamięci (`OriginalMap`), żeby własny format mapy był później
tylko drugim loaderem; bez `KR_KAM_REMAKE_DIR` testy robią `SKIP`.

**Wymogi:** gra i testy składają świat tą samą funkcją; prawdziwe dane (`unit.dat` z łatkami, `units.json`,
`mapelem.dat`, `movement.json`); brak danych to błąd lub `SKIP`, nigdy cicha degradacja; rozkazy przez
`World::enqueue`; testy w `ctest`.

**Wycinki** (`implementer` sonnet → `verifier`):

1. Składanie świata bez okna: API w `game` (np. `kr/game/scenario.hpp`), które ładuje same dane symulacji z błędem przy
   brakach i składa `World` z `OriginalMap` (przeniesiony `buildWorld` z `application.cpp`); gra przechodzi na to API.
   Read: `application.cpp:162-600`, `original_map.hpp:100-193`, `world.hpp:60-80`; do ok. 250 linii zmian. Done: gra
   z `--map` startuje jak przedtem, szybki zestaw zielony.
2. Pierwszy test: `tests/game/scenario_support.hpp` (wczytanie, N ticków, hash po zapisie i wczytaniu oraz przy
   powtórce) i `scenario_march_test.cpp`: marsz przez wąskie przejście, wszyscy na slotach, nikt nie utknął. Mapę
   `march_obstacle` robi wcześniej użytkownik w edytorze r16397: najmniejsza, trawa, blok gór z jednym przejściem,
   9 mieczników gracza 0 na zachodzie.
3. Z użytkownikiem: lista następnych scenariuszy z Backlogu → Wojsko.

## Fazy

Stan faz zmienia tylko użytkownik.

| Faza | Cel | Stan |
|---|---|---|
| 0 | Pierwszy obraz: teren z oryginalnej mapy | zakończona |
| 1 | Świat z misji: teren, obiekty, domy, jednostki, zwierzęta, kamera | zakończona |
| 2 | Wojsko: ruch oddziałów, UI w grze, walka | zakończona; otwarte w Backlogu → Wojsko |
| 3 | Gospodarka: budowa, robotnicy, drogi, towary i produkcja, magazyn, głód, rynek | w toku |
| 4 | Grywalna misja: warunki zwycięstwa, skrypty, AI ([#10](design/deviations.md)), mgła wojny | — |
| 5 | Pełna gra: menu, zapis z UI, dźwięk, kampania | — |
| później | Edytor map ([#11](design/deviations.md)), multiplayer | — |

Sektory fazy 3 (research E1–E25 w [remake-inventory.md](design/economy-recon/remake-inventory.md)):

| Sektor | Zakres | Research | Stan |
|---|---|---|---|
| G1 | Towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu | E1–E11, E17, E18 | ADR-0015 |
| G2 | Budowa: plan domu, robotnicy, plac budowy, drogi i pola, menu budowy | E12–E15 | — |
| G3 | Pozostałe łańcuchy produkcji | E16, E23 | — |
| G4 | Ludzie: szkoła, głód, karczma, myśli | E19–E21 | — |
| G5 | Rynek, dystrybucja, statystyki, pełny panel domu | E22, E24, E25 | — |

## Stan gry

Ostatni przegląd kodu: `c45fb84` (część poprawek otwarta: [raport sesji 45](sessions/2026-10-27-combat-review.md)).
Zapis: wersja 18. Research: [kam-remake](research/kam-remake/README.md); przeglądy: [design/reviews](design/reviews/).

| Obszar | ADR |
|---|---|
| Fundamenty: `core`, `data`, szkielet `sim` | [0001](decisions/0001-tech-stack.md), [0002](decisions/0002-simulation-core.md), [0003](decisions/0003-asset-pipeline.md), [0005](decisions/0005-json.md) |
| Teren i kamera | [0004](decisions/0004-terrain.md), [0006](decisions/0006-terrain-appearance.md) |
| Obiekty mapy, drogi, pola, skrypt misji | — |
| Domy z misji | [0007](decisions/0007-houses.md) |
| Jednostki, oddziały, zwierzęta | [0008](decisions/0008-units.md) |
| Ruch: A*, marsz, mijanie, `standard2` (#28); wyłączone `shieldLeader`, `rowDepart` | [0009](decisions/0009-movement.md), [0014](decisions/0014-astar-route-shape.md) |
| Walka C0a–C12b | [0011](decisions/0011-combat.md) |
| UI w grze U0–U7 | [0010](decisions/0010-in-game-ui.md) |

## Kierunki produktu (decyzje użytkownika)

- **AI przeciwnika:** przebudowa ([#10](design/deviations.md)), własny ADR przed implementacją.
- **Edytor map:** generatory plus ręczne wykończenie ([#11](design/deviations.md)), wymaga własnego formatu mapy.
- **Mgła wojny** ([#12](design/deviations.md)): już teraz widoczność per gracz i kafel w dwóch stanach (odkryty,
  widoczny), czytana przez widok tylko do odczytu, bez flagi w encjach.
- **Miękkie reguły rozgrywki:** jak w oryginale, ale każda to jedna wymienna funkcja lub parametr danych.
- **Ruch:** najpierw szukać błędu portu lub researchu; bez nowych mechanik (pasy, mapy kosztów).
- **Funkcje spoza oryginału z G1** (tryby drwala, „zabierz”, flagi magazynu itp.): decyzja użytkownika później.

## Backlog

**Wojsko** ([raport sesji 54](sessions/2026-10-30-astar-shape-ranged-facing.md), „Otwarte”):

- wojsko czeka w marszu za kolegami i stoi przed ruszeniem przy obchodzeniu góry;
- strzelcy: strzelanie przy odwrocie, `followTarget` po śmierci celu;
- decyzja o odstępstwach szturmu ([storm-collision](design/combat-recon/storm-collision.md));
- M4: użytkownik ocenia w grze `shieldLeader` i `rowDepart`;
- sesja przeglądowa `c45fb84..main`, gdy użytkownik ją zleci;
- porządki: odsyłacze do ADR-0012 ([raport sesji 52](sessions/2026-10-29-std2-only-projectiles.md)), stare worktree,
  scalone gałęzie.

**Rozgrywka:** odłożone w Konsekwencjach ADR-ów [0007](decisions/0007-houses.md), [0008](decisions/0008-units.md),
[0009](decisions/0009-movement.md), [0011](decisions/0011-combat.md); bit nakładki w `TerrainDirtyMask`; z G1:
remisy puli i liczby z `unit.dat` do sprawdzenia ([raport sesji 56](sessions/2026-10-30-economy-g1-design.md)).

**Wygląd:** płoty pól ([fences.md](design/fences.md)), wygładzanie animacji
([propozycja](research/kam-remake/animation-interpolation.md)), skala UI ([#16](design/deviations.md)), pełny ekran
i okno bez ramki.

**UI i kamera:** drobiazgi z [raportu sesji 26](sessions/2026-10-23-ui-u6b.md), „Otwarte”; AltGr w skrótach; ikony
towarów 351–378; szerokość paska w widoku kamery; blokada przewijania w pauzie.

**Infrastruktura:** importer i `assets_src/` w pełnym zakresie, hash hierarchiczny, `GenerateAddnData`; ujednolicenie
znaczników i linii wzorca w `docs/research/kam-remake/`.
