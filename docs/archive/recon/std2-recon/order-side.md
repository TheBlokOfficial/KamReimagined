# Standard2: strona rozkazu (przydział slotów, cele, trasy)

Stan: `main` @ 7ec5db0. Ścieżki `src/sim/src/` skrócone. **V** = sprawdzone w kodzie, **W** = wniosek, nie sprawdzony w grze.
Numeracja linii w `movement-recon/code-map.md` jest nieaktualna (group_order.cpp urosło); poniżej numery z `main`.

## 1. Rozkaz marszu w Standard2 krok po kroku

Standard2 = Standard + jedna zmiana: `tradeTargetsWithStanding` (unit_interaction.cpp:410-414). `groupRules()` wypełnia
`alternative`/`flow` tylko w trybach Alternative/Flow (group_order.cpp:154-164), więc w Standard2 wszystkie flagi
Alternative są `false` (movement_rules.hpp:98-111): brak `lanes`, `inexactTargets`, `rowDepart`, `leaderFinish`,
`shieldLeader`. `orderDoneEvery` = 7 (movement.json:17). **V**

| Krok | Gdzie | Co |
|---|---|---|
| wejście | group_order.cpp:166-182, 473-478 | `OrderGroupWalk` -> `issueGroupWalk`. Bez kierunku (zwykłe kliknięcie, `direction=nullopt`) formacja zostaje w dotychczasowym `group.direction` (:515); obrót tylko przy przeciągnięciu (group_march.cpp:80-84). |
| wczesne wyjście | :530-538 | Jeśli każdy członek stoi bezczynnie na swoim slocie i patrzy w `group.direction`: nic. |
| przydział | :555-592, formation_assignment.cpp:172-197 | Pozycje = `logicalTile()`, sloty = `orderTile + groupOffset(...)` (placement.cpp:82-96). **Lider (indeks 0) jest poza macierzą**: zawsze slot 0 (środek frontu), niezależnie od położenia (:182). Reszta: koszt = kwadrat odległości oktylnej (:60-65); <=25 członków (exactAssignmentMax) Hungarian, preferencja tożsamości; powyżej greedy. `group.members` jest przestawiane wg wyniku (:585-590): indeks w `members` = slot. |
| cel członka | :717-750 | `slot` dla każdego; `exact` = slot na mapie, przechodni i w tym samym WalkConnect co `unit->next` (:726-729). Inaczej `target = slot`, `exact=false` (rezerwacji w Standard2 brak: :574 wymaga `inexactTargets`). `departTick=0` -> **wszyscy startują w tym samym ticku**. |
| start | :757-845, 848-911 | `updateGroups` przed `updateUnits`; `takeMemberOrder` dla każdego członka w kolejności `members`. Bezczynny: `walkUnitTo(slot)` (:826-830), trasa liczona z `unit.next`. Idący: `walk->newTarget`, trasa liczona od następnego węzła (`takeNewGoal`, unit_walk.cpp:150-164) - bez cofania. Nieeksaktny cel: `closestTile` (spirala 256, unit_walk.cpp:166-182) w chwili przejęcia rozkazu. |
| trasa | unit_walk.cpp:119-146, pathfinder.cpp:117-219 | **Własny A\* każdego członka** do własnego slotu. Trasy lidera nikt nie używa (Standard2 nie ma `laneRoute`/`flowRoute`; `laneMaskFor` zwraca `nullptr`: group_lanes.cpp:96). |
| kontrola | :1034-1096 co 7 ticków (`age % every`) | Bezczynny i niedoszły -> `orderMember(..., correction=true)` (:1073), do `pushbackLimit` (~2,5*n^1,07, movement.json:19-20) łącznie na rozkaz; `orderMember` ustawia ponownie `pending=Walk` -> replan od następnego węzła. Wszyscy gotowi -> `OrderNone`. |

Wyzwalacze przeliczenia trasy członka: (1) nowy rozkaz/korekta (`takeMemberOrder` -> `newTarget`), (2) **zamiana celów** w Standard2
(:757 + unit_interaction.cpp:181-202), (3) przeszkoda na trasie (`checkForObstacle` -> `planRoute`, unit_interaction.cpp:670-695),
(4) wiersz "avoid": zajęty kafel i `kDestBlocked` -> `planRoute(..., avoidLocked=true)` (:570-606), (5) `orderRepeat` po śmierci
członka (unit_death.cpp:163) i po walce (group_combat.cpp:133,186) -> cały `issueGroupWalk` od nowa, **z ponownym przydziałem slotów**.

Zamiana celów (Standard2): chodzący członek tej samej grupy, zablokowany przez **stojącego na swoim slocie** (`groupOnSlot`,
:129-137), zamienia się z nim miejscem w `members` oraz `orderTile`/`exact` (:195-198), obaj dostają `pending=Walk`; chodzący czeka
(`Wait`), stojący rusza w następnym ticku **z trasą własną** do dawnego celu chodzącego. Lider nigdy nie uczestniczy (:191). **V**

## 2. Dlaczego (d): ten sam kierunek u wszystkich

| # | Hipoteza | Pewność | Dowód |
|---|---|---|---|
| H-d1 | **Kształt trasy "prosto po dominującej osi, ukosy na końcu"**: A\* idzie od celu do startu, przy równym `f` bierze węzeł o mniejszym `h` (bliższy startowi), a skok po przekątnej zmniejsza `h` o 14 przy `g`+14 (`straight=10`, `diagonal=14`: movement.json:3), więc przekątne wybierane są przy celu, proste przy starcie (pathfinder.cpp:78-88, komentarz 114-116). Pierwszy krok każdego członka = prosty krok po osi, na której `|dx|>|dy|` (lub `|dy|>|dx|`); gdy `|dx|==|dy|` - pierwsza przekątna. Na dystansie przesunięcie slotu względem członka ~ przesunięcie grupy (blok to translacja), więc **wszyscy mają tę samą oś i znak -> ten sam pierwszy krok**; różnią się dopiero w pasie `\|\|dx\|-\|dy\|\| <= szerokość formacji`. | wysoka (kod + rozumowanie; nie uruchomiono) | pathfinder.cpp:78-88,187-203 |
| H-d2 | **Wszyscy startują w tym samym ticku** (`departTick=0`, :723; jeden przebieg `updateGroups`), a ruch jednostek idzie po slocie w puli (unit_walk.cpp:190-199), nie wg odległości do celu. Brak jakiegokolwiek rozłożenia w czasie (rowDepart tylko Alternative). | wysoka (V) | group_order.cpp:723,905-909 |
| H-d3 | **Brak losowości i brak osobistego przesunięcia** w wyborze trasy: A\* jest deterministyczny, remisy rozstrzyga `seq`/kolejność sąsiadów (kNeighbourOrder, pathfinder.cpp:20-22, :196-200 "remis zostawia pierwszego rodzica"). Dwóch członków w tej samej odległości po osi ma identyczny kształt trasy przesunięty o wektor. | wysoka (V) | pathfinder.cpp:78-88 |
| H-d4 | Identyczne wektory slot-pozycja przy translacji: przydział z preferencją tożsamości (formation_assignment.cpp:156-168) zachowuje strukturę bloku, nikt nie "szuka własnej drogi". | średnia (W) | :156-168 |

Przykład: blok 5x4 zwrócony N, kliknięcie 20 pól na wschód i 2 na południe: dla każdego członka `dx~20, dy~2`, wszyscy robią najpierw ~18 kroków E, na końcu 2 skosy SE; nikt nie skręca w innym ticku ani w inną stronę.
Dla marszu pod 45 stopni (`|dx|~|dy|`) pierwsze kroki to mieszanina E/S/SE zależnie od +-1 różnic, czyli widoczny "szum" zamiast jednolitości.

## 3. (b) sznury, (c) rozłam przy przeszkodzie, (a) kroki wstecz/bokiem

| # | Zjawisko | Mechanizm po stronie rozkazu | Pewność |
|---|---|---|---|
| H-c1 | rozłam wokół góry | każdy członek ma **własny A\*** ze swojej pozycji do własnego slotu; przy przeszkodzie symetrycznej strona obejścia zależy od pozycji członka i remisu (pathfinder.cpp:197-200), lider nie daje trasy wspólnej. Szeroki blok (do ±perRow/2 pól) obejmuje oś symetrii -> część idzie lewą, część prawą stroną. | wysoka (V mechanizm, W skutek) |
| H-c2 | część grupy zatrzymuje się przed górą | slot w przeszkodzie lub poza obszarem WalkConnect -> `exact=false` (:726-729); w Standard2 bez rezerwacji, `closestTile` (spirala po slocie, unit_walk.cpp:166-182) wybiera **najbliższy wolny kafel w obszarze członka**, często brzeg tej samej strony góry; `isOrderDone` uznaje nieeksaktnego za skończonego (:72-76), więc ogon "dochodzi" przed przeszkodą. | wysoka (V) |
| H-c3 | trasy niezsynchronizowane po przeliczeniu | kara `unit=15` za stojącą cudzą jednostkę (pathfinder.cpp:58-74) i `locked=200` (avoid) zmieniają stronę obejścia dla niektórych; idący (WalkAction) mają karę 0, więc A\* widzi własnych członków jako przezroczystych. | średnia (V kod, W skutek) |
| H-b1 | sznury w wąskich przejściach | idący = kara 0 (pathfinder.cpp:69-72): wszyscy A\* wybierają ten sam wąski korytarz mimo dużej szerokości formacji; slot poza przejściem -> inexact -> zbieg na brzeg (H-c2). Nic nie utrzymuje szerokości. | średnia (W) |
| H-b2 | sznury po obrocie formacji | przeciągnięcie kierunku obraca sloty o 90-180 stopni (`groupOffset`), przydział (kwadrat odległości) krzyżuje ścieżki; rząd poprzeczny do marszu staje się kolumną wzdłuż marszu. | średnia (W) |
| H-a1 | cofnięcie/krok w bok już zadowolonego członka | **Standard2: zamiana celów** (unit_interaction.cpp:195-200) każe stojącemu na slocie członkowi ruszyć ponownie, w stronę dawnego celu chodzącego, czyli przez środek grupy; trasa startuje "od zera" (własny A\*), pierwszy krok = prosty po osi dominującej do **nowego** celu, nie w stronę dotychczasowego ruchu. Chodzący dostaje cel = kafel zajęty przez stojącego i czeka. | wysoka dla "kroków w bok / ruszania na nowo" (V mechanizm) |
| H-a2 | korekty co 7 ticków | `checkOrderDone` odsyła bezczynnych, niedoszłych (odepchnięci przez `walkAside`) na slot, do ~2,5*n razy na rozkaz (:1069-1076) - widać jako krok wstecz po odepchnięciu. | wysoka (V) |
| H-a3 | zmiana przydziału w marszu | `orderRepeat` (śmierć członka, koniec walki) = pełny `issueGroupWalk` + nowy `assignGroupSlots` z aktualnych pozycji; `members` przetasowane, wszyscy dostają nowy cel jednocześnie. | średnia (V mechanizm, rzadkie) |
| H-a4 | przy krótkim marszu formacja nie obraca się | bez kierunku `group.direction` stałe; nieznaczne przesunięcia dają przetasowanie nearest-slot (kwadrat oktylny), zwłaszcza dla `>25` członków (greedy, :192). | niska-średnia (W) |
| H-e | lider zostaje w tyle i przepycha się | lider ma zawsze slot 0 (środek frontu), poza macierzą przydziału (formation_assignment.cpp:182-189); członkowie z przodu bloku zajmują sąsiednie sloty frontu, a lider z tyłu ma najdłuższą drogę przez grupę; nie bierze udziału w zamianie (unit_interaction.cpp:191), więc **przepycha** stojących (zwykły push). | wysoka (V) |

## 4. Pomysł użytkownika a kod

Standard2 nie ma niczego, co trzyma członka na pasie przesuniętym od trasy lidera. Najbliższe istniejące elementy (poza zakresem,
tylko wskaźniki): `planGroupLanes`/`laneMaskFor` (group_lanes.cpp:75,94-108) - maska pasa wokół trasy lidera + kara `laneOffPenalty` w
A\* (pathfinder.cpp:183-186), włączana `alternative.lanes` (Alternative); `planFlowRoute` (group_order.cpp:594) - trasa lidera w Flow.
Oba wymagają trasy lidera policzonej raz na rozkaz (`group.laneRoute`); w Standard2 `unit_walk.cpp:136` przekazuje `lane=nullptr`.

## Nie zweryfikowane

- Kształt tras (H-d1) wywiedziony z kodu A\* i komentarzy, bez uruchomienia gry/testu; test w `tests/sim/pathfinder_test.cpp` nie czytany.
- Skutki widoczne (b), (c) są wnioskami z mechanizmów; wymagają obserwacji w grze.
- Strona kroków per tick (push, swap, `walkAside`) zostawiona drugiemu badaczowi.
