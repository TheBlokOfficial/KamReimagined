# C1b: mapa kodu (prezentacja śmierci)

Stan: working tree po C1a (śmierć) i C2a (wykrywanie). Spec: ADR-0011 pkt 1, 10, 15; combat.md E1 (54-88), E11 (325-337), E16 (428-448).
Wszystkie ścieżki od `src/sim/` chyba że podano inaczej. Zdarzeń w kodzie jeszcze NIE MA (grep `Event`/`lastEvents` pusty).

## Lokalizacje

- `include/kr/sim/unit.hpp:83-94` — `StayAction` (`ticksLeft`, `locked`, `operator==` default, `visit`) — pola stanu — dopisać NA KOŃCU `data::UnitAction anim = Walk` i `bool animate = false` (domyślne = dzisiejsze zachowanie), w `visit` `ar.value` obu + `ar.check(anim <= UnitAction::Unknown)` (enum `data/unit_dat.hpp:42-56`); `unit.hpp` musi włączyć nagłówek `kr/data/unit_dat.hpp` (jest już użyty w `animationOf`)
- `include/kr/sim/unit.hpp:291-293` — `animationOf(const StayAction&)` — zwraca stałe `Walk` — zwraca `action.anim`; usunąć `constexpr`-owy komentarz parametru; to jedyne źródło `animId`
- `src/snapshot.cpp:48` + `include/kr/sim/snapshot.hpp:30` — `UnitSnapshot::write`, `animId` — JUŻ istnieje, wypełnia `animationOf(unit.action)` — bez zmian (po zmianie wyżej `animId` = Die automatycznie)
- `src/unit_death.cpp:29-46` — `World::kill` — zdarzenie `UnitDied` — dopisać emisję po sprawdzeniu `isDeadOrDying` (parametr `hand` jest dziś nieużywany: `/*hand*/`); gałąź zwierzęcia (l.37-39) i wymiany (l.40-42) też
- `src/unit_death.cpp:70-77` — `startDying` — `StayAction{.ticksLeft=0,.locked=true}` — dodać `.anim=Die,.animate=true`; zerować `unit.animStep` (precedens: `animal_steer.cpp:46`); gdy `dieTicks==0` → `vanish` od razu (tu też `UnitRemoved`)
- `src/unit_death.cpp:79-101` — `updateDying` — domknięcie zwłok l.96-99 — emisja `UnitRemoved` przed `vanish`; w ticku T (l.92) animStep nie rośnie
- `src/unit_death.cpp:103-120` — `leaveGroup`, `m_groups.kill(groupId)` l.118 — koniec grupy — emisja `GroupDied{group, owner}` (jedyne miejsce zabicia grupy; `owner` z `group->owner`, `group.hpp:56`, przeczytać przed `kill`)
- `src/unit_walk.cpp:183-206` — gałąź `StayAction` w `updateUnit` i `++unit.animStep` l.203-206 — jedyne miejsce wzrostu `animStep` — dodać wzrost dla `stay->animate` (dziś rośnie tylko przy `isStepping()`); NIE rośnie w ticku `startTick` (wcześniejszy `return` z `updateDying` l.155-157 to gwarantuje)
- `src/unit_walk.cpp:154-157` — wejście `updateUnit` — `DieTask` przechodzi do reszty update dopiero od T+1 — bez zmian
- `src/animal_steer.cpp:146-154` — `World::vanish` (`noexcept`) — zwolnienie kafla `unit.next` i `m_units.kill` — emisja `UnitRemoved` tu albo u wołających (patrz uwagi)
- `src/unit_walk.cpp:208-210` — `vanishing` → `vanish` — ścieżka zwierzęcia (`VanishTask`) — jw.
- `include/kr/sim/world.hpp:236-238` — `lastTerrainDirty()` — wzorzec — dopisać obok `lastEvents()` zwracające `std::span/vector<const WorldEvent>`; nowy nagłówek `include/kr/sim/world_event.hpp` (typy zdarzeń + `std::variant`), dopisać do `src/sim/CMakeLists.txt` jeśli ma .cpp
- `include/kr/sim/world.hpp:437-445` — pola `m_tick`, `m_pending`, `m_lastTerrainDirty` — dopisać `std::vector<WorldEvent> m_events` (poza `visitFields`: nie zapis, nie hash; `world.cpp:464`, `:533`)
- `src/world.cpp:375-377` — `World::tick` początek — czyszczenie `m_events` tuż po `++m_tick` (przed `regenerateHitPoints`); `game` czyta po każdym ticku (ADR pkt 15)
- `src/world.cpp:229-251` — `createUnit` — `StayAction{.ticksLeft, .locked}` — designated init, kompiluje się z domyślnymi; bez zmian
- `include/kr/sim/world_save.hpp:20` — `kWorldSaveVersion = 5` — podbić do 6
- `tests/sim/world_save_test.cpp:167-174` — `kSaveVersions` — dopisać wiersz `{6, <odcisk>}` (komentarz "StayAction anim, animate (ADR-0011 pkt 1, 15)"); odcisk poda padający test (l.294-302); nie edytować wierszy 1-5
- `src/game/src/unit_sprites.cpp:48-74` — `poseOf` — czyta `current.animId[slot]`/`animStep` ze snapshotu, a zapasowo `animationOf(unit.action)` l.55 — bez zmian; `loopStep` l.85-87 robi `step % loop.count`, `recordOf(...)->anim(pose.action, dir)` l.168 — Die już obsługiwany przez dane
- `src/game/src/game_session.cpp:30-38` — `simulateTick` — jedyne wywołanie `m_world.tick()` — miejsce, gdzie `game` mógłby czytać `lastEvents()` (C1b tylko dostarcza API; konsumpcja = wycinek prezentacji, zaznaczenie/dźwięk)

## Konstrukcje `StayAction` (wszystkie kompilują się bez zmian, pola trailing z domyślnymi)

`animal_steer.cpp:41,48`, `group_order.cpp:619,685`, `flow_phase.cpp:621`, `unit_walk.cpp:186,193`, `world.cpp:248`, `unit_death.cpp:38,72`. Czytelnicy `get_if<StayAction>`: `combat_policy.cpp:43`, `group_order.cpp:60,515,679`, `flow_phase.cpp:40`, `unit_interaction.cpp:76`, `unit_walk.cpp:28`, `unit.hpp:373` (`isBusy`). Testy porównujące `==`: `unit_test.cpp:437-455`, `unit_walk_test.cpp:373-375`, `group_order_test.cpp:235`, `animal_test.cpp:166` — nadal prawdziwe przy domyślnych `Walk`/`false`.

## Uwagi

1. Domyślne `anim = Walk`, `animate = false` zachowują dotychczasowy hash zachowania (animStep stoi w bezruchu); inaczej zmieniłyby się wszystkie testy ruchu.
2. Podwójny wzrost: zwłoki po śmierci w trakcie kroku (`kill` bez wymiany podczas `isStepping`) mają stay `animate` ORAZ `++animStep` z l.203-206 (krok kończy się mimo śmierci). Rozważyć wzrost raz (`else if` / flaga); do ustalenia w kodzie, spec milczy.
3. Zdarzenie `UnitDied` powstaje w `kill` (także poza `tick()` w testach): `m_events.clear()` na początku ticku skasuje je przed odczytem; testy czytają po `tick()`.
4. `vanish` jest `noexcept`; `push_back` do wektora może rzucić (-> terminate). Emitować u wołających (`updateDying`, `startDying`) zamiast w `vanish` i nie emitować `UnitRemoved` dla zwierzęcia ze zablokowania (`animal_steer.cpp:42`, nie jest śmiercią) — patrz niejednoznaczności.
5. Kolejność zdarzeń: wewnątrz ticku kolejność emisji = kolejność aktualizacji (grupy, potem ludzie po slotach, potem zwierzęta); to determinizm, bez sortowania.
6. Zmiana układu zapisu: `Unit::visit` -> `StayAction::visit` wpływa na `World::visit`, hash i odcisk schematu jednocześnie; test `world_save_test.cpp:294-306` padnie do czasu dopisania wiersza 6.
7. `GroupDied`: `m_groups.kill` zostawia slot do sweepu (`pool.hpp:18`), więc `EntityId<Group>` w zdarzeniu jest jeszcze rozwiązywalny w tym ticku.
8. Zakres poza C1b: `UnitHit`, `MeleeStrike` itd. z tabeli E16 (combat.md 430-441) — nie dotykać; `WorldEvent` ma być otwarty na dopisywanie wariantów na końcu.
9. Wyjaśnienie: `animId` w snapshocie już istnieje (C1a/ruch); C1b dodaje tylko jego źródło z `StayAction::anim`.
