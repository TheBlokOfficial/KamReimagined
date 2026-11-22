# Inwentaryzacja kodu pod fazę 3 (Gospodarka)

main `dae80a9`, zapis `kWorldSaveVersion = 18` (`src/sim/include/kr/sim/world_save.hpp:20`). [V] sprawdzone, [?] nie.

## 1. Co istnieje
- `sim/house.hpp:14-34` `House{type,owner,x,y,damage}` — tylko gotowy dom; bez robotnika, towarów, budowy [V]
- `data/house_types.hpp:52-79`, `assets_src/houses/houses.json` — 30 slotów skryptowych (26 pusty), plan 4x4, `mine`, koszt tylko rynku [V]
- `data/house_dat.hpp:37-111` — `houses.dat`: `wareInput/Output[4]`, stosy `supplyIn/Out`, Work1..5; nieużywane przez sim/grę [V]
- `sim/world.cpp:304,356`, `world.hpp:258` — `insertBuiltHouse`, `destroyHouse`, `damageHouse`: domy zniszczalne (ADR-0011), brak sprawdzenia miejsca [V]
- `units.json` — 36 typów; 14 cywilów (serf, woodcutter, miner, animal_breeder, farmer, carpenter, baker, butcher, fisher, builder, stonemason, smith, metallurgist, recruit) [V]
- `sim/unit.hpp:454-526` `Unit`; `:272` `UnitAction` (Stay,Walk,Steer,Fight,AbandonWalk,Storm); `:387` `UnitTask` (No,Vanish,MemberOrder,Die) — zero zachowania cywila: stoi [V]
- Głód: `Unit::condition` ustawia tylko misja (`game/mission_units.cpp:231-393`), sim go nie zmniejsza [V]
- Towary: brak enumu, danych, magazynu, stanu gracza [V]
- Drogi: `sim/terrain.hpp:19-28` `TileOverlay::Road` — nakładka bez właściciela; wpływ tylko `passability.cpp:120-134` (wilki/kraby); `pathCost.offRoad=25` (`movement.json:3`) wczytane, nieużywane (`pathfinder.hpp:118`) [V]
- Pola: obiekty terenu (etapy w `map_objects.json`), bez stanu czasu/wzrostu [V]
- Misja: `data/mission_script.hpp:27-71` tokenizer generyczny; użyte w `game/mission_terrain.cpp:153-224`: SET_CURR_PLAYER, SET_UNIT, SET_GROUP, SET_UNIT_BY_STOCK, SET_UNIT_FOOD, SET_GROUP_FOOD, SEND_GROUP, SET_HOUSE, SET_STOCK (dom + 3 kafle drogi, `:297`), SET_STREET (`:415`), SET_FIELD(_STAGED), SET_WINEFIELD(_STAGED), SET_MAP_COLOR, SET_RGB_COLOR, SET_ALLIANCE [V]
- Misja, reszta: każda inna komenda jest parsowana i cicho pomijana (brak gałęzi w `apply`, `:151-205`), np. SET_HOUSE_DAMAGE, ADD_WARE*, BLOCK_*, SET_TRADE [V mechanizm; nazwy z wiedzy o formacie, ?]
- UI: 4 zakładki (`game/panel_layout.hpp:37-46`, `panel_ui.cpp:18-74`); klik tylko czyści zaznaczenie (`game_input.cpp:110`); brak stron Build/Ratios/Stats [V]
- Panel domu: `ui/house_panel.hpp:17-43`, `game/house_panel.hpp:19` — nazwa, flaga, pasek zdrowia; bez towarów/robotnika [V]
- Zapis: `World::visit` (`world.hpp:300`) obejmuje domy, jednostki (cały `Unit::visit`, `unit.hpp:504`), teren z nakładkami i lockami; wersja 18, bez migracji (`world_save.hpp:25`); `hashState` `world.cpp:612` [V]

## 2. Punkty rozszerzeń
- `sim/pool.hpp:31-232` — `Pool<T>` — pule ze stabilnym `EntityId`, `forEachAlive`, `sweep`, własne `visit`
- `sim/world.hpp:105,119-121` — `houses()/units()/groups()/projectiles()` — pule; stan per gracz dodać w `World::visit` i `hashState`
- `sim/world.cpp:432-474` — `World::tick` — kolejność: regen HP, grupy, jednostki, pociski, komendy `m_pending`, sweep, passability, snapshot; brak faz domów/logistyki/konstrukcji (ADR-0002 pkt 2, krok 4; kadencja Q-T4 otwarta)
- `sim/unit_walk.cpp:192-262` — `updateUnits/updateUnit` — dispatch po wariancie akcji; nowe zadania cywila = nowe alternatywy `UnitTask` na końcu
- `sim/unit.hpp:30-72` — `UnitDefinitions` — definicje z danych, w tym `stepTicks` także dla cywili
- `sim/command.hpp:78-80`, `command_codec.hpp` — `Command` (9 alternatyw, indeks = format kodeka) — dopisywać na końcu; `World::enqueue(hand,cmd)` `world.hpp:74`; `apply` `world.cpp:482`, `group_order.cpp:459-492`
- `sim/world_event.hpp:94-95` — `WorldEvent` (9 alternatyw) — kanał w górę; są `HouseDamaged/HouseDestroyed`; konsumenci `game_session.cpp:36`, `game_input.cpp:67`
- `sim/passability.cpp:53-134`, `terrain_dirty.hpp` — cache przejezdności z `TerrainDirty` — tędy wchodzą nowe blokady (place, pola)
- `sim/terrain.hpp:19-37,157` — `TileOverlay`, `TileLock{None,House}`, `setTileOverlay` — drogi/dig; właściciela kafla dodać w `Terrain::visit`
- `sim/pathfinder.hpp:118` — `RouteGoal`, koszty `pathCost` — miejsce na ścieżki "tylko drogi" tragarzy
- `data/*_types.hpp`, `movement_rules.hpp`, `combat_rules.hpp` — rejestry danych JSON + `.dat`; nowe pliki (towary, receptury, koszty) wzorem `houses.json` (błędny plik = błąd startu, `overview.md:77-79`)
- `game/mission_terrain.cpp:151-205` — if-łańcuch komend misji; `original_map.hpp:183` `populateWorld` wstawia do `World`
- `game/panel_layout.hpp:37-46`, `panel_ui.cpp`, `ui/house_panel.hpp` — miejsce na strony zakładek i panel domu
- `render/world_sprite_layer.hpp:24` `HouseDrawItem` — budowany w `game` (filtr mgły); budowa/ogień/dym = nowe pola

## 3. Luki i ryzyka
- Luki ADR-0007: robotnik i stany Idle/Work, dym, towary w domach, budowa (maska), `SET_HOUSE_DAMAGE` i "ostatni dom" skryptu, ogień, rynek, `EnsureWalkable` (267 kafli kampanii bez progu `hpWalking`, także drogi), właściciel kafli, dom jako widzenie, śnieg
- Luki ADR-0008: ruch zwierząt jest, brak głodu, przypisania obywateli do domów, myśli, paska HP cywili
- Brak w ogóle: towary i magazyn, zlecenia dostaw, tragarze, place budowy, budowa dróg i pól przez gracza, komendy gospodarcze, strony Build/Ratios/Stats
- Ryzyko: `group_combat.cpp:25`, `combat_detect.cpp:148`, `combat_fight.cpp:102` zakładają `UnitKind::Warrior`; `checkForEnemy` biegnie dla każdej jednostki (`unit_walk.cpp:217`) — zachowanie cywila w walce niezweryfikowane [?]
- Ryzyko: `insertBuiltHouse` wstawia dom gotowy i bez walidacji; budowa gracza potrzebuje drugiej ścieżki zachowującej inwariant "kafel House <=> dom"
- Ryzyko: `destroyHouse` kończy tylko marsze `WalkAction::house`; robotnik, towary i dostawy w drodze wymagają sprzątania
- Ryzyko: nowe pola `House/Unit` i alternatywy wariantów = bump `kWorldSaveVersion` (stare zapisy odpadają); warianty tylko dopisywane
- Ryzyko: droga bez właściciela i bez wpływu na prędkość; brak reguły dla cywili
- Ryzyko: brak harmonogramu terenu (ADR-0002 krok 2, ADR-0004) — wzrost pól potrzebuje nowej fazy ticku
- Ryzyko: logistyka musi iterować po slotach puli (determinizm); kadencja otwarta (Q-T4)
- Ryzyko: reguła "dane w plikach" — przed kodem trzeba założyć pliki towarów i receptur
