# ADR-0011: Walka: starcie, pociski, śmierć, oddział w walce, atak jednostki i domu, szturm

- **Status:** Accepted (2026-10-24)
- **Data:** 2026-10-24
- **Poziom decyzji:** D2; odstępstwa w pkt 16: decyzja użytkownika (D3)

## Kontekst
Jednostki chodzą i przyjmują rozkazy marszu ([ADR-0009](0009-movement.md)), ale nie walczą: haki walki są puste,
`inFight` jest zawsze fałszem. Ten ADR ustala walkę wręcz i dystansową, pociski, HP, śmierć, walkę oddziału, rozkazy
ataku jednostki i domu, szturm oraz zniszczenie domu w zakresie potrzebnym walce. Projekt z tabelami pól, przepływem
i testami C1–C78: [notatka combat.md](../design/combat.md) (dalej „notatka”, elementy E1–E16). Werdykty przeglądu:
model stanu (**RS**), wojownik (**RF**),
oddział (**RG**). Zachowanie r16397: [starcie](../research/kam-remake/combat-fight.md)
(**F**), [wojownik](../research/kam-remake/combat-warrior.md) (**W**), [oddział](../research/kam-remake/combat-group.md)
(**G**), [pociski](../research/kam-remake/combat-projectiles.md) (**P**), [atak domu](../research/kam-remake/combat-house-attack.md)
(**H**). Poza zakresem (wieże, AI, skrypty, mgła, jednostki w domach, ogień, ruina, naprawa, audio): notatka §1.

Notatka jest specyfikacją szczegółów; ten ADR wiąże decyzje i poprawki z przeglądu. Gdzie się różnią, wiąże ADR.

## Decyzja

1. **Stan i zapis** (notatka E1, RS E1): pola i warianty z tabeli E1, dopisywane na koniec wariantów, wszystkie
   w `visit`. Zmiany względem tabeli:
   - `Projectile::fireTick` (`u32`) zamiast `elapsed`; `elapsed = tick − fireTick` jest pochodne, więc stan pocisku
     nie zmienia się do lądowania. Pełna pula (65535) → brak pocisku, losowania wystrzału już zużyte.
   - `Group::pruneGrace` (`bool`) dla odstępstwa #22 (pkt 16) (wycofane w sesji 123, zob. pkt 16).
   - `isDeadOrDying` = zadanie `DieTask` lub `VanishTask`, bez flagi `dying`. `memberInFight` = akcja `Fight`
     z przeciwnikiem-wojownikiem bez `DieTask`/`VanishTask`; `groupInFight` = któryś członek; bez pola w zapisie.
   - Odczyt zapisu odrzuca: `delay` poza [−1, 15], `vertexKind > 2`, duplikat w `offenders`, bit „wróg” na przekątnej
     macierzy sojuszy, naruszenie niezmiennika `houseAttackPhase ≠ 0xFF ⇔ current == AttackHouse ∧ targetHouse ważny`.
   - `kWorldSaveVersion` +1 z nowym odciskiem schematu; kodek komend +3 warianty i +1 wersja (pkt 15).
2. **Kolejność ticku i RNG** (notatka E2, RS E2, RF E10):
   - Nowy krok 0 ticku przed skryptami: regeneracja HP (pkt 9). Faza 4a grupy: co tick czyszczenie celów martwych
     i niewidocznych; co 5 ticków od `bornTick` czyszczenie napastników i pomoc (pkt 11); co 7 `CheckOrderDone`
     (pomijane według S7). Faza 4b, aktualizacja jednostki: test wroga co 6 → przybycie → test wroga na węźle → akcja
     → nowy krok → ruch → zadanie. Faza 7 pociski po slotach rosnąco. Sweep: zamknięte zwłoki, puste grupy, zniszczone
     domy, wylądowane pociski.
   - Obustronne ciosy w jednym ticku: bije niższy slot, zabity nie zadaje ciosu (ADR-0009 pkt 4). Import misji wstawia
     ręka po ręce, więc ręka 0 ma niższe sloty i wygrywa takie remisy na starcie; Remake ma tę samą skłonność,
     przyjęte. Ofiara dostaje `Fight` od `fightEnemy` napastnika i wykonuje go w T przy wyższym slocie, w T+1 przy
     niższym, jak w Remake'u. Komendy z ticku T: członek przejmuje rozkaz w T+1.
   - Domeny `RngDomain` (append): `Combat = 4` (slot jednostki), `GroupCombat = 5` (slot grupy), `Projectile = 6`
     (slot pocisku); `nonce` = tick; jeden `RandomStream` na aktualizację encji. Losowanie wywołane w aktualizacji
     jednej encji, a decydujące o innej (wezwanie ofiary, `enemyBlocksPush`), idzie ze strumienia encji aktualizowanej.
   - Losowania per zdarzenie: tabela notatki E2. Poprawka RS E2(c): przy lądowaniu `below(101)` tylko, gdy jednostka
     jest ważna i `friendlyFire ∨ wróg`. Dźwięki nie losują w `sim`.
3. **Sojusze i widoczność** (notatka E3, RS E3): `World::alliances[27][27]` (bit „wróg”, zapis i hash), może być
   asymetryczna; domyślnie różne ręce wrogami, ta sama ręka sojusznikiem. `kNatureOwner` przechodzi osobną gałęzią
   (zawsze sojusznik) przed indeksowaniem macierzy. Import misji ustawia macierz; do researchu komendy sojuszu
   wszystkie różne ręce są wrogami. `fullyRevealed(hand, tile)` zwraca prawdę do ADR-u mgły (Q8), `isVisible(unit)`
   prawdę do ADR-u zadań (Q11); obie wołane tylko w `combat_policy`.
4. **Wykrywanie wroga** (notatka E4, RF E4): tabela E4 z poprawkami:
   - Filtr przekątnej: `canStepDiagonal` i zgodny wierzchołek sprawdzane do `next` celu i drugi raz do jego
     `logicalTile()`, gdy ta leży po przekątnej (W Q1).
   - S9: łucznik szuka tylko, gdy jest bezczynny i (`faceDir == dirNA` ∨ `faceDir == direction`).
   - `checkForEnemy` zwraca prawdę bez walki (S10): `Walk` kończy tick bez ruchu (W Q6 M10).
   - Faza testu stojącego: `(tick + slot) mod 6 == 0` (Q2) ∧ ¬`inFight` ∧ `canInterruptAction` ∧ `mayAutoEngage`.
     Test na węźle: w ticku przybycia, gdy marsz porzucalny, bez fazy 6.
   - Wybór: wojownicy, gdy brak — cywile; zawsze `below(n)`, także dla n = 1. Wybór losowy jest stałą, nie
     parametrem (RF §4(3)).
   - Zasięg szukania łucznika liczony od kafla `next` celu do kafla strzelca (spójnie z sektorem i walidacją 16..120);
     łucznik w `Walk` nie szuka (bez wyjątku W „`WalkTo` bez celu rozkazu w zasięgu”). Oba do potwierdzenia
     researchem (Konsekwencje).
5. **`Fight` wręcz i obrażenia** (notatka E5, E6, RF E5, E6):
   - Automat, kroki, pauzy, obrót na kroku 0 i walidacja jak E5. Wierzchołek przekątnej zajmuje tylko melee.
   - Nowy cel znaleziony w walidacji idzie tą samą ścieżką co `checkForEnemy`: dopisanie do `offenders`, `locked`.
   - `cycle = max(Count(Work, direction), 1)`, `step = animStep mod cycle`, bez zerowania przy obrocie (skok fazy przy
     różnych `Count` per kierunek to zachowanie Remake'a). Import ostrzega, gdy melee ma `Count(Work) ≤ strikeStep`
     albo dystansowy `Count(Work) ≤ firingStep` w którymś kierunku.
   - `meleeDamage` całkowicie: `D = (attack + [cel konny]·attackHorse)·multipliers[m] div max(defence, 1)`, `m` jak E6,
     asercja `dir ≠ dirNA`; trafienie `D ≥ below(101)` → `hit(1)`. Zdarzenie `MeleeStrike` niesie `hit`.
   - Koniec walki: `Stay(afterFightStay = 50)`, melee zostaje w ostatnim kierunku.
6. **`Fight` dystansowa** (notatka E7, RF E7): parametry z `combat.json` `ranged`. Na kroku 0 przy `delay = −1`:
   `delay = aimMin + below(aimRandom)`. Potem w każdym ticku: `delay > 0` → `--delay` i koniec ticku bez
   `++animStep`; `delay == 0` → dalej (strzał w ticku `d + 1` od pierwszego ticku na kroku 0). Na kroku `firingStep`:
   `lastShotTick = tick`, wystrzał (pkt 7), `delay = −1`. Zdarzenie `RangedAim` na kroku `aimSoundStep`. Przeładowanie,
   walidacja (`16 ≤ d² ≤ 120`, `fullyRevealed`), zmiana celu i powrót do `faceDir` jak E7.
   `canInterruptAction(unit, forced)` = `forced ∨ ¬locked` dla dystansowych, `¬locked` dla melee.
7. **Pocisk: celowanie** (notatka E8, RS E8, Q3), `Fixed` Q16.16, kolejność kroków:
   `P` → `V` → `s` → przechwycenie → rozrzut → docisk → łuk → ochrona sojuszników.
   - `V` jak E8, składowe przekątne × `predictDiagonal` z danych (pkt 16, #21) (wycofane w sesji 123, zob. pkt 16).
   - Przechwycenie: `A = 0` albo wyróżnik < 0 → `t = 0`; `t = 0` → brak pocisku (zużyte tylko losowanie prędkości).
     Pozostałe gałęzie P §4 zostają. Asercja `|P| < 181` kafli (granica `C = P·P` w Q16.16).
   - Łuk losowany zawsze, z `d'` sprzed ochrony. Jednostka: `arc = (d' − 4)/(10,99 − 4)·(arcBase + U[−r, r])`; dom:
     `arc = max((d' − 4)/6,99·arcBase + U[−r, r], 0)` (P §7). Łuk jest w stanie (Q7).
   - Ochrona sojuszników: tylko gdy kafel `roundHalfEven(punkt)` leży w mapie; zajęty przez sojusznika strzelca →
     punkt = bieżąca `PositionF` celu.
   - Cel w dom jak E8 (losowa komórka stopy, `houseJitter`, punkt bez docisku).
   - Liczby z danych `×100`/`×10000` zamienia na `Fixed` jedna funkcja `Fixed::fromRatio` (zaokrąglenie w dół, floor).
8. **Pocisk: lot i lądowanie** (notatka E9, RS E9):
   - `L` w przestrzeni ekranu jak E9, `hY(p) = p.y − h(p)·heightScale`, `heightScale = 0,03` z danych (Remake
     `1/33,333`; różnica < 10⁻⁵ kafla). `heightScale` dotyczy wysokości w jednostkach Remake'a; sim przelicza
     naszą wysokość terenu (`round(h_R·17/10)`) przez `×10/17`, więc uniesienie to `h·3/170` kafla jak teren.
     `flightTicks = max(⌈L/s⌉, 1)`, lądowanie w ticku `fireTick + flightTicks − 1`.
   - Hit-test: najbliższa jednostka z `|PositionF − punkt|² ≤ 1` w kaflach 4×4 według `UnitOccupancy`, z pominięciem
     zwierząt i umierających (#23) (wycofane w sesji 123, zob. pkt 16); remis: pierwsza w skanie Y, X. Bliskość, ważność, dom bez ważnej jednostki:
     jak E9.
   - Obrażenia: `dmg = roundHalfEven(attack·10000, max(defence·10000 + shield1e4, 10000))`; `dmg ≥ below(101)` →
     `hit(1)`. `friendlyFire = true` (S23) rani także sojuszników i własne domy.
9. **HP i regeneracja** (notatka E10, RF E10, Q12): `hit(unit, amount, hand)`: przy pełnym HP
   `hpRegenFrom = tick`; `HP = max(HP − amount, 0)`; HP 0 i nie umiera → `kill`. Regeneracja w kroku 0 ticku (pkt 2),
   pętla po jednostkach bez `isDeadOrDying`: `HP < max ∧ tick > hpRegenFrom ∧ (tick − hpRegenFrom) mod restorePace == 0`
   → `HP + 1`; `restorePace = 0` wyłącza. Wynik trafienia w ticku regeneracji nie zależy od slotów. Wstawienie
   jednostki: `hpRegenFrom = tickCount()`.
10. **Śmierć** (notatka E11, RF E11, Q1): `kill` jak E11. `DieTask::startTick` = tick rozpoczęcia śmierci T (przy
    wymianie w toku: tick końca kroku wymiany). W ticku `startTick` akcja i zadanie śmierci nic nie robią, niezależnie
    od slotu; `animStep` rośnie od T+1. Zamknięcie zwłok, gdy `tick − startTick == Count(Die, direction)`: zwolnienie
    kafla, `UnitRemoved`, slot w sweepie. Grupa w ticku T: usunięcie z `members`, nowy chorąży = najbliższy członek bez
    `isDeadOrDying` (kwadrat odległości od miejsca śmierci; remis: niższy indeks), przycięcie `unitsPerRow`,
    ponowny przydział, `OrderRepeat(False)` według S21; pusta → `GroupDied`.
11. **Oddział w walce** (notatka E12, RG E12): predykaty z pkt 1; co 5 ticków czyszczenie napastników (S12, #22) (wycofane w sesji 123, zob. pkt 16),
    potem pomoc: melee przez `pickOffender` (S13), łucznicy `OrderFight` dla każdego napastnika w zasięgu, wygrywa
    ostatni (wniosek z G §4.5, do potwierdzenia). `OrderRepeat`, pomijanie `CheckOrderDone`, `MemberOrderTask::forced`
    i przejmowanie rozkazu przy `canInterruptAction(unit, forced)` jak E12.
12. **Atak jednostki** (notatka E13, RG E13): jak E13 z poprawkami:
    - `clearOffenders`: komenda ataku czyści napastników; ponowienie ze śledzenia i z `OrderRepeat` nie czyści.
      Tak samo komendy gracza: marsz, halt, formacja, połączenie, podział i karmienie (u AI marsz, halt, formacja,
      połączenie i karmienie listy nie czyszczą, bo grupa może gonić napastnika); podział czyści u każdego, jak Remake.
    - Śledzenie: `octile(dowódca.tile, cel.tile)`.
    - `Halt` przy `order ∈ {AttackUnit, AttackHouse, Storm}` albo `orderTileSet == false` → marsz grupy na kafel `next`
      dowódcy.
    - Łucznicy: dowódca w zasięgu 10,99 → stanowisko = kafel dowódcy; dalej → trasa `walkUnitTo` do `next` celu
      z `distance100 = 1099`, stanowisko = ostatni węzeł. Członkowie dostają miejsca wokół stanowiska przez przydział
      jak `orderGroupWalk` (ADR-0009 pkt 6). Brak trasy → rozkaz `None` i zdarzenie #17.
13. **Atak domu i zniszczenie** (notatka E14, RG E14, Q4, Q9): jak E14 z poprawkami:
    - Fazy w `MemberOrderTask` (Q4) z niezmiennikiem z pkt 1.
    - Każdy `Stay(N)` zadania walki ma `ticksLeft = max(N, 1)` (jedna funkcja pomocnicza; `ticksLeft = 0` w `StayAction`
      znaczy postój bez końca). Faza 1 melee trwa 1 tick (Q9).
    - Postoje faz 1–4 są zablokowane (`locked = true`, jak `LockedStay`): przechodzący czekają, nie pchają. Rozkazy
      przerywają je przez `canInterruptAction`.
    - Faza 1 melee: bez obrotu, gdy jednostka stoi na komórce domu (H §2.1).
    - `maxHealth = (woodCost + stoneCost)·healthPerResource` z `houses.dat`; rynek nie ma tam rekordu, więc jego koszty
      (5 + 6) są w `houses.json`; walidacja `maxHealth > 0`.
    - `RouteGoal` „dom”: cel to wszystkie kafle w promieniu od komórek domu, z deduplikacją. Od sesji 54 A* szuka od
      jednostki, a `h` mierzy odległość do najbliższej komórki celu ([ADR-0014](0014-astar-route-shape.md)); wcześniej
      zasiew od celu i `h` do startu (korekta z sesji 44).
    - Strzelec za blisko (#19), ponowienie zadań (#18), `Cycle` procarza (#24): pkt 16 (wycofane w sesji 123, zob. pkt 16).
    - `destroyHouse` jak E14: dom znika bez ruiny i ognia (Konsekwencje).
14. **Szturm** (notatka E15, RG E15): jak E15. Reguła walki dla `Storm` działa dla każdego źródła, także `Mission`.
    `locked` przez cały bieg łącznie z opóźnieniem rzędu. Rozkaz wydany w biegu czeka w `pending` (Q10).
15. **Komendy, zdarzenia, snapshot, prezentacja** (notatka E16, RS E16):
    - Komendy `OrderGroupAttackUnit`, `OrderGroupAttackHouse`, `OrderGroupStorm` jak E16; nie losują.
    - Zdarzenia z tabeli E16 plus `RangedAttackNoRoute{group, owner}` (#17). `World::lastEvents()` jest tylko dla
      prezentacji (`game`, `ui`, audio) i nie jest stanem. Konsument w `sim` (AI, skrypty) czyta zapisywaną kolejkę
      zdarzeń w `visit` albo pola stanu; kolejka wchodzi z ADR-em AI lub skryptów. `game` czyta `lastEvents()` po
      każdym ticku, także przy nadrabianiu.
    - Dźwięk trafienia strzały liczy `game` z widoku pocisku: gdy `flightTicks − elapsed == min(hitSoundLead, flightTicks)`.
    - `ProjectileSnapshot` jak E16; `screenStart` zawiera już przesunięcie startu i render go nie przesuwa.
    - Wymagania wobec `game`, `ui`, `render`: tabela E16.
16. **Miękkie reguły i odstępstwa** (notatka §4, RF §4): każda reguła S1–S23 to jedna funkcja w
    `src/sim/src/combat_policy.cpp` (`kr/sim/combat_policy.hpp`) albo parametr `combat.json`; bramka zostaje
    w `group_order_gate.cpp`. Haki `World` tylko wołają te funkcje. Zmiany względem tabeli §4:
    - Jeden predykat `mayAutoEngage(unit)` (r16397: prawda) wołają S1, S2, wezwanie ofiary i S13. Odstępstwo
      „wyjście z wymuszonej walki” (kandydat w [deviations.md](../design/deviations.md)) zmienia tylko ten predykat
      i `acceptsGroupOrder`.
    - `canInterruptAction(unit, forced)` ma jedną sygnaturę dla melee i dystansowych; hak ruchu podaje jednostkę,
      `forced` pochodzi z `MemberOrderTask`.
    - S10 przeniesione do `combat_policy`; S8 bez parametru; S9 z wyjątkiem `dirNA` (pkt 4).

    Przyjęte odstępstwa, każde jedną wymienną regułą ([deviations.md](../design/deviations.md)):

    | # | Reguła | r16397 | Reimagined |
    |---|---|---|---|
    | 17 | gałąź braku trasy w `issueGroupAttack` (S15; zdarzenie, nie predykat polityki) | łucznicy bez trasy porzucają rozkaz po cichu | to samo plus zdarzenie `RangedAttackNoRoute`; `game` gra dla własnej ręki dźwięk odmowy (`sfxCantPlace`) (wycofane w sesji 123, zob. pkt 16) |
    | 18 | `houseAttackRetry()` (S16) | nic nie odnawia zakończonego zadania | co 7 ticków przy `AttackHouse`, domu żywym i wrogim: członek niewalczący z `current ≠ AttackHouse` dostaje rozkaz ataku domu ponownie, bez czyszczenia napastników |
    | 19 | `rangedTooCloseToHouse()` | faza 0, `d < 4`: `Stay(20)` i koniec zadania | marsz na najbliższy kafel z `4 ≤ d ≤ 10,99` (`RouteGoal` dom z przedziałem), potem faza 1; brak trasy → jak r16397 |
    | 20 | `switchFromCivilian()` | melee walczący z cywilem nie zmienia celu | w fazie testu co 6 ticków `findEnemy` tylko wśród wojowników; znaleziony → zmiana celu jak w walidacji i dopisanie do `offenders` |
    | 21 | `projectiles.predictDiagonal100` | 70 | 100 (dokładny wektor prędkości) |
    | 22 | `pruneOffender()` (S12) | w trybie „zapomnij drobnych” bez walczących członków lista czyszczona od razu | pierwsza taka kontrola ustawia `pruneGrace` i zostawia listę, druga z rzędu czyści jak r16397; walczący członek zeruje flagę |
    | 23 | `projectileCannotHit(unit)` | zwierzęta i zwłoki biorą udział w hit-teście | walidacja po wyborze trafienia, nie pominięcie w wyborze: wybrane zwierzę lub zwłoki nie są trafiane |
    | 24 | `rangedHouseCycle()` | `Cycle = max(AnimLen, 1) − firingStep` w `Byte`, może się przekręcić | wynik `max(…, 0)`; działa tylko, gdy pomiar `Count(Work)` procarza da `< 15` |

    Bez zmian: friendly fire (S23) i nieprzerywalny szturm (S18).
    Odstępstwa #17, #18, #19, #21, #22, #23 i #24 wycofane w sesji 123 (2026-11-22): wrócono do zachowania Remake r16397
    ([deviations.md](../design/deviations.md), sekcja Wycofane). #17: bez zdarzenia `RangedAttackNoRoute`, rozkaz
    porzucany po cichu. #23: zwierzę lub zwłoki wybrane przy lądowaniu nie przechodzą walidacji, pocisk trafia w dom,
    bez obrażeń dla nich. Miejsca opisujące stan sprzed wycofania: pkt 2 (`pruneGrace`), pkt 7, pkt 8, pkt 11, pkt 13,
    wiersz 17 tabeli, wiersze C42, C55, C58, C61, C65 i „nowe” tabeli testów, wiersz ADR-0009 pkt 2 i tabela domyślnych.
    Scenariusze i testy w tych miejscach pilnują teraz zachowania Remake r16397.
17. **Dane `assets_src/units/combat.json`** (notatka §5, RS §5): sekcje i wartości z tabeli §5, czyta je
    `data::readCombatRules` z walidacją zakresów. Zmiany: bez `detect.randomTargets`; `projectiles.predictDiagonal100`
    = 100 (#21); `projectiles.heightScale1e4 = 300`; tarcze jako `1e4` do wzoru z pkt 8. Walidacja dodatkowo:
    `aimMin + aimRandom − 1 ≤ 15`, `speed1e4 − speedJitter1e4 > 0`. `houses.json`: `woodCost`, `stoneCost` rynku.
18. **Testy-kotwice:** C1–C78 z notatki, liczby z raportów, z poprawkami:

    | Test | Zmiana |
    |---|---|
    | C2b | zapis i odczyt w losowych tickach bitwy, potem hash co tick równy przebiegowi ciągłemu |
    | C3 | także bit „wróg” na przekątnej, niezmiennik `houseAttackPhase`; test parsera odrzuca dane łamiące walidację pkt 17 |
    | C5b | `friendlyFire = false`, sojusznik w punkcie lądowania → 1 losowanie zamiast 2 |
    | C10a, C15b | łucznik z `faceDir = dirNA` strzela; przekątna z drzewem dla `logicalTile()` celu w kroku |
    | C16a | dwie jednostki melee z HP 1 i krokiem 5 w tym samym ticku → ginie wyższy slot, hash powtarzalny |
    | C24a, C25 | `m(N,S) = 0`, `m(N,N) = 4`, `m(N,E) = 2`, `m(NW,SE) = 0`, `m(N,NW) = 3`; C25 na 10 000 seedów |
    | C27b | Rogue strzela w ticku `d + 16` od pierwszego ticku na kroku 0 |
    | C34, C36b | lądowanie 4 / 10,99 od strzelca (bez warunku „na linii”); cel przy krawędzi mapy |
    | Q3 | `A = 0` → brak pocisku, 1 losowanie |
    | C38, C39 | C38 sprawdza przynależność do przedziału; C39 plus typ z `Defence 0` bez tarczy, jeśli import go ma |
    | C42 | zwierzę i zwłoki przy punkcie lądowania nie pochłaniają strzał (#23) (wycofane w sesji 123, zob. pkt 16) |
    | C44–C46 | C44: T+100 to wybór z 99–100 (F §7); C45a: zamiana slotów → ten sam HP; C46: cywil się regeneruje, HP zwłok zostaje 0 |
    | C47, C78 | w obu układach slotów zabójcy i ofiary; C78 także przy nadrabianiu wielu ticków |
    | C55 | pomocnicy zawracają po dwóch kolejnych kontrolach bez walczących (#22) (wycofane w sesji 123, zob. pkt 16) |
    | C56 | łucznicy strzelają do napastnika z listy w zasięgu; który — bez przypięcia |
    | C58 | liczba kontroli z ruchem celu między ponowieniami: 1 / 2 / 3 dla odległości 0–7 / 8–11 / 12–15, cel przesuwany w harnessie (wycofane w sesji 123, zob. pkt 16) |
    | C61 | plus zdarzenie `RangedAttackNoRoute` (#17) (wycofane w sesji 123, zob. pkt 16) |
    | C63, C64 | rynek 550 pada w ciosie 275; przechodzień czeka przy bijącym dom; C64 po `max(N, 1)` |
    | C65 | strzelec 3 kafle od domu odchodzi na `d ≥ 4` i strzela (#19) (wycofane w sesji 123, zob. pkt 16) |
    | C70 | wytrzymałość tylko ze zbioru {12, 13} albo ≥ 2400 prób dla ±2 % |
    | nowe | `Halt` w ataku → szyk wokół `next` dowódcy; zapis–odczyt–hash w fazie 2 ataku domu; `combat_policy` z `mayAutoEngage = false` nie wchodzi w walkę żadnym z 4 wyzwalaczy; ponowienie ataku domu (#18); zmiana celu z cywila (#20); wyprzedzenie celu idącego ukośnie (#21) (wycofane w sesji 123, zob. pkt 16; #18 i #21 nie są już nowe) |

## Rozważone alternatywy

| Opcja | Dlaczego nie |
|---|---|
| Faza testu wroga z `bornTick` jednostki | Jednostki misji testowałyby w tym samym ticku; Remake rozprasza fazy. |
| Globalna faza `tick mod 6` | Cała armia reaguje naraz. |
| Skan wroga po liście jednostek | Kolejność losowania zależna od slotów. |
| Regeneracja na początku aktualizacji jednostki | Przeżycie przy HP 1 zależy od slotu napastnika (RF E10). |
| Animacja śmierci od T albo T+1 zależnie od slotu | Kolejność inna niż w Remake'u, więc i tak nie odda jego par; różnica ≤ 1 tick. |
| Osobne zadanie `AttackHouseTask` | Zastąpiłoby `MemberOrderTask` i zgubiło `pending`, `forced`, `attackingUnit`. |
| `DieAction`, pole `inFight` | `StayAction` z `anim` wystarcza; stan pochodny w zapisie. |
| `lastShotTick` w `MemberOrderTask` | Zadanie znika po zakończeniu rozkazu, a nowy rozkaz tworzy je od zera, więc ochrona przeładowania by nie działała; pole jest w `Unit` (sesja 46). |
| Rezolucja ciosów na końcu fazy | Obustronne zabójstwa, których Remake nie ma. |
| Licznik cyklu zerowany przy obrocie | Zmienia fazę przy różnych `Count` per kierunek. |
| `roundHalfEven(2·attack, 2·(def + shield))` | 2× za duży wynik przy `def + shield < 1`; tylko tarcze wielokrotności 0,5. |
| `__int128` w wyróżniku | Q32.32 w int64 wystarcza do `|P| < 181`. |
| Łuk w `render` z hasha slotu | `render` musiałby znać ziarno i klucz `sim`. |
| `elapsed` w stanie pocisku | Zapis co tick; `fireTick` daje to samo. |
| Kolizja pocisku w locie | Remake jej nie ma. |
| `lastEvents()` jako wejście AI i skryptów | Znika przy zapisie w T, desync replayu i MP. |
| Sojusze tylko w `game` | Bramka i wybór celu są w `sim`. |
| Reguły walki rozproszone w ruchu | Odstępstwo „wyjście z wymuszonej walki” wymagałoby zmian w wielu miejscach. |

## Konsekwencje

- Zmiany w istniejących decyzjach:

  | Decyzja | Zmiana |
  |---|---|
  | ADR-0002 pkt 2 | krok 0 regeneracja HP; kolejność w aktualizacji jednostki z pkt 2 |
  | ADR-0002 pkt 3 | +3 komendy, wersja kodeka +1 |
  | ADR-0002 pkt 4 | konwersja danych na `Fixed` przez `Fixed::fromRatio` (zaokrąglenie w dół, floor) |
  | ADR-0002 pkt 5 | domeny 4–6; losowania o innej encji ze strumienia encji aktualizowanej |
  | ADR-0002 pkt 6 | „umierający” = `DieTask`/`VanishTask`; zwłoki w puli do zamknięcia, potem sweep |
  | ADR-0002 pkt 8–9 | `ProjectileSnapshot`; `lastEvents()` tylko dla prezentacji; hash obejmuje pulę pocisków i macierz sojuszy |
  | ADR-0002 pkt 10 | `kWorldSaveVersion` +1, nowy odcisk schematu |
  | [ADR-0007](0007-houses.md) | `House::damage`, `destroyHouse` z przeliczeniem blokad i przechodniości; koszty rynku w `houses.json` |
  | [ADR-0008](0008-units.md) pkt 2 | `Unit::hpRegenFrom`; `StayAction::anim`, `animate`; pasek HP z pkt 15 |
  | ADR-0009 pkt 1 | `VertexOccupancy` także z wierzchołków walki wręcz; testy wroga w aktualizacji jednostki |
  | ADR-0009 pkt 2 | `RouteGoal` „dom” z heurystyką z pkt 13 i przedziałem odległości (#19) (wycofane w sesji 123, zob. pkt 16) |
  | ADR-0009 pkt 6 | `GroupOrder` += `AttackUnit`, `AttackHouse`, `Storm`; `orderTileSet`, `orderFacing`; `Halt` w ataku; `AbandonWalkAction` i śledzenie celu dostają wywołującego |
  | ADR-0009 pkt 7 | `acceptsGroupOrder(context, source, kind)`; `inFight` prawdziwy; haki wypełnia `combat_policy`; miejsce odstępstwa „wyjście z wymuszonej walki” to `mayAutoEngage` i bramka (zamiast bramki, `canAbandon()` i kontroli wroga) |
  | [ADR-0010](0010-in-game-ui.md) pkt 8, 10, 11 | szturm aktywny; PPM na wrogu → atak; kursor `Attack`; aktywności walki |

- Luka niedokończonej implementacji, nie odstępstwo: zniszczony dom znika do czystego terenu bez ruiny
  (`AddHouseRemainder`), a uszkodzony nie płonie (ogień od `damage`, H §3–§4). Wejdzie z ADR-em domów (backlog).
- Research lub pomiar przed wycinkiem; do tego czasu obowiązuje decyzja domyślna z tego ADR-u:

  | Pytanie | Domyślnie | Przed wycinkiem |
  |---|---|---|
  | `Count(Work/Die)` per typ i kierunek (F §13 p. 1), także dla #24 | bez zerowania fazy przy obrocie; #24 nieaktywne | `FightAction` wręcz (wycofane w sesji 123, zob. pkt 16) |
  | komenda sojuszu w skrypcie misji | różne ręce wrogami | sojusze i dane walki |
  | remis przy wyborze nowego chorążego i najbliższego członka celu (`<`/`<=`) | niższy indeks | śmierć |
  | remis hit-testu przy lądowaniu (`UnitsHitTestF`) | pierwszy w skanie Y, X | pociski |
  | czy umierająca jednostka zostaje w `IsUnit` | nieistotne dla hit-testu przy #23 (wycofane w sesji 123, zob. pkt 16) | pociski |
  | zasięg szukania łucznika od `PositionF` czy kafla; wyjątek `WalkTo` w bramce łucznika (RF B5) | kafel `next`; brak wyjątku | `FightAction` dystansowa |
  | cel trasy strzelca do domu (`Route_Make`, `fDistance`) | A* do regionu `d ≤ r` od najbliższej komórki | atak domu |
  | `sfxArrowHit` przy locie ≤ 6 ticków | w pierwszym ticku lotu (pkt 15) | render pocisków |
  | wygląd paska HP; źródło nazwy ręki do „Owner” | — | UI walki |

- Wykonanie rozkazu wydanego w trakcie szturmu po biegu (Q10) przypina C72 tymczasowo, do sprawdzenia w r16397.
- Kolejka zdarzeń w zapisie dla konsumentów w `sim`: ADR AI lub skryptów.
- Wycinki implementacji: zrealizowane, faza zamknięta ([status](../status.md)).
