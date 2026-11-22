# C5b: mapa kodu (lot, lądowanie, hit-test, obrażenia, dom, faza pocisków)

Źródła: ADR-0011 pkt 2, 8, 16 (`docs/decisions/0011-combat.md:32-47, 90-97, 144-166`), research `combat-projectiles.md` §5-7,
odstępstwo #23. Stan kodu: zapis v10 (`src/sim/include/kr/sim/world_save.hpp:20`). Format: `ścieżka:linie — symbol — rola — zmiana`.

## Wycinek C5b-1: lot, faza pocisków w ticku, lądowanie bez efektu (~110 linii, zapis bez zmian)

- `src/sim/src/projectile.cpp:92-154` — `World::fireProjectile(Unit)` — celowanie w jednostkę — po obliczeniu `landing`/`arc` wypełnić pola lotu: `screenStart`, `screenEnd`, `length`, `flightTicks` (dziś 0, `projectile.hpp:19`).
- `src/sim/src/projectile.cpp:156-211` — `fireProjectile(House)` — celowanie w dom — to samo; wspólny helper w anonimowej przestrzeni (np. `finishFlight(Projectile&, shooter, rules)`), żeby nie dublować.
- `src/sim/src/projectile.cpp:15-90` — anon. namespace — `length(x,y)`, `fromData1e4`, `mulDiv`, `isqrt` — gotowe do `L = |screenEnd − screenStart|`; dodać `heightAt(PositionF)` (dwuliniowo z `Terrain::heightAt(x,y)`, `terrain.hpp:131`, `heightScale1e4` = 300 → `/10000`).
- `src/data/include/kr/data/combat_rules.hpp:61-91` — `ProjectileTypeRules::startOffset[9]`, `ProjectileRules::heightScale1e4` — dane już są; indeks przesunięcia = kierunek strzelca z dirNA na 0, więc `direction + 1` (do potwierdzenia na `Direction` w `direction.hpp`).
- `src/sim/src/world.cpp:378-420` — `World::tick()` — wstawić `updateProjectiles()` po `updateUnits()` (l. 386), przed pętlą komend (l. 388); ADR pkt 2: „Faza 7 pociski po slotach rosnąco”.
- `src/sim/include/kr/sim/world.hpp:466-471` — prywatne metody — deklaracja `updateProjectiles()` przy `sweepUnits()`; implementacja w `projectile.cpp`: `m_projectiles.forEachAlive`, lądowanie gdy `m_tick == fireTick + flightTicks − 1`, potem `m_projectiles.kill(id)`.
- `src/sim/src/animal_steer.cpp:156-160` — `sweepUnits()` — już woła `m_projectiles.sweep()`; nic do zmiany.
- `src/sim/src/snapshot.cpp:64-89` — `ProjectileSnapshot::capture` — czyta `length`, `speed`, `fireTick`; po wycinku `progress` przestaje być stale 1; bez zmian kodu.
- `tests/sim/projectile_test.cpp` — istniejący test C5a — rozszerzyć o `flightTicks`/tik lądowania (kotwica: czas lotu §5 researchu).

Przypisy C5b-1:
- Niezmienniki: `flightTicks = max(⌈L/s⌉, 1)` w `Fixed` raw bez float; `s > 0` gwarantuje walidacja danych (`speed1e4 > speedJitter1e4`). Lądowanie w ticku wystrzału jest możliwe (`flightTicks = 1`), bo faza pocisków idzie po `updateUnits()`.
- Kolejność w ticku: regeneracja HP → grupy → jednostki (ruch, walka wręcz, `fireProjectile`) → POCISKI → komendy → sweep. Jednostka zabita pociskiem w fazie 7 dostaje `DieTask.startTick = m_tick` (`unit_death.cpp:78`), więc nic jej nie zmienia w tym ticku.
- `Pool::forEach` zabrania tworzenia encji w pętli (`pool.hpp:99`); lądowanie nie tworzy pocisków. `m_projectiles.kill(id)` w pętli jest dozwolone (tylko oznacza Dying do sweepu).
- Strumień RNG lądowania: `projectileRandom` ma klucz `(Projectile, slot, nonce = tick, salt 0)` (`projectile.cpp:21-29`). Przy `flightTicks = 1` tick lądowania = tick wystrzału, więc ten sam klucz odtworzyłby ciąg z wystrzału. Rekomendacja: strumień lądowania z `salt = 1` (nowa funkcja obok `projectileRandom`).
- `screenEnd`: cel dociśnięty do `[0, szer−0,01]×[0, wys−0,01]` tylko dla ekranu; `Projectile::target` zostaje nietknięty (research §5, §6). Kafel poza mapą na hit-teście obsługuje `unitAt` (`world.cpp:219`).
- Kamień z wieży: poza zakresem (`ProjectileKind` ma tylko Arrow, Bolt, SlingRock, `combat_rules.hpp:42`).

## Wycinek C5b-2: hit-test, rzut na bliskość, obrażenia, trafienie domu (~125 linii, zapis v11)

- `src/sim/src/projectile.cpp` (nowa funkcja `World::landProjectile`) — wołana z `updateProjectiles()` — skan kafli `⌊x⌋−1..+2` (Y zewnętrznie, X wewnętrznie), `World::unitAt` (`world.cpp:219`, `world.hpp:134`, trzyma jednostkę stojącą lub wchodzącą na kafel), `positionF` (`combat_detect.hpp:25`), `|PositionF − target|² ≤ 1` w int64 raw; najbliższa, remis: pierwsza w skanie (ścisłe `<`).
- `src/sim/include/kr/sim/combat_policy.hpp:26-28` + `src/sim/src/combat_policy.cpp` — nowa `projectileHitTestSkips(const Unit&)` (#23, ADR pkt 16): `owner == kNatureOwner || isDeadOrDying(unit)` (`unit.hpp:461`); wołana w skanie PRZED wyborem najbliższej (pominięta jednostka nie „pochłania” strzały).
- Ta sama logika — rzut na bliskość: `Fixed(1) − min(d,1) > random.unit()` (`random.hpp:83`), `d = length(...)` z anon. namespace; tylko gdy znaleziono jednostkę; porażka → pocisk znika bez skutku (także dla domu).
- Ważność (4a): jednostka znaleziona, `isVisible` (`combat_policy.hpp:28`), `|from − PositionF|² ≤ maxRange²` (`combat.ranged.maxRange100`, `Projectile::from`); wróg: `isEnemy(world, shooterHand, unit.owner)` (`combat_policy.hpp:20`), `ProjectileRules::friendlyFire` (`combat_rules.hpp:85`). Użyć `Projectile::shooterHand`, nie strzelca (może zniknąć, `projectile.hpp:22`).
- Obrażenia: `dmg = roundHalfEven(attack·10000, max(defence·10000 + shield1e4, 10000))`; `attack` z typu jednostki dystansowej danego pocisku (`combat.ranged.types[].projectile == type` → `unitType` → `m_unitDefinitions.stats[...]`, `combat_rules.hpp:46-53`), `defence` i `shield` (`ProjectileRules::shield.unitTypes/factor1e4[kind]`, `:79-82`); `dmg ≥ random.below(101)` → `hit(id, 1, shooterHand)` (`unit_death.cpp:13`, `world.hpp:229`). `below(101)` tylko gdy ważna ∧ (friendlyFire ∨ wróg) (ADR pkt 2).
- `meleeDamage` (`combat_fight.cpp:47-59`) dzieli całkowicie (obcięcie), nie half-even: NIE reużywać. W `sim` nie ma helpera half-even (kopie lokalne: `data/src/movement_rules.cpp:206`, `game/src/mission_terrain.cpp:63`); dodać ~8 linii w `combat_policy.cpp` albo `core`.
- Dom (4b, tylko gdy brak ważnej jednostki): kafel `target.x.roundToInt()` (jak `projectile.cpp:139`); `House` wg kafla — NIE ISTNIEJE (`TileLock::House` nie mówi który). Dodać `World::houseAt(TilePos)` przez `m_houses.forEachAlive` + `m_houseTypes.types[type].plan` (`kHousePlanPositionRow/Column = 3/2`, wzór w `projectile.cpp:172-191`); wróg lub `friendlyFire` → `damageHouse(id, 1, hand)`.
- `src/sim/include/kr/sim/house.hpp:14-28` — `struct House` — brak `damage` ("damage join later", l. 12); dodać `std::int32_t damage = 0` na końcu `visit` (przed `visit` także walidacja `>= 0` przy odczycie).
- `src/sim/include/kr/sim/world.hpp:227-234` + `src/sim/src/` — nowa `World::damageHouse(EntityId<House>, uint16 amount, uint8 hand)`: tylko `damage += amount` (bez `destroyHouse`, bez `maxHealth`: sim nie zna `maxHealth`, jest tylko w `data::houseMaxHealthTable`, `house_types.hpp:93-105`; ADR-0007 w Konsekwencjach: `House::damage`, `destroyHouse` należą do C8b).
- `src/sim/include/kr/sim/world_save.hpp:20` — `kWorldSaveVersion = 10` → `11`; `tests/sim/world_save_test.cpp:~169-179` — dopisać wiersz `SaveVersion{11, <nowy odcisk>}` (odcisk z uruchomienia testu); `world.cpp:494` odczyt domów przechodzi przez `House::visit`, bez zmian w `visitFields`.

Przypisy C5b-2:
- Zapis: C5b-1 nie zmienia układu (`Projectile::visit` ma już `length`, `flightTicks`, punkty ekranu, `projectile.hpp:37-52`). Zmienia go tylko `House::damage` w C5b-2, stąd jedno podbicie do v11. Alternatywa bez podbicia: trafienie domu tylko ze zdarzeniem, bez stanu, ale C8b i tak doda `damage`; rekomenduję pole teraz.
- Wszystkie miejsca szukania jednostek na kaflu: tylko `unitAt` (`world.cpp:219`); wzór skanu prostokąta w `combat_detect.cpp:113-129`; `UnitOccupancy` to cache puli (`world.cpp:212`); `unitAt` czyta go, więc skan nie iteruje po puli jednostek. Odczyt HP: `Unit::hitPoints`, max z `m_unitDefinitions.stats[type].hitPoints` (`unit_death.cpp:18`). Jedyne miejsce obrażeń jednostki: `World::hit`. Dom: zero istniejących funkcji obrażeń.
- Zdarzenia: `world_event.hpp:51` nie ma `ProjectileHit`/`HouseHit`; ADR ich nie wymaga (dźwięk z widoku, pkt 15). Nie dodawać.
- Remisy hit-testu przy `UnitOccupancy`: jednostka stojąca na `next` jest widziana przez `unitAt` tylko na `next`; jednostka idąca ma `PositionF` między kaflami, więc `d` bierze `positionF`, nie kafel. Test C5b z ADR: `friendlyFire = false` + sojusznik → 1 losowanie zamiast 2.

## Pytania otwarte

| Pytanie | Rekomendacja |
|---|---|
| R2 (roadmap `:64`): remis hit-testu przy lądowaniu | ADR pkt 8 i `combat.md:291` już ustalają pierwszą w skanie Y, X; zastosować ścisłe `<` (research: TODO, brak danych z Remake'a) |
| `House::damage` w C5b-2 czy dopiero C8b (roadmap `:88`) | w C5b-2, ze względu na v11; C8b dodaje `destroyHouse` bez zmiany układu |
| Źródło `attack` pocisku (research §6: „Attack_pocisku”) | typ jednostki dystansowej z `combat.ranged.types` dla danego `ProjectileKind` (`combat.md:294`); nie strzelec, który mógł zniknąć |
| `ProjectileRules::maxHitRadius100` (`combat_rules.hpp:88`) | wygląda na promień „≤ 1” hit-testu; zweryfikować w `combat.json`, jeśli = 100, użyć zamiast stałej 1 |
| Salt strumienia lądowania | `salt = 1` (kolizja kluczy przy `flightTicks = 1`) |
| Indeks `startOffset` | `direction + 1` (dirNA = 0); do potwierdzenia na enumie `Direction` |
