# Mapa kodu: C2b (kontrole wroga w ticku i ruchu)

Stan: `main` + C1a + C2a (working tree, 2026-10-25). Spec: ADR-0011 pkt 2, 4; combat.md E2, E4 (:89-181).
Format: `plik:zakres — symbol — rola — co się zmienia`.

## Haki do wypełnienia

- `src/sim/src/unit_walk.cpp:179-181` — `updateUnit`, wywołanie `checkForEnemy` — stoi po `completeStep` (:161-164), przed
  łańcuchem akcji (:183) — dziś warunek `!group.empty() && m_tick % kEnemyCheckEvery == 0 && canBeInterrupted`; zmiana:
  faza `(m_tick + id.slot) % detect.enemyCheckEvery == 0`, `!inFight`, `canInterruptAction`, `mayAutoEngage`; dodać drugie
  wywołanie dla `arrived` (bez fazy), gdy marsz porzucalny.
- `src/sim/src/unit_walk.cpp:21-33` — `kEnemyCheckEvery = 6`, `canBeInterrupted` — lokalne stałe/pomocnik — usunąć stałą
  (jest `DetectRules::enemyCheckEvery`); pomocnik: dodać `walk->status != Pushed` (dziś tylko `kDoExchange`).
- `src/sim/src/unit_walk.cpp:213-215` — `World::checkForEnemy(id, unit)` — pusty — ciało: `mayAutoEngage`, łucznik
  `rangedMaySearch`, `findEnemy` z `RandomStream` domeny `Combat`, wezwanie ofiary; zwraca `bool` (S10), dziś `void`.
- `src/sim/include/kr/sim/world.hpp:281-285` — deklaracje `checkForFight`, `checkForEnemy` — zmiana typu zwrotnego na `bool`.
- `src/sim/include/kr/sim/world.hpp:393-398` — `fightBlocksExchange(unit, opponent)`, `enemyBlocksPush(opponent)`
  (`const noexcept`) — enemyBlocksPush woła mutujące `checkForEnemy` z losowaniem: zdjąć `const`/`noexcept`, dodać
  parametry (pchający `id`/`Unit&`, strumień).
- `src/sim/src/unit_interaction.cpp:776-782` — definicje obu haków (zwracają `false`) — ciała: wróg-wojownik z
  `checkForEnemy == true` / przeciwnik `inFight` z wrogiem.
- `src/sim/src/unit_interaction.cpp:384-389` — `tryPush`, warunek `enemyBlocksPush(opponent)` — bramka pchnięcia (wiersz 2,
  przed `swapWithStanding`/`tradeTargets`, więc osłania je też) — dopisać parametry z `context`.
- `src/sim/src/unit_interaction.cpp:441-452` — `tryExchange`, warunek `fightBlocksExchange(unit, opponent)` — bramka
  wymiany (wiersz 3) — bez zmiany układu.
- `src/sim/src/unit_interaction.cpp:263-309` — `interact`, tablica wierszy 0a-8, `InteractionContext` — kontekst ma
  `random` = `moveRandom` (domena `UnitMove`), nie `Combat` — nie używać go do wyboru celu.
- `src/sim/src/unit_interaction.cpp:255-261` — `moveRandom(id)` — wzór strumienia (`seed`, `domain`, `salt 0`, `subject
  = id.slot`, `nonce = m_tick`) — dodać analogiczne `combatRandom(id)` z `RngDomain::Combat` (nie istnieje).
- `src/sim/src/group_order.cpp:555-559, 583-585` — `updateGroups` -> `checkForFight(group)` co `fightCheckEvery` — C2b nie
  rusza (grupowe czyszczenie napastników to C4a).
- `src/sim/src/group_order.cpp:124-127` — `groupInFight` (stała `false`), używana w :257 i :565 — bez zmian w C2b;
  `memberInFight` nie istnieje.

## Przełączenie reguł

- `src/sim/include/kr/sim/combat_detect.hpp:34-36` i `src/sim/src/combat_detect.cpp:90-91` — `findEnemy(world, seeker, rules,
  rng)` — usunąć parametr `const data::CombatRules&`; brać `world.unitDefinitions().combat` (:104-105 `melee`/`shot`);
  usunąć `#include <kr/data/combat_rules.hpp>` z nagłówka, jeśli niepotrzebny.
- `src/sim/include/kr/sim/unit.hpp:57-58` — `UnitDefinitions::combat` (`data::CombatRules`) — gotowe; `detect.enemyCheckEvery`
  (`combat_rules.hpp:22-25`) to okres fazy. Zero (brak danych) -> dzielenie przez zero: sprawdzić `!= 0`.
- `src/sim/src/combat_detect.cpp:94-101` — bramki `findEnemy`: `canInterruptAction(…, false)`; łucznik odrzucany przy
  `isBusy` lub `WalkAction`. `rangedMaySearch` (S9) NIE jest tu wołane — wołać w `checkForEnemy`.
- `src/sim/src/combat_policy.cpp:38-49` — `canInterruptAction(world, unit, forced)`, `rangedMaySearch(unit)` — gotowe;
  `forced` z `MemberOrderTask::forced` zastąpi `false`.
- `tests/sim/combat_detect_test.cpp:63, 67-77, 92-95, 149, 154` — budowa świata (`definitions`), `rules()`, wywołania
  `findEnemy(…, rules(), rng)` — przestawić: `definitions.combat = rules()` przed `World(...)` (:63), usunąć argument.
  Jedyne wywołania `findEnemy` w repo to te testy.

## MemberOrderTask::forced (opcjonalne)

- `src/sim/include/kr/sim/unit.hpp:224-269` — `MemberOrderTask`, `visit` — brak `forced`; dopisać `bool forced` na końcu
  `visit` (:268) -> zmienia format zapisu: `world_save.hpp:20` `kWorldSaveVersion = 5` +1 i wiersz w
  `tests/sim/world_save_test.cpp:166` (append-only, test :301 pilnuje liczby wierszy).
- `src/sim/src/group_order.cpp:494` — `orderMember` tworzy `MemberOrderTask{.pending = Walk, …}` (jedyne miejsce tworzenia) —
  `forced` domyślnie `false`, brak zmiany; ustawia je dopiero C4a/C7.
- Inni konsumenci: `world.cpp:120, 173` (walidacja/odczyt), `unit_interaction.cpp:127, 180, 193, 409`,
  `pathfinder.cpp:65`, `flow_phase.cpp:98, 171, 534, 544, 669`, `flow_field.cpp:317` — tylko czytają pola walk, `forced` ich
  nie dotyczy. `operator==` jest `= default`.
- Wniosek: w C2b `forced` nikt nie ustawia na `true`; dodawanie pola tylko kosztuje bump zapisu. Rozważyć odłożenie do C4a.

## Kolejność ticku (kontekst)

- `src/sim/src/world.cpp:375-386` — `World::tick`: `++m_tick`, `regenerateHitPoints`, `updateGroups`, `updateUnits`, komendy,
  `sweepUnits`. `updateUnits` (`unit_walk.cpp:142-150`): ludzie po slocie rosnąco, potem zwierzęta. Brak etapu pocisków.
- `src/sim/src/unit_walk.cpp:154-211` — `updateUnit`: DieTask (:155) -> przybycie (:161) -> krok 0 zwierzęcia (:170) ->
  kontrola wroga (:179) -> akcja (:183-200) -> `++step` (:203). Przybycie węzła = `arrived` (`step == stepTotal`), po
  `completeStep` `tile == next` (:222), co spełnia założenie `findEnemy` (`combat_detect.cpp:109-110`).
- `src/sim/src/unit_walk.cpp:228-295` — `updateWalk`: węzeł bez ruchu to `!isStepping()`; czekanie w interakcji = `interact`
  (:285); wejście w walkę w tym samym przebiegu musi zastąpić `unit.action`, bo :183 czyta wariant po kontroli.

## Przypisy

1. Nie ma jeszcze: `FightAction`, `fightEnemy`, `Group::offenders`, `memberInFight`, `AbandonWalkAction`, `Unit::isBusy`
   dla walki (C3a/C3b/C4a). Wezwanie ofiary i "wejście w walkę" w C2b muszą kończyć się pustym hakiem (np. `fightEnemy`
   zwracające nic), a prawda z `checkForEnemy` bez walki (S10) to zwrot `true` bez ruchu `Walk` w tym ticku.
2. RNG: ADR pkt 2 każe losowanie decydujące o innej encji brać ze strumienia encji aktualizowanej. Wezwanie ofiary i
   `enemyBlocksPush` losują więc ze strumienia `Combat` napastnika/pchającego (subject = jego slot, nonce = `m_tick`),
   jeden `RandomStream` na aktualizację encji — strumień trzeba przekazać w dół, nie tworzyć drugi z tym samym kluczem.
3. Ryzyko determinizmu: `enemyBlocksPush`/`fightBlocksExchange` wołane z wierszy interakcji mogą wołać `checkForEnemy`
   przeciwnika (mutacja cudzej jednostki w trakcie aktualizacji pchającego). Kolejność slotów rozstrzyga; zamrozić testem.
4. Tryb Flow: brak własnych punktów węzła ani pchnięcia. Członkowie Flow przechodzą przez ten sam `updateUnit` (hak :179)
   i, gdy napotkają obcego (`unit_walk.cpp:284`), przez `interact` -> `tryPush`/`tryExchange` (:302 pomija tylko wiersze 5-7).
   `flowGroupmates` (:387) już wyłącza pchanie w grupie. Flow kończy krok własnym `completeStep` (`flow_phase.cpp:668`),
   a `startStep` woła z fazy (:640): węzeł Flow mija `arrived` w `updateUnit` tak samo, ale nie przez `updateWalk` — sprawdzić,
   czy kontrola na węźle ma tam sens (walka członka Flow zrywa jego fazę).
5. Zwierzęta (`kNatureOwner`) mają `group` puste, więc `!group.empty()` w :179 je pomija; `isEnemy` też je wyklucza.
6. Niejasności spec: (a) ADR pkt 4 mówi "test na węźle: w ticku przybycia, bez fazy 6", E4 "w marszu przechodzi tylko czekający
   w interakcji" — oba spójne z miejscem :179, ale po dodaniu wywołania przy `arrived` czekający na węźle może być
   sprawdzony dwa razy w jednym ticku (przybycie i faza); ADR nie mówi, czy to dozwolone (dwa losowania). (b) `checkForEnemy`
   dla jednostki bez grupy (wstawionej `insertUnit`, jak w testach C2a) — dziś pomijana; ADR mówi "wojownik".
   (c) Wywołanie przy `arrived` stoi przed `updateWalk`, który dopiero na węźle bierze nowy cel i sprawdza `walkGoalReached`
   (:234-242) — czy jednostka u celu marszu ma jeszcze walczyć, ADR nie rozstrzyga.
