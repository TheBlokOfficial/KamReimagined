# C6: mapa kodu (FightAction dystansowa, ADR-0011 pkt 6)

Stan: HEAD 18c99b8. Źródła: ADR-0011 pkt 6-8, `docs/design/combat.md` E7, research `combat-fight.md` §2, §3.2, §5 i `combat-projectiles.md` §3-§4.

## Miejsca zmian

- `src/sim/src/combat_fight.cpp:142-148` — `World::updateFight` — wejście walki — usunąć bramkę R1-1 (`isRangedUnit` -> `endFight`), rozgałęzić na nową funkcję cyklu dystansowego (np. `updateRangedFight`); melee od l. 149 bez zmian.
- `combat_fight.cpp:157-162` — lambda `engaged` — walidacja — dla dystansowego zamiast `inMeleeReach`/`canStepDiagonal(next)`: `withinRangedRange(*this, unit, opponent->logicalTile())` (`combat_detect.cpp:162`, 16 <= d² <= 120) plus `fullyRevealed(unit.owner, opponent->next)`; reszta warunków 1-3 i 6 jak dziś.
- `combat_fight.cpp:164-181` — zmiana celu — dla dystansowego: obrót od razu (`directionTowards`), `delay = kNoDelay`, `animStep` BEZ resetu (melee resetuje przy `animStep % cycle <= strikeStep`, l. 177).
- `combat_fight.cpp:182-191` — obrót na kroku 0 i wierzchołek — dystansowy: bez `holdFightVertex` (wierzchołek tylko melee, ADR pkt 5).
- nowy kod w `combat_fight.cpp` — cykl: krok 0 i `delay == kNoDelay` -> `delay = aimMin + below(aimRandom)` (strumień `combat`); `delay > 0` -> `--delay`, return bez `++animStep`; krok `aimSoundStep` -> zdarzenie `RangedAim`; krok `firingStep` -> `lastShotTick = m_tick`, `fireProjectile(id, fight.opponent, projectile)`, `delay = kNoDelay`; potem `++animStep`. Parametry: `m_unitDefinitions.combat.ranged.types` (`data::RangedUnitRules`, `combat_rules.hpp:46`), szukane po `unitType` jak `projectile.cpp:342`. `cycle` z `combatTraits[].workCount[direction]` (l. 151-154).
- `combat_fight.cpp:96-99` — `fightEnemy` — start walki — dla dystansowego `animStep` = `(firingStep + (tick - lastShotTick)) mod cycle`, gdy `lastShotTick != 0` i `tick - lastShotTick < cycle` (ochrona przed nadużyciem szybkostrzelności), inaczej 0.
- `combat_fight.cpp:135-140` — `endFight` — dla dystansowego z `MemberOrderTask`: `direction = faceDir` przed `stand()` (research §2 "Koniec").
- `src/sim/include/kr/sim/unit.hpp:277-330` — `MemberOrderTask` — dopisać `std::uint32_t lastShotTick = 0` na końcu `visit` (miejsce według `combat.md:67`; `Unit` odrzucone w `combat.md:80`). ZMIANA ZAPISU.
- `src/sim/include/kr/sim/world_save.hpp:20` — `kWorldSaveVersion = 12` -> 13 (+ odcisk schematu, `tests/sim/world_save_test.cpp`).
- `src/sim/include/kr/sim/world_event.hpp:44-51` — `WorldEvent` — dopisać `RangedAim{unit, type}` na końcu wariantu (zdarzenia poza zapisem, ADR pkt 15).
- `src/sim/src/unit_walk.cpp:193` — bramka co 6 ticków — punkt 2 z przeglądu (niżej).
- `src/sim/src/combat_policy.cpp:50-57` — `rangedMaySearch` — S9: dziś `faceDir == direction`; ADR pkt 4 dodaje wyjątek `faceDir == dirNA` (C10a); `MemberOrderTask::faceDir` nie ma wartości NA.
- `combat_fight.cpp:104-106` i `projectile.cpp:76-85` — `movement()` — patrz rozstrzygnięcie.

## Wycinki (po <= 150 linii produkcyjnych)

| Wycinek | Zakres | Linie | Zapis |
|---|---|---|---|
| C6a | `updateRangedFight`: walidacja, celowanie, strzał, `RangedAim`, zmiana celu z obrotem; usunięcie R1-1 | ~100 | bez zmiany |
| C6b | `lastShotTick` w `MemberOrderTask`, ustawianie przy strzale, przeładowanie w `fightEnemy` | ~40 | **v13** |
| C6c | `endFight` -> `faceDir`; punkty 1 i 2; `dirNA` w S9, jeśli zdecydowane | ~40 | bez zmiany (chyba że `dirNA` zmieni `Direction`) |

C6a nie wymaga `lastShotTick`; po nim łucznik strzela z pełnym czasem celowania po każdym wejściu w walkę (bez ochrony przed nadużyciem).

## Wspólne z C7a

- `unit.hpp` (`MemberOrderTask::visit`) i `world_save.hpp` (wersja): oba wycinki dopisują pola (`combat.md:67`: `targetUnit`, `current` itd. po stronie C7a). Jeden numer v13 na oba albo drugi scalany bierze v14; do uzgodnienia przy scalaniu.
- `combat_fight.cpp:93-95` (`fightEnemy` ustawia `attackingUnit`) — C7a (śledzenie celu) może tu sięgać.
- `group_order.cpp:505-540` (rozkaz `Fight` -> `fightEnemy`, l. 539 `holds FightAction`), `group_combat.cpp:60-62, 139-185` (ofiary dystansowe, pomoc łuczników), `world.hpp` (deklaracje). C6 ich nie zmienia, ale ich zachowanie zależy od tego, że dystansowy zostaje w `FightAction`.

## Inne miejsca wywołań do przeglądu

- `unit_walk.cpp:234-236, 249` (animStep w walce rośnie tylko w `updateFight`), `occupancy.cpp:38` (wierzchołek: dystansowy `vertexKind = 0`), `unit_interaction.cpp:808` (`FightAction` blokuje wymianę), `group_order_gate.cpp:6` (`ranged || !inFight`), `combat_policy.cpp:42-48` (`canInterruptAction`: `forced && ranged` już jest).
- `tests/sim`: brak testów FightAction dystansowej (grep); C27-C32 z `combat.md:241-245` są do napisania.

## Rozstrzygnięcie: pęd w AbandonWalkAction

`movement()` (`projectile.cpp:76-85`) daje 0 dla wszystkiego poza `WalkAction` w kroku. Research `combat-projectiles.md:87` mówi, że `V` jest niezerowe tylko gdy akcja `WalkTo` faktycznie idzie albo przy szturmie; `AbandonWalk` nie jest tam wymieniony. Wniosek (wnioskowany, nie zweryfikowany, bo źródło `RU:443-462` jest w Remake'u): zostaje 0, bez zmiany kodu. Do dodania dopiero przy szturmie (C10, `StormAction`).

## Punkty z przeglądu sesji 45

1. Zmiana celu w `FightAction` (`combat_fight.cpp:164-181`) nie ustawia `attackingUnit` w `MemberOrderTask` ani nie wzywa ofiary (`fightEnemy` robi oba: l. 93-95, 104-106). Research `combat-fight.md:163` opisuje tę ścieżkę tylko jako `OnPickedFight`, `Locked`, `delay = -1`; nie wspomina o `attackingUnit` ani o wezwaniu ofiary. Sugeruje to, że obecny kod jest zgodny z Remake'em, ale research milczy. **Pytanie otwarte**, nie zgaduję.
2. Brak `¬inFight` przy `unit_walk.cpp:193`. ADR pkt 4 i `combat.md:162` wymagają go (walka z cywilem się nie liczy). Dziś jest zbędny: melee w `FightAction` jest `locked`, więc `canBeInterrupted` odrzuca; łucznik w walce nie przechodzi `rangedMaySearch` (wymaga `StayAction`). Staje się istotny tylko gdy C6 zrobi dystansową walkę przerywalną dla szukania; wtedy dodać `!memberInFight(...)` (`group_combat.cpp:95`) w jednym miejscu, `checkForEnemy` (`unit_walk.cpp:262`). Rekomendacja: dodać w C6c dla jawności, bez wpływu na zachowanie.

## Ryzyka

- `fightEnemy` zawsze zeruje `animStep` (l. 99): ścieżka przeładowania musi to nadpisać dla dystansowych.
- `lastShotTick == 0` znaczy "nie strzelał"; strzał w ticku 0 jest nieodróżnialny (research tak samo).
- `fireProjectile` zwraca `{}` przy `t = 0` lub pełnej puli; cykl i `lastShotTick` biegną mimo to (losowanie wystrzału już zużyte, ADR pkt 1).
- Pułapka Rogue: `delay = 0` z losowania zostaje 0 do strzału (nie redraw w tym cyklu); `delay` jest `int8` z walidacją <= 15, zgodnie z `aimMin + aimRandom - 1 <= 15`.
- Kierunek strzelca musi być obrócony na cel przed `fireProjectile` (przesunięcie startu pocisku zależy od `shooter->direction`, `projectile.cpp:228`).
