# 2026-10-27: sesja 41, walka, część 5

## Zakres

- W zakresie: według [raportu sesji 40](2026-10-25-combat-impl-4.md), „Następne briefy”: dokończenie C4a
  (`feat/combat-group-fight`) i C5a (`feat/combat-projectiles`) równolegle, scalenie, potem C4b z sekcji C4b
  w [mapie C4a](../../recon/combat-recon/c4a-code-map.md). Punkty [ADR-0011](../../../decisions/0011-combat.md) 7 i 11.
- Poza zakresem: C5b i dalej, `standard2`, sesja przeglądowa.

## Zrobione

- C4a, `afef857`, scalenie `7a69db1`: `Group::offenders`, czyszczenie z `pruneGrace` (#22), `inFight` w bramce,
  pomijanie `CheckOrderDone`; `src/sim/src/group_combat.cpp`, `group.hpp`, `group_order.cpp`. Zapis v8.
- C5a, `05d7e10`, scalenie `2b336d9`: `Pool<Projectile>` w `World`, `fireProjectile` w jednostkę i dom, celowanie
  w `Fixed` z `core/isqrt.hpp`, `ProjectileSnapshot`; `src/sim/src/projectile.cpp`, `projectile.hpp`,
  `snapshot.*`, `world.*`; testy `tests/core/isqrt_test.cpp`, `tests/sim/projectile_test.cpp`. Zapis v9.
- C4b, `91ed049`, scalenie `7d25066`: pomoc członków w `checkForFight` (wręcz: do celu `attackingUnit` albo losowego
  napastnika; łucznik: `Fight` z ostatnim napastnikiem w zasięgu), `orderRepeat` po ostatnim usuniętym napastniku
  i po śmierci, `MemberOrderTask` z `Fight`, `forced`, `attackingUnit`; `group_combat.cpp`, `group_order.cpp`,
  `unit.hpp`, `combat_detect.cpp`, `unit_walk.cpp`, `combat_fight.cpp`, `unit_death.cpp`. Zapis v10.

## Log decyzji

- Agenci C4a i C5a pracowali w istniejących worktree z WIP, nie w nowej izolacji: ta startuje z `main` bez gałęzi WIP.
- C4a scalony od razu po powrocie; szybki zestaw agenta 789/790 (oczekiwany fingerprint), po dopisaniu v8
  `-L save` 17/17 — wystarcza według kontraktu.
- C4b ruszył z `main` po C4a, równolegle z C5a, w worktree `c4b-help`; wersja zapisu z góry v10 (C5a v9 scalany
  pierwszy).
- Konflikty obu scaleń tylko w `kWorldSaveVersion` i wierszach fingerprintu w `world_save_test.cpp`; fingerprinty
  wzięte z builda po scaleniu: v9 `0x4D48'B4D6'DA99'C99A`, v10 `0x08E3'B5AD'1E8D'71EE`.
- deviation: `verifier` po konflikcie scalenia — build i szybki zestaw uruchomiłem sam, bo i tak był potrzebny do
  odczytu nowego fingerprintu.
- C5a ma ~400 linii produkcyjnych razem z WIP (limit ~250); zostaje, bo celowanie w dom należy do ADR pkt 7.
- `ProjectileFired` nie wchodzi do C5a (ADR pkt 7 i mapa go nie przypisują) — przechodzi do C6.
- C4b przyjęte bez zmian: `orderRepeat` obejmuje też `GroupOrder::None` (stój na `orderTile`, jak dawny kod śmierci
  i Remake), bo inaczej bezczynna grupa nie wraca do szyku po walce; członek bez zadania (świeży `insertGroup`) dostaje
  `MemberOrderTask` przy pomocy.

## Decyzje użytkownika

- Wycinki implementacji były za duże: C5a doszedł do ~155k tokenów, C4b do ~200k (sufit ~120k). Od sesji 42
  wycinek implementera ma najwyżej ~150 linii produkcyjnych i jedno zachowanie. Przegląd miejsc wywołań (jak 12
  `get_if<MemberOrderTask>` w C4b) robi mapa kodu, nie implementer. Linie dokańczanego WIP liczą się do limitu.
  C5b (~230 linii) i C8a (~200) dzielić na dwa wycinki każdy, według map.

## Otwarte

- ADR-0011 pkt 7: `Fixed::fromRatio` ma zaokrąglać half-even, obecna funkcja zaokrągla w dół (zgłosił C5a).
- C5a: nieudane celowanie (t = 0) nie zajmuje slotu, więc następny strzał w tym samym ticku dostaje ten sam strumień
  RNG (deterministyczne, ale skorelowane) — ocenić w C6.
- C4a: brak walidacji przy odczycie, że `offenders` wskazują istniejące jednostki; brak testu symulacji ścieżki łaski
  #22 (jest tylko zapis i odczyt).
- C4b: `pathfinder.cpp:68` traktuje oczekujący `Fight` jak ruch; zamiana miejsc w `unit_interaction.cpp:199` może
  nadpisać oczekujący `Fight`. W trybie Flow nie ma pomocy (członkowie nie przejmują tam rozkazów), czyszczenie
  i `orderRepeat` działają.
- Punkty otwarte z [raportu sesji 39](2026-10-25-combat-impl-3.md), sekcja „Otwarte”, bez zmian.
- Pełny `check` (z testami `[slow]`) nie biegł; ostatni wynik to szybki zestaw 798/798 na `7d25066`.

## Następne sesje

1. **Walka, część 6**: mapy kodu C5b i C8a (briefy niżej), potem C5b i C8a równolegle (rozłączne pliki poza wersją
   zapisu: z góry C5b v11, C8a v12, jeśli C8a zmienia zapis), C12b (render pocisków, `render`/`game`) obok. Dalej
   C7a. Start: ten raport, [roadmapa](../../../roadmap.md) „Plan walki”.
2. **Gra: test walki oddziałów** przez użytkownika (pomoc członków, powrót do szyku); błędy do sesji poprawek razem
   z punktami C4b z „Otwarte”.
3. **`standard2`**: utwardzenie po potwierdzeniu gracza, [raport sesji 37](2026-10-24-flow-finish.md), 0b.
4. **Sesja przeglądowa** `b418680..main`, gdy użytkownik ją zleci; zakres obejmuje już C0a–C5a i C12a.
5. **Porządki**: stare worktree scalonych gałęzi w `.claude/worktrees/` (teraz także C4a, C5a, `c4b-help`) do
   usunięcia, po sprawdzeniu, że nie mają niezacommitowanych zmian.

## Następne briefy

### Mapa kodu C5b

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu dla C5b (ADR-0011 pkt 8: lot, lądowanie, hit-test bez zwierząt i zwłok #23, rzut na bliskość,
  obrażenia, trafienie domu, faza pocisków), żeby implementer nie szukał kodu sam.
Read: docs/decisions/0011-combat.md pkt 8; docs/design/deviations.md #23; src/sim/include/kr/sim/projectile.hpp;
  src/sim/src/projectile.cpp; src/sim/include/kr/sim/world.hpp (pętla ticku i faza pocisków — znaleźć Grepem
  `tick(` / `phase`); src/sim/src/combat_fight.cpp (obrażenia: `hit`); docs/research/kam-remake/combat-projectiles.md
  — tylko sekcje o locie i lądowaniu.
Constraints: format mapy z zasad orkiestratora (Slice size 6); ≤ ~6 KB; bez kodu Remake'a; wersja zapisu C5b: v11;
  mapa dzieli C5b na dwa wycinki po ≤ ~150 linii i zawiera już przegląd miejsc wywołań, które implementer musi ruszyć.
Done when: docs/archive/recon/combat-recon/c5b-code-map.md istnieje, każda pozycja `path:start-end — symbol — rola — zmiana`.
```

### Mapa kodu C8a

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu dla C8a (ADR-0011 pkt 13 i ADR-0009 pkt 2: `AbandonWalkAction`, `RouteGoal` „dom” w A*).
Read: docs/decisions/0011-combat.md pkt 13; docs/decisions/0009-*.md pkt 2; src/sim/src/pathfinder.cpp
  i jego nagłówek (`RouteGoal`); src/sim/include/kr/sim/unit.hpp (warianty akcji, `visit`); src/sim/src/unit_walk.cpp.
Constraints: format mapy z zasad orkiestratora (Slice size 6); ≤ ~6 KB; zaznaczyć, czy C8a zmienia układ zapisu
  (wtedy v12) i które pliki dzieli z C5b; podział na wycinki po ≤ ~150 linii, jeśli C8a ich przekracza.
Done when: docs/archive/recon/combat-recon/c8a-code-map.md istnieje.
```

## Stan

- gałąź: `main` = `7d25066` + ten raport i roadmapa; niewypchnięte. Gałęzie funkcji C4a, C5a, C4b scalone.
- testy: build bez ostrzeżeń, szybki zestaw 798/798 na `7d25066`; pełny `check` nie biegł.
