# C7b: mapa kodu (ADR-0011 pkt 12, atak łuczników na jednostkę, odstępstwo #17)

Stan: `main` po sesji 46, zapis v14 (`world_save.hpp:20`). Melee `AttackUnit` jest gotowe (C7a); łucznicy są dziś
odrzucani bramką w `orderGroupAttackUnit`. ADR pkt 12 (`0011-combat.md:118-120`): dowódca w zasięgu 10,99 ->
stanowisko = kafel dowódcy; dalej -> trasa do `next` celu z `distance100 = 1099`, stanowisko = ostatni węzeł; członkowie
dostają miejsca wokół stanowiska przez przydział jak `orderGroupWalk`; brak trasy -> rozkaz `None` + zdarzenie #17.
Odstępstwo #17: `deviations.md:24`, status Przyjęte (sesja 28); dźwięk odmowy w `game` poza zakresem (patrz Przypisy).

## Miejsca zmian

- `sim/src/group_order.cpp:245-261` — `World::orderGroupAttackUnit` — komenda ataku — usunąć `isRangedGroup(...)` z bramki
  (l. 249) wraz z komentarzem l. 248; reszta (offenders, `pruneGrace`, `pushbackCount`) bez zmian
- `sim/src/group_order.cpp:264-284` — `World::issueGroupAttack` — wspólny tor komendy, ponowienia i śledzenia — gałąź dla
  `isRangedGroup`: zamiast `victim->next` liczyć stanowisko (nowa funkcja niżej), `issueGroupWalk(group, station, ...)`,
  potem jak dziś `order = AttackUnit`, `targetUnit/Group`, `attackingUnit`, `exact = false`; brak trasy -> `order = None`,
  `targetUnit/Group = {}`, zdarzenie, wyjście przed `issueGroupWalk`. Funkcja jest `void`, więc zwraca `bool` albo
  gałąź jest w osobnej funkcji, by `orderGroupAttackUnit` mogła zwrócić `false`/`true` świadomie
- `sim/src/group_ranged.cpp` (NOWY, +1 linia w `sim/CMakeLists.txt:12`) — `World::rangedAttackStation` — stanowisko:
  `std::optional<TilePos>` — dowódca `withinRangedRange(*this, *leader, target->logicalTile())` ->
  `leader->next`; inaczej `planRoute(*leader, leader->next, {.target = target->next, .distance100 = 1099})`, ostatni
  węzeł = `leader->next` przesunięty o kroki (`neighbour`, jak `group_order.cpp:442-443`); pusty `codes` = już w zasięgu.
  `nullopt` = brak trasy
- `sim/include/kr/sim/world.hpp:~369-374` — deklaracje prywatne — dodać deklarację `rangedAttackStation`; l. 213-216 —
  komentarz `orderGroupAttackUnit` ("until C7b") poprawić
- `sim/include/kr/sim/world_event.hpp:52-58` — `RangedAim`, `WorldEvent` — dopisać `RangedAttackNoRoute{EntityId<Group>
  group; std::uint8_t owner}` (jak `GroupDied`, l. 37-42, z `operator==`) na końcu wariantu; `m_events` nie jest
  zapisywany ani haszowany (`world.hpp:546`)
- `sim/src/group_order.cpp:697-745` — `World::followTarget` (część pierwsza, cel żyje) — dla grupy łuczników warunek
  `target->next != group.orderTile` (l. 705) nie działa (`orderTile` = stanowisko, nie kafel celu): gałąź ranged — ponowienie
  `issueGroupAttack`, gdy cel wyszedł z zasięgu stanowiska (`orderTile`), bez `followTicker`; członkowie bezczynni na
  swoje miejsca jak w l. 733-744
- `sim/src/group_order.cpp:680-695` — `orderRepeat`, `case AttackUnit` — bez zmiany kodu: woła `issueGroupAttack`, które
  przy łucznikach liczy stanowisko od nowa; wywołują je `checkForFight` (`group_combat.cpp:133,186`) i `unit_death.cpp`
- `tests/sim/group_order_test.cpp` — `orderGroupAttackUnit` — test łuczników: stanowisko w zasięgu, trasa, brak trasy
  (zdarzenie + `order == None`), przydział członków wokół stanowiska; hash determinizmu

## Przydział Hungarian: nic nowego do pisania

`assignMembersToSlots` (`formation_assignment.cpp:172`, wywołanie `group_order.cpp:403-404`) działa dla każdego
`issueGroupWalk`, więc `issueGroupWalk(group, stanowisko, ...)` już robi przydział Hungarian wokół `orderTile`
(`exactAssignmentMax`, powyżej zachłanny). Wycinek tylko podaje stanowisko jako `orderTile`.

## Przypisy

- Niezmienniki: `targetUnit/targetGroup` tylko przy `AttackUnit` (`group.hpp:219-220`) — przy braku trasy wyzerować oba;
  `issueGroupWalk` zeruje je w l. 341-342, więc przypisać po wywołaniu (jak dziś l. 271-274); `planRoute` odrzuca trasę
  dłuższą niż `kMaxRouteLength` (`unit_walk.cpp:115`) — to też "brak trasy".
- Zapis: przy projekcie "stanowisko w `orderTile`, śledzenie przez zasięg od `orderTile`" układ `Group` się nie zmienia,
  v16 niepotrzebne. v16 byłoby potrzebne tylko, gdyby dodać pole (np. kafel celu z chwili rozkazu dla `followTicker`);
  decyzja do orkiestratora, rekomendacja: bez pola. Jeśli jednak pole: `group.hpp:216-222` (`visit`), `world.cpp`
  (konstrukcja `Group`, ~290-312), `world_save.hpp:20`, `tests/sim/world_save_test.cpp` (wiersz `kSaveVersions`).
- Ryzyko (zachowanie): po dojściu na stanowisko członkowie nie dostają `PendingOrder::Fight` na cel rozkazu; strzelają do
  tego, kogo znajdzie `checkForEnemy` (stojący, faza 6, `faceDir`) — wniosek z kodu, nie zweryfikowany grą. Gdyby rozkaz
  miał wymusić cel, trzeba `PendingOrder::Fight` po dojściu (`takeMemberOrder`, `group_order.cpp:569-590`) — poza C7b.
- Ryzyko: `fighting()` dla łuczników = `allMembersInFight` (`group_order.cpp:652-655`) — `followTarget` jest pomijany do
  końca walki całej grupy; stanowisko nie odświeża się w trakcie.
- Ryzyko: ponowienie z `checkForFight` (l. 186, `forced = true`) przy braku trasy zakończy rozkaz zdarzeniem — zdarzenie
  wtedy idzie też z ponowienia, nie tylko z komendy; do rozstrzygnięcia (zalecenie: tak, rozkaz i tak ginie).
- Dźwięk odmowy (`sfxCantPlace`) w `game`: `game` nie odczytuje dziś żadnych zdarzeń `WorldEvent` (brak trafień w
  `src/` poza `sim`); część `game` zostaje do wycinka z konsumentem zdarzeń, nie do C7b.
- `Halt` (`group_order.cpp:203-214`) i `orderGroupFormation` (l. 216) już obsługują `AttackUnit`; bez zmian.

## Podział na wycinki (≤ ~120 linii produkcyjnych)

1. **C7b-1 (~75)**: `rangedAttackStation` (nowy `group_ranged.cpp`, ~35) + gałąź w `issueGroupAttack` i zmiana
   sygnatury (~20) + usunięcie bramki (~3) + `RangedAttackNoRoute` (~10) + komentarz `world.hpp`. Test: stanowisko,
   brak trasy, przydział.
2. **C7b-2 (~50)**: gałąź ranged w `followTarget` (zasięg od `orderTile`, ~30) + obsługa braku trasy w ponowieniu (~10)
   + test ponowienia po ruchu celu.

Razem ~125 linii (roadmapa mówi ~160).

## Pliki wspólne z C8b (przydzielać jednemu wycinkowi naraz)

- `sim/src/group_order.cpp` — C8b dopisze `orderGroupAttackHouse`, `apply`, `case` w `orderRepeat`, gałąź w
  `checkOrderDone`/`updateGroups`; C7b-1 i C7b-2 edytują `issueGroupAttack`, `orderGroupAttackUnit`, `followTarget`.
- `sim/include/kr/sim/world.hpp` — oba dopisują deklaracje (C7b: l. ~213-216, ~369-374).
- `sim/include/kr/sim/world_event.hpp` — C7b `RangedAttackNoRoute`; C8b prawdopodobnie zdarzenia domu (E16).
- `command*` (`command.hpp`, `command_codec.cpp`, `world.cpp` `kIsGroupOrder`) — **C7b nie dotyka** (komenda jest od C7a).
- `group.hpp`, `world_save.hpp`, `world_save_test.cpp` — C8b (v15); C7b tylko gdy dodać pole (v16, zalecane: nie).

Niedotykające plików wspólnych: `group_ranged.cpp` (ciało `rangedAttackStation`), `sim/CMakeLists.txt`, testy w
`tests/sim/group_order_test.cpp` (osobne przypadki; ten plik testów C8b też rozszerza, łatwy konflikt w tym samym pliku).
