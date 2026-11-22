# 2026-10-29: sesja 48, walka, część 9

## Zakres

- W zakresie: mapy kodu C10 (szturm) i C9 (atak domu strzelców), implementacja C10 i C9.
- Poza zakresem: sesja przeglądowa, poprawki po przeglądzie (sesja 45), porządki worktree, C11 i dalej.

## Zrobione

- Mapy kodu, `18f7065`: [c10-code-map.md](../../recon/combat-recon/c10-code-map.md),
  [c9-code-map.md](../../recon/combat-recon/c9-code-map.md).
- C9-1, `fc45174`: `RouteGoal::minDistance100` (dolna granica tylko w `routeGoalReached`),
  `World::walkUnitToHouseBand` — trasa w pasmo [min; max] od domu, potem zwykły marsz na ostatni kafel.
  `pathfinder.hpp`, `unit_walk.cpp`, `world.hpp`.
- C10-1, `861928d`: `StormAction{delayLeft, stamina, tilesRun}` (zablokowana w `isBusy`), `GroupOrder::Storm`,
  `PendingOrder::Storm`, `stormDelay`, `faceAny` (S9: rozkaz bez kierunku → łucznik szuka w każdą stronę), zapis v17
  (odcisk `0xCE24'06F3'37EC'48F4`). `unit.hpp`, `group.hpp`, `group_order.cpp`, `combat_policy.*`, `combat_fight.cpp`,
  `world_save.hpp`, `tests/sim/storm_state_test.cpp`.
- C9-2, `5277d14`: `updateRangedHouseAttack` — fazy 0–4 strzelca (odejście w pasmo #19, celowanie, strzał w dom,
  przeładowanie wspólne z walką przez `lastShotTick`, procarz #24); `rangedRulesOf`, `fightCycle`,
  `rangedHouseCycle` w `combat_policy`. `house_attack.cpp`, `combat_fight.cpp`, `unit_walk.cpp`, `world.hpp`.
- C10-2, `793d83f`: komenda `OrderGroupStorm` z kodekiem, bramka `acceptsStorm`, `orderGroupStorm`, przejęcie przez
  członków z wytrzymałością ze strumienia `combat`, guardy Flow. `command*`, `world.cpp`, `group_order_gate.*`,
  `group_order.cpp`, `world.hpp`.
- C10-3, `dd5fec6`: bieg szturmu `World::updateStorm` (opóźnienie rzędu, kroki szturmowe, ostatni chodem, koniec na
  wytrzymałości, zablokowanym kaflu albo wrogu w 1,42 → walka), `findStormEnemy`, pęd w `projectile.cpp`; testy C69,
  C70, C73, determinizm. `storm.cpp`, `combat_detect.*`, `unit_walk.cpp`, `projectile.cpp`.
- C9-3, `3fb731f`: grupy dystansowe przyjmują `OrderGroupAttackHouse`, wróg nie przerywa ataku domu strzelca; testy
  C64, C65, C67 w `tests/sim/house_attack_ranged_test.cpp`. `group_order.cpp`, `combat_fight.cpp`.
- `main` = `4edfdf9`: build bez ostrzeżeń, szybki zestaw 844/844. Pełny `check` nie biegł.
- [combat.md](../../../design/combat.md) E14, C65 zgodny z #19.

## Log decyzji

- C9 bez bumpu zapisu (mapa C9, przypis 1): cel #19 wyliczany raz i przekazywany jako zwykły kafel; v17 dla C10.
- C10 S9: dirNA jako pole `faceAny` w `MemberOrderTask`, nie 9. wartość `Direction` — enum ma tablice i walidację po
  8 kierunkach.
- C10-2 bramka: osobna `acceptsStorm(context)` zamiast parametru `OrderKind` — istniejące wywołania bez zmian.
- Kolejność fal: C9-1 ∥ C10-1, C9-2 ∥ C10-2, C9-3 ∥ C10-3 (pliki rozłączne w każdej fali); scalenia bez konfliktów.
- C9-1 poza mapą: wczesne wyjście `planRoute` przy `walkGoalReached(from)` wymaga też `routeGoalReached`, gdy
  `minDistance100 != 0` (inaczej start za blisko nie dostaje trasy).
- C9-2, przyjęte wybory agenta (nie zmieniają liczb E14): postój celowania bez animacji (klatka 0), postój „za blisko”
  zablokowany z animacją Work, marsz w pasmo pod oknem ponowienia marszu długiego (zamknięte okno → koniec zadania,
  #18 odnawia), `RangedAim` łucznika i kusznika przy wejściu w fazę 1, procarza w fazie 3.
- C10-2: bez `issueGroupStorm` (nic nie ponawia szturmu); `orderGroupStorm` sprawdza bramkę sam, więc odrzuca też
  rozkaz ze skryptu; członkowie przejmują rozkaz tick po komendzie.
- C10-3: oczekiwanie testu C10-2 poprawione (rząd 2 `delayLeft` 4 po przejęciu — faza jednostki w tym samym ticku już
  odlicza; różnica 5 ticków z C69 trzyma).
- C9-3: `checkForFight` bez zmian — strzelec w ataku domu nie wybiera walki sam (postoje zablokowane albo marsz).
- Worktree agentów startują z `18c99b8`, nie z `main`; briefy kazały tworzyć gałąź od bieżącego `main`.

## Decyzje użytkownika

- Brak w tej sesji.

## Otwarte

- `orderGroupFormation` na grupie w `Storm` wydaje marsz — niesprawdzone z Remake'iem.
- C10-3: wróg szukany dopiero po wejściu na kafel (`tilesRun > 0`), nie na kaflu startowym — sprawdzić z E15; brak
  testu C71 (koniec biegu na wrogu).
- C10-1: odczyt nie wiąże `pending == Storm` z rozkazem grupy ani `stormDelay` z pending; test C10a na predykacie,
  nie w świecie.
- C9-2: blokada i animacja postoju „za blisko” w r16397 niesprawdzone; #19 bez osobnego predykatu polityki
  (ADR-0011 pkt 16). Brak testu kusznika w C64.
- C9-3: członek już w `FightAction`, gdy przychodzi rozkaz domu, może dodać napastnika z `updateFight` — niesprawdzone.
- Punkty otwarte z raportów [sesji 47](2026-10-28-combat-impl-8.md), [46](2026-10-28-combat-impl-7.md)
  i [45](2026-10-27-combat-review.md) bez zmian.
- Szturm, atak domu i łuczników nie da się sprawdzić w grze do C11a (PPM, przycisk szturmu).

## Następne sesje

1. **Walka, część 10**: C11a — PPM atak na jednostkę i dom, kursor `Attack`, przycisk i skrót szturmu (ADR-0011
   pkt 15, ADR-0010 pkt 8, 10, 11); po nim gracz może sprawdzić C7–C10 w grze. Najpierw mapa kodu (brief niżej), potem
   implementacja sonnet (`game`, `ui`). Start: ten raport, [roadmapa](../../../roadmap.md) „Plan walki”.
2. **Sesja przeglądowa** `c45fb84..main` (~3150 dodanych linii w `src`/`tests`: C6, C7a, C7b, C8b, C9, C10) — zakres
   rośnie szybko; dzielić recenzentów po obszarach (dystansowi, dom, szturm, rozkazy).
3. **Poprawki po przeglądzie**: brief w [raporcie sesji 45](2026-10-27-combat-review.md) — wersję i odcisk przeliczyć
   względem v17.
4. **Porządki**: worktree w `.claude/worktrees/` (także `agent-*` z tej sesji) i katalogi `build/c*`, `build/tw-*`.

## Następne briefy

### Mapa kodu C11a

```
Agent: stack:researcher, model sonnet
Goal: mapa kodu dla C11a (ADR-0011 pkt 15 i ADR-0010 pkt 8, 10, 11): PPM na wrogiej jednostce → OrderGroupAttackUnit,
  na wrogim domu → OrderGroupAttackHouse, kursor `Attack` nad wrogiem, przycisk i skrót szturmu → OrderGroupStorm
  (aktywny tylko, gdy `acceptsStorm`).
Read: docs/decisions/0011-combat.md:137-145 i :242 (tabela odniesień do ADR-0010); docs/decisions/0010-in-game-ui.md
  pkt 8, 10, 11 (Grep `^8\.`, `^10\.`, `^11\.`); docs/design/combat.md E16 (Grep `E16`); src/sim/include/kr/sim/command.hpp
  (komendy ataku i szturmu); src/sim/include/kr/sim/group_order_gate.hpp (`acceptsStorm`); w `src/game/` i `src/ui/`
  obsługa PPM na grupie, kursory i panel grupy (Grep `OrderGroupWalk`, `Cursor`, `rightClick`/`RightClick`, `Halt`).
Size: reading ≈ 35k, expected peak ≈ 60k.
Constraints: format mapy z zasad orkiestratora; ≤ ~6 KB, po polsku; wycinki ≤ ~150 linii produkcyjnych; granice
  modułów z docs/architecture/overview.md (UI nie zna `sim` poza tym, co już importuje); wskazać, skąd UI ma wiedzieć
  o wrogości celu i o `acceptsStorm` (snapshot czy zapytanie). Nie czytaj kodu Remake'a. Nic nie implementuj.
Done when: docs/archive/recon/combat-recon/c11a-code-map.md istnieje.
```

## Stan

- gałąź: `main` = `4edfdf9` + ten raport, roadmapa i korekta combat.md; niewypchnięte. Gałęzie
  `feat/combat-ranged-house-route`, `feat/combat-storm-state`, `feat/combat-ranged-house-phases`,
  `feat/combat-storm-order`, `feat/combat-storm-run`, `feat/combat-ranged-house-order` scalone. Zapis v17.
- testy: build bez ostrzeżeń, szybki zestaw 844/844 na `main`; pełny `check` nie biegł.
- bez przeglądu: `c45fb84..main`, ~3150 dodanych linii w `src`/`tests` (w tej sesji ~1100).
