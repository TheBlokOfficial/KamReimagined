# C8a: mapa kodu (`AbandonWalkAction`, `RouteGoal` „dom")

Stan: `main` @ fd8c2b5, zapis v10. Źródła: ADR-0011 pkt 13, ADR-0009 pkt 2, [combat.md](../../../design/combat.md) E14 (l. 389-390).
Format: `path:start-end — symbol — rola — co się zmienia`. Ścieżki względem `src/sim/`.

## A. `RouteGoal` „dom" (wycinek C8a-1)

- include/kr/sim/pathfinder.hpp:23-26 — `RouteGoal` — cel trasy `{target, distance100}` — nowy wariant „dom": komórki stopy (np. `span<const TilePos>`, puste = cel punktowy) i promień
- include/kr/sim/pathfinder.hpp:37-52 — `routeGoalReached`, `walkGoalReached` — testy celu A* i końca marszu — wariant „dom": najbliższa komórka, euklides w kwadratach całkowitych `(dx²+dy²)·10⁴ ≤ distance100²` (E14 l. 390; zaokrąglenie jak w `walkGoalReached` tylko jeśli wymagane)
- src/pathfinder.cpp:118-123 — wczesne wyjścia `findRoute` — walidacja i „już na celu" — dopuścić pusty/cel domu
- src/pathfinder.cpp:133-146 — zasiew `findRoute` — pętla po kwadracie `target ± radius`, push każdego kafla celu — dla domu: suma kwadratów wokół komórek, deduplikacja przez `m_stamp == m_generation`, klucz zasiewu `estimate` do najbliższej komórki
- src/pathfinder.cpp:162-166 — kara wejścia — „cel bez kar" `tile == target` — dla domu bez zmian (komórki domu są nieprzechodnie)
- src/pathfinder.cpp:181 — heurystyka `h = estimate(from, query.from)` — bez zmian (patrz przypis 1)
- src/unit_walk.cpp:57-73 — `World::walkUnitTo` — walidacja celu i start marszu — dom: wejście z komórkami/identyfikatorem domu
- src/unit_walk.cpp:75-101 — `World::planRoute` — buduje `PathView`, woła `findRoute`, wczesne `walkGoalReached(from, goal)` w l. 78 — przekazać cel „dom"
- src/unit_walk.cpp:105-118 — `World::takeNewGoal` — nowy cel marszu z `newTarget/newDistance100` — przy opcji A (przypis 2) także cel domu
- src/unit_walk.cpp:272-275 — `updateWalk` — test końca marszu na każdym węźle `walkGoalReached(unit.tile, ...)` — dla domu: test na komórkach
- include/kr/sim/unit.hpp:139-196 — `WalkAction` (pola celu 141-148, `visit` 168-196, walidacja przy wczytaniu 181-194) — przechowuje cel — opcja A: pole `EntityId<House>` + walidacja; zmienia układ zapisu
- src/unit_interaction.cpp:116-125 — `walkGoal` — odtwarza `RouteGoal` z `WalkAction` (cel = koniec trasy, gdy `kNoGoal`) — dom: zwrócić cel domu
- src/unit_interaction.cpp:566-576, 676 — `tryAvoid`, `checkForObstacle` — ponowne trasy przez `walkGoal` + `planRoute` — bez zmian, jeśli `walkGoal` zwraca cel domu; l. 566-568 komentarz „no walk has one before the houses' entrance ADR"
- src/world.cpp:27-43 — `forEachPlanTile` (anonimowy namespace) — wyliczanie komórek planu domu `data::HousePlan` — nie ma publicznego dostępu; nowa funkcja pomocnicza poza `world.cpp`
- src/projectile.cpp:172-191 — losowanie komórki planu domu (C5a) — drugi kod wyliczający komórki — nie ruszać (plik C5b)

## B. `AbandonWalkAction` (wycinek C8a-2)

- include/kr/sim/unit.hpp:83-101, 201-211, 217-242 — `StayAction`, `SteerAction`, `FightAction` — wzorzec akcji: `operator==`, statyczne `visit` — nowy `AbandonWalkAction` bez pól (`visit` puste jak `NoTask`)
- include/kr/sim/unit.hpp:244 — `using UnitAction = std::variant<Stay, Walk, Steer, Fight>` — dopisać na końcu (indeks wariantu jest w zapisie, tylko dopisywanie); zmienia układ zapisu
- include/kr/sim/unit.hpp:338-352 — `animationOf` + `std::visit` — wymusza przeciążenie dla nowego typu (błąd kompilacji) — `Walk`
- include/kr/sim/unit.hpp:417-427 — `isStepping`, `isBusy` — `isBusy` fałsz dla nowej akcji (bez zmiany); krok dalej dokańcza się przez pola `step`
- src/unit_walk.cpp:195-214 — łańcuch `if/else if` po akcjach w `updateUnit` — dodać gałąź: `!unit.isStepping()` → `StayAction{}` + `stand(unit)`; krok posuwa l. 221-226 bez zmian
- src/unit_walk.cpp:174-177, 250-259 — `completeStep` przy przybyciu — `tile = next` zanim gałąź zadziała, więc koniec w tym samym ticku
- src/unit_walk.cpp:27-35 — `canBeInterrupted` (anonimowy) — decyzja o przerwaniu dla nie-marszu idzie przez `canInterruptAction` — bez zmiany, jeśli patrz niżej
- src/combat_policy.cpp:38-40 — `canInterruptAction` — `!isBusy || (forced && ranged)`; dla `AbandonWalkAction` ma być prawdą tylko gdy `!isStepping()` (E14 l. 389) — dodać gałąź
- src/group_order.cpp:513-556 — `World::takeMemberOrder` — jedyne dziś miejsce redirectu marszu (`walking`, `onNode`, `Pushed`, `kDoExchange`, l. 522-528) — przyszły wołający (C8b/C10): `AbandonWalk` poza wymianą i popchnięciem; C8a tylko udostępnia funkcję
- include/kr/sim/world.hpp:136-148 — deklaracje `walkUnit`, `walkUnitTo` — dopisać `abandonWalk(id)` (nowa funkcja w nowym pliku `src/abandon_walk.cpp`, jak w combat.md C8 l. 584); zwraca fałsz przy `kDoExchange`/`Pushed`/nie-marszu
- src/snapshot.cpp:51 — `animId[slot] = animationOf(unit.action)` — korzysta z przeciążenia, bez zmiany
- src/world_save.cpp:69-71 — `worldSchemaFingerprint` — iteruje `variant_size_v<UnitAction>`, więc nowy wariant zmienia odcisk — bez zmiany kodu
- include/kr/sim/world_save.hpp:20 — `kWorldSaveVersion = 10` — podbić
- tests/sim/world_save_test.cpp:163-167, 281, 300-312 — tabela `kSaveVersions` (dopisywana, nigdy edytowana) — nowy wiersz z odciskiem
- CMakeLists modułu `sim` — lista źródeł — dopisać `src/abandon_walk.cpp` (nie sprawdzono pliku, wnioskowane)

## C. Trafienia `WalkAction` poza powyższymi (rola, czy zmiana)

- src/pathfinder.cpp:65-69 — `unitPenalty`: `moving = holds_alternative<WalkAction>` — jednostka w `AbandonWalk` liczy się jako stojąca (+kara); poprawne, bez zmiany
- src/projectile.cpp:54 — `movement()` celowania: pęd tylko dla `WalkAction` — cel w `AbandonWalk` ma V = 0; do decyzji (przypis 5), plik C5b
- src/combat_detect.cpp:101 — łucznik szukający: pomija gdy `WalkAction` — `AbandonWalk` nie jest pomijany; bez zmiany
- src/unit_interaction.cpp:295, 357, 403, 537, 744 — `get_if<WalkAction>(&opponent->action)` — przeciwnik w `AbandonWalk` = „nie idzie" (`opponentWalk == nullptr`); sprawdzić, czy to właściwa gałąź (przypis 6)
- src/flow_phase.cpp:43, 611, 630-638 — tylko Flow; bez zmiany
- src/group_order.cpp:522-523, 548 — `takeMemberOrder`; patrz B
- ../game/src/group_panel.cpp:41 — tekst aktywności „marsz" tylko dla `WalkAction` — przez ~1 krok pokaże „bezczynny"; kosmetyka, bez zmiany w C8a
- src/world.cpp:389 — `std::visit` po komendach, nie po akcjach — nie dotyczy

## Przypisy

1. Heurystyka z ADR-0011 pkt 13 (`max(0, octile − ⌈10,8·r⌉)`) dotyczy A* w przód. Nasz A* idzie od kafli celu do startu (pathfinder.cpp:111-113), `h` to odległość do startu, niezależna od celu (l. 181). Nowa heurystyka niepotrzebna: zmienia się tylko zbiór zasiewów i klucz zasiewu. Zweryfikowane w kodzie; ADR trzeba skorygować albo uznać zapis za nieaktualny.
2. Decyzja do podjęcia: opcja A (`EntityId<House>` w `WalkAction`, +~35 linii, wierne ponowne trasy i test końca na komórkach) albo B (dom tylko w trasie, `distance100 = kNoGoal`, ponowna trasa do ostatniego kafla; bez pola w zapisie, ale gubi cel domu po obejściu przeszkody). Rekomendacja: A. Metryka: ADR pkt 13 uzasadnia heurystykę euklidesem, combat.md E14 też; `diagLength100` (0,41) tu nie pasuje.
3. Zapis: C8a zmienia układ w obu wycinkach (nowy wariant `UnitAction`; przy A także `WalkAction`), więc potrzebna wersja **v12**, C5b bierze v11.
4. Wspólne z C5b (poza wersją): `world.hpp` (deklaracje, obie strony dopisują; konflikt tekstowy mało prawdopodobny), `projectile.cpp` tylko do odczytu. Wspólne w kodzie wersji: `world_save.hpp:20` i wiersz w `world_save_test.cpp:167`. Odcisk v12 obejmuje oba układy, więc C8a scala się po C5b i liczy odcisk na nowo po scaleniu. `combat_fight.cpp`, `projectile.*`, faza ticku: C8a nie dotyka.
5. `projectile.cpp:54` (V dla `AbandonWalk`) nie zmieniać w C8a; zgłosić orkiestratorowi, czy Remake celuje w taki krok.
6. `unit_interaction.cpp`: stojący przeciwnik w `AbandonWalk` jest w trakcie kroku, a wątek pchania zakłada kafel zajęty przez stojącego; nie sprawdzono głębiej, ryzyko zwykle niskie (krok trwa najwyżej `stepTotal` ticków).
7. Inwariant: `AbandonWalk` nie zmienia `tile/next/step/stepTotal`; rezerwacja kafla i wierzchołek (`VertexOccupancy`) zwalniane przez `completeStep` jak zwykle, więc `releaseFightVertex` (jak w `walkUnit`, l. 52) tu niepotrzebne.
8. Niezmiennik kolejności: `takeMemberOrder` biegnie w `updateGroups` przed `updateUnits`, więc akcja `AbandonWalk` kończy się w następnym ticku jednostki i dopiero potem wchodzi faza 0.

## Rozmiar i podział

Szacunek kodu produkcyjnego łącznie ~175 linii (> 150), więc dwa wycinki, sekwencyjnie na jednej gałęzi (wspólne `unit.hpp`, `unit_walk.cpp`, `world.hpp`):

| Wycinek | Zakres | Pliki | Linie |
|---|---|---|---|
| C8a-1 | `RouteGoal` dom: cel, zasiew, test końca, `WalkAction` (opcja A), `walkGoal` | pathfinder.hpp/.cpp, unit.hpp, unit_walk.cpp, unit_interaction.cpp, world.hpp, nowy plik pomocniczy komórek domu | ~120 |
| C8a-2 | `AbandonWalkAction`: wariant, `animationOf`, gałąź w `updateUnit`, `canInterruptAction`, `abandonWalk`, wersja v12 + wiersz testu | unit.hpp, unit_walk.cpp, combat_policy.cpp, world.hpp, abandon_walk.cpp, world_save.hpp, world_save_test.cpp | ~55 |

Wersję zapisu podbija ten wycinek, który scala się jako drugi z dwóch (C8a-2), jedna zmiana na gałąź.
