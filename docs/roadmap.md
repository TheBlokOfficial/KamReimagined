# Roadmapa

Plan pracy na poziomie sesji. Architekt aktualizuje go na koniec każdej sesji. Następna sesja zaczyna się od sekcji „Następna sesja”. Przebieg prac: raporty w [sessions](sessions/) i [ADR-y](decisions/).

## Następna sesja (54): kształt trasy A* jak w Remake'u, kierunek szyku strzelców

Sesja 53 ([raport](sessions/2026-10-29-group-rope-detour.md)): test w grze i weryfikacja z kodem Remake'a, bez zmian
w kodzie. Sznurki, czekanie za kolegami i rozłam przy górze wynikają z błędu researchu w kształcie trasy A* (ADR-0009
pkt 8, `pathfinding.md` L1); strzelcy podchodzą do wroga przez błąd portu w kierunku szyku przy ataku. Plan i gotowe
briefy w raporcie. M4 odłożone.

### Sesja 52

Sesja 52 ([raport](sessions/2026-10-29-std2-only-projectiles.md)) dała na `main`:

- `standard2` jako jedyny tryb ruchu: Flow, Alternative i flaga zniknęły; pasy, `shieldLeader` i `rowDepart` są
  wyłączonymi regułami sekcji `group`;
- bez kaskady zamian slotów (M3);
- poprawkę wysokości wylotu pocisków;
- porzucanie marszu pchniętego przy szturmie;
- diagnozę zderzeń w szturmie: zgodne z Remake'iem.

Najpierw test użytkownika w grze (lista „Otwarte” w raporcie) i decyzja o dwóch propozycjach szturmu. Potem M4
(pomiar w harnessie). Przegląd `c45fb84..main` czeka na później.

### Historia: test `Flow` w grze, strojenie T1

Stan po sesji 37 ([raport](sessions/2026-10-24-flow-finish.md)): F1–F8 na `main` według
[ADR-0013](decisions/0013-flow-movement-mode.md); sektor zamknięty decyzją użytkownika. Pomiar: 0 timeoutów i zatrzymań,
stanie −66%, ale `reversals` −39% (cel −50%) i `backSteps` +152% względem v1. Następny krok to test użytkownika w grze.
Po teście w sesji 37 dodany tryb `flow2` (TSWAP, [propozycja](design/movement-recon/group-movement-proposal.md)): w pomiarze
spełnia pkt 14 poza 2 zatrzymaniami przy obrocie o 180°. Następny krok: test gracza `flow` wobec `flow2`, potem wybór
jednego trybu i decyzja o usunięciu pozostałych.

Wycinki (implementer `sim`: opus; każdy ≤ ~300 linii produkcyjnych; numery punktów z ADR-0013):

| W | Zakres | Pkt | Zależy | Linie | Status |
|---|---|---|---|---|---|
| F1 | `Flow` w enum, CLI, sekcja `flow` w `movement.json` z parserem, `groupRules()` dla `Flow`, nowe pola stanu z `visit`, wersja zapisu | 1–3, 13 | — | ~150 | zrobione (s35) |
| F2 | Wejście rozkazu `Flow`: jedna procedura, przydział węgierski dla każdego n, trasa grupy, zmiana składu, pominięcie `takeMemberOrder` | 4, 5, 11 | F1 | ~120 | zrobione (s35) |
| F3 | Korytarz, pole Dijkstry, mapy slotów, bloki 8×8, epoka przechodności | 6, 7 | F2 | ~280 | zrobione (s35) |
| F4 | Faza kroków: domknięcie przybyłych kroków, zbiór N, priorytet, PIBT rekurencyjny bez zamian, start kroku bez wierzchołka, histereza | 8 | F3 | ~250 | zrobione (s35) |
| F5 | Zamiana kafli i zamiana celów przez permutację `members`, swoi się nie pchają | 9 | F4 | ~150 | zrobione (s36) |
| F6 | Obcy: `kFlow`, `interact` tylko wobec obcych, adopcja, ominięcie z limitem, dojście do korytarza | 6, 10 | F4 | ~220 | zrobione (s37) |
| F7 | Zakończenie: potencjał grupy, stop po `stallTicks`, obrót `turnStay`; mapa slotu po korytarzu dla celów z drogą poza strefą | 12 | F4 | ~100 | zrobione (s36; mapa podejścia na składową strefy) |
| F8 | Harness `--movement-mode flow` i scenariusze pomiaru (narzędzie) | 14 | F5–F7 | ~80 | zrobione (s37) |
| T1 | Tryb `flow2`: zamiana celów TSWAP zamiast pchnięcia między swoimi, wymiana kafli dowódcy; prowadzenie poza strefą do własnego slotu (oba tryby) | 15 | — | ~200 | zrobione (s37); czeka na test gracza |
Każdy wycinek przechodzi review i testy `test-writer`a według pipeline'u kontraktu.

## Walka, część 2

Stan po sesji 50 ([raport](sessions/2026-10-29-combat-impl-11.md)): R1–R4 i wszystkie wycinki C0a–C12b na `main`
(zapis v17). Następne: przegląd `c45fb84..main` i poprawki. Wycinek implementera ≤ ~150 linii produkcyjnych (decyzja
z sesji 41), mapy kodu w `docs/design/combat-recon/`. Panel domu z C11b jest minimalny (nazwa, Owner, pasek HP);
pełny panel domu to osobna pozycja.

## Plan walki (z sesji 28)

Sektor walki według [ADR-0011](decisions/0011-combat.md) (punkty „pkt N” niżej), notatki
[combat.md](design/combat.md) (testy C1–C78, elementy E1–E16) i przyjętych odstępstw #17–#24
([deviations.md](design/deviations.md)). Start: [raport sesji 28](sessions/2026-10-24-combat-plan.md). Całość to
~3–4 sesje; sesja 29 robi research R1–R4 i wycinki C0a–C2b.

Rozmiar (decyzja użytkownika, sesja 28): wycinki mniejsze niż w notatce. Research: jeden obszar pytań, ≤ ~300–500
linii źródła, raport ≤ ~8 KB. Implementacja: ≤ ~300 linii produkcyjnych. Briefy wskazują punkty ADR-u i elementy
notatki; research implementer czyta tylko w sekcjach z briefu.

**Research przed wycinkami** (sonnet, równolegle na starcie; domyślne decyzje do tego czasu: ADR-0011,
Konsekwencje):

| # | Pytanie | Przed |
|---|---|---|
| R1 | komenda sojuszu w skrypcie misji (`.dat`) | C0b |
| R2 | remisy: nowy chorąży i najbliższy członek celu (`<`/`<=`), hit-test przy lądowaniu, zasięg szukania łucznika od `PositionF` czy kafla | C1a, C5b, C6 |
| R3 | cel trasy strzelca do domu (`Route_Make`, `fDistance`) | C9 |
| R4 | wygląd paska HP, źródło nazwy ręki do podpowiedzi „Owner” | C11b |

**Wycinki implementacji** (`sim`: implementer opus; reszta: sonnet):

| Wycinek | Cel | Moduły | Linie | Zależy od |
|---|---|---|---|---|
| C0a | `combat.json` + `data::readCombatRules` (walidacja zakresów); definicje: dystansowy, konny, `Count(Work/Die)`; `maxHealth` domów, rynek w `houses.json` (pkt 13, 17) | `data`, `assets_src` | ~220 | — |
| C0b | macierz sojuszy w `World` (zapis, hash), import z misji; `RngDomain` 4–6; szkielet `combat_policy` (`fullyRevealed`, `isVisible`, `mayAutoEngage`) (pkt 2, 3, 16) | `sim`, `game` | ~200 | C0a, R1 |
| C1a | HP: `hit`, faza regeneracji na początku ticku, `kill`, usunięcie z grupy (chorąży, szyk, koniec grupy) (pkt 9, 10) | `sim` | ~220 | C0b, R2 |
| C1b | `DieTask`, zwłoki, `StayAction::anim/animate`, zdarzenia `lastEvents()`, `animId` w snapshocie, wersja zapisu (pkt 1, 10, 15) | `sim` | ~200 | C1a |
| C2a | `combat_policy` S1–S23, `findEnemy` (losowy wybór, wojownicy przed cywilami, #20) (pkt 4, 16) | `sim` | ~220 | C0b |
| C2b | `checkForEnemy`: faza `(tick+slot) mod 6`, węzły marszu, wezwanie ofiary, sektor, wyjątek `faceDir`; `enemyBlocksPush`, `fightBlocksExchange` (pkt 4) | `sim` | ~210 | C2a |
| C3a | `FightAction` wręcz: cykl, pauzy, cios na kroku 5, obrażenia, atak od tyłu, obrót; najpierw pomiar `Count(Work)` per kierunek na danych gry (pkt 5) | `sim` | ~250 | C1b, C2b |
| C3b | walidacja i zmiana celu (z `offenders`), wierzchołek w `VertexOccupancy`, `Stay(50)`, `isBusy` (pkt 5) | `sim` | ~200 | C3a |
| C4a | oddział w walce: `offenders`, czyszczenie z `pruneGrace` (#22), `inFight` w bramce, pomijanie `CheckOrderDone` (pkt 11) | `sim` | ~200 | C3b |
| C4b | pomoc członków wręcz i łuczników, `OrderRepeat`, pola walki w `MemberOrderTask` (pkt 11) | `sim` | ~200 | C4a |
| C5a | `Pool<Projectile>`, celowanie w `Fixed` (`isqrt`, #21), `ProjectileSnapshot`, zapis (pkt 7) | `sim`, `core` | ~250 | C1b |
| C5b | lot, lądowanie, hit-test bez zwierząt i zwłok (#23), rzut na bliskość, obrażenia, trafienie domu, faza pocisków (pkt 8) | `sim` | ~230 | C5a, R2 |
| C6 | `FightAction` dystansowa: celowanie, strzał, przeładowanie, `lastShotTick`, bramki łucznika (pkt 6) | `sim` | ~220 | C3b, C5b |
| C7a | komenda `AttackUnit` + kodek, atak wręcz (śledzenie, łańcuch celu), `Halt` w ataku (pkt 12) | `sim` | ~220 | C4b |
| C7b | atak łuczników: stanowisko, przydział Hungarian, porzucenie ze zdarzeniem (#17) (pkt 12) | `sim` | ~160 | C6, C7a |
| C8a | `AbandonWalkAction`, `RouteGoal` „dom” w A* (pkt 13, ADR-0009 pkt 2) | `sim` | ~200 | C0b |
| C8b | atak domu wręcz: komenda + kodek, fazy, zablokowane postoje, `destroyHouse`, ponowienie (#18) (pkt 13; `damageHouse` już w C5b) | `sim` | ~250 | C4b, C8a |
| C9 | atak domu strzelców: fazy 0–4, strzał w dom, cofnięcie na zasięg (#19) (pkt 13) | `sim` | ~200 | C6, C8b, R3 |
| C10 | szturm: komenda + kodek, bramka `Storm`, opóźnienie rzędów, `StormAction`, bieg, test 1,42, koniec (pkt 14) | `sim` | ~300 | C4b, C8a |
| C11a | PPM atak na jednostkę i dom, kursor `Attack`, przycisk i skrót szturmu (pkt 15, ADR-0010) | `game`, `ui` | ~180 | C7a, C8b, C10 |
| C11b | pasek HP, teksty aktywności, podpowiedź „Owner”, zaznaczenie po śmierci (pkt 15) — zrobione (s50, ~730 z testami) | `game`, `ui` | ~170 | C1b, R4 |
| C12a | render: klatki `Work`/`Die`, zwłoki (pkt 15) | `render`, `game` | ~150 | C1b |
| C12b | render: pociski (tor, przesunięcia) (pkt 15) | `render`, `game` | ~150 | C5a |

Ścieżka krytyczna: C0a → C0b → C1a → C1b → C3a → C3b → C4a → C4b → C8b → C10 → C11a. Równolegle tylko wycinki
o rozłącznych plikach: C2a–C2b obok C1a–C1b, C5a i C12a po C1b, C8a po C0b, C12b po C5a; wspólne nagłówki
(`unit.hpp`, `world.hpp`, `group.hpp`) przydziela brief jednemu wycinkowi naraz.

## Stan gry

Faza 0 („pierwszy obraz z gry”: teren z oryginalnej mapy z naszych paczek zasobów) spełniona w sesji 6.

Ostatni przegląd kodu: `c45fb84` (sesja 45; walka C0a–C8a, C12a–C12b; poprawki z przeglądu częściowo otwarte, lista
w [raporcie sesji 45](sessions/2026-10-27-combat-review.md)). Sesja przeglądowa obejmuje `c45fb84..main`
i na końcu przesuwa ten znacznik (kontrakt, Pipeline).

| Obszar | Co działa | Dokumenty |
|---|---|---|
| Fundamenty | `core` (Fixed, RNG, hash, archiwa), `data` (czytniki `.rxx`, JSON), `sim` (szkielet encji) | [ADR-0001](decisions/0001-tech-stack.md), [ADR-0002](decisions/0002-simulation-core.md), [ADR-0003](decisions/0003-asset-pipeline.md), [ADR-0005](decisions/0005-json.md); [przegląd rdzenia](design/reviews/simulation-core.md) |
| Teren | model, generator i render terenu z map kampanii; kamera jak w Remake'u | [ADR-0004](decisions/0004-terrain.md), [ADR-0006](decisions/0006-terrain-appearance.md); [przegląd terenu](design/reviews/terrain.md); research: [zasoby terenu](research/kam-remake/terrain-resources.md), [kamera](research/kam-remake/camera.md), [.map](research/kam-remake/map-file.md) |
| Obiekty mapy i skrypt misji | obiekty mapy, nakładki, drogi, pola, czytnik `.dat` misji | research: [obiekty mapy](research/kam-remake/map-objects-render.md), [nakładki](research/kam-remake/tile-overlays.md), [sprite'y obiektów](research/kam-remake/sprites-mapelem.md) |
| Domy | domy z misji (blokady kafli, kolory graczy) | [ADR-0007](decisions/0007-houses.md); [przegląd](design/reviews/houses.md); research: [umieszczenie](research/kam-remake/house-placement.md), [render](research/kam-remake/house-render.md) |
| Jednostki | jednostki, oddziały i zwierzęta z misji | [ADR-0008](decisions/0008-units.md); [przegląd](design/reviews/units.md); research: [rozstawienie](research/kam-remake/unit-placement.md), [render](research/kam-remake/unit-render.md) |
| Ruch | W1–W9: chód, A*, zwierzęta, marsz oddziałów, mijanie, rozładowanie zatorów | [ADR-0009](decisions/0009-movement.md); [przegląd](design/reviews/movement.md); research: [chód](research/kam-remake/unit-walk.md), [ścieżki](research/kam-remake/pathfinding.md), [rozkazy grupy](research/kam-remake/group-orders.md), [zwierzęta](research/kam-remake/animal-movement.md) |
| UI w grze | U0–U7 (sesje 22–27): panel, zakładki, zaznaczanie, panel oddziału, marsz myszą | [ADR-0010](decisions/0010-in-game-ui.md); [notatka](design/ui.md); [przegląd](design/reviews/ui.md); research `gui-*` w [kam-remake](research/kam-remake/README.md) |

Ustalenia przekrojowe architekta: [overview.md](architecture/overview.md).

## Kierunki produktu (decyzje użytkownika)
- **AI przeciwnika:** przebudowa, [deviations.md #10](design/deviations.md). Własny ADR przed implementacją.
- **Edytor map:** generatory plus ręczne wykończenie, [#11](design/deviations.md). Wymaga własnego formatu mapy.
- **Mgła wojny:** dynamiczna, [#12](design/deviations.md); bez implementacji. Do tego czasu kod dotykający widoczności
  zostawia na nią miejsce: widoczność per gracz i kafel jako dwa stany (odkryty na zawsze, widoczny teraz), a `render`
  i UI pytają o nią przez widok tylko do odczytu, bez flagi „odkryty” w danych encji.
- **Miękkie reguły rozgrywki** (np. kiedy oddział wchodzi w walkę i czy może z niej wyjść): implementacja jak
  w oryginale, ale każda taka reguła to jedna wymienna funkcja lub parametr danych, bez rozproszenia po kodzie ruchu
  i walki. Kandydat na odstępstwo: wyjście z wymuszonej walki ([deviations.md](design/deviations.md), kandydaci).
- **Zasoby:** jedyne źródło to instalacja KaM Remake (wersja zamrożona); importer buduje z niej paczki przy buildzie.
  Projekt prywatny, bez publikacji. [ADR-0003](decisions/0003-asset-pipeline.md).

## Backlog

### Rozgrywka (`sim`)
- Z jednostek: głód, przypisanie obywateli do domów, myśli, pasek HP ([ADR-0008](decisions/0008-units.md), Konsekwencje).
- Z ruchu: drogi cywilów, kolejka tras, wariant hierarchiczny ([ADR-0009](decisions/0009-movement.md), Konsekwencje); szturm, atak, śledzenie celu i `AbandonWalk` w sektorze walki.
- Z walki ([ADR-0011](decisions/0011-combat.md), Konsekwencje): ruina i ogień zniszczonego domu (ADR domów), wieża i kamień z wieży, kolejka zdarzeń dla AI i skryptów, sprawdzenie w r16397 rozkazu wydanego w trakcie szturmu (C72); pomysł użytkownika: wzmocnienie friendly fire.
- Z domów: `EnsureWalkable`, śnieg, rynek, stany domu, towary, budowa, uszkodzenia i ogień, „ostatni dom”, właściciel kafli, dom jako źródło widzenia ([ADR-0007](decisions/0007-houses.md), Konsekwencje).
- Z sesji 8: bit nakładki w `TerrainDirtyMask`, gdy `sim` zacznie zmieniać nakładki; padające drzewa ze ścinaniem ([research](research/kam-remake/map-objects-render.md)).

### Wygląd
- **Płoty pól i winnic:** odłożone do budowy pól przez robotnika, [fences.md](design/fences.md).
- **Wygładzanie animacji** (jak „HD movements” + „HD animations” Remake'a): propozycja, zmienia ADR-0003 pkt 6, [animation-interpolation.md](research/kam-remake/animation-interpolation.md).
- **Skala UI w opcjach** (1–4): czeka na decyzję użytkownika, niski priorytet, [deviations.md #16](design/deviations.md).
- **Tryby okna:** pełny ekran i okno bez ramki, z ograniczeniem kursora do okna w pełnym ekranie jak w Remake'u.

### UI: drobne domknięcia
Z [raportu sesji 26](sessions/2026-10-23-ui-u6b.md), „Otwarte” (pozostałe z sesji 17, 18 i 21: w ich raportach):
- brak `sfxCantPlace` (brak dźwięku); deselect podpowiedzi zakładki bez testu; `\n` w tekstach `ui`; hotspot kursora 9;
- `--hand` bez skutku, dopóki misje nie ustawiają kontrolerów rąk;
- skróty z Ctrl na polskim układzie (AltGr);
- `UiSprite` z `tiled`; `addSprites` na pustej klatce;
- podpowiedź flagi „Owner” i teksty aktywności poza 196/197: zablokowane przez `sim` (brak nazw rąk i stanów walki);
- `FewerRows`/`MoreRows` w `ui::ArmyButton` to liczba jednostek w rzędzie, nie rzędów (komentarze poprawione, nazwy zostały).

### Kamera, infrastruktura, proces
- Kamera: szerokość paska bocznego w widoku kamery w U5 ([ADR-0010](decisions/0010-in-game-ui.md) pkt 5); blokada przewijania w pauzie, gdy pojawi się pauza.
- Odłożone do czasu, aż będą potrzebne: importer `tools/asset_import` i `assets_src/` w pełnym zakresie, własny format mapy, hash hierarchiczny z chunkami `terrainRoot`, research Q-T4/Q-T5/Q6/Q-C5, nity z review RNG, `GenerateAddnData` (edytor i mapy bez ADDN).
- Proces, do decyzji architekta: brief recenzenta podaje, że testy przeszły; bez przeglądu małych diffów renderu lub danych ([przegląd sesji 12–13](process/optimizer/reviews/2026-10-21-a74a6657.md)).
