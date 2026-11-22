# 2026-10-25: sesja 39, walka, część 3

## Zakres

- W zakresie: według [roadmapy](../../../roadmap.md), sekcja „Plan walki”, i [ADR-0011](../../../decisions/0011-combat.md):
  C3a (`FightAction` wręcz, pkt 5) i równolegle C12a (render klatek `Work`/`Die` i zwłok, pkt 15); potem C3b.
- Poza zakresem: C4a i dalej, `standard2`, sesja przeglądowa.

## Zrobione

- Mapy kodu, `2ce3cc1`: [c3a-code-map.md](../../recon/combat-recon/c3a-code-map.md),
  [c12a-code-map.md](../../recon/combat-recon/c12a-code-map.md).
- C12a, `a55c433`: zwłoki (`isDeadOrDying`) nie są wybieralne w `isPickableUnit`; test klatki Die
  (`steps[animStep]`) i niewybieralnych zwłok. Klatki `Work`/`Die` renderer brał już z danych. Pliki:
  `src/game/src/unit_pick.cpp`, `tests/game/unit_sprites_test.cpp`.
- C3a, `59259e7`: `FightAction` (opponent, delay, locked, vertex, vertexKind) na końcu `UnitAction`, zapis v7;
  `fightEnemy` (obrót na przeciwnika, wezwanie ofiary), `updateFight` (cykl `max(Count(Work),1)`, pauzy 0/3/6,
  cios na kroku 5, `meleeDamage` z atakiem od tyłu), `directionTowards` w liczbach całkowitych, `MeleeStrike`
  w `WorldEvent`; flaga `answering` usunięta. Pliki: `src/sim/{include/kr/sim,src}/combat_fight.*`, `unit.hpp`,
  `unit_walk.cpp`, `world.hpp`, `unit_interaction.cpp`, `tests/sim/combat_fight_test.cpp`.
- C3b, `e6d5336`: walidacja celu co tick (research `combat-fight.md` §5, warunki 1–4 i 6), zmiana celu przez
  `findEnemy`, wierzchołek walczącego po przekątnej w `VertexOccupancy` (`hold`/`release`, odtwarzany w `rebuild`),
  zwolnienie przy śmierci, `walkUnit*` i Flow; koniec walki `Stay(afterFightStay)`; `fightBlocksExchange` sprawdza
  `FightAction`. Zapis bez zmian (v7). Pliki: `combat_fight.cpp`, `occupancy.*`, `unit_death.cpp`, `unit_walk.cpp`,
  `flow_phase.cpp`, `unit_interaction.cpp`.
- Poprawka po teście gracza (TSK20, wojsko obok wroga nie walczyło): `src/app/CMakeLists.txt` nie kopiował
  `units/combat.json` do `data/` obok exe, więc `UnitDefinitions::combat` było wyzerowane (`enemyCheckEvery = 0`,
  zasięgi 0) i wykrywanie wroga nie działało. Plik dopisany do `KR_GAME_DATA_OUTPUTS`; build kopiuje go do
  `build/debug/src/app/data/units/`.
- Scalenia na `main`: `060a28f` (C12a), `acaeace` (C3a), `d10c12f` (C3b). Build bez ostrzeżeń, szybki zestaw
  788/788 z danymi gry.

## Log decyzji

- C12a = wykluczenie zwłok z wyboru i test klatki Die. Wykluczenie wchodzi w C12a, a nie w C11, bo dotyczy zwłok.
  Oryginał też pomija umierających ([unit-render.md:27](../../../research/kam-remake/unit-render.md)). Ostatnia klatka
  Die nie jest trzymana, bo ADR zamyka zwłoki po `Count(Die)`.
- Podział C3a/C3b: C3a = automat walki, koniec walki `stand`. Walidacja ze zmianą celu, wierzchołek
  i `Stay(afterFightStay)` przeszły do C3b. `FightAction` od razu z polami `vertex`/`vertexKind`, żeby C3b nie
  podbijał zapisu.
- Pauza: jedno losowanie na wizytę kroku 0/3/6; `delay` to licznik ticków pauzy, wraca do -1 przy `++animStep`.
  Przy braku danych `below(max(n, 1))`.
- Ryzyko UB: `enemyBlocksPush` działa w trakcie `updateWalk`. Dlatego `World::m_updating` pamięta aktualizowaną
  jednostkę, a `fightEnemy` nie wzywa ofiary, która jest tą jednostką (zareaguje przy swojej kontroli). Drugi wiszący
  wskaźnik, `context.opponentWalk` po `enemyBlocksPush`, jest odświeżany w `tryPush`.
- C3b bez osobnej mapy kodu: miejsca znała mapa C3a i nowy `combat_fight.cpp`.
- `Stay(afterFightStay)` jest niezablokowany, z klatką stania i bez zachowania `animStep`; zgodne
  z [combat-warrior.md:181](../../../research/kam-remake/combat-warrior.md) (`SetActionStay(50, uaWalk)`). Za pozycję
  walidacji przyjęto `next` walczącego i `logicalTile()` celu.
- Worktree agentów startowały z `acc937a`, nie z `main`. Do tego mapy kodu nie były śledzone, więc agenci dostawali
  ścieżkę bezwzględną i polecenie gałęzi od `main`. Mapy commitować przed briefem implementacji.
- deviation: gałąź funkcji przed merge — jednoliniowa poprawka listy kopiowania w CMake prosto na `main`, po buildzie
  (bez zmian kodu, szybki zestaw nie dotyczy).

## Decyzje użytkownika

- Brak nowych w tej sesji.

## Otwarte

- Rozkazy grupy mogą nadpisać walkę (`memberInFight` = false) — C4a.
- Brak testu pełnej ścieżki walki na danych jak w grze (dwie grupy → `FightAction` przez `tick()` z wczytanym
  `combat.json`) i testu, że lista kopiowania w `src/app/CMakeLists.txt` zawiera każdy plik czytany przez
  `application.cpp`; brak `combat.json` daje tylko ostrzeżenie na stderr. Do sesji przeglądowej.
- Po zmianie celu nowy cel nie jest wzywany (`checkForEnemy`); źródło `offenders` to C4a.
- `isVisible` zawsze zwraca prawdę, więc warunek widoczności w walidacji jest pusty do czasu mgły.
- `fightBlocksExchange` nieosiągalne: `tryExchange` odpada wcześniej na `theirs == nullptr` (E4).
- Do oceny w grze: walka wręcz (rytm ciosów, pauzy, obrót, zmiana celu), zwłoki niewybieralne. Z sesji 38 nadal:
  jednostka zabita w pół kroku dokańcza krok jako zwłoki (E11, `AbandonWalkAction` to C8a); `passingByRange100` = 0;
  S21 bez sprawdzania źródła rozkazu; Flow bez sprawdzenia w węźle.
- Sesja przeglądowa: zakres bez przeglądu `b418680..main` wzrósł o tę sesję (C3a +444/−35, C3b +224/−38, C12a +46/−1
  linii). Testy C16–C22 z combat.md poza krytycznymi — do `test-writer`a. Pełny `ctest` (`[slow]`) nie był
  uruchamiany.

## Następne sesje

1. **Walka, część 4**: C4a (oddział w walce: `offenders`, `pruneGrace`, `inFight` w bramce, pomijanie
   `CheckOrderDone`, pkt 11), od mapy kodu; potem C4b. Równolegle C5a (`Pool<Projectile>`, pkt 7), jeśli brief
   przydzieli `world.hpp` jednemu z nich. Start: ten raport, [roadmapa](../../../roadmap.md) „Plan walki”.
2. **`standard2`**: utwardzenie po potwierdzeniu gracza, [raport sesji 37](2026-10-24-flow-finish.md), 0b.
3. **Sesja przeglądowa** `b418680..main`, gdy użytkownik ją zleci.

## Następne briefy

### Mapa kodu C4a

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu pod C4a (oddział w walce: Group::offenders, czyszczenie z pruneGrace #22, inFight w bramce rozkazów,
  pomijanie CheckOrderDone; ADR-0011 pkt 11), żeby implementer pracował bez szukania.
Read: docs/decisions/0011-combat.md pkt 11 (Grep nagłówka); docs/design/combat.md, element o oddziale w walce
  (Grep „pkt 11”); src/sim/include/kr/sim/group.hpp (Grep: struct Group, visit); src/sim/src/group_order.cpp (Grep:
  memberInFight, groupInFight, CheckOrderDone, takeMemberOrder); src/sim/src/combat_fight.cpp (fightEnemy,
  endFight); src/sim/include/kr/sim/world_save.hpp:20.
Constraints: budżet czytania ~40k tokenów; plików > ~200 linii nie czytać w całości; bez kodu poza pojedynczymi
  liniami. Mapa w docs/archive/recon/combat-recon/c4a-code-map.md (format jak c3a-code-map.md) ≤ ~6 KB, po polsku; zaznacz
  wersję zapisu (Group::offenders) i nagłówki wspólne z C5a (world.hpp).
Done when: mapa zapisana; zwrot ≤ ~150 słów z niejasnościami.
```

### Mapa kodu C5a

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu pod C5a (Pool<Projectile>, celowanie w Fixed z isqrt #21, ProjectileSnapshot, zapis; ADR-0011
  pkt 7) w modułach sim i core.
Read: docs/decisions/0011-combat.md pkt 7 (Grep); docs/design/combat.md, element o pociskach (Grep „pkt 7”);
  src/sim/include/kr/sim/world.hpp (Grep: Pool<, m_units, snapshot); src/sim/src/snapshot.cpp:1-60;
  src/sim/src/world_save.cpp:60-80; w src/core Grep: isqrt, Fixed.
Constraints: jak mapa C4a; mapa w docs/archive/recon/combat-recon/c5a-code-map.md ≤ ~5 KB; zaznacz pliki wspólne z C4a.
Done when: mapa zapisana; zwrot ≤ ~150 słów z niejasnościami.
```

## Stan

- gałąź: `main` ze scaleniami C12a, C3a, C3b i mapami kodu; niewypchnięte. Gałęzie `feat/combat-render-frames`,
  `feat/combat-melee`, `feat/combat-fight-validation` scalone; worktree agentów w `.claude/worktrees/` do usunięcia.
- niezacommitowane: brak poza tym raportem i roadmapą (commit końcowy).
- testy: build bez ostrzeżeń, `ctest --preset debug -LE slow` 788/788 (z `KR_KAM_REMAKE_DIR`).
