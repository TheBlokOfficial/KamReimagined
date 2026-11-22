# 2026-10-28: sesja 47, walka, część 8

## Zakres

- W zakresie: mapy kodu C8b i C7b, implementacja C8b (atak domu wręcz) i C7b (atak łuczników na jednostkę).
- Poza zakresem: poprawki po przeglądzie (sesja 45), C9 i dalej, sesja przeglądowa, porządki worktree.

## Zrobione

- Mapy kodu, `8d52916`: [c8b-code-map.md](../../recon/combat-recon/c8b-code-map.md),
  [c7b-code-map.md](../../recon/combat-recon/c7b-code-map.md).
- C7b-1, `cf9af55`: łucznicy przyjmują `OrderGroupAttackUnit` — stanowisko w `orderTile` (kafel dowódcy w zasięgu
  albo ostatni węzeł trasy do zasięgu `maxRange100` z danych), członkowie wokół przez istniejący przydział, brak trasy
  → `order = None` i zdarzenie `RangedAttackNoRoute` (#17), także przy ponowieniu. `group_ranged.cpp`,
  `group_order.cpp` (`issueGroupAttack` zwraca `bool`), `world_event.hpp`.
- C7b-2, `6fe68b0`: `followTarget` dla łuczników ponawia atak tylko, gdy cel wyjdzie z zasięgu od stanowiska, bez
  `followTicker`; `rangedStationReaches` w `group_ranged.cpp`.
- C8b-1, `d0897ac`: pełne `damageHouse` (klamra do `maxHealth`, `HouseDamaged`, zdrowie 0 → `destroyHouse`),
  `destroyHouse` (blokady kafli, przechodniość z epoką, przerwanie marszów do domu, `HouseDestroyed`),
  `m_houses.sweep()`; `UnitDefinitions::houseMaxHealth` wypełniane w `game/application.cpp`. `world.cpp`,
  `animal_steer.cpp`, `unit.hpp`.
- C8b-2a, `31d5ee8`: komenda `OrderGroupAttackHouse` z kodekiem, `GroupOrder::AttackHouse`, `Group::targetHouse`,
  `checkHouseAttack` co 7 ticków, `orderRepeat`; zapis v15. `command*`, `group.hpp`, `group_order.cpp`, `world.cpp`.
- C8b-2b, `217a45c`: `PendingOrder::AttackHouse`, `MemberOrder{Walk, AttackHouse}`, pola zadania
  (`targetHouse`, `houseAttackPhase` 0..4/0xFF, `houseAttackTick`), `endHouseAttack()`, przejęcie w
  `takeMemberOrder`, wyjątek bramki Flow, sprzątanie zadań w `destroyHouse`; zapis v16.
- C8b-3, `4355848`: fazy ataku domu wręcz w `house_attack.cpp` (marsz do r=1 z ponowieniem, zablokowane postoje
  `max(N,1)`, uderzenia, `HouseStruck`), postój ataku domu zawsze przerywalny, wykrycie tylko wojowników w postoju,
  przerwanie przez wojownika, odnowienie #18 (`houseAttackRetry()` w `combat_policy`).
- `main` = `f8ea6ae`: build bez ostrzeżeń, szybki zestaw 833/833. Pełny `check` nie biegł.
- ADR-0011 tabela odstępstw: #17 emitowane w `issueGroupAttack`, nie w predykacie polityki.

## Log decyzji

- Numer sesji 47: raport z 2026-10-28 (część 7) ma numer 46; użytkownik podał 46 dyktując.
- C7b bez nowego pola: stanowisko w `orderTile`, śledzenie przez zasięg od niego; C7b bez bumpu zapisu.
- C7b: `RangedAttackNoRoute` także z ponowienia — rozkaz i tak ginie, gracz powinien wiedzieć.
- C7b: #17 z `issueGroupAttack`, nie z `combat_policy` (polityka trzyma tylko predykaty); ADR poprawiony.
- C7b-2: zasięg od stanowiska do `target.next`; minimalny zasięg pomijany (cel zbyt blisko nie zmienia stanowiska).
- C8b: `AttackHouse` działa w obu trybach ruchu; członkowie przyjmują rozkaz domu także w Flow — atak domu nie jest
  marszem w szyku. Grupa dystansowa odrzuca komendę do C9.
- C8b-1: `maxHealth` domów jako definicja w `UnitDefinitions` (combat.md C0), wypełniana w `game`; brak wpisu → bez
  klamry i bez zniszczenia; błąd tabeli w grze tylko ostrzega (houses.dat opcjonalny jak inne zasoby).
- C8b-2 podzielone na 2a (grupa, v15) i 2b (członkowie, v16) — ~110 linii w kilkunastu plikach przekraczało limit
  kontekstu implementera; 2b dodało od razu wszystkie pola faz, więc C8b-3 bez zmiany zapisu.
- C8b-2a poza mapą: `issueGroupWalk` czyści `targetHouse`, `groupMembersChanged` wychodzi od razu dla `AttackHouse` —
  niezmiennik w Flow.
- C8b-2b: `destroyHouse` zeruje `pending` tylko, gdy to `AttackHouse` (wezwanie do walki przetrwa); przejęcie
  `Walk`/`Fight` kończy atak domu; w Flow przy `AttackHouse` członkowie przyjmują każdy rozkaz; zadania domu
  z `forced = true`.
- C8b-3: #18 pomija członków z `pending != None` (nie gubi wezwania do walki); marsz kończący się dalej niż 1,42 kończy
  zadanie, #18 je odnawia; ponowienie trasy co `attackHouseRetry` bez warunku Remake'a „ostatni węzeł zajęty przez
  swojego”. Dokończenie `partial` C8b-3 osobnym agentem opus (logika, nie tylko mechanika).
- Kolejność: fale C8b-1 ∥ C7b-1, C8b-2a ∥ C7b-2, potem C8b-2b, C8b-3. Konflikt w `world_event.hpp` rozwiązałem
  sam (wariant: C7b, potem domy), `verifier` zielony (829/829).

## Decyzje użytkownika

- Brak w tej sesji.

## Otwarte

- C7b: łucznicy na stanowisku strzelają do celu z `checkForEnemy`, nie wymuszonego celu rozkazu — czy rozkaz
  w Remake'u wymusza cel (`PendingOrder::Fight` po dojściu).
- C8b-2a: po końcu rozkazu domu `order = None`, `orderTileSet = false`; `orderRepeat` dla `None` (np. po walce) może
  wracać na stary `orderTile` zamiast zostać — sprawdzić z Remake'iem.
- C8b-1: `destroyHouse` nie ustawia brudnych kafli terenu — sprawdzić, czy renderer zależy od blokad kafli.
- C8b-1: jednostka z uzgodnioną wymianą (`kDoExchange`) dostaje `StayAction` przy zniszczeniu domu — reakcja
  partnera niesprawdzona.
- C8b-2b: członek Flow w połowie kroku przy rozkazie domu (`completeFlowSteps` pomija rozkazy inne niż marsz).
- C8b-3: przy samych cywilach wokół filtr nie losuje celu (Remake losuje i odrzuca) — niewidoczne dla gracza.
- Punkty otwarte z raportów [sesji 46](2026-10-28-combat-impl-7.md) i [sesji 45](2026-10-27-combat-review.md) bez
  zmian.
- Atak domu i łuczników nie da się sprawdzić w grze do C11a (PPM).

## Następne sesje

1. **Walka, część 9**: mapy kodu C10 (szturm, ścieżka krytyczna) i C9 (atak domu strzelców) równolegle, potem
   implementacja; wspólne pliki (`group_order.cpp`, `world.hpp`, `command*`, `unit.hpp`) jednemu wycinkowi naraz.
   Zapis: C10 v17, C9 v18, jeśli zmieniają. Start: ten raport, [roadmapa](../../../roadmap.md) „Plan walki”.
2. **Sesja przeglądowa** `c45fb84..main` (~2100 dodanych linii w `src`/`tests`: C6, C7a, C7b, C8b) — zakres rośnie,
   warto przed C10.
3. **Poprawki po przeglądzie**: brief w [raporcie sesji 45](2026-10-27-combat-review.md) — wersję i odcisk przeliczyć
   względem v16.
4. **Porządki**: worktree w `.claude/worktrees/` (także `agent-*` z tej sesji) i katalogi `build/c*`, `build/tw-*`.

## Następne briefy

### Mapa kodu C10

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu dla C10 (ADR-0011 pkt 14: szturm — komenda + kodek, bramka `Storm`, opóźnienie rzędów, `StormAction`,
  bieg, test 1,42, koniec; także wyjątek `faceDir == dirNA` w S9 i test C10a przeniesione z C6).
Read: docs/decisions/0011-combat.md pkt 14 (l. ~135-140) i pkt 4 (S9, Grep `dirNA`); docs/design/combat.md E15
  (Grep `E15`); docs/archive/recon/combat-recon/c8b-code-map.md (wzorzec komendy grupy z v15/v16: kodek, `kIsGroupOrder`,
  `GroupOrder`, `orderRepeat`, `checkHouseAttack`); src/sim/src/group_order.cpp — `orderGroupAttackHouse`,
  `issueGroupAttackHouse`, `orderGroupHalt`, `updateGroups` (Grep); src/sim/src/abandon_walk.cpp; src/sim/src/unit_walk.cpp
  `updateUnit` (Grep); src/sim/src/combat_detect.cpp S9 (Grep `faceDir`).
Size: reading ≈ 35k, expected peak ≈ 60k.
Constraints: format mapy z zasad orkiestratora; ≤ ~6 KB; wycinki ≤ ~100 linii produkcyjnych z przeglądem miejsc
  wywołań (`switch` po `GroupOrder`, `isMarchOrder`, `visit` komend, bramka Flow `takeOrders`); zapis v17, jeśli się
  zmienia; pliki wspólne z C9.
Done when: docs/archive/recon/combat-recon/c10-code-map.md istnieje.
```

### Mapa kodu C9

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu dla C9 (ADR-0011 pkt 13: atak domu strzelców — fazy 0–4, strzał w dom, cofnięcie na zasięg, #19;
  cel trasy z researchu R3).
Read: docs/decisions/0011-combat.md:121-134 i tabela odstępstw #19 (Grep `| 19`); docs/design/combat.md E14 część
  strzelców (Grep `AttackHouse`, l. ~385-420); research R3 (Grep `Route_Make` w docs/research/kam-remake/);
  docs/archive/recon/combat-recon/c8b-code-map.md; src/sim/src/house_attack.cpp (cały, nowy); src/sim/src/group_order.cpp
  `orderGroupAttackHouse` (bramka dystansowych); src/sim/src/combat_fight.cpp `fireProjectile` (Grep);
  `Unit::lastShotTick` (Grep).
Size: reading ≈ 35k, expected peak ≈ 60k.
Constraints: format mapy z zasad orkiestratora; ≤ ~6 KB; wycinki ≤ ~100 linii produkcyjnych; pola faz zadania są od
  v16 — wskazać, czy C9 potrzebuje nowych (wtedy v18); pliki wspólne z C10.
Done when: docs/archive/recon/combat-recon/c9-code-map.md istnieje.
```

## Stan

- gałąź: `main` = `f8ea6ae` + ten raport, roadmapa i korekta ADR-0011; niewypchnięte. Gałęzie
  `feat/combat-ranged-attack`, `feat/combat-ranged-follow`, `feat/combat-house-destroy`,
  `feat/combat-attack-house-order`, `feat/combat-attack-house-members`, `feat/combat-attack-house-phases` scalone.
  Zapis v16.
- testy: build bez ostrzeżeń, szybki zestaw 833/833 na `main`; pełny `check` nie biegł.
- bez przeglądu: `c45fb84..main`, ~2100 dodanych linii w `src`/`tests` (w tej sesji ~980).
