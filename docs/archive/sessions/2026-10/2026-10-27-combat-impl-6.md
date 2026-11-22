# 2026-10-27: sesja 44, walka, część 6

## Zakres

- W zakresie: według [raportu sesji 41](2026-10-27-combat-impl-5.md), „Następne briefy”: mapy kodu C5b, C8a i C12b,
  potem implementacje C5b (dwa wycinki), C8a (dwa wycinki) i C12b. Wycinek implementera ≤ ~150 linii produkcyjnych
  i jedno zachowanie (decyzja użytkownika z sesji 41). Punkty [ADR-0011](../../../decisions/0011-combat.md) 8, 13 i 15.
- Poza zakresem: C6, C7a i dalej, `standard2`, sesja przeglądowa.

## Zrobione

- Mapy kodu, `61e132d`: [c5b](../../recon/combat-recon/c5b-code-map.md), [c8a](../../recon/combat-recon/c8a-code-map.md),
  [c12b](../../recon/combat-recon/c12b-code-map.md).
- Research renderu pocisku, `c4e933c`: [combat-projectiles.md](../../../research/kam-remake/combat-projectiles.md),
  sekcja 11 (kierunek klatki, klucz sortowania, łuk bez skali).
- C5b-1, `e7063d6`, scalenie `2be29be`: pola lotu przy wystrzale (`screenStart/End`, `length`, `flightTicks`), faza
  `World::updateProjectiles` po `updateUnits`, lądowanie; `src/sim/src/projectile.cpp`, `world.cpp`.
- C5b-2, `36749a7`, scalenie `7f82b46`: `landProjectile` (hit-test bez zwierząt i zwłok #23, rzut na bliskość,
  obrażenia z zaokrągleniem half-even), `House::damage`, `World::houseAt`, `World::damageHouse`,
  `projectileHitTestSkips`; `projectile.cpp`, `world.cpp`, `house.hpp`, `combat_policy.*`. Zapis v11.
- C12b, `006b351`, scalenie `ac0a9aa`: pociski w locie z pętli `Special` typu strzelca; `ProjectileSnapshot` z polami
  `fromX/Y`, `targetX/Y`, `travelled`; `src/game/src/projectile_sprites.cpp`, `unit_sprites.cpp`, `snapshot.*`.
- C8a-1, `f16580f`: `RouteGoal` „dom” (zasiew A* wokół komórek domu, koniec w promieniu euklidesowym), `WalkAction::house`,
  `walkUnitTo(id, house, distance100)`, `routeGoalOf`; `house_cells.hpp`, `pathfinder.*`, `unit_walk.cpp`,
  `unit_interaction.cpp`.
- C8a-2, `d430ddd`, scalenie `c45fb84`: `AbandonWalkAction` (dokończenie kroku i postój), `World::abandonWalk`,
  `canInterruptAction`; `src/sim/src/abandon_walk.cpp`, `unit.hpp`, `unit_walk.cpp`, `combat_policy.cpp`. Zapis v12.
- ADR-0011 pkt 13: korekta zapisu o heurystyce A* dla celu „dom”.

## Log decyzji

- Mapa kodu także dla C12b (brak briefu w raporcie 41): moduły `render`/`game` są duże, implementer nie szuka sam.
- C8a: cel domu jako `EntityId<House>` w `WalkAction` (opcja A mapy) — opcja B gubi cel domu po obejściu przeszkody.
  Metryka euklides. Dwa wycinki na jednej gałęzi; v12 podbija C8a-2.
- C5b: `House::damage` i `damageHouse` (bez `destroyHouse`) w C5b-2, nie w C8b — trafienie domu z łuku należy do
  ADR pkt 8, a jedno podbicie do v11 obejmuje oba. `attack` pocisku z typu jednostki dystansowej (strzelec mógł
  zginąć). Strumień RNG lądowania `salt = 1`. R2: remis hit-testu ścisłe `<` (pierwsza w skanie Y, X).
- C12b według researchu §11: kierunek z wektora ekranowego, klatka z `travelled/maxRange`, klucz sortowania Y toru
  w kaflach, łuk bez skali (`heightScale1e4` zbędne), bez płynnego ruchu (ADR pkt 15). Bez osobnego design review:
  szczegół pkt 15 już przejrzanego ADR-u, wygląd sprawdza użytkownik.
- C12b: snapshot niesie `travelled`, ułamek klatki liczy `game` z jednego `ranged.maxRange100` (dane mają jeden zasięg
  dla wszystkich typów). Wektor zerowy: pocisk niewidoczny.
- C5b-1 i C12b scalone od razu po zielonym szybkim zestawie agenta (800/800, 801/801, fingerprint bez zmian), żeby
  następne wycinki ruszały z `main`.
- C8a-1 i C5b-2 wróciły `partial` przy ~100k tokenów, z kodem przed buildem; dokończenie przez nowego agenta (~40k),
  nie kontynuację.
- Scalenie C8a: konflikt tylko w `kWorldSaveVersion` i tabeli fingerprintów; v11 `0xB53C'C27C'3C06'3E8F` z C5b-2,
  v12 przeliczony po scaleniu `0x1EA6'BB66'443E'A6ED`.
- deviation: `verifier` po konflikcie scalenia — build i szybki zestaw uruchomiłem sam, bo i tak był potrzebny do
  odczytu fingerprintu.

## Decyzje użytkownika

- Brak nowych.

## Otwarte

- Implementery `sim` przy limicie ~150 linii nadal dochodzą do ~100k tokenów (C8a-1, C5b-2), głównie na czytaniu;
  dokończenie osobnym agentem działało tanio.
- C5b-1: docinanie punktów ekranu do `[0, szer − 0,01]` (0-based) może na krawędzi mapy różnić się o kafel od
  Remake'a (1-based).
- C5b-2: `World::houseAt` przegląda wszystkie domy przy każdym wywołaniu; w C8b rozważyć wyszukiwanie po kaflu.
  Jednostka ważna, ale ani wróg, ani trafiona ogniem sojuszniczym, zatrzymuje pocisk i dom nie jest trafiony (E9).
- C8a: cel w `AbandonWalkAction` ma pęd 0 przy celowaniu (`projectile.cpp`, `movement()`) — sprawdzić z Remake'iem
  w C6. Stojący przeciwnik w `AbandonWalk` w `unit_interaction.cpp` (mapa C8a, przypis 6) nie sprawdzony głębiej.
  `houseGoalReached` przepełniłby się dla domu bez komórek; dziś każde wywołanie to wyklucza.
- C12b nie był uruchomiony w grze: kotwica `lround(x·40) + pivot`, kolejność rysowania i klatki do sprawdzenia przez
  użytkownika.
- Punkty otwarte z [raportu sesji 41](2026-10-27-combat-impl-5.md), sekcja „Otwarte”, bez zmian.
- Pełny `check` (z testami `[slow]`) nie biegł; ostatni wynik to szybki zestaw 806/806 na `c45fb84`.

## Następne sesje

1. **Walka, część 7**: mapy kodu C6 i C7a (briefy niżej), potem C6 i C7a równolegle (wersje zapisu z góry: C6 v13,
   C7a v14, jeśli zmieniają zapis), dalej C8b. Start: ten raport, [roadmapa](../../../roadmap.md) „Plan walki”.
2. **Gra: test walki i pocisków** przez użytkownika: pomoc członków, powrót do szyku, lot i trafienie strzał, render
   pocisków (C12b). Błędy do sesji poprawek razem z punktami C4b z raportu 41.
3. **`standard2`**: utwardzenie po potwierdzeniu gracza, [raport sesji 37](2026-10-24-flow-finish.md), 0b.
4. **Sesja przeglądowa** `b418680..main`, gdy użytkownik ją zleci: ~3900 dodanych linii w `src`/`tests`, C0a–C8a,
   C12a–C12b.
5. **Porządki**: stare worktree scalonych gałęzi w `.claude/worktrees/` (teraz także `c5b`, `c8a`, `c12b`) do
   usunięcia, po sprawdzeniu, że nie mają niezacommitowanych zmian.

## Następne briefy

### Mapa kodu C6

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu dla C6 (ADR-0011 pkt 6: `FightAction` dystansowa — celowanie, strzał przez `fireProjectile`,
  przeładowanie, `lastShotTick`, bramki łucznika), żeby implementer nie szukał kodu sam.
Read: docs/decisions/0011-combat.md pkt 6; src/sim/src/combat_fight.cpp (wręcz — wzorzec cyklu); src/sim/src/projectile.cpp
  — tylko `fireProjectile` i `movement()` (Grep); src/sim/include/kr/sim/unit.hpp — `FightAction` (Grep);
  src/sim/src/combat_detect.cpp — szukanie celu przez łucznika (Grep `WalkAction`, ranged);
  docs/research/kam-remake/combat-projectiles.md — sekcje o strzale i przeładowaniu (Grep nagłówków).
Size: reading ≈ 35k, expected peak ≈ 60k.
Constraints: format mapy z zasad orkiestratora (Slice size 6); ≤ ~6 KB; bez kodu Remake'a; podział na wycinki po
  ≤ ~150 linii produkcyjnych, z przeglądem miejsc wywołań; zaznaczyć zmianę układu zapisu (wtedy v13) i pliki wspólne
  z C7a; rozstrzygnąć z researchu, czy celowanie w jednostkę w `AbandonWalkAction` liczy pęd (Otwarte w raporcie 44).
Done when: docs/archive/recon/combat-recon/c6-code-map.md istnieje.
```

### Mapa kodu C7a

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu dla C7a (ADR-0011 pkt 12: komenda `AttackUnit` + kodek, atak wręcz ze śledzeniem i łańcuchem celu,
  `Halt` w ataku).
Read: docs/decisions/0011-combat.md pkt 12; plik komend sim i kodek (Grep `std::variant` komend w
  src/sim/include/kr/sim/, `visit` po komendach w src/sim/src/world.cpp ~l. 389); src/sim/src/group_order.cpp
  (`takeMemberOrder`, `GroupOrder`); src/sim/src/group_combat.cpp (pomoc członków, C4b).
Size: reading ≈ 35k, expected peak ≈ 60k.
Constraints: format mapy z zasad orkiestratora; ≤ ~6 KB; podział na wycinki po ≤ ~150 linii z przeglądem miejsc
  wywołań (np. wszystkie `switch`/`visit` po `GroupOrder`); zaznaczyć zmianę zapisu (wtedy v14) i pliki wspólne z C6.
Done when: docs/archive/recon/combat-recon/c7a-code-map.md istnieje.
```

## Stan

- gałąź: `main` = `c45fb84` + ten raport, roadmapa i korekta ADR-0011; niewypchnięte. Gałęzie
  `feat/combat-projectile-flight`, `feat/combat-projectile-render`, `feat/combat-abandon-walk` scalone.
- testy: build bez ostrzeżeń, szybki zestaw 806/806 na `c45fb84`; pełny `check` nie biegł.
- bez przeglądu: `b418680..main`, ~3900 dodanych linii w `src`/`tests` (ta sesja: ~900).
