# 2026-10-28: sesja 46, walka, część 7

## Zakres

- W zakresie: mapy kodu C6 i C7a, implementacja C6 (dystansowa `FightAction`) i C7a (komenda ataku na jednostkę).
- Poza zakresem: C8b (przeniesione do następnej sesji), poprawki po przeglądzie (brief w
  [raporcie sesji 45](2026-10-27-combat-review.md)), `standard2`, porządki worktree.

## Zrobione

- Mapy kodu: [c6-code-map.md](../../recon/combat-recon/c6-code-map.md),
  [c7a-code-map.md](../../recon/combat-recon/c7a-code-map.md).
- C6a, `758e3fd`: łucznik zostaje w `FightAction` i strzela — walidacja zasięgu i widoczności, losowe celowanie ze
  strumienia `combat`, zdarzenie `RangedAim`, `fireProjectile` na `firingStep`, zmiana celu z obrotem bez resetu
  `animStep`. Bramka R1-1 usunięta. `combat_fight.cpp`, `world_event.hpp`.
- C6b+C6c, `b53255f`, `9f2ba6a`, `11526ef`: `lastShotTick` w `Unit` (zapis v14, odrzucenie `lastShotTick > tick`
  przy odczycie), przeładowanie w `fightEnemy`, `endFight` obraca łucznika na `faceDir`, bramka `memberInFight`
  w `checkForEnemy` (`unit_walk.cpp`).
- C7a-1, `59cd24e`, `98347be`: komenda `OrderGroupAttackUnit` z kodekiem, `GroupOrder::AttackUnit`, pola grupy
  `targetUnit`, `targetGroup`, `followTicker`, `orderFacing`, `orderTileSet` (zapis v13), atak melee na `target.next`
  z `exact = false`, `Halt` w ataku, pomocnik `isMarchOrder` w Flow, pasach i wymianie. `group_order.cpp`,
  `group.hpp`, `command*`.
- C7a-2, `bc21a5e`: śledzenie celu (`followTarget`, octile z `combat.json`, `followTicker`), czyszczenie martwego celu
  w fazie 4a, przejście na członka grupy celu najbliższego dowódcy, koniec rozkazu bez obrotu.
- Szybki zestaw 823/823 na `main` po ostatnim scaleniu (`4468227`); build bez ostrzeżeń. Pełny `check` nie biegł.
- ADR-0011 tabela „Odrzucone” i [combat.md](../../../design/combat.md) (tabela pól): `lastShotTick` w `Unit`.

## Log decyzji

- Numer sesji 46: raport przeglądu z 2026-10-27 ma już numer 45.
- Wersje zapisu: C7a v13 (gotowe pierwsze), C6 v14.
- C7a: nazwa `OrderGroupAttackUnit` z ADR-u pkt 15; `orderTileSet` i `orderFacing` dodane od razu — jeden bump zapisu.
- C7a: grupy dystansowe odrzucają komendę do C7b — bez tego łucznicy szliby wręcz.
- C7a: `AttackUnit` jak `WalkTo` w porównaniach Flow, pasów i wymiany (`isMarchOrder`) — grupa melee maszeruje
  w szyku do celu; żaden test nie wymagał wyjątku.
- C7a: `groupMembersChanged` zachowuje `AttackUnit` — inaczej odczyt odrzuciłby zapis z celem.
- C7a-2: zmiana celu na członka grupy i koniec rozkazu w kontroli co 7 ticków (pomijanej w walce), nie w fazie 4a —
  ADR pkt 2; faza 4a tylko czyści cele. `orderRepeat` przy martwym celu nic nie robi — zachowuje `targetGroup` (C59).
- C6: zmiana celu w `FightAction` bez `attackingUnit` i wezwania ofiary zostaje — research opisuje tylko
  `OnPickedFight`, `Locked`, `delay = -1`. Pęd celu w `AbandonWalkAction` zostaje 0 (research: tylko marsz i szturm).
- C6: wyjątek `faceDir == dirNA` w S9 przesunięty do C10 (test C10a) — wymaga nowej wartości kierunku.
- C6: typ dystansowy bez wpisu w `combat.ranged.types` kończy walkę — dane zawsze mają wpis.
- C6b: `lastShotTick` w `Unit`, nie w `MemberOrderTask` — zadanie znika po rozkazie, więc ochrona przeładowania nie
  działała; koszt 4 B na jednostkę pomijalny.
- Dokończenia `partial` (C7a-1) i poprawka C6b: sonnet — praca mechaniczna (merge, format, build, odcisk) i mała
  poprawka; szybki zestaw C7a-2 uruchomiłem sam (implementer doszedł do limitu kontekstu).

## Decyzje użytkownika

- Brak w tej sesji.

## Otwarte

- C6a: `delay > 0` odliczane na każdym kroku, nie tylko na kroku 0; różnica tylko przy zmianie długości cyklu po
  obrocie na kroku 0 — research nie rozstrzyga.
- C7a-1: zmiana szyku w trakcie ataku zamienia atak w marsz (`orderGroupFormation` → `issueGroupWalk`) — sprawdzić
  z Remake'iem.
- C7a-1: `exact = false` dotyczy też członków już na miejscu (wczesny `return` „positioned”) — niesprawdzone.
- Bez testu odrzucenia `lastShotTick > tick` przy odczycie (brak prostego sposobu na zmianę bajtów zapisu).
- Implementery `sim` nadal dochodzą do ~100k kontekstu przy ~100 liniach (C7a-1, C7a-2 wróciły `partial`/bez testów);
  dokończenie osobnym agentem sonnet działa tanio.
- Punkty otwarte z [raportu sesji 45](2026-10-27-combat-review.md) bez zmian (poza zamkniętymi przez C6: bramka
  `¬inFight`, zmiana celu w `FightAction`).

## Następne sesje

1. **Walka, część 8**: mapy kodu C8b i C7b równolegle (briefy niżej), potem implementacja; wspólne pliki
   (`group_order.cpp`, `world.hpp`, `command*`) przydziela brief jednemu wycinkowi naraz, wersje zapisu z góry (C8b
   v15, C7b v16, jeśli zmieniają zapis). Start: ten raport, [roadmapa](../../../roadmap.md) „Plan walki”.
2. **Poprawki po przeglądzie**: brief w [raporcie sesji 45](2026-10-27-combat-review.md) — numer wersji
   i odcisk przeliczyć względem v14.
3. **Gra: test walki** przez użytkownika: łucznicy strzelają (C6), atak na jednostkę ma już komendę w `sim`, ale bez
   PPM do C11a.
4. **Sesja przeglądowa** `c45fb84..main` (~1150 dodanych linii w `src`/`tests`, C6, C7a), gdy użytkownik ją zleci.
5. **Porządki**: worktree w `.claude/worktrees/` (także `agent-*` z tej sesji) i katalogi `build/tw-*`.

## Następne briefy

### Mapa kodu C8b

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu dla C8b (ADR-0011 pkt 13: atak domu wręcz — komenda + kodek, fazy, zablokowane postoje,
  `destroyHouse`, ponowienie, odstępstwo #18; `damageHouse` jest od C5b).
Read: docs/decisions/0011-combat.md pkt 13 (Grep nagłówków); docs/design/combat.md E dla ataku domu (Grep `AttackHouse`);
  docs/archive/recon/combat-recon/c7a-code-map.md (wzorzec komendy grupy: kodek, `kIsGroupOrder`, `apply`, `orderRepeat`);
  src/sim/src/group_order.cpp — `issueGroupAttack`, `orderGroupAttackUnit`, `orderRepeat`, `followTarget` (Grep);
  src/sim/src/world.cpp ok. l. 538 (`WalkAction::house`, walidacja odczytu); `World::houseAt`, `damageHouse` (Grep).
Size: reading ≈ 35k, expected peak ≈ 60k.
Constraints: format mapy z zasad orkiestratora; ≤ ~6 KB; podział na wycinki ≤ ~120 linii produkcyjnych z przeglądem
  miejsc wywołań (`switch` po `GroupOrder`, `isMarchOrder`, `visit` komend); zapis v15, jeśli się zmienia; pliki
  wspólne z C7b. Ująć: `destroyHouse` musi przerwać marsze z `WalkAction::house` na zniszczony dom (inaczej zapis po
  zniszczeniu się nie wczyta); niezmiennik `houseAttackPhase` (0xFF = brak) przy odczycie; czy `houseAt` potrzebuje
  wyszukiwania po kaflu.
Done when: docs/archive/recon/combat-recon/c8b-code-map.md istnieje.
```

### Mapa kodu C7b

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu dla C7b (ADR-0011 pkt 12: atak łuczników na jednostkę — stanowisko strzeleckie, przydział
  Hungarian, porzucenie ze zdarzeniem `RangedAttackNoRoute`, odstępstwo #17).
Read: docs/decisions/0011-combat.md pkt 12 — część o łucznikach (Grep); docs/design/deviations.md #17 (Grep);
  src/sim/src/group_order.cpp — `orderGroupAttackUnit` (bramka „ranged until C7b”), `issueGroupAttack`,
  `followTarget` (Grep); istniejący przydział węgierski z Flow (Grep `hungarian` w src/sim/); src/sim/src/combat_fight.cpp
  — `updateRangedFight`, `fightEnemy` (Grep); src/sim/src/combat_detect.cpp `withinRangedRange` (Grep).
Size: reading ≈ 35k, expected peak ≈ 60k.
Constraints: format mapy z zasad orkiestratora; ≤ ~6 KB; podział na wycinki ≤ ~120 linii produkcyjnych z przeglądem
  miejsc wywołań; zapis v16, jeśli się zmienia; pliki wspólne z C8b.
Done when: docs/archive/recon/combat-recon/c7b-code-map.md istnieje.
```

## Stan

- gałąź: `main` = `4468227` + ten raport, roadmapa i korekta ADR-0011; niewypchnięte. Gałęzie
  `feat/combat-ranged-fight`, `feat/combat-attack-unit`, `feat/combat-attack-follow`, `feat/combat-ranged-reload`
  scalone. Zapis v14.
- testy: build bez ostrzeżeń, szybki zestaw 823/823 na stanie `main`; pełny `check` nie biegł.
- bez przeglądu: `c45fb84..main`, ~1150 dodanych linii w `src`/`tests` (C6, C7a i testy/poprawka z sesji 45).
