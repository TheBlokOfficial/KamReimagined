# Mapa kodu: C5a (Pool<Projectile>, celowanie w Fixed, ProjectileSnapshot, zapis)

Stan: `main` po C3b i C12a (2026-10-25), zapis v7. Spec: ADR-0011 pkt 7 (`docs/decisions/0011-combat.md:79-89`); combat.md E8 (`docs/design/combat.md:247-281`, testy C33-C37), tabela pól `:70`, snapshot `:446-448`; odstępstwo #21 (`docs/design/deviations.md:28`).
Format: `plik:zakres — symbol — rola — co się zmienia`. Znacznik **[C4a]** = plik, który C4a też zmienia (konflikt scalenia).

## core

- `src/core/include/kr/core/fixed.hpp:19-130` — `Fixed` Q16.16 (`fromRaw/fromInt/fromRatio(num, den)`, `raw()`, `operator*` i `/` zaokrąglają w dół, `abs`, `min`, `max` :125-129) — jest. Brak `mulDiv` i `roundHalfEven` (0 trafień w `src/`; `roundHalfEven` jest tylko lokalnie w `ui/widgets.cpp:22` na `double`) — dopisać, jeśli pkt 7 ich wymaga (docisk `mulDiv(punkt, d', d)`, rzut `roundHalfEven(punkt)` na kafel).
- `src/core/include/kr/core/` (brak `isqrt`) — nowy plik, np. `isqrt.hpp` albo funkcja w `fixed.hpp` — `isqrt(uint64) -> uint32` w dół, czysto całkowitoliczbowy; wyróżnik `B'² − A·C` jest w int64 Q32.32, `d = isqrt(|punkt|²)` — dopisać. Plik nagłówkowy nie wymaga zmiany `src/core/CMakeLists.txt`; `.cpp` wymaga.
- `src/core/include/kr/core/random.hpp:62-90`, `src/core/src/random.cpp:32-80` — `RandomStream::below`, `signedRange`, `belowFixed(Fixed)`, `signedFixed(Fixed range)` — losowania pocisku — bez zmian.
- `src/core/include/kr/core/archive.hpp:37-41` — `ArchiveValue` obejmuje `Fixed` — `ar.value(fixed)` działa w `visit` pocisku — bez zmian.

## sim: dane i stan

- `src/sim/include/kr/sim/rng_domain.hpp:18` — `RngDomain::Projectile = 6` (subject = slot pocisku) — gotowe; strumień: wzór `World::combatRandom` w `src/sim/src/unit_interaction.cpp:266-272` (`RngKey{seed, domain, salt 0, subject slot, nonce m_tick}`).
- `src/data/include/kr/data/combat_rules.hpp:42-92` — `ProjectileKind`, `ProjectileTypeRules` (`speed1e4`, `speedJitter1e4`, `arcBase1e4`, `arcRandom1e4`, `jitter1e4`, `houseJitter1e4`, `predictJitter100`, `startOffset[9]`), `ProjectileRules` (`friendlyFire`, `predictDiagonal100`, `heightScale1e4`, `types[3]`, `shield`) — dane już wczytane; zmian brak. Dostęp w `sim`: `world.unitDefinitions().combat.projectiles` (wzór `combat_detect.cpp:105` dla `.ranged`).
- `src/sim/include/kr/sim/projectile.hpp` — NOWY — `struct Projectile` (pola z `combat.md:70`: `type`, `shooter`, `shooterHand`, `from`, `target`, `speed`, `length`, `elapsed`, `flightTicks`, `arc`, `screenStart`, `screenEnd`) z `operator==` i `static visit(ar, self)` (wzór `Group::visit`, `group.hpp:96-122`; `EntityId<Unit>::visit` dla strzelca; `ar.check` zakresów) — plus deklaracja funkcji celującej.
- `src/sim/src/projectile.cpp` — NOWY — `aimProjectile(...)`: kolejność P, V, s, przechwycenie, rozrzut, docisk, łuk, ochrona sojuszników (+ gałąź domu); zwraca `std::optional<Projectile>`; liczba losowań: 4 na jednostkę, 5 na dom (C37). `positionF(const Unit&)` jest w `src/sim/include/kr/sim/combat_detect.hpp:18-25`; `stepTotal` celu z `Unit` (V = kierunek × `kOne / stepTotal`). Dopisać do `src/sim/CMakeLists.txt:4-29` (lista alfabetyczna) **[wspólne z C4a tylko jeśli C4a doda plik]**.
- `src/sim/include/kr/sim/world.hpp:464-466` — `Pool<House> m_houses`, `m_units`, `m_groups` — **[C4a]** dopisać `Pool<Projectile> m_projectiles{kMaxProjectiles}` po `m_groups`; stała `kMaxProjectiles = 65535` obok `kMaxHouses/kMaxUnits/kMaxGroups` (`:47-50`).
- `src/sim/include/kr/sim/world.hpp:112-125` — akcesory `houses()/units()/groups()` — **[C4a]** dodać `projectiles()`.
- `src/sim/include/kr/sim/world.hpp:286-307` — deklaracje metod walki (`checkForEnemy`, `fightEnemy`, `updateFight`) — **[C4a]** dodać prywatną `spawnProjectile`/`fireAt(shooter, target)` (jedyne miejsce wołające celowanie; wołający `FightAction` dystansowa to C6, nie C5a — w C5a funkcja jest testowana bezpośrednio).
- `src/sim/include/kr/sim/world.hpp:476` — `m_events` — **[C4a]** `ProjectileFired` (combat.md:437) to zdarzenie dla audio; `WorldEvent` w `src/sim/include/kr/sim/world_event.hpp:51` to `variant<UnitDied, UnitRemoved, GroupDied, MeleeStrike>`; dopisać `ProjectileFired{projectile, type}` NA KONIEC (zdarzenia nie są zapisywane, ale kolejność wariantu może być w testach). Czy zdarzenie należy do C5a czy C5b/C6: patrz stopka 6.

## sim: zapis i hash

- `src/sim/src/world.cpp:465-507` — `World::visitFields` — **[C4a]** po `Pool<Group>::visit(ar, self.m_groups)` (:500) dopisać `Pool<Projectile>::visit(ar, self.m_projectiles)` (jedna kolejność dla Save/Load/Hash/Schema; hash świata = ta sama funkcja, `World::hashState` :534). Przy wczytaniu opcjonalna walidacja (`ar.check`): strzelec to `EntityId<Unit>` o ważnym slocie albo pusty, `elapsed < flightTicks`.
- `src/sim/src/world.cpp:509-532` — `World::visit` (ładowanie przez tymczasowy `World`, jawne instancje szablonu) — bez zmian.
- `src/sim/src/world_save.cpp:63-79` — `worldSchemaFingerprint` — odcisk pokrywa `World::visit` automatycznie (nowa pula wchodzi sama); warianty akcji/zadań i `Pool<Unit>` sprawdzane osobno — **bez zmian kodu**. Pocisk nie ma wariantów, więc nie trzeba osobnego sprawdzenia.
- `src/sim/include/kr/sim/world_save.hpp:20` — `kWorldSaveVersion = 7` — **[C4a]** podbić do 8 (C4a dopisuje `Group::offenders`); jeśli C4a scala pierwsze, C5a bierze 9 (stopka 1).
- `tests/sim/world_save_test.cpp:166-175` — tabela `SaveVersion{n, odcisk}` (append-only, ostatni wiersz `{7, 0x8537'FB9E'2208'3DBEULL}` :175); `:294-303` — czerwony test podaje nowy odcisk, `kSaveVersions.size() == kWorldSaveVersion` — **[C4a]** dopisać wiersz `{8 lub 9, <odcisk>}`.

## sim: sweep, snapshot

- `src/sim/src/animal_steer.cpp:156-159` — `World::sweepUnits` (`m_units.sweep(); m_groups.sweep();`) — **[C4a?]** dopisać `m_projectiles.sweep()`; faza lądowania (kolejne wycinki, C5b) używa `kill`, więc w C5a sweep może być pusty, ale dopisać teraz.
- `src/sim/src/world.cpp:375-416` — `World::tick` — faza 7 (pociski, po slotach rosnąco) trafia między `updateUnits()` (:383) a komendy (:385); to C5b, w C5a bez zmian. Zdarzenia czyszczone w :377.
- `src/sim/include/kr/sim/snapshot.hpp:25-53` — `UnitSnapshot` (SoA: `generation`, `posX`, ..., `resize`, `write`, `capture`) i `UnitSnapshotView{previous, current}` — **[C4a]** dopisać `struct ProjectileSnapshot` obok: `generation`, `type`, `screenStart` (x,y), `screenEnd`, `arc`, `progress` (raw `Fixed`, obcięte do 1) + `resize` i `capture(const Pool<Projectile>&)`; pociski nie interpolują (jeden snapshot, nie para) — decyzja w stopce 4.
- `src/sim/src/snapshot.cpp:29-59` — `UnitSnapshot::resize/write/capture` — **[C4a]** wzór dla `ProjectileSnapshot::capture` (zerowanie `generation`, potem `forEach`); dopisać implementację.
- `src/sim/include/kr/sim/world.hpp:233-235, 488-489` — `unitSnapshot()` zwraca widok; `m_previousSnapshot/m_currentSnapshot` — **[C4a]** dopisać `m_projectileSnapshot` i `projectileSnapshot()`; `src/sim/src/world.cpp:206-208, 255, 413-415, 420-422` — `rebuildCaches` (po wczytaniu), `matchSnapshotSizes`, koniec `tick` — dopisać `capture` pocisków w :414 i w `rebuildCaches` (:207).

## Testy

- `tests/CMakeLists.txt` + nowy `tests/sim/projectile_test.cpp` — C33-C37 z `combat.md:277-281` oraz zapis/odczyt/hash z pociskiem w locie (ADR-0011 `:85`, test C1).

## Stopki: niezmienniki i ryzyka

1. **Wersja zapisu:** C4a i C5a oba podbijają `kWorldSaveVersion` i dopisują wiersz odcisku; to pewny konflikt scalenia (`world_save.hpp:20`, `world_save_test.cpp:175`). Scalać po kolei; drugi bierze wersję +1 i nowy odcisk z czerwonego testu po scaleniu.
2. **Zakres arytmetyki:** asercja `|P| < 181` kafli (ADR pkt 7); wyróżnik w int64 Q32.32; mnożenia `Fixed` zaokrąglają w dół (`fixed.hpp:15`), a `roundHalfEven` jest osobną funkcją.
3. **Losowania:** jedno `RandomStream` na pocisk (`RngDomain::Projectile`, subject = slot pocisku, nonce = tick). Prędkość losowana zawsze, nawet gdy `t = 0` (brak pocisku, zużyte tylko to losowanie); łuk losowany zawsze, z `d'` sprzed ochrony sojuszników. Strumień nie może pochodzić ze strumienia strzelca (ADR-0002 pkt 5).
4. **Snapshot:** `UnitSnapshot` jest parą previous/current (interpolacja), `ProjectileSnapshot` niesie `progress = elapsed·s/L`, więc jeden bufor wystarczy. `Pool<Projectile>` slotów nie zmniejsza; rozmiar tablic = `slotCount()`, wolny slot = `generation 0`. Nie jest stanem: nie zapisywać, nie hashować.
5. **Odstępstwo #21** dotyczy tylko `predictDiagonal100 = 100` (dokładny wektor, mnożnik 1) w danych, nie `isqrt`; kod mnoży składową przekątną przez `predictDiagonal100/100` bez gałęzi specjalnej. `isqrt` pochodzi z E8 (combat.md:258, 260).
6. **Wołający:** nic w C5a nie strzela (strzał to `FightAction` dystansowa, C6; lot i lądowanie to C5b). `spawnProjectile` ma być wywoływalne z testu; wykonawca decyduje, czy `ProjectileFired` dopisać teraz.
7. **Shared z C4a (wszystkie linie oznaczone [C4a]):** `world.hpp` (pole, akcesory, deklaracje), `world.cpp` (`visitFields`, `tick`, `rebuildCaches`), `world_save.hpp/.cpp` (wersja), `world_save_test.cpp` (tabela), `snapshot.hpp/.cpp` (tylko jeśli C4a dotyka snapshotu; wg zadania zmienia `group.hpp`, `group_order.cpp`, `world_save.*`). Pojedyncze, dopisywane na końcu bloki ograniczają konflikt do sąsiednich linii.
