# Mapa kodu: budowa świata dla testów scenariuszowych

Tymczasowa. Stan: `main` @ 9ec5af7. Tylko odczyt kodu; wszystko poniżej zweryfikowane w źródle, chyba że oznaczone (niezweryfikowane).

## 1. Składanie `World`

**Konstruktor** `src/sim/include/kr/sim/world.hpp:64`:
`World(Terrain terrain, uint64_t seed, data::HouseTypeTable houseTypes = {}, UnitDefinitions units = {}, PassabilityRules rules = {})`.
Seed bez wartości domyślnej, jest stanem (zapisany i hashowany). Definicje (house types, unit defs, passability rules) NIE są stanem: nie trafiają do save ani hasha (world.hpp:59-63, 548-550).
Bez definicji: brak domów i jednostek (insert zwraca puste id), żaden kafel nie jest przechodni (world.hpp:59-61).

**`buildWorld`** (`src/game/src/application.cpp:570`) jest w anonimowej przestrzeni nazw, więc test go nie wywoła. Robi tylko:
1. `PassabilityRules(assets.terrainKinds, assets.mapElements)` jeśli `mapElementsLoaded`, inaczej puste reguły (:571-574);
2. `World(move(map.terrain), seed, assets.houseTypes, assets.unitDefinitions.value_or({}), rules)` (:575-577);
3. `populateWorld(world, map)` (`original_map.hpp:183`), ostrzeżenie na stderr przy `PopulateFailures != {}` (:578-584).
Wołane z `runApplication` (:956) po `loadStartupAssets` + `loadStartingMap`; seed: `--seed` albo `std::random_device` (:952, 561).

**Pliki ładowane przy starcie** (`loadStartupAssets`, application.cpp:402-471; `kamDir` z `--kam-dir` lub env `KR_KAM_REMAKE_DIR`, brak = błąd fatalny :405-407):

| Plik | Skąd | Brak / zepsuty | Ładowarka |
|---|---|---|---|
| `terrain/terrain_kinds.json`, `terrain_transitions.json` | `options.dataDir` (assets_src) | fatalny | :409-426 |
| `<kam>/data/defines/tiles.json`, `data/Sprites/Tileset.rxx` | KaM | fatalny | :427-441 (tylko render/import mapy) |
| `terrain/overlays.json`, `objects/map_objects.json`, `houses/houses.json`, `players/player_colors.json` | dataDir | brak = ostrzeżenie + degradacja (bez misji / domów / kolorów); zepsuty = fatalny (`acceptDataFile` :259-273, `loadOptionalGameData` :277-312) | |
| `<kam>/data/defines/mapelem.dat` | KaM | ostrzeżenie, `mapElementsLoaded=false` (bez misji, puste reguły przechodniości) | `loadMapObjectAssets` :197-218 |
| `units/movement.json` | dataDir | brak = jednostki nie chodzą; zepsuty fatalny | `loadUnitData` :317-377 |
| `units/units.json` | dataDir | brak = brak jednostek | :330-337 |
| `<kam>/data/defines/unit.dat` + `applyStatPatches(types, dat)` (łatki z units.json `statPatches`) | KaM | brak = ostrzeżenie, brak jednostek | :338-349 |
| `units/combat.json` | dataDir | brak = brak regeneracji HP; zepsuty fatalny | :360-375 |
| `<kam>/data/defines/houses.dat` (`houseMaxHealthTable`) | KaM | brak = domy nigdy nie niszczone | :368-374 |
| Trees_a/Houses_a/Units_a.rxx, pal0.bbm, UI | KaM | tylko render; brak = niewidoczne | :244-253, :379-391 |

`UnitDefinitions` składane (application.cpp:352-359): `makeUnitDefinitions(unitTypes, unitDat, rules.speed)` (`unit.hpp:76`), potem ręcznie `animal, pathCost, walk, group, interaction, outOfTheWay, jam` z `MovementRules`, `combat` z combat.json, `houseMaxHealth`.
Wniosek: zasoby z `assets_src/` (houses/units/movement/combat/terrain_kinds, wszystkie `.json`) wczytują się bez katalogu KaM i bez GL. Z `<kam>` potrzebne tylko: `unit.dat` (statystyki: HP, speed -> `stepTicks`; bez niego `makeUnitDefinitions(types, UnitDatFile{}, {})` daje zerowe staty i brak chodzenia, `mission_units_test.cpp:100-105`) oraz `mapelem.dat` (obiekty blokujące; testy podstawiają `std::array<MapElement, kMapElementCount>{}` = żaden obiekt nie blokuje).
GL/okno: tylko `createWorldSpriteLayer` (:476), `TerrainRenderer::create` (:933), `Window::create` (:928). Budowa `World` nie potrzebuje GL. Brak funkcji "załaduj definicje bez okna": `loadStartupAssets` i `loadUnitData` są w anonimowej przestrzeni nazw i mieszają dane sim z RXX/tilesetem.

## 2. Struktury ustawiania

| Dane | Struktura | `path:line` | Pola kluczowe | Bez pliku .map? |
|---|---|---|---|---|
| Teren | `sim::Terrain` | `src/sim/include/kr/sim/terrain.hpp:87` | `Terrain(w,h)` = płasko, Grass, bez obiektów (:101). Wierzchołki `(w+1)x(h+1)`: `heights` (uint8 0..255), `kinds` (`TerrainKind`); kafle `w*h`: `objects` (id mapelem, 255=brak `kNoObject`), `overlays` (`TileOverlay` None/Dig1-4/Road), `locks` (None/House), `tileBases` (override przechodniości) | tak: `setVertexHeight/Kind`, `setTileObject/Overlay/Lock/Base` (:151-161) przed przekazaniem do `World` |
| Generator | `generateTerrain(TerrainGenParams{w,h,seed})` | `terrain_generator.hpp:9,20` | losowy teren deterministyczny | tak |
| Rodzaje terenu | `enum TerrainKind` | `terrain_kind.hpp:10` | Custom0, Grass1, Moss2 ... Abyss22 ... (numeracja z Remake) | |
| Obiekty/drzewa | brak osobnej struktury: bajt `objects` kafla = id rekordu `mapelem.dat` | terrain.hpp:137,155 | `setTileObject(x,y,id)`; to, czy blokuje, zależy od `PassabilityRules` (`passability.hpp:59`) z `MapElement` | tak, ale `World` nie interpretuje obiektu poza przechodniością |
| Dom | `sim::House` | `src/sim/include/kr/sim/house.hpp:14` | `type` (id `HouseTypeDefinition`), `owner` (<27), `x,y` (kafel 0-bazowy; plan `[3][2]`), `damage`. **Brak zapasów, magazynu, stanu budowy, pracowników** ("Workers and wares join later", house.hpp:10-12). Dom jest zawsze ukończony. | tak: `World::insertBuiltHouse(type, owner, x, y)` (world.hpp:113); nie sprawdza miejsca, nie zmienia wysokości/nakładek; zwraca puste id dla nieznanego typu / pełnej puli |
| Plan domu | `data::HouseTypeDefinition{id,key,scriptId,plan,mine,...}` | `src/data/include/kr/data/house_types.hpp:52` | `plan` 4x4 `HousePlanTile{None,House,Entrance}` | tak: `HouseTypeTable.types.push_back({...})` (`world_save_test.cpp:38-49`) lub `readHouseTypes(houses.json)` (:91) |
| Jednostka | `sim::Unit` | `src/sim/include/kr/sim/unit.hpp:454` | `type` (`UnitType` = id z units.json), `owner` (<27 lub `kNatureOwner=255`), `tile`, `next`, `direction`, `condition`, `hitPoints`, `fishCount`, `group`, `action`, `task` | tak: `insertUnit(type, owner, tile, dir, condition, fishCount=0)` (world.hpp:239) ; wolny kafel, w mapie, znany typ; nie sprawdza przechodniości |
| Grupa | `sim::Group` | `src/sim/include/kr/sim/group.hpp:37` | `owner`, `direction`, `unitsPerRow` (formacja = ten + kierunek), `members` (`[0]` = lider/flaga), `order`, `orderTile`, ... | tak: `insertGroup(owner, dir, unitsPerRow, span<MemberPlacement{type,tile,condition}>)` (world.hpp:53,244); wszystko albo nic (pusta lista, zduplikowany kafel, `unitsPerRow==0` odrzucone) |
| Gracz / ręka | brak struktury `Player`; tylko tablice w `World` | world.hpp:76-88, 558-560 | `setHandController(hand, Human/Ai)`, `setAlliance(hand, other, Ally/Enemy)` (jednostronne; domyślnie wszyscy Enemy, każdy Ally do siebie), `kMaxPlayers=27` (house.hpp:8) | tak |
| Definicje jednostek | `sim::UnitDefinitions` | unit.hpp:30 | `types` (`UnitTypeTable`), `stats`, `stepTicks`, `animal`, `pathCost`, `walk`, `group`, `interaction`, `outOfTheWay`, `jam`, `combat`, `combatTraits`, `houseMaxHealth` | tak: testy ręcznie (`unit_walk_test.cpp:45-59`, `world_save_test.cpp:52-92`) lub `makeUnitDefinitions` + dane z `assets_src/units` |
| Typy jednostek | `data::UnitTypeDefinition` | `src/data/include/kr/data/unit_types.hpp:61` | `id, key, kind (Citizen/Warrior/Animal), datRecord, scriptUnitId, scriptGroupId, passability, groupType (Melee/AntiHorse/Ranged/Mounted), statPatches` | `readUnitTypes(units.json)` (:137) |

Dla scenariusza z nazwami (klucze `key` z `units.json` i `houses.json`) trzeba samemu mapować `key -> id`; `UnitTypeTable::types[i].key`, `HouseTypeTable::types[i].key`, `typeOfScriptUnitId/GroupId`, `HouseTypeTable::typeOfScriptId` (unit_types.hpp:123-124, house_types.hpp:78).

**Ścieżka mapa -> świat** (alternatywa dla ręcznego składania, wymaga `MapFile`): `loadOriginalMap(MapFile, transitions[, MissionScript, MissionTerrainRules])` (`src/game/include/kr/game/original_map.hpp:130,164`) -> `OriginalMap{terrain, look, houses, playerColors, units, groups, groupOrders, alliances}` (:88-97; `MissionHouse/MissionUnit/MissionGroup/MissionGroupOrder/MissionAlliance` :34-82) -> `populateWorld(world, map)` (:183) wstawia aliansy, domy, jednostki i grupy w kolejności pliku, potem rozkazy `SEND_GROUP`. Tekst misji: `data::tokenizeMission(text)` (`mission_script.hpp:65`); `mission_units_test.cpp:107-165` buduje `MapFile` w kodzie (`flatMap`, :133) + syntetyczne `tiles.json` i ładuje skrypt z tekstu, bez żadnych plików KaM. Same `MissionHouse/MissionUnit/MissionGroup` to zwykłe struktury, więc scenariusz może wypełnić `OriginalMap` i zawołać `populateWorld` (publiczne, `kr_game`).

## 3. API w czasie działania

**`World::enqueue(Command)` / `enqueue(hand, Command)`** (world.hpp:69,74; efekt widoczny po `tick()`; kolejność enqueue). Warianty `Command` (`src/sim/include/kr/sim/command.hpp:78`; indeks = format kodeka, tylko dopisywać):

| # | Komenda | Pola |
|---|---|---|
| 0 | `SetVertexHeight` | x, y (wierzchołek), height 0..255 |
| 1 | `AdjustVertexHeight` | x, y, delta |
| 2 | `SetVertexKind` | x, y, kind |
| 3 | `OrderGroupWalk` | group, tile (wierzchołek), `optional<Direction>` |
| 4 | `OrderGroupHalt` | group |
| 5 | `OrderGroupFormation` | group, `int8 turnSteps` (x45 st.), `int16 rowDelta` |
| 6 | `OrderGroupAttackUnit` | group, target (`EntityId<Unit>`) |
| 7 | `OrderGroupAttackHouse` | group, house (`EntityId<House>`) |
| 8 | `OrderGroupStorm` | group |

Edycje terenu bez ręki (`kNoHand=255`); rozkazy grup wymagają `enqueue(hand, ...)`, ręka musi być właścicielem żywej grupy i `acceptsGroupOrder` musi przepuścić źródło z kontrolera ręki (world.hpp:67-75; bramka `group_order_gate.hpp`). Zakolejkowane komendy aplikowane są **na końcu następnego ticka**. `IssuedCommand{hand, command}` (command.hpp:86); kodek `encodeCommands/decodeCommands` (`command_codec.hpp:17,21`) - gotowy format skryptu ticków/replayu.

**Rozkazy bezpośrednie** (poza kolejką, między tickami): `orderGroupWalk(id, tile, dir, OrderSource)` (world.hpp:195), `orderGroupHalt/Formation/AttackUnit/AttackHouse/Storm` (:205-225), `walkUnit(id, route)` (:133), `walkUnitTo(id, RouteGoal)` (:141), `hit(id, amt, hand)`, `kill`, `damageHouse`, `destroyHouse`, `fireProjectile` (:249-273). Testy używają ich do rozkazów o zadanym ticku przez pętlę `for i... if (i==15) world.orderGroupWalk(...); world.tick();` (`group_order_test.cpp:580-596`).

**Dodawanie bytów po konstrukcji:** `insertBuiltHouse`, `insertUnit`, `insertGroup` (patrz wyżej; tylko te trzy; przed lub po tickach). Teren: tylko przez komendy 0-2 po konstrukcji (`World` nie wystawia mutowalnego `Terrain`; `terrain()` const). **Brak API zmiany zapasów/zawartości domu** - nie ma takiego stanu. Brak API usuwania/przesuwania jednostek poza `kill`.

**Odczyt:** `units()/groups()/houses()/projectiles()` (`Pool<T>`, `forEach` po slotach, `.get(id)`), `unitAt(tile)`, `houseAt(tile)`, `tickCount()`, `terrain()`, `lastEvents()` (`WorldEvent`, nie stan), `unitSnapshot()`, `lastTerrainDirty()`.

**Hash stanu:** `World::hashState(core::StateHasher&)` (world.hpp:303, world.cpp:612) -> `StateHasher::value()` (`src/core/include/kr/core/state_hasher.hpp:26,57`; FNV-1a 64-bit). Test-helper: `kr::sim::test::hashOfState(world)` w `tests/sim/archive_helpers.hpp:20` (także `saveState/loadState`). Hash obejmuje tick, seed, kontrolery rąk, aliansy, teren, JamMeter, domy, jednostki, grupy, pociski (world.hpp:293-299); nie obejmuje definicji, kolejki ani cache.

**Zapis/odczyt:** `saveWorld(const World&) -> vector<byte>` i `loadWorld(span<const byte>, World&) -> core::ReadError` (`src/sim/include/kr/sim/world_save.hpp:22,27`); `loadWorld` zachowuje definicje świata docelowego, odrzuca nieznaną wersję (`kWorldSaveVersion=18`, :20), niepoprawny stan, zostawia świat bez zmian przy błędzie; odrzuca kolejkę. `worldSchemaFingerprint(world)` (:32). Plik: nagłówek `KRWS`.

**Testy budujące `World` / tickujące** (wszystkie sami składają świat w kodzie, wzorzec `makeWorld()` + `place(...)`):

| Plik | Jak |
|---|---|
| `tests/sim/unit_walk_test.cpp:45-76` | `UnitDefinitions` ręcznie (3 typy, stepTicks), `PassabilityRules` z `terrain_kinds.json` (`KR_TERRAIN_ASSETS_DIR`) + puste `MapElement[]`, `World(Terrain(10,10), seed, {}, defs, rules)`, `insertUnit`, `walkUnit`, pętla `tick()` |
| `tests/sim/world_save_test.cpp:38-112` | domy + jednostki + grupy ręcznie, `saveWorld/loadWorld`, hash |
| `tests/sim/group_order_test.cpp` (`placeGroup`, `makeWorld`) | `insertGroup`, `orderGroupWalk`, 200 ticków, determinizm: dwa przebiegi -> te same wektory hashów (:580-596) |
| `tests/sim/{push,interaction,animal,combat_*,projectile,storm_state,slot_trade,pathfinder,house,unit,world,state_archive}_test.cpp` | te same wzorce (niezweryfikowane szczegółowo) |
| `tests/game/mission_units_test.cpp:60-165` | dane z `assets_src` (`houses.json`, `units.json`, `map_objects.json`), `flatMap` + tekst misji + `loadOriginalMap` + `populateWorld`; testy z `KR_KAM_REMAKE_DIR` używają prawdziwych `unit.dat`, `mapelem.dat`, mapy kampanii i robią `SKIP` bez zmiennej (:490, 571, 784) |
| `tests/game/{mission_houses,original_map,group_attack,group_march}_test.cpp` | misje/rozkazy (niezweryfikowane szczegółowo) |

Definicje makr w `tests/CMakeLists.txt`: grupa `sim` (:83-85) ma tylko `KR_TERRAIN_ASSETS_DIR`, `KR_UNITS_ASSETS_DIR`; grupa `game` (:161-166) dodatkowo `KR_OBJECTS_ASSETS_DIR`, `KR_HOUSES_ASSETS_DIR`, `KR_PLAYERS_ASSETS_DIR`, `KR_TERRAIN_KINDS_PATH`, `KR_TERRAIN_TRANSITIONS_PATH`. Testy GPU w osobnych plikach wykonywalnych (`kr_render_gpu_tests`, `kr_game_gpu_tests`); `sim` i `game` (poza `*_gpu_test`) nie wymagają okna.

## Luki istotne dla loadera scenariuszy

- Brak zapasów/zawartości domu, stanu budowy, pracowników, towarów, ekonomii w `sim` (House ma tylko type/owner/x/y/damage). Scenariusze "dom z towarem" nie mają gdzie się zapisać do czasu rozbudowy `sim`.
- Brak wspólnej funkcji "wczytaj definicje bez okna": logika w `application.cpp` (anonimowa przestrzeń nazw) miesza dane sim z RXX; testy kopiują składanie `UnitDefinitions` ręcznie. Loader scenariuszy wymaga jej wyodrębnienia (np. do `kr_game`).
- Komendy nie mają pola ticka: harmonogram "rozkaz w ticku N" robi się pętlą wywołań `enqueue` + `tick()`; efekt dopiero po ticku N+1 w ramach tego ticka (na jego końcu).
- Nie sprawdzone (budżet): `game_session.cpp` / `fixed_step_loop` (jak gra aplikuje komendy i ticki), `WorldEvent`, `MapElement` pola, `GroupOrderContext`/bramka, `Pool` API.
