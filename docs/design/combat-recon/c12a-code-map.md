# C12a: mapa kodu (render: klatki Work/Die, zwłoki)

Stan: `main` po C1a-C2b (89498d9). Spec: ADR-0011 pkt 15; combat.md E16 (422-461, wiersz `render` l.458). Ścieżki od `src/`.
Wniosek wstępny: strona `sim` jest GOTOWA (animId = Die, animStep, zdarzenia). Renderer czyta klatkę z danych, więc
`Work` i `Die` działają bez nowego kodu wyboru akcji; C12a to głównie weryfikacja i drobne luki (niżej).

## Skąd klatka jednostki (łańcuch)

- `sim/include/kr/sim/unit.hpp:298-300` — `animationOf(StayAction)` zwraca `action.anim` — jedyne źródło `animId`; `Walk`/`Steer` stałe `Walk` (l.301-306)
- `sim/src/snapshot.cpp:48-49` — `UnitSnapshot::write` — `animId[slot] = animationOf(unit.action)`, `animStep[slot] = unit.animStep` — bez zmian
- `sim/src/world.cpp:414` — koniec `tick()`: `swap` + `m_currentSnapshot.capture(m_units, 0)` — snapshot po aktualizacji ticku
- `game/src/unit_sprites.cpp:48-74` — `poseOf` — `current.animId/animStep/direction[slot]` (l.70-72); zapasowo `animationOf(unit.action)` (l.55) — bez zmian
- `game/src/unit_sprites.cpp:132-151` — `placementOf` — `drawnAction` (l.143, tylko ryba zmienia akcję), `record->anim(pose.action, pose.direction)` (l.144), klucz sortowania z klatki stojącej `stillStep(loop, stillFrames[dir])` (`data/src/unit_types.cpp:478`) — dla `Die` z pętli Die; bez zmian
- `game/src/unit_sprites.cpp:162-179` — `addUnit` — `loopStep(loop, animStep)` = `steps[step % count]` (l.85-87), `count==0` -> brak sprite'a (-1, rysunek pomijany) — tu wchodzi `Work`/`Die`
- `game/src/unit_sprites.cpp:270-334` — `buildWorldDrawList` — jednostki przez `forEachAlive` (l.283, `orderByOwner` l.223-236); zwłoki są ŻYWE w puli aż do `vanish`, więc rysują się same
- `game/src/game_session.cpp:34-38,59-63` — `simulateTick`, `draw` — `m_world.tick()` jedyne wywołanie; `lastEvents()` NIE jest tu jeszcze czytane

## Jak działa Die po stronie sim (to, na czym stoi render)

- `sim/src/unit_death.cpp:75-78` — `startDying`: `StayAction{anim=Die, animate=true}`, `animStep = 0`, `dieTicks == 0` -> `removeUnit` od razu
- `sim/src/unit_walk.cpp:155-157,209-219` — w ticku T śmierci `updateDying` kończy update (animStep=0); od T+1 `++animStep` raz na tick (`animated`, bez podwójnego wzrostu przy kroku, l.213)
- `sim/src/unit_death.cpp:97-104` — przy `tick - startTick >= dieTicks` -> `removeUnit` (zdarzenie `UnitRemoved` l.108-111, potem `vanish`); `dieTicks = dieCount[dir] = Count(Die, dir)` (`data/src/unit_types.cpp:463`)
- Wynik: klatki 0..Count-1 po jednej na tick, bez zawinięcia `% count` i bez wiszącej ostatniej klatki; jednostka znika (slot `Dying`, `sweep`) w ticku T+Count. Zwłoki NIE mają stałej klatki końcowej: znikają od razu po ostatniej.
- Zwierzę: `VanishTask`, `anim` zostaje `Walk` (`unit_death.cpp:40`) — znika bez animacji Die (zgodnie z oryginałem wg `unit_death.cpp`; patrz niejasności).

## Zdarzenia (opcjonalnie dla renderu)

- `sim/include/kr/sim/world_event.hpp:18-43` — `UnitDied`, `UnitRemoved`, `GroupDied`; `world.hpp:243` `lastEvents()` (span, czyszczone na początku ticku, nie stan)
- Znikanie zwłok po `UnitRemoved` NIE wymaga konsumpcji zdarzenia: jednostka znika z puli, `buildWorldDrawList` jej nie widzi, `poseOf` ma zapas po `generation` (l.52). Zdarzenia są dla audio/UI (C11b), nie dla renderu klatek.

## Luki i miejsca zmian C12a

1. `Work`: nic w `sim` jeszcze nie ustawia `Work` (poza testem `tests/game/unit_sprites_test.cpp:389-399` i rybą). `FightAction` -> `Work` dochodzi z C3a (E16 l.446). Render nic nie dodaje; `loopStep` zapętla `Work` poprawnie.
2. `Die` bez pętli: `% count` jest nieszkodliwe, bo `animStep < Count` (wyżej). Nie dodawać obcinania ani trzymania ostatniej klatki bez decyzji (zmieniłoby czas życia zwłok).
3. Wybieranie zwłok: `game/src/unit_pick.cpp:41-44` `isPickableUnit` = `isAlive && owner != Nature`; zwłoki (`DieTask`) są żywe w puli, więc dałoby się je kliknąć. Oryginał: UID pomijane dla `uaDie`/`uaEat` (`docs/research/kam-remake/unit-render.md:27`). Dopisać `!isDeadOrDying` (z `sim`) w `isPickableUnit` — wspólne z C11b/C11a, uzgodnić właściciela.
4. Teksty: `tests/game/unit_sprites_test.cpp` (l.389-399, 546-551) — dopisać przypadek `Die`: `animId=Die`, `animStep` w zakresie `Count`, klatka = `steps[animStep]`.
5. `render`: `world_sprite_layer.cpp` rysuje gotowe `WorldDrawList` (sprite + `spriteWithTeam`); brak potrzeby zmian w `render` dla klatek (brak `animId` w tym module poza `terrain_atlas.cpp`, inna sprawa). Zmiany `render` zaczną się dopiero przy C12b (pociski).

## Niejasności

- Czy zwłoki w oryginale mają trzymać ostatnią klatkę przez czas: ADR pkt 10/15 mówi, że nie (zamknięcie po `dieTicks`); nie sprawdzono r16397.
- Zwierzę ginie bez animacji Die: potwierdzić w ADR-0011 pkt 10 (nie czytano).
- `isPickableUnit` (luka 3) — czy należy do C12a, czy C11a/C11b.
