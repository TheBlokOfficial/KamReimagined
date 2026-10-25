# 2026-10-25: sesja 38, walka, część 2

## Zakres

- W zakresie: według [roadmapy](../roadmap.md), sekcja „Walka, część 2”, i [ADR-0011](../decisions/0011-combat.md):
  C1a (HP, regeneracja, `kill`, `DieTask`, zamknięcie zwłok, usunięcie z grupy) i C2a (`findEnemy`, reguły
  `combat_policy` potrzebne do wykrywania) od nowa, równolegle; potem C1b i C2b, jeśli starczy sesji.
- Poza zakresem: C3a i dalej, `standard2` (czeka na potwierdzenie gracza), sesja przeglądowa.
- Stare gałęzie `feat/combat-hp` i `feat/combat-detect` z sesji 29: bez commitów i bez zmian w worktree, porzucone.

## Log decyzji

- Podział C1a/C1b przesunięty: C1a = stan `sim` śmierci (`DieTask`, zamknięcie zwłok po `Count(Die)`, zwolnienie
  kafla, usunięcie z grupy, wersja zapisu); C1b = prezentacja (`StayAction::anim/animate`, `animId` w snapshocie,
  zdarzenia `lastEvents()`: `UnitDied`, `UnitRemoved`, `GroupDied`). Powód: `kill` bez `DieTask` nie ma czego ustawić,
  a zmiana stanu i wersja zapisu powinny iść w jednym wycinku.
- `CombatRules` i `UnitCombatTraits` nie są jeszcze podpięte do `World`: C1a dodaje je do `UnitDefinitions`
  i wczytuje `combat.json` w `game`. C2a przyjmuje `data::CombatRules` jawnym parametrem (bez `world.hpp`
  i `unit.hpp`, które należą do C1a); C2b przełącza na `UnitDefinitions`.
- C2a: tymczasowy `isDeadOrDying` na `VanishTask` w `combat_detect.cpp`, podmieniany przy scaleniu po C1a.
- Konflikt w `combat_policy.*` i `tests/CMakeLists.txt` (dopiski obu wycinków) rozwiązuje orkiestrator przy scaleniu.

- deviation (błąd orkiestratora, nie decyzja): mapowanie kodu zrobione samemu zamiast slice'u `researcher` z mapą
  kodu (reguła Slice size 6) — kontekst urósł do ~150k przed pierwszym agentem. Sesja przerwana przez użytkownika
  przed wysłaniem agentów; wynik rozpoznania zapisany niżej jako gotowe briefy.

## Zrobione

- Rozpoznanie kodu pod C1a i C2a (niżej). Bez zmian w kodzie, bez agentów.

## Ustalenia z rozpoznania (stan `main` = `acc937a`)

- `combat_policy.hpp/.cpp`: tylko `isEnemy`, `fullyRevealed`, `isVisible`, `mayAutoEngage` (C0b).
- `data::CombatRules` (`src/data/include/kr/data/combat_rules.hpp`, `readCombatRules`) i `data::UnitCombatTraits`
  (`unit_types.hpp:139-151`, `workCount`/`dieCount` per kierunek, `unitCombatTraitsTable`) istnieją, ale nikt ich nie
  wczytuje do `sim`: `UnitDefinitions` (`unit.hpp:27-67`) nie ma pól walki; `game` składa definicje przez
  `makeUnitDefinitions` (`application.cpp:571` bierze `assets.unitDefinitions`).
- `Unit` (`unit.hpp:320-379`): `hitPoints` (`i16`) jest, brak `hpRegenFrom`. `UnitTask` = `NoTask | VanishTask |
  MemberOrderTask` (`unit.hpp:202-265`), warianty dopisywane na koniec. `isBusy()` = zablokowany `StayAction`.
- Śmierć zwierzęcia: `VanishTask` (`animal_steer.cpp:39-52` nadaje, `:146-175` `vanish`, `sweepUnits`),
  obsługa w `unit_walk.cpp:150-160`. `Pool::kill` dwuetapowy (`pool.hpp:18-26, 75`).
- `World` (`world.hpp`): publiczne `occupancy()`, `vertexOccupancy()`, `unitAt()`, `terrain()`, `passability()`,
  `units()`, `groups()` (`:106-129, 196`); `tick()` w `world.cpp:369-410`; `insertUnit`/`createUnit` `world.cpp:254-330`;
  haki walki puste: `checkForFight` (`group_order.cpp:584`), hak w `unit_walk.cpp:210`, `world.hpp:272, 384-390`.
- Grupa: `group.hpp:45-100` (`members`, `unitsPerRow`, `bornTick`, `order`); `groupMembersChanged`
  (`group_order.cpp:395-428`), `issueGroupWalk` (`:285`), `orderGroupFormation` powtarza rozkaz (`:216-243`),
  `updateGroups` (`:545-583`).
- `canStepDiagonal`: `walk_connect.hpp:25, 85`; `VertexOccupancy`: `occupancy.hpp:56`. W `sim` nie ma `PositionF`
  (pozycja `Fixed` z kroku) — C2a ją dodaje.
- `kWorldSaveVersion = 4` (`world_save.hpp:20`).

## Odłożone

## Następne sesje

1. **Walka, część 2:** wysłać od razu briefy C1a i C2a niżej (równolegle, osobne worktree, implementer opus), bez
   ponownego rozpoznania. Potem scalenie (C1a pierwszy; w C2a podmiana tymczasowego `isDeadOrDying`, konflikty
   w `combat_policy.*` i `tests/CMakeLists.txt`), C1b, C2b.

## Następne briefy

Zakresy linii z rozpoznania na `acc937a`; tam, gdzie oznaczone „ok.”, potwierdzić Grepem.

### C1a: HP, regeneracja, śmierć w `sim` (implementer opus, worktree `feat/combat-hp`)

```
Goal: ADR-0011 pkt 9 i stanowa część pkt 10: HP i regeneracja, kill z DieTask, zamknięcie zwłok po Count(Die),
  usunięcie z grupy. Prezentacja (StayAction anim/animate, animId w snapshocie, zdarzenia UnitDied/UnitRemoved/
  GroupDied w lastEvents()) to C1b, nie tu.
Read: docs/decisions/0011-combat.md:22-46, 98-108, 144-153; docs/design/combat.md:54-88 (tylko wiersze Unit/DieTask),
  311-342; docs/research/kam-remake/combat-tiebreaks.md (tylko część o nowym chorążym);
  src/sim/include/kr/sim/unit.hpp:20-75, 200-265, 311-379; src/data/include/kr/data/combat_rules.hpp:94-96;
  src/data/include/kr/data/unit_types.hpp:139-151; src/sim/include/kr/sim/world.hpp:205-221 i ok. 266-410
  (prywatne hooki, sweep); src/sim/src/world.cpp:254-330, 369-410; src/sim/src/animal_steer.cpp:39-52, 146-175;
  src/sim/src/unit_walk.cpp:140-215; src/sim/include/kr/sim/group.hpp:45-100;
  src/sim/src/group_order.cpp:216-243, 285-300, 395-428, 545-583; src/sim/include/kr/sim/world_save.hpp;
  w src/game miejsce wywołania makeUnitDefinitions (Grep).
Constraints:
  - UnitDefinitions dostaje data::CombatRules combat i std::vector<data::UnitCombatTraits> combatTraits (po id typu);
    game wczytuje assets_src/units/combat.json (readCombatRules) i unitCombatTraitsTable tam, gdzie składa definicje.
    Zerowe domyślne = brak regeneracji, zwłoki zamykane od razu.
  - Unit::hpRegenFrom (u32, w visit), insertUnit ustawia tickCount(). Publiczne World::hit(id, amount, hand)
    i World::kill(id, hand). isDeadOrDying(const Unit&) w unit.hpp = DieTask lub VanishTask.
  - DieTask {faza PendingExchange|Animating, startTick} dopisany na koniec UnitTask. Wymiana w toku → PendingExchange,
    właściwa śmierć po końcu kroku wymiany. W ticku startTick akcja i zadanie nic nie robią; zamknięcie, gdy
    tick − startTick == Count(Die, direction): zwolnienie kafla, slot w sweepie. Akcja śmierci: zablokowany
    StayAction. kill zwierzęcia może iść istniejącą ścieżką VanishTask.
  - Regeneracja jako krok 0 ticku przed resztą (pkt 2), pętla po slotach bez isDeadOrDying.
  - Grupa w ticku T: usunięcie z members, nowy chorąży według pkt 10 i researchu, przycięcie unitsPerRow,
    ponowny przydział, powtórzenie rozkazu według S21 (repeatAfterMemberDied w combat_policy; dziś grupa nigdy nie
    walczy), pusta grupa → nieżywa, slot w sweepie.
  - kWorldSaveVersion +1 z nowym odciskiem schematu; odczyt odrzuca złą fazę DieTask i HP poza [0, max].
  - Nie dotykać combat_detect.* (C2a). ≤ ~300 linii produkcyjnych, kontekst ≤ ~80k.
  - Testy tylko krytyczne: zapis–odczyt–hash w trakcie umierania i regeneracji = przebieg ciągły; determinizm
    (ten sam seed → ten sam hash ze śmiercią w grupie). Plus dowód działania: C47 (kafel zwolniony dokładnie po
    Count(Die)), C48 (śmierć chorążego → flaga u najbliższego).
Done when: build bez ostrzeżeń, clang-format, szybki zestaw raz po buildzie, commit na feat/combat-hp.
Return: format protokołu.
```

### C2a: wykrywanie wroga (implementer opus, worktree `feat/combat-detect`)

```
Goal: ADR-0011 pkt 4 (część wyboru) i pkt 16: findEnemy oraz reguły combat_policy, których potrzebuje wykrywanie.
  checkForEnemy, faza co 6 ticków, haki ruchu i wezwanie ofiary to C2b, nie tu.
Read: docs/decisions/0011-combat.md:52-63, 144-153; docs/design/combat.md:147-182, 463-496;
  src/sim/include/kr/sim/combat_policy.hpp, src/sim/src/combat_policy.cpp;
  src/data/include/kr/data/combat_rules.hpp:22-59; src/sim/include/kr/sim/unit.hpp:320-355 (Unit, isBusy,
  logicalTile); src/sim/include/kr/sim/world.hpp:106-129; src/sim/include/kr/sim/walk_connect.hpp:20-30, 80-90;
  src/sim/include/kr/sim/occupancy.hpp:1-90; src/sim/include/kr/sim/rng_domain.hpp.
Constraints:
  - Nowe pliki src/sim/include/kr/sim/combat_detect.hpp i src/sim/src/combat_detect.cpp; wolna funkcja
    findEnemy(const World&, EntityId<Unit> seeker, const data::CombatRules&, core::RandomStream&) →
    std::optional<EntityId<Unit>>. Reguły walki jawnym parametrem: world.hpp i unit.hpp należą do C1a.
  - Pozycja Fixed jednostki z kroku (PositionF, E4) w combat_detect.hpp.
  - Tymczasowy isDeadOrDying na VanishTask w combat_detect.cpp, z komentarzem, że C1a go zastępuje.
  - Reguły w combat_policy: canInterruptAction(unit, forced) (S4, S5, S18; dziś „locked” = isBusy()),
    rangedMaySearch (S9 z wyjątkiem dirNA), canFightDiagonal (S14, filtr przekątnej do next i do logicalTile celu),
    passingByRange = 0 (S11). Wybór losowy jest stałą (S8), nie parametrem.
  - Skan: prostokąt Round(r + 1) przycięty do mapy, Y potem X; kafel celu = next; zasięgi w kwadratach int64 według
    E4; sektor łucznika według E4; wojownicy przed cywilami, zawsze below(n), brak kandydatów = 0 losowań.
  - ≤ ~300 linii produkcyjnych, kontekst ≤ ~80k.
  - Testy: C10 (liczby sektora łucznika z combat.md:176-177), C11 (wojownik przed cywilem), C12 (liczba losowań),
    C15 (drzewo na przekątnej). Bez testu 10 000 seedów.
Done when: build bez ostrzeżeń, clang-format, szybki zestaw raz po buildzie, commit na feat/combat-detect.
Return: format protokołu.
```

## Stan

- gałąź: `main` = `acc937a` + ten raport; niewypchnięte. Stare worktree `feat/combat-hp`, `feat/combat-detect`
  (sesja 29, `8887e0b`, bez zmian) do usunięcia przy nowym starcie albo ponownego użycia.
