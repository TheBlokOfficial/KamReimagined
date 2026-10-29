# Standard2: połowa „per tick” (krok, blokada, pchnięcia, wymiana slotów)

Zakres: `src/sim/src/unit_interaction.cpp`, `unit_walk.cpp`, wywołania z `group_order.cpp`. Znacznik: **V** = zweryfikowane w kodzie,
**I** = wniosek, niesprawdzony w grze. Ścieżki względem `src/sim/src/`, `assets_src/units/movement.json` = `movement.json`.

## 0. Reguły obowiązujące w Standard2

- `groupRules()` (group_order.cpp:154-164) zeruje `alternative` i `flow` poza Alternative/Flow: w Standard2 `shieldLeader`,
  `swapStanding`, `laneOffPenalty`, `leaderFinish` = 0/false; `orderDoneEvery` = `group.orderDoneEvery` = **7** (movement.json:17). **V**
- Progi (movement.json:4-11, liczone w tickach `interactionCount`): `exchange` 0, `push` 1, `pushed` 10, `dodge` 5 co 8,
  `avoid` 10 co 50 (tylko zajęty/„busy” blokujący), `sideStep` 10 co 15, `waiting` 40. `stepTaken()` zeruje licznik przy każdym
  kroku (unit.hpp:168-172). **V**
- `getOutOfTheWay` wagi: free 40000, pushable 1000, jam 300·jam, random 0..1999 (movement.json:13). **V**

## 1. Co robi zablokowany chodzący w Standard2

Wejście: `updateWalk` (unit_walk.cpp:316) tylko na węźle (318); kafel zajęty lub wierzchołek diagonali zajęty -> `interact`
(unit_walk.cpp:364-373). Zajęcie jest natychmiastowe: `startStep` zwalnia kafel bieżący i rezerwuje docelowy w tym samym ticku
(unit_walk.cpp:384-398), jednostki aktualizowane sekwencyjnie wg slotu puli (unit_walk.cpp:192-199). Wiersze kolejno
(unit_interaction.cpp:277-290, 313-320), pierwszy `Wait` decyduje:

| Wiersz | Warunek | Efekt | Linie |
|---|---|---|---|
| 0a-0d | wierzchołek/rezerwacja/zwierzę | czeka bez liczenia | 325-375 |
| 1 checkPushing | status Pushing | czeka aż pchnięty zejdzie, potem count=0 | 380-391 |
| 2 tryPush | blokuje **bezczynny** (Stay, nie locked) i `highest>=1` | najpierw handel (niżej), inaczej `getOutOfTheWay` + status Pushing | 396-455 |
| 3 tryExchange | blokujący chodzi, naprzeciw (head-on) lub „Waiting”; `exchange`=0 | uzgodniona zamiana kafli | 461-489 |
| 4 checkPushed | walker jest Pushed | czeka i liczy; przy count 10 losuje nowy kafel obok | 494-513 |
| 5 tryDodge | count 5, 13, 21... | zamiana z chodzącym z boku (changeStepTo) | 519-552 |
| 6 tryAvoid | blokujący „busy”, count 10, 60, 110... | nowa trasa omijająca (kosztem) | 568-607 |
| 7 trySideStep | count 10, 25, 40... | losowy wolny kafel po bokach blokującego | 613-668 |
| 8 markWaiting | zawsze | Trying; count++; od 40 status Waiting | 726-740 |

Pierwszy zablokowany tick: count 0 < push 1, wiersze 3-7 nie decydują, `markWaiting` -> count 1. Od drugiego ticku `tryPush` działa
(**V**: 398). Nie ma „poddania się” w sensie rozkazu: jedyne przeplanowanie to `tryAvoid` (busy), `checkForObstacle` (teren, 670-695,
`NoRoute` kończy marsz) i `takeNewGoal` (unit_walk.cpp:150). Przed `interact`: `smoothDiagSideStep` i `checkForObstacle`
(unit_walk.cpp:338-349) — dotyczą terenu, nie jednostek.

### Handel `tradeTargetsWithStanding` (unit_interaction.cpp:181-202, wywołanie 410-414)

Warunki (**V**): walker nie Pushed, ma `MemberOrderTask`, ta sama grupa co blokujący; blokujący `groupOnSlot` (stoi na swoim
`orderTile`, `exact`, `pending==None`, rozkaz grupy WalkTo/AttackUnit, 129-137) i jest bezczynnym Stay (isPushable, 78-81);
żaden z dwóch nie jest `members.front()`. Brak sprawdzenia: czy blokujący leży na **celu** walkera, ile walkerowi zostało do slotu,
czy zamiana skraca drogę którejkolwiek ze stron. Skutek: `iter_swap(members)`, zamiana `orderTile`/`exact`, oba `pending=Walk`,
walker zwraca `Wait`.

Następny tick: `updateGroups` (group_order.cpp:905-909) -> `takeMemberOrder` (757-845). Blokujący (Stay) dostaje `walkUnitTo(slot walkera)`
(826-829) i rusza w tym samym ticku. Walker ma chód: `newTarget` = tył jego nowego slotu, trasa liczona na następnym węźle
(`takeNewGoal`, unit_walk.cpp:150-164; 837 pomija, gdy cel ten sam). **`takeNewGoal` nie zeruje count/status** (komentarz
unit_walk.cpp:148-149) — walker zachowuje count>=1 do następnego kroku. **V**

Pchnięty (bez handlu): `walkAside` (863-873) = jednokrokowy chód Pushed, `distance100=0`; po kroku `walkGoalReached` kończy chód (unit_walk.cpp:327),
jednostka stoi poza slotem, wraca dopiero przy korekcie `checkOrderDone` w ticku `age%7==0` (group_order.cpp:889, 1069-1073), maks.
`pushbackLimit` (n=9: ok. 26) korekt na rozkaz, potem zostaje gdzie stoi (1059). **V**

## 2. Hipotezy (a), (b), (e) wg pewności

| # | Hipoteza | Pewność | Mechanizm |
|---|---|---|---|
| H1 (a,b) | **Kaskada handlu bez czekania**: walker po handlu ma count>=1, więc przy następnym zablokowaniu handluje od razu (bez tick-wait); wymieniony stojący ma świeży chód (count 0) i po 1 ticku handluje z następnym stojącym. Przydział slotów (obliczony w `assignMembersToSlots` jako najbliższy) rozpada się w losową permutację; ostatni w łańcuchu idzie przez kolumnę do slotu odległego | wysoka (kod **V**, skutek w grze **I**) | unit_interaction.cpp:398, 410-414; unit_walk.cpp:148-164 |
| H2 (a) | **Handel nie patrzy na odległość/geometrię**: dowolny stojący na swoim slocie na drodze walkera zabiera mu cel; wymieniany dostaje cel walkera, który może być z tyłu/z boku (rząd tylny <-> przedni) -> kroki wstecz/w bok całych jednostek | wysoka (**I**) | unit_interaction.cpp:181-201 |
| H3 (a) | **Pchnięcie lidera lub pchnięcie przez lidera zostaje losowe**: wykluczenie lidera z handlu (191) wraca do `getOutOfTheWay` -> losowy wolny sąsiad (free 40000 >> pushable 1000; random 2000 rozstrzyga), bez preferencji kierunku trasy; powrót dopiero przy korekcie co 7 ticków (do 6 ticków postoju) | wysoka (**V** mechanizm) | 823-847, group_order.cpp:889 |
| H4 (e) | **Lider tylko pcha**: nie handluje (191), więc gdy dociera do slotu przez stojących członków, każdego pcha losowo (1 tick czekania, potem push), każdy pchnięty zużywa korektę z `pushbackCount`; członek blokowany przez stojącego lidera też pcha lidera (bez `shieldLeader`, bo off) -> lider spychany z slotu | wysoka (**V**) | 191-193, 441-454; wykluczenie `shieldLeader` tylko w Alternative (group_order.cpp:156) |
| H5 (e) | **Lider przegrywa o kafel**: sekwencyjna aktualizacja wg slotu puli i natychmiastowa rezerwacja: niższy slot puli bierze wolny kafel pierwszy, niezależnie od roli w grupie; lider z wyższym slotem puli traci remisy | średnia (**V** reguła, wpływ **I**) | unit_walk.cpp:190-199 |
| H6 (b) | **Kolumny**: za chodzącym/czekającym obieg dopiero przy count 10 (side step) lub 5 (dodge, tylko z chodzącym z boku zwróconym na walkera); do tego czas 1 ticku opóźnienia dla wyższego slotu za niższym; trasy z planRoute o koszcie `unit` 15 (obszar drugiego badacza) | średnia (**I**) | movement.json:8,10; unit_interaction.cpp:613-668 |
| H7 (c) | **Rozdzielenie przy przeszkodzie**: każdy członek ma własną trasę i własny los `random.below` w `sideStep` (659) i `getOutOfTheWay`; `checkForObstacle` dla terenu przeplanowuje po jednym (685-694); brak wspólnego koryta (lanes off) | średnia (**I**) | unit_interaction.cpp:659; unit_walk.cpp:341-348 |

Cykl niewystępujący (**V**): walker po handlu nie jest „stojącym na slocie”, więc para nie wymieni się z powrotem (komentarz 178-180).
Walker Pushed nie handluje (184). Handel bez `kDoExchange`; jeśli walker ma `kDoExchange`, `takeMemberOrder` zostawia `pending`
(810, 813-816) do końca zamiany.

## 3. Lockstep (d)

| Źródło | Lokalizacja | Pewność |
|---|---|---|
| Wszyscy członkowie biorą rozkaz w jednej pętli `takeMemberOrder` i ruszają w tym samym ticku; `departTick` = 0 (rowDepart tylko Alternative) | group_order.cpp:905-909, 723 | **V** |
| Czas kroku całkowity, jednakowy dla typu, bez jittera/przesunięcia fazy: `ticks.straight/diagonal` | unit_walk.cpp:352-353 | **V** |
| Decyzje tylko na węźle w tym samym ticku; `animStep` rośnie razem | unit_walk.cpp:318, 275-280 | **V** |
| Korekty (`age%7`) dla całej grupy w jednym ticku -> pchnięci wracają jednocześnie; 7 vs krok (rezonans opisany w code-map §4, exp-turn.md) | group_order.cpp:889 | **V** (cykl), rezonans **I** |
| Rozsynchronizowanie tylko przez blokady (całkowite ticki) i 1 tick przesunięcia wg slotu puli | unit_walk.cpp:190-199 | **V** |
| Losowy kierunek `getOutOfTheWay` ma wspólny wpływ „jam” (300·jam vs random 2000): przy jednakowym zatłoczeniu wszyscy wybierają ten sam najmniej zajęty kafel | 840-842 | **I** (skala `jamAt` niesprawdzona) |

## 4. Co zaleca się zbadać dalej (bez edycji tu)

1. Zmierzyć w teście: liczba handli na rozkaz i średnia odległość `orderTile` przed/po (H1, H2).
2. Sprawdzić, czy ograniczenie handlu do przypadku „blokujący leży na celu walkera lub jest bliżej celu niż walker” usuwa wstecz-kroki (zmiana wymaga zgody, D3).
3. Wspólny offset startu (`departTick`) lub rozrzut kroków to odstępstwo widoczne dla gracza (deviations.md).
