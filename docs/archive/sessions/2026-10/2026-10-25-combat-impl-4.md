# 2026-10-25: sesja 40, walka, część 4

## Zakres

- W zakresie: według [roadmapy](../../../roadmap.md), sekcja „Plan walki”, i [ADR-0011](../../../decisions/0011-combat.md):
  mapy kodu C4a i C5a, C4a (oddział w walce, pkt 11), równolegle C5a (`Pool<Projectile>`, pkt 7), potem C4b.
- Poza zakresem: C5b i dalej, `standard2`, sesja przeglądowa.

## Zrobione

- Mapy kodu, `e1e6fde`: [c4a-code-map.md](../../recon/combat-recon/c4a-code-map.md) (z krótką sekcją C4b),
  [c5a-code-map.md](../../recon/combat-recon/c5a-code-map.md).
- C4a i C5a przerwane w połowie na prośbę użytkownika (koniec budżetu). Częściowa praca jest zapisana jako commity WIP
  na gałęziach, bez builda i testów:
  - `feat/combat-group-fight` `ac85aff` (+195/−16): nowe `group_combat.{hpp,cpp}`, zmiany w `group.hpp`,
    `group_order_gate.hpp`, `group_order.cpp`, `combat_fight.cpp`, `unit_walk.cpp`, `world.hpp`, `world_save.hpp`,
    `src/sim/CMakeLists.txt`. Agent przerwany przed dopisaniem nagłówka i implementacji `group_combat`.
  - `feat/combat-projectiles` `450458c` (+151/−2): nowe `core/isqrt.hpp`, `sim/projectile.hpp`, zmiany w `fixed.hpp`,
    `pool.hpp`, `snapshot.hpp`, `snapshot.cpp`, `world_event.hpp`. Agent przerwany w trakcie snapshotu, przed
    `World`, zapisem i testami.
- `main` bez zmian kodu.

## Log decyzji

- C4a i C5a ruszają równolegle w osobnych worktree, mimo wspólnych plików (`world.hpp`, `world.cpp` `visitFields`,
  `world_save.hpp`, `world_save_test.cpp`). Konflikty dotyczą tylko wersji zapisu i wierszy fingerprintu.
  Z góry przydzielone wersje: C4a v8, C5a v9. Konflikt rozwiązuję przy drugim scaleniu, potem `verifier`.
- Mapy kodu przekroczyły limit (7–8 KB zamiast 5–6 KB), ale są użyteczne, więc zostają bez skracania.
- Własność `offenders` (mapa zakłada grupę ofiary) sprawdza implementer C4a w `combat-group.md` §4.4.
- Przerwana praca agentów trafiła do commitów WIP na gałęziach funkcji, nie na `main`. Agent, który podejmie wycinek,
  zaczyna od przeglądu WIP: dokończyć go albo zacząć od nowa.
- deviation: skill `end` — raport napisany bezpośrednio, bo użytkownik kazał kończyć natychmiast z powodu budżetu.

## Decyzje użytkownika

- C4b przeniesiony do następnej sesji. Sesja zamknięta przed powrotem agentów (budżet).

## Otwarte

- Z mapy C5a: `isqrt`, `mulDiv` i zaokrąglenie na `Fixed` nie istnieją w `src`, C5a dodaje je w `core`. Odstępstwo
  #21 to `predictDiagonal100 = 100`, a nie `isqrt`; `isqrt` pochodzi z combat.md E8 (:258, :260). Nie ustalono, czy
  zdarzenie `ProjectileFired` należy do C5a.
- Z mapy C4a: `checkForFight` i `groupInFight` to stuby. Pomijanie `checkOrderDone` przy `!groupInFight` już jest
  (`group_order.cpp:565`). C4b (`MemberOrderTask`) da kolejny bump wersji zapisu.
- Punkty otwarte z [raportu sesji 39](2026-10-25-combat-impl-3.md), sekcja „Otwarte”, bez zmian.

## Następne sesje

1. **Walka, część 5**: dokończyć C4a z `feat/combat-group-fight` i C5a z `feat/combat-projectiles` (briefy niżej),
   scalić (C4a v8, C5a v9), potem C4b z sekcji C4b w mapie C4a. Start: ten raport.
2. **`standard2`**: utwardzenie po potwierdzeniu gracza, [raport sesji 37](2026-10-24-flow-finish.md), 0b.
3. **Sesja przeglądowa** `b418680..main`, gdy użytkownik ją zleci.

## Następne briefy

### C4a (dokończenie)

```
Agent: stack:implementer, model opus, worktree
Goal: dokończyć C4a (ADR-0011 pkt 11: Group::offenders, pruneGrace #22, inFight w bramce, pomijanie CheckOrderDone,
  allMembersInFight); bez C4b.
Start: git checkout feat/combat-group-fight (WIP ac85aff, niezbudowany); najpierw `git show --stat HEAD` i przegląd
  WIP, potem dokończyć albo przepisać.
Read: docs/archive/recon/combat-recon/c4a-code-map.md (bez sekcji C4b); ADR-0011 pkt 11; deviations.md #22;
  docs/research/kam-remake/combat-group.md §4.4 (kto dopisuje do czyich offenders).
Constraints: zapis v7 → v8; edycje w world.hpp/world_save.* minimalne (C5a bierze v9); ≤ ~300 linii produkcyjnych;
  testy krytyczne (zapis offenders/pruneGrace, determinizm); build bez ostrzeżeń, szybki zestaw raz; commit na
  gałęzi, bez merge.
```

### C5a (dokończenie)

```
Agent: stack:implementer, model opus, worktree
Goal: dokończyć C5a (ADR-0011 pkt 7: Pool<Projectile> w World, celowanie w Fixed z isqrt (combat.md E8),
  ProjectileSnapshot, zapis); bez lotu i lądowania (C5b) i bez strzału (C6).
Start: git checkout feat/combat-projectiles (WIP 450458c, niezbudowany, przerwany w snapshot.cpp); przegląd WIP,
  potem World, zapis, testy.
Read: docs/archive/recon/combat-recon/c5a-code-map.md; ADR-0011 pkt 7; combat.md E8 (:247-281);
  combat-projectiles.md, sekcje o celowaniu i stanie pocisku.
Constraints: zapis v9 (C4a ma v8); isqrt dokładny, testowany na wartościach brzegowych; ≤ ~250 linii produkcyjnych;
  testy krytyczne; build bez ostrzeżeń, szybki zestaw raz; commit na gałęzi, bez merge.
```

## Stan

- gałąź: `main` = `e1e6fde` + ten raport i roadmapa; niewypchnięte. WIP na `feat/combat-group-fight` (`ac85aff`)
  i `feat/combat-projectiles` (`450458c`), worktree w `.claude/worktrees/agent-a01d0f7caa2689e03`
  i `agent-ac8df2a9accddc336`. Stare worktree scalonych gałęzi w `.claude/worktrees/` do usunięcia.
- testy: w tej sesji nic nie budowano.
