# 2026-10-25: sesja 38, walka, część 2

## Zakres

- W zakresie: według [roadmapy](../../../roadmap.md), sekcja „Plan walki”, i [ADR-0011](../../../decisions/0011-combat.md):
  C1a (HP, regeneracja, `kill`, `DieTask`, zamknięcie zwłok, usunięcie z grupy) i C2a (`findEnemy`, reguły
  `combat_policy` potrzebne do wykrywania), równolegle; potem C1b i C2b.
- Poza zakresem: C3a i dalej, `standard2` (czeka na potwierdzenie gracza), sesja przeglądowa.

## Zrobione

- C1a, `d093341`: HP i regeneracja w kroku 0 ticku, `World::hit`/`kill`, `DieTask` (`PendingExchange`/`Animating`),
  zamknięcie zwłok po `Count(Die)`, usunięcie z grupy (nowy chorąży, szyk, ponowienie rozkazu S21, pusta grupa);
  `UnitDefinitions::combat`/`combatTraits`, `game` wczytuje `combat.json`; zapis v5. Pliki: `src/sim/src/unit_death.cpp`,
  `unit.hpp`, `world.hpp`, `world.cpp`, `tests/sim/combat_hp_test.cpp`.
- C2a, `fef2018`: `findEnemy` (prostokąt skanu, zasięgi int64, sektor łucznika, wojownicy przed cywilami, losowanie
  `below(n)`), `PositionF`; reguły `canInterruptAction`, `rangedMaySearch`, `canFightDiagonal`, `passingByRange100`,
  `kRandomTargets`. Pliki: `src/sim/{include/kr/sim,src}/combat_detect.*`, `combat_policy.*`,
  `tests/sim/combat_detect_test.cpp` (C10, C11, C12, C15).
- C1b, `1231f4b`: `StayAction::anim/animate`, animacja śmierci w `animId`, `World::lastEvents()` z `UnitDied`,
  `UnitRemoved`, `GroupDied` (`src/sim/include/kr/sim/world_event.hpp`); zapis v6.
- C2b, `ebbb13f`: `checkForEnemy` w ticku: faza `enemyCheckDue` (`(tick + slot) mod 6`), sprawdzenie w węźle marszu
  (czekanie ticku, S10), odpowiedź ofiary, bramka łucznika, `enemyBlocksPush`; strumień RNG walki `combatRandom`;
  `findEnemy` czyta `unitDefinitions().combat`. Znaleziony wróg trafia do zaślepki `fightEnemy` (C3a).
- Mapy kodu: [c1b-code-map.md](../../recon/combat-recon/c1b-code-map.md),
  [c2b-code-map.md](../../recon/combat-recon/c2b-code-map.md).
- Scalenia na `main`: `cf67771` (C2a), potem C1b i C2b. Build bez ostrzeżeń, szybki zestaw 780/780 z danymi gry.

## Log decyzji

- Podział C1a/C1b przesunięty: C1a = stan śmierci w `sim` z wersją zapisu, C1b = prezentacja i zdarzenia. Powód:
  `kill` bez `DieTask` nie ma czego ustawić.
- C2a przyjmował `data::CombatRules` jawnym parametrem (`world.hpp` i `unit.hpp` należały do C1a); C2b przełączył na
  `UnitDefinitions::combat`.
- deviation (błąd orkiestratora w pierwszej części sesji): mapowanie kodu zrobione samemu zamiast slice'u `researcher`
  z mapą kodu (reguła Slice size 6), kontekst ~150k przed pierwszym agentem; sesja przerwana i wznowiona z gotowymi
  briefami. W drugiej części mapy C1b i C2b robił `researcher` sonnet.
- Stare worktree `feat/combat-hp` i `feat/combat-detect` (czyste, przodkowie `main`) przesunięte fast-forwardem
  i użyte ponownie, potem z gałęziami `feat/combat-death-view` i `feat/combat-checks`.
- C2a: `canInterruptAction(const World&, const Unit&, bool forced)` z `World`, bo strzelca rozpoznaje `groupType`.
- C1a: `combatTraits` wypełnia `sim::makeUnitDefinitions` (ma już typy i dane), `game` wczytuje tylko `combat.json`.
  Zamknięcie zwłok przy `tick − startTick >= Count` (równoważne `==` z ADR-u).
- Scalenie C2a: konflikt w `combat_policy.*` = oba dopiski; tymczasowy test śmierci → `goneOrDying` (`isAlive` puli
  ∨ `isDeadOrDying`).
- C1b: `kill` emituje `UnitDied` zawsze (także zwierzę); każde zwolnienie slotu jednostki (zwłoki, `vanish`, także
  zwierzę z zakleszczenia) emituje `UnitRemoved`, z wywołującego, nie z `noexcept vanish()`; kafel w zdarzeniach =
  kafel zwłok (`next`); `animStep = 0` w T, rośnie od T+1; `Count(Die) = 0` → `UnitDied`, potem `UnitRemoved` w T;
  krok dokańczany przez zwłoki nie podbija `animStep`. Zdarzenia nie są zapisywane ani haszowane.
- C1b: `killerHand` tylko w zdarzeniu `UnitDied`, nie w `DieTask` jak w tabeli E1 — nikt go nie czyta po T.
- C2b: bez `MemberOrderTask::forced` (zmiana zapisu, nikt go nie ustawia przed C4a), `forced = false`; faza według
  ADR-u zamiast dawnego `m_tick % 6`; kolejność w ticku według ADR-u pkt 4 (co 6 → przybycie → węzeł), inaczej niż
  w mapie; szukają jednostki z grupą; bez blokady podwójnego sprawdzenia w jednym ticku. Flaga `answering`
  w zaślepce `fightEnemy` zapobiega wzajemnemu wołaniu.
- deviation: `verifier` tylko po konflikcie — uruchomiony też po automatycznym scaleniu C1b i C2b, bo obie gałęzie
  zmieniały te same funkcje w `unit_walk.cpp` i `world.hpp`.

## Decyzje użytkownika

- Brak nowych w tej sesji.

## Otwarte

- Widoczne do C3a: jednostka idąca, która w węźle znajdzie wroga, czeka ten tick (S10), a zaślepka nie zaczyna walki
  — przy wrogu w pobliżu marsz może się zacinać. Do sprawdzenia w grze; znika z C3a.
- Jednostka zabita w pół kroku (bez wymiany) dokańcza krok jako zwłoki; E11 zakłada zamianę akcji na `StayAction`
  od razu. Do oceny w grze po C12a; `AbandonWalkAction` to C8a.
- `fightBlocksExchange` zwraca false i brak bramki fazy `¬inFight` — czekają na `FightAction` (C3a).
- `findEnemy` liczy od `tile` szukającego (założenie: stoi na węźle) — sprawdzić z E4 przy C3a.
- `passingByRange100` zwraca stałe 0 (S11, do ADR-u AI); bramki S17 i zasięg szturmu czekają na swoje zadania.
- S21: `repeatAfterMemberDied` = tylko `!inFight`, bez sprawdzania źródła rozkazu.
- Flow: członkowie kończą krok w `completeFlowSteps`, więc nie mają sprawdzenia w węźle, tylko fazę.
- Sesja przeglądowa: brak testów odrzucenia przy odczycie złej fazy `DieTask` i HP poza zakresem. Zakres bez przeglądu
  `b418680..main`: 22 pliki `src`/`tests`, +1259/−60 linii (w tym ta sesja: 16 plików `src`, +699/−45).
- Pełny `ctest` (testy `[slow]`) nie był uruchamiany w tej sesji.

## Następne sesje

1. **Walka, część 3**: C3a (`FightAction` wręcz, ADR-0011 pkt 5; najpierw pomiar `Count(Work)` per kierunek na
   danych gry), równolegle C12a (render klatek `Work`/`Die` i zwłok, pkt 15) — rozłączne moduły. Oba zaczynają od mapy
   kodu `researcher`a (briefy niżej). Potem C3b. Start: ten raport, [roadmapa](../../../roadmap.md) „Plan walki”.
2. **`standard2`**: utwardzenie po potwierdzeniu gracza, [raport sesji 37](2026-10-24-flow-finish.md), 0b.
3. **Sesja przeglądowa** `b418680..main`, gdy użytkownik ją zleci.

## Następne briefy

### Mapa kodu C3a

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu pod C3a (FightAction wręcz: cykl, pauzy, cios na kroku 5, obrażenia, atak od tyłu, obrót;
  ADR-0011 pkt 5), żeby implementer pracował bez szukania. Plus pomiar Count(Work) per kierunek dla typów wojowników
  z danych gry (assets przez data::unitCombatTraitsTable albo test na KR_KAM_REMAKE_DIR) — tylko liczby, w mapie.
Read: docs/decisions/0011-combat.md pkt 5 (Grep nagłówka punktu); docs/design/combat.md E5 (Grep „### E5”);
  src/sim/src/unit_walk.cpp (Grep: fightEnemy, checkForEnemy, answering); src/sim/include/kr/sim/world.hpp (Grep:
  fightEnemy, combatRandom, enemyBlocksPush, fightBlocksExchange); src/sim/src/unit_death.cpp (hit, kill);
  src/sim/include/kr/sim/unit.hpp (Grep: UnitAction variant, StayAction, isBusy); src/sim/src/combat_policy.cpp;
  src/data/include/kr/data/unit_types.hpp:139-151; src/sim/src/unit_interaction.cpp (Grep: fightBlocksExchange).
Constraints: budżet czytania ~40k tokenów; plików > ~200 linii nie czytać w całości. Bez kodu poza pojedynczymi
  liniami. Mapa w docs/archive/recon/combat-recon/c3a-code-map.md: `path:start-end — symbol — rola — co się zmienia`, potem
  przypisy (niezmienniki, ryzyka, wersja zapisu dla nowej akcji, gdzie zdjąć flagę `answering`). ≤ ~6 KB.
Done when: mapa zapisana; zwrot ≤ ~150 słów z niejasnościami specyfikacji.
```

### Mapa kodu C12a

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu pod C12a (render: klatki Work/Die jednostek i zwłoki, ADR-0011 pkt 15) w modułach render i game:
  skąd renderer bierze klatkę jednostki z UnitSnapshot::animId/animStep i kierunku, gdzie dodać akcje Work i Die,
  jak zwłoki znikają po UnitRemoved.
Read: docs/decisions/0011-combat.md pkt 15 (Grep); docs/design/combat.md, element o renderze walki (Grep „pkt 15”
  albo „C12a”); src/sim/include/kr/sim/world_event.hpp; src/sim/src/snapshot.cpp:40-60 (animId); w src/render
  i src/game Grep: animId, animStep, UnitSnapshot, UnitAction.
Constraints: budżet czytania ~40k tokenów; plików > ~200 linii nie czytać w całości; bez kodu poza pojedynczymi
  liniami. Mapa w docs/archive/recon/combat-recon/c12a-code-map.md (format jak c1b-code-map.md). ≤ ~5 KB.
Done when: mapa zapisana; zwrot ≤ ~150 słów z niejasnościami.
```

## Stan

- gałąź: `main` ze scaleniami C1a, C2a, C1b, C2b i mapami kodu; niewypchnięte. Gałęzie `feat/combat-hp`,
  `feat/combat-detect`, `feat/combat-death-view`, `feat/combat-checks` scalone; worktree `agent-a71a5c3e714df5ba0`
  i `agent-adba923f28bd54f37` do ponownego użycia albo usunięcia.
- niezacommitowane: brak poza tym raportem i roadmapą (commit końcowy).
- testy: build bez ostrzeżeń, `ctest --preset debug -LE slow` 780/780 (z `KR_KAM_REMAKE_DIR`).
