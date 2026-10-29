# Mapa kodu: tryb ruchu alternatywnego (odstępstwo #25)

Historyczne: tryb usunięty w sesji 52 (2026-10-29), kod w historii gita.

Format: `path:start-end — symbol — rola — co się zmienia`. Linie z `main`. Łaty z `movement-recon/patches/`:
`dW` = exp-walk.diff, `dA` = exp-assign.diff, `dF` = exp-follow.diff. Ścieżki `sim` bez `src/sim/src/`.

## 1. Argument → ustawienie meczu → World → zapis / hash / replay

- src/game/include/kr/game/application.hpp:24-61,71-75 — `ApplicationOptions`, `kCommandLineUsage` — nowe pole `movementMode`, tekst usage.
- src/game/src/application.cpp:781-890 — `parseCommandLine` — wzór `--hand` (867-878), nieznany argument = błąd (879) — `--movement-mode standard|alternative`.
- src/game/src/application.cpp:553-569,930-934 — `buildWorld`, `runApplication` — jedyny ctor `World` w `src/` (558) — przekazać tryb obok `matchSeed`.
- src/sim/include/kr/sim/world.hpp:59-60 — `World::World(terrain, seed, ...)` — nowy parametr z domyślną `standard` (testy się kompilują).
- world.hpp:351-352; world.cpp:403-443 — `m_tick`, `m_seed`, `visitFields` (`m_seed` w 406) — dodać `m_movementMode` + `ar.check(<= Alternative)`: jeden wpis daje zapis, load, hash i fingerprint.
- world.cpp:445-463,470-473 — `visit`, `hashState` — load buduje `World loaded(..., self.m_seed, ...)` (448) — tryb czyta się z zapisu, bez zmian w `hashState`.
- world_save.cpp:16-44; world_save.hpp:20 — `saveWorld`, `loadWorld`, `kWorldSaveVersion = 2` — podbić do 3; wiersz w `kSaveVersions` (tests/sim/world_save_test.cpp:148,244-256).
- src/sim/include/kr/sim/command_codec.hpp:12-21 — `encodeCommands` — jedyny element replaya; pliku replaya nie ma (Grep `replay` w `src/`: komentarze). Tryb do nagłówka replaya z `seed` (docs/decisions/0002-simulation-core.md:139), nagłówek do napisania.
- src/app/src/main.cpp:22-33 i `game_session.cpp:30-34` bez zmian. Zapisu gry w `game/` nie ma (Grep `saveWorld`: 0).

## 2. Funkcje `sim` zmieniane przez kandydatów

- group_order.cpp:221-260 — `issueGroupWalk` — przydział (249-251), pętla `orderMember` (258) — F6: `expBuildGroupRoute` przed pętlą (dF:80); P2: `expAssign` zamiast `assignMembersToSlots` (dA:228-238); R4: zerowanie `m_expDepart` (dW:74-82).
- group_order.cpp:265-278 — `orderMember` — `MemberOrderTask{orderTile=slot}` — P2: dla slotu nieosiągalnego cel z `Group::expTargets` (dA:247-250).
- group_order.cpp:159-178 — `orderGroupFormation` — obrót przyciskiem — R4: po `issueGroupWalk` (177) `expPlanTurn` dla obrotu 90-270° (dW:55-66, 147-245; R4 = `order=row,gap=4`, bez flank).
- group_order.cpp:283-315 — `takeMemberOrder` — R4: `return`, gdy `m_expDepart[slot] > m_tick` (dW:100-102).
- group_order.cpp:318-336,342-375 — `updateGroups`, `checkOrderDone` — `age % orderDoneEvery` (319,327) — orderDoneEvery: tylko wartość; reszta bez zmian (W4 i `keep` odpadają).
- unit_interaction.cpp:300-320 — `tryPush` (wiersz 2, tabela 189-202) — W2: `expSwapStanding(context,false)` przed `getOutOfTheWay` (dW:343-345); W1b: gałąź `expShielded` z progiem `context.highest >= 20` (dW:328-342).
- unit_interaction.cpp:651-681 — `getOutOfTheWay` — `pushable` w wadze kafla — W1b: `!expShielded(*occupant,&unit)` (dW:414-421).
- unit_walk.cpp:54-112 — `walkUnitTo`, `planRoute` (71; wołane z 60, 102, unit_interaction.cpp:434,534) — F6: rozbicie na `planRoute` + `planRouteRaw`, maska korytarza i kara (dF:206-298).
- pathfinder.hpp:53-60; pathfinder.cpp:109,158 — `RouteQuery`, `findRoute`, koszt wejścia — F6: pola korytarza, `offCorridor` dodany do `unitPenalty` (dF:5-16,150-181).
- group.hpp:44-78; unit.hpp:211-236 — `Group::visit`, `MemberOrderTask::visit` — P2: `expTargets` (dA:9) do `Group`; R4: `departTick` zamiast `m_expDepart` w `World`.
- assets_src/units/movement.json:17; src/data/src/movement_rules.cpp:114-117 — `group.orderDoneEvery` 7, zakres 1..255 — orderDoneEvery 3: wartość; w żadnej łacie (reports/strategies.md:11-21: wariant `movement.json`).

## 3. Ustawienia meczu i parametry ruchu

- Pojęcia "ustawień meczu" w kodzie nie ma (Grep match settings / game options / ruleset: tylko docs sesji). Najbliższe: `ApplicationOptions` (aplikacja, nie sim) i jednorazowy stan świata `m_seed`, `m_handControllers`, `m_enemies` (world.cpp:405-416).
- Dane: `readMovementRules` (application.cpp:316-328) → `MovementRules` (movement_rules.hpp:95-104) → `UnitDefinitions` (application.cpp:351-358) → `m_unitDefinitions` (world.hpp:345). `UnitDefinitions` to definicje: ani zapis, ani hash (unit.hpp:27).
- Drugi zestaw w danych się da: parser wymaga wszystkich kluczy i odrzuca nieznane (movement_rules.hpp:16-17), więc potrzebna nowa sekcja lub plik, struktura w `UnitDefinitions` i wybór po `m_movementMode`. Do danych: orderDoneEvery 3, `k`=1 i `p`=40 F6 (dF:325), próg 20 W1b, odstęp 4 R4. W kodzie: przełączniki pięciu mechanizmów.

## 4. Przypisy

**Niezmienniki.** `standard` daje dokładnie dzisiejszy hash. Łaty czytają `getenv` w ctorze `World` (dW:441-467, dA:392, dF:317): w produkcji zakazane. "Stan poza zapisem i hashem" (README.md:20) musi trafić do zapisu albo być wyliczalny ze stanu.

**Ryzyka determinizmu.**
- F6: `m_expRoutes` (dF:55) = trasa dowódcy, indeks po slocie grupy, ważność tylko po `orderTile`: nowa grupa w tym slocie z tym samym `orderTile` dostanie cudzą trasę. Po wczytaniu zapisu trasy brak, więc kolejny `planRoute` w marszu różni się od gry bez zapisu: zapisać trasę w `Group` albo planować z `orderTile`.
- R4: `m_expDepart` (dW:32) po slocie puli i bezwzględnym `m_tick`; slot po śmierci jest używany ponownie (zerowanie tylko w `issueGroupWalk`). Zapis przez `MemberOrderTask`.
- W1b: nowego stanu nie ma, próg bierze `context.highest` (licznik z zapisanej `WalkAction`; wniosek, nie sprawdzony w `interact`). Liczniki W4 (`m_expCorrCount/Tick`) nie są kandydatem.
- P2: `expTargets` zależą od zajętości kafli w chwili rozkazu, nie do odtworzenia: zapis obowiązkowy.
- R4 zmierzono przy `orderDoneEvery` 7 (rezonans z krokiem 10, exp-turn.md:49-50); połączenie z 3 niezmierzone (README.md:49).

**Inne miejsca.** `orderGroupWalk` z `populateWorld` (original_map.cpp:201) i `GroupMarch` wchodzą w `issueGroupWalk`, więc tryb obejmuje też rozkazy misji. Łaty kolidują: `dA` i `dF` oba dodają `m_expMode` (inne typy), `dA` i `dW` zmieniają te same funkcje w group_order.cpp. Ctory `World` w testach nieprzeliczone.
