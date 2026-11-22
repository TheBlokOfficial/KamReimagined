# C7a: mapa kodu (ADR-0011 pkt 12, notatka combat.md E13)

Stan: `main` @ 18c99b8, zapis v12 (`world_save.hpp:20`). Dziś `GroupOrder { None, WalkTo }` (`group.hpp:19`), brak
`targetUnit`, `targetGroup`, `followTicker`, `orderFacing`, `orderTileSet`. Nazwy komendy: ADR pkt 15 mówi
`OrderGroupAttackUnit`.

## Miejsca zmian

- `sim/include/kr/sim/command.hpp:57-60` — `Command` (variant) — alternatywy tylko dopisywane — dodać
  `OrderGroupAttackUnit{EntityId<Group> group; EntityId<Unit> target;}` na końcu (indeks 6); forward `struct Unit;`
- `sim/src/command_codec.cpp:27-62` — `visitCommand` — kodowanie pól — nowa gałąź `if constexpr`; bez niej `static_assert`
  (l. 60) zatrzyma build; `EntityId<Unit>::visit` jak w `Group`
- `sim/src/command_codec.cpp:24` — `kMinEncodedCommandBytes = 10` — dolna granica rozmiaru — nowa komenda (2 id = 16 B +
  2) jest większa, bez zmiany; `Halt` nadal najmniejszy
- `sim/src/world.cpp:22-25` — `kIsGroupOrder` — wybór `apply(hand, c)` w `visit` (l. 415-423) — dopisać nowy typ, inaczej
  trafi do `apply(c, dirty)` i nie skompiluje się
- `sim/include/kr/sim/world.hpp:300-302` — deklaracje `apply(hand, ...)` — dodać `apply(hand, OrderGroupAttackUnit)`;
  `world.hpp:~208` — dodać `bool orderGroupAttackUnit(group, target, source)`; pola prywatne przy l. 316-370
- `sim/src/group_order.cpp:259-282` — `mayOrderGroup`, `apply(...)` — bramka (żywa grupa, właściciel, `acceptsGroupOrder`) —
  nowe `apply` wołające `orderGroupAttackUnit`
- `sim/src/group_order.cpp:166-182` — `orderGroupWalk` — wzorzec walidacji i `GroupOrderKind` ze źródła — nowa
  `orderGroupAttackUnit`: cel żywy, nieumierający (`isDeadOrDying`), `isEnemy(world, owner, target.owner)`; `offenders.clear()`
  + `pruneGrace = false` + `pushbackCount = 0` tylko w komendzie (nie w ponowieniu)
- `sim/src/group_order.cpp:284-320` — `issueGroupWalk` — przydział slotów i `orderMember` — melee: wołać z
  `target.next`, kierunek `orderFacing ? direction : direction dowódcy`; funkcja ustawia `order = WalkTo` (l. 306) i może
  wyjść wcześnie (l. 303 `positioned`), więc po niej nadpisać `order = AttackUnit`, `orderTile`, `targetUnit` i dla
  członków `attackingUnit`; wcześniejszy `return` przy `positioned` nie może pominąć tych pól
- `sim/src/group_order.cpp:479-506` — `orderMember` — buduje `MemberOrderTask` (`attackingUnit = {}`, l. 505) — dla ataku
  ustawić `attackingUnit = target`; `exact = false` jak w `group_combat.cpp:179-180`
- `sim/src/group_order.cpp:203-213` — `orderGroupHalt` — Halt — gałąź: `order ∈ {AttackUnit, ...}` (dziś tylko `WalkTo`,
  l. 210) → marsz na `leader->next`; sprawdzić `orderTile` po ataku, gdy `orderTileSet` nie istnieje
- `sim/src/group_order.cpp:610-619` — `orderRepeat` — `switch (group.order)` bez `default` — dodać `case AttackUnit`: ponowny
  atak, gdy cel żyje (bez `offenders.clear()`), inaczej postój; `-Wswitch` jest błędem, więc build wskaże to miejsce
- `sim/src/group_order.cpp:559-606` — `updateGroups` — faza 4a — co tick czyszczenie `targetUnit` (martwy,
  umierający), zmiana na członka `targetGroup` najbliższego dowódcy (kwadrat odległości), brak → `None` bez obrotu; co
  `orderDoneEvery` (l. 590) wywołanie `checkOrderDone` jest pomijane przy `fighting()` (l. 586-590)
- `sim/src/group_order.cpp:621-683` — `checkOrderDone` — `if (group.order != WalkTo) return;` (l. 622) — dla
  `AttackUnit` osobna `followTarget`: `++followTicker` gdy `target.next ≠ orderTile`, ponowienie gdy
  `followTicker mod max(roundHalfEven(octile) div 4, 1) == 0`; `octile = max + 0,41·min` w `Fixed`; bezczynni członkowie
  na swoje miejsca. Tu `order = None` kończy rozkaz
- `sim/include/kr/sim/group.hpp:19,66-102,127-128` — `GroupOrder`, pola, `visit` — dopisać `AttackUnit` (wartość 2),
  poluzować `ar.check(order <= ...)`; pola: `targetUnit`, `targetGroup`, `followTicker`, `orderFacing` (dopisane na końcu
  `visit`, po `pruneGrace`, l. 200) ze sprawdzeniem sensu przy odczycie
- `sim/src/world.cpp:290-312` — konstrukcja `Group` (wszystkie pola jawnie) — dopisać nowe pola, inaczej
  `-Wmissing-field-initializers`; `world.cpp:~147` walidacja grupy przy odczycie (kafel rozkazu) — dodać: `targetUnit`/
  `targetGroup` mogą być martwe (jak `offenders`), ale niepuste id musi mieć poprawny slot
- `sim/include/kr/sim/world_save.hpp:20` + `tests/sim/world_save_test.cpp:168-182` — wersja i tabela odcisków — bump +
  nowy wiersz `kSaveVersions` (odcisk z komunikatu testu)
- `sim/src/unit_death.cpp:161-165` — śmierć członka — `orderRepeat(*group, false)` — po dodaniu `case AttackUnit` grupa
  w ataku też powtórzy rozkaz po stracie członka; dowódca zmienia się (chorąży), więc `octile` liczy od nowego

## Przegląd miejsc wywołań po `GroupOrder` i komendach

- `switch` po `GroupOrder`: tylko `orderRepeat` (`group_order.cpp:611`).
- Porównania `== / != WalkTo` (przegląd, co ma się dziać dla `AttackUnit`): `flow_phase.cpp:660,681`,
  `group_lanes.cpp:96`, `unit_interaction.cpp:132`, `group_order.cpp:210,622,688`. Wszystkie dziś przepuszczają
  `AttackUnit` jak `None` (nie `WalkTo`): dla `unit_interaction.cpp:132` (wyjątek przy wymianie dla stojącego
  członka) i Flow to świadoma decyzja do zapisu w kodzie. `GroupOrder::None` jeszcze w `group_order.cpp:221,233,612`.
- `visit` po komendach: `world.cpp:415` (`kIsGroupOrder`), `command_codec.cpp:78,100` (`std::visit`) i
  `emplaceAlternative` (l. 64-67, generowane z `variant_size_v`). Brak innych odwiedzających w `src/`; `game/group_march.cpp`
  tylko buduje komendy; testy: `tests/sim/command_codec_test.cpp`, `group_order_test.cpp`.
- `acceptsGroupOrder` (`group_order_gate.cpp:5`) — bez zmian dla melee; `groupInFight` blokuje gracza w walce.

## Podział na wycinki (≤ ~150 linii produkcyjnych)

1. **C7a-1 (~110)**: komenda + kodek + `kIsGroupOrder` + `apply` + `GroupOrder::AttackUnit` i pola grupy + `visit` +
   bump zapisu + `orderGroupAttackUnit` (melee, `clearOffenders`) + `case` w `orderRepeat` + `Halt`. Testy: round trip
   kodeka, zapis/odczyt/hash, atak idzie na `target.next`, Halt w ataku.
2. **C7a-2 (~110)**: faza 4a (czyszczenie celu, łańcuch `targetGroup`, `None` bez obrotu) + `followTarget` w
   `checkOrderDone` (octile, `followTicker`, C58, C59, C60). Bez zmiany układu zapisu.

## Zmiana układu zapisu i wspólne pliki z C6

- Zmiana układu tak (`Group` +4 pola, `GroupOrder` +1 wartość): `kWorldSaveVersion` +1 i wiersz w
  `world_save_test.cpp`. Brief mówi v14; dziś v12, więc zakłada, że C6 zajmie v13 (patrz Attention).
- C6 dotyka: `combat_fight.cpp`, `projectile.cpp`, `combat_detect.cpp`, `unit.hpp` (`FightAction`, l. ~274-330
  to `MemberOrderTask`), `unit_walk.cpp` (l. 272 `fightEnemy`). C7a-1/2 nie musi ich ruszać (melee idzie przez
  `PendingOrder::Walk` + `attackingUnit`, `takeMemberOrder` l. 513-556). Wspólne w praktyce: `world.hpp`,
  `world_save_test.cpp`, `world_save.hpp` (wersja).

## Ryzyka

- `takeMemberOrder` (l. 518) zeruje zadanie, gdy `attackingUnit` nie żyje: członek stoi, grupa musi sama zmienić cel.
- `checkForFight` (`group_combat.cpp:131`) przy ostatnim napastniku woła `orderRepeat(group, true)`; ponowienie ataku
  tam nie może czyścić `offenders`.
- Łucznicy (ranged) w C7a: `isRangedGroup` → komenda ma odrzucać lub zostawić do C7b; wybrać jawnie.
- Chorąży/dowódca po śmierci: `members.front()` używane do `octile` i `leader->next`.
