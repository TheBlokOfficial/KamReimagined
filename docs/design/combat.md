# Notatka projektowa: walka

Status: wejście do ADR-0011 (przyjęty 2026-10-24); wycinki C0a–C12b zrealizowane (sesje 29–50); decyzje są w ADR-ze.

Decyzje: [ADR-0011](../decisions/0011-combat.md); werdykty przeglądu: [reviews/combat-state.md](../archive/reviews/combat-state.md),
[reviews/combat-fighter.md](../archive/reviews/combat-fighter.md), [reviews/combat-group.md](../archive/reviews/combat-group.md).

Wejście do design review i ADR-0011. Zakres: starcie wręcz i dystansowe, pociski, HP, śmierć, walka oddziału, rozkazy
ataku jednostki i domu, szturm, zniszczenie domu w zakresie potrzebnym walce. Wzorzec zachowania: r16397 według
raportów: [starcie](../research/kam-remake/combat-fight.md) (dalej **F**), [wojownik](../research/kam-remake/combat-warrior.md)
(**W**), [oddział](../research/kam-remake/combat-group.md) (**G**), [pociski](../research/kam-remake/combat-projectiles.md)
(**P**), [atak domu](../research/kam-remake/combat-house-attack.md) (**H**). Tło: [rozkazy grupy](../research/kam-remake/group-orders.md),
[chód](../research/kam-remake/unit-walk.md), [ADR-0002](../decisions/0002-simulation-core.md),
[ADR-0008](../decisions/0008-units.md), [ADR-0009](../decisions/0009-movement.md), [ADR-0010](../decisions/0010-in-game-ui.md),
[przegląd ruchu](../archive/reviews/movement.md) §8.

Stan kodu `sim`: `Unit` ma `hitPoints`, akcje `Stay`/`Walk`/`Steer`, zadania `NoTask`/`VanishTask`/`MemberOrderTask`;
`Group` ma tylko `GroupOrder::{None, WalkTo}`; puste haki walki (`checkForFight`, `checkForEnemy`,
`fightBlocksExchange`, `enemyBlocksPush`); `GroupOrderContext::inFight` zawsze fałsz; `House` bez uszkodzeń;
brak sojuszy, mgły, puli pocisków, zdarzeń w górę, akcji `AbandonWalk` i celu „dom” w `RouteGoal`; `RngDomain` ma
wartości 0–3.

Oznaczenia: **O** = obserwowalne (specyfikacja z raportu), **I** = wybór wewnętrzny (do oceny w review). Testy
`Cn` używają liczb z raportów; statystyki (`Attack`, `Defence`, `HitPoints`, `Count`) test czyta z `unit.dat` przez
import ze `statPatches`, nie z tej notatki.

## 1. Cel i zakres

| W zakresie | Poza zakresem (miejsce na przyszłość) |
|---|---|
| Akcja walki wręcz i dystansowej, obrażenia, HP, regeneracja, śmierć z animacją | Wieża strażnicza i `ptTowerRock` (ADR domów/wież; typ pocisku zarezerwowany w danych) |
| Wykrywanie wroga, wybór celu, wejście i wyjście z walki | AI: `AutoAttackRange`, `CheckForEnemyPassingBy`, powiadomienia AI (ADR AI; hak w `combat_policy`, S11) |
| Pociski: strzała, bełt, kamień procarza (wystrzał, lot, lądowanie) | Skrypty: `ProcUnitDied`, `HitPointsInvulnerable`, `HitPointsChangeFromScript`, zmiana sojuszy (ADR skryptów; zdarzenia E16 są ich źródłem) |
| Stan „oddział w walce”, napastnicy, pomoc członków, powrót do rozkazu | Mgła wojny: predykat `fullyRevealed(hand, tile)` zwraca prawdę do ADR-u mgły |
| Rozkazy: atak jednostki, atak domu, szturm; śledzenie celu; `AbandonWalk` | Jednostki w domach (`Visible`): predykat `isVisible(unit)` zwraca prawdę do ADR-u zadań |
| Uszkodzenia domu, zniszczenie (usunięcie, zwolnienie kafli), los atakujących | Ogień (poziomy z `damage`), naprawa, dom w budowie, ruina (`AddHouseRemainder`), mieszkańcy, podklasy `Demolish` (ADR domów) |
| Sojusze (macierz rąk), zdarzenia w górę, komendy, wymagania wobec `game`/`ui`/`render` | Statystyki rąk, audio, komunikat głodu, podział i łączenie oddziałów |

## 2. Przegląd przepływu walki

| # | Etap | Gdzie | Element |
|---|---|---|---|
| 1 | Wróg w zasięgu: test co 6 ticków (stojący), na każdym węźle marszu i szturmu, po stracie przeciwnika, gdy zaatakowano | aktualizacja jednostki | E4 |
| 2 | Wybór celu: losowo spośród wojowników, gdy brak — cywili | `findEnemy` | E4 |
| 3 | Wejście: akcja `Fight`, napastnik dopisany do grupy, ofiara natychmiast szuka własnego celu | jednostka → grupa | E5, E12 |
| 4 | Cykl ciosu (krok 5) lub celowanie i strzał | akcja `Fight` | E5, E7 |
| 5 | Trafienie wręcz albo pocisk w locie do lądowania | akcja / faza pocisków | E6, E8, E9 |
| 6 | −1 HP; HP 0 → śmierć, usunięcie z grupy w tym ticku | `World::kill` | E10, E11 |
| 7 | Pomoc członków co 5 ticków, czyszczenie napastników | aktualizacja grupy | E12 |
| 8 | Zabójca w następnym ticku: nowy cel albo koniec walki i `Stay(50)` | akcja `Fight` | E5 |
| 9 | Ostatni napastnik usunięty → powtórzenie rozkazu grupy | aktualizacja grupy | E12 |
| 10 | Zwłoki przez `Count(Die)` ticków, potem zwolnienie kafla i slotu | zadanie `Die`, sweep | E11 |

## 3. Elementy projektu

### E1. Model stanu i format zapisu (I)

Akcje i zadania jako warianty POD dopisywane na koniec (ADR-0002 pkt 7). Wszystkie pola poniżej: zapis i hash przez
`visit`, chyba że zaznaczono inaczej.

| Encja | Pole / wariant | Typ | Snapshot / widok |
|---|---|---|---|
| `Unit` | `hpRegenFrom` (tick bazowy regeneracji, E10); `lastShotTick` (0 = nie strzelał; przeżywa rozkaz, jak w oryginale) | `u32`, `u32` | — |
| `StayAction` | `anim` (pętla `data::UnitAction`), `animate` (czy `animStep` rośnie) | `u8`, `bool` | `animId` |
| `UnitAction` += `FightAction` | `opponent`, `delay` (−1 nowy cykl; wręcz: pauza 0/1; dystans: ticki celowania), `locked`, `vertex` + `vertexKind` (0 brak, 1 NW–SE, 2 NE–SW) | `EntityId<Unit>`, `i8`, `bool`, `TilePos`, `u8` | `animId = Work` |
| `UnitAction` += `StormAction` | `delayLeft`, `stamina`, `tilesDone` | `u16`, `u8`, `u8` | `animId = Walk` |
| `UnitAction` += `AbandonWalkAction` | bez pól (dokańcza krok na polach `step` jednostki) | — | `Walk` |
| `UnitTask` += `DieTask` | `phase` (`PendingExchange`, `Animating`), `killerHand`, `startTick` | `u8`, `u8`, `u32` | `animId = Die` |
| `MemberOrderTask` | `PendingOrder` += `AttackUnit`, `Fight`, `AttackHouse`, `Storm`; `forced`; `current` (`Walk`/`AttackHouse`/`Storm`, odpowiednik `fOrder`); `targetUnit`; `targetHouse`; `stormDelay`; `attackingUnit`; `houseAttackPhase` (0xFF = brak) | `u8`, `bool`, `u8`, `EntityId<Unit>`, `EntityId<House>`, `u16`, `EntityId<Unit>`, `u8` | aktywność (E16) |
| `Group` | `GroupOrder` += `AttackUnit`, `AttackHouse`, `Storm`; `targetUnit`, `targetGroup`, `targetHouse`; `offenders` (lista, bez duplikatów, ≤ 65535); `followTicker`; `orderTileSet` (Remake `fOrderLoc = (0,0)`); `orderFacing` (fałsz = `dirNA`) | `EntityId`×3, `vector<EntityId<Unit>>`, `u16`, `bool`, `bool` | — |
| `House` | `damage` | `u16` | widok `const` |
| `Pool<Projectile>` (nowa, ≤ 65535) | `type`, `shooter`, `shooterHand`, `from` (pozycja strzelca), `target` (punkt lądowania), `speed`, `length`, `elapsed`, `flightTicks`, `arc`, `screenStart`, `screenEnd` | `u8`, `EntityId<Unit>`, `u8`, `Fixed`×2, `Fixed`×2, `Fixed`, `Fixed`, `u16`, `u16`, `Fixed`, `Fixed`×2, `Fixed`×2 | `ProjectileSnapshot` (E16) |
| `World` | macierz sojuszy `alliances[27][27]` (E3) | bity | `isEnemy(a, b)` |
| `World` | zdarzenia ostatniego ticku (E16) | wektor, **nie stan** | `lastEvents()` |
| cache | `VertexOccupancy` także z `FightAction::vertex` (E5) | pochodny, bez zapisu | — |

- `isDeadOrDying(unit)` = zadanie `DieTask` lub `VanishTask`; osobnej flagi `dying` nie ma (doprecyzowanie ADR-0002
  pkt 6). Slot zwalnia sweep w ticku zamknięcia zwłok.
- `inFight` członka i grupy są predykatami pochodnymi (akcja `Fight`, przeciwnik żywy wojownik), bez pola.
- `kWorldSaveVersion` +1, dopisany odcisk schematu; kodek komend +3 warianty (E16).

**Zmiana (C6b):** `lastShotTick` leży w `Unit` (4 B na jednostkę), nie w `MemberOrderTask`: zadanie znika z końcem
rozkazu, a nowy rozkaz tworzy je od zera, więc ochrona przed nadużyciem szybkostrzelności prawie by nie działała.
Odczyt zapisu odrzuca `lastShotTick > tick`.

**Odrzucone:** osobne zadanie
`AttackHouseTask` (zastąpiłoby `MemberOrderTask` i zgubiło miejsce w szyku, `faceDir` i oczekujący rozkaz); `DieAction`
jako nowa akcja (`StayAction` z `anim` obsłuży też zamach przy domu, jak `LockedStay(…, uaWork)` Remake'a); pole
`inFight` w `Group` (stan pochodny w zapisie).

**Testy:** C1 zapis → odczyt → hash identyczny w trakcie walki z pociskami w locie, zwłokami i atakiem domu; C2 ten sam
seed i komendy → identyczny hash co tick przez 2000 ticków bitwy 20 na 20 (determinizm); C3 odczyt zapisu z
`delay` poza [−1, 15], `vertexKind > 2` lub `offenders` z duplikatem jest odrzucany.

### E2. Kolejność ticku i strumienie RNG (I, skutki O)

Kolejność według ADR-0002 pkt 2 i ADR-0009 pkt 4:

| Faza | Walka w fazie |
|---|---|
| 4a grupy (po slotach) | co tick: czyszczenie celów martwych/niewidocznych; co 5 od `bornTick`: czyszczenie napastników + pomoc (E12); co 7: `CheckOrderDone` dla ataku (E13), pomijane w walce |
| 4b jednostki (po slotach rosnąco) | regeneracja (E10) → test wroga co 6 / na węźle (E4) → przybycie → akcja (`Fight`, `Storm`, `AbandonWalk`, `Stay`, `Walk`) → nowy krok → ruch → zadanie (`MemberOrderTask` z fazami ataku domu, `DieTask`) |
| 5 zwierzęta | bez zmian |
| 7 pociski (po slotach rosnąco) | krok lotu, lądowanie, skutek (E9) |
| 9 sweep | zamknięte zwłoki, puste grupy, zniszczone domy, wylądowane pociski |

| Skutek kolejności | Rozstrzygnięcie | O / I |
|---|---|---|
| Obustronne zabójstwo w jednym ticku | niższy slot bije pierwszy; zabity dostaje `DieTask`, a jego akcja walki znika przed jego aktualizacją, więc nie zadaje ciosu. Jak w Remake'u (wynik zależy od kolejności), inna kolejność (Remake: od końca listy); bez przewagi ręki (K1) | I |
| Pierwszy tick animacji śmierci | zawsze T+1 (`DieTask::startTick`; aktualizacja ofiary w ticku T go nie przesuwa). Remake: T albo T+1 zależnie od kolejności | I, pytanie Q1 |
| Regeneracja | z `hpRegenFrom`, bez zależności od kolejności (E10). Remake: 99 albo 100 ticków | I |
| Pocisk wystrzelony w T | pierwszy krok w T (faza 7 po jednostkach), jak w Remake'u | O zachowane |
| Dwa pociski lądujące w tym samym ticku | po slotach puli; drugi widzi skutek pierwszego (np. umierający cel) | I |
| Komendy ataku z ticku T | wykonane na końcu T, członek przejmuje rozkaz w T+1 | jak ruch |

Nowe domeny `RngDomain` (append): `Combat = 4` (podmiot = slot jednostki), `GroupCombat = 5` (slot grupy),
`Projectile = 6` (slot pocisku); `nonce` = tick. Jeden `RandomStream` na aktualizację encji. Losowania wywołane w
aktualizacji jednej encji, a decydujące o innej (ofiara wybiera cel na wezwanie napastnika, `enemyBlocksPush`
w interakcji chodu), idą ze strumienia `Combat` encji aktualizowanej. Sekwencja Philox zamiast Park-Millera jest
wewnętrzna (ADR-0002 pkt 5).

| Zdarzenie | Strumień | Losowania w kolejności |
|---|---|---|
| Wejście na krok 0, 3, 6 wręcz (raz na wizytę) | `Combat` | `below(2)` |
| Cios wręcz | `Combat` | `below(101)` |
| Początek cyklu dystansowego (`delay = −1`, krok 0) | `Combat` | `below(aimRandom)` (6 / 8 / 4) |
| Wystrzał w jednostkę | `Combat` strzelca | `signedFixed(0,05)` prędkość; gdy `t ≠ 0`: `signedFixed(j)` X, `signedFixed(j)` Y, `signedFixed(r)` łuk |
| Wystrzał w dom | `Combat` strzelca | prędkość, `below(liczba komórek)`, X, Y, łuk (zawsze 5) |
| `findEnemy` z ≥ 1 kandydatem (także n = 1) | strumień bieżącej aktualizacji | `below(n)` |
| Start szturmu członka | `Combat` | `below(2)` (wytrzymałość) |
| Pomoc w grupie melee | `GroupCombat` | `below(liczba napastników)` na członka bez przypisanego napastnika, w kolejności indeksów |
| Lądowanie przy jednostce | `Projectile` | `belowFixed(1)` bliskość; gdy jednostka ważna: `below(101)` |
| Dźwięki (`KaMRandom(20)` okrzyku, wybór próbki) | **poza symulacją** | 0 (zdarzenie E16) |

**Testy:** C4 obustronny cios w tym samym ticku: ginie tylko jednostka o wyższym slocie; C5 `KR_RNG_TRACE` dla
jednego cyklu wręcz z trafieniem: `(Combat, slot)` zużywa 2 losowania pauzy (kroki 0 i 3), 1 rzut ciosu, 1 pauzę
(krok 6); C6 strażnik duplikatów kluczy strumieni milczy w bitwie z C2.

### E3. Sojusze i widoczność (O, warunek wstępny)

Zachowanie: wróg = `CheckAlliance = atEnemy` z perspektywy szukającego, może być asymetryczny; zwierzęta zawsze
sojusznikiem; brak neutralnych (W Q1 „Co jest wrogiem”, [zaznaczanie](../research/kam-remake/gui-selection-orders.md) §Atak).

Projekt: `World` trzyma macierz `alliances[a][b]` (bit „wróg”, zapis i hash); domyślnie różne ręce wrogami, ta sama
ręka sojusznikiem; `kNatureOwner` zawsze sojusznikiem. Import misji ustawia macierz (komenda sojuszu: TODO research).
`fullyRevealed(hand, tile)` i `isVisible(unit)` to dwie funkcje w `combat_policy` (S1–S23, §4), dziś zawsze prawda.

**Odrzucone:** sojusze tylko w `game` (bramka i wybór celu są w `sim`).

**Testy:** C7 asymetria: A wrogiem B, B sojusznikiem A → jednostka A atakuje stojącą B, B nie szuka A; C8 wilk obok
wojownika nigdy nie jest celem.

### E4. Wykrywanie wroga i wybór celu (O)

Zachowanie: W Q1 (wyzwalacze, bramki, co jest wrogiem, zasięgi, sektor łuczników, kolejność skanu), W Q2 (losowanie,
pierwszeństwo wojowników), W Q5, F §5 warunek 6.

| Część | Projekt |
|---|---|
| Zasięgi | porównania kwadratów odległości w int64: próg `r²` w Q32.32 obcięty w dół, więc `d ≤ r` ⇔ `d² ≤ ⌊r²⌋` dokładnie. Szukanie wręcz: `PositionF` celu (`Fixed`, pochodna z kroku) od kafla szukającego, `0,5 ≤ d ≤ 1` (1,42, gdy `next` celu po przekątnej; 1,42 zawsze w szturmie). Dystans: `4 ≤ d ≤ 10,99` |
| Kafel celu w skanie | `next` (jak `IsUnit` Remake'a, z `UnitOccupancy`) |
| Sektor łucznika | całkowite nierówności na `(dx, dy)` do kafla `next` celu: N/E/S/W z osiami włącznie (np. E: `|dy| ≤ dx`), NE/SE/SW/NW ścisłe kwadranty |
| Kolejność listy | wiersze Y rosnąco, w wierszu X rosnąco; prostokąt `Round(r + 1)` przycięty do mapy |
| Filtry | wróg (E3), nie `isDeadOrDying`, `isVisible`, `fullyRevealed`, `canStepDiagonal` od kafla szukającego do `next` celu i zgodny wierzchołek przy kroku po przekątnej |
| Wybór | lista wojowników, gdy pusta — cywili; `below(n)` (gałąź „najbliższy” Remake'a pominięta, martwa) |
| `findEnemy` | bramki: `canInterruptAction`; łucznik: akcja zablokowana, atak domu albo `Walk` → brak wyniku; członek atakujący dom wręcz: wynik inny niż wojownik odrzucany |
| `checkForEnemy` | łucznik nie szuka, gdy nie stoi bezczynnie albo `faceDir ≠ direction`; znaleziony → `Group::offenders` (tylko wojownik) + `fightEnemy`; poza zasięgiem walki zwraca prawdę bez walki (S10) |
| Faza co 6 ticków | `(tick + slot) mod 6 == 0` i nie `inFight` (walka z cywilem się nie liczy) i `canInterruptAction`; test przed akcją, więc w marszu przechodzi tylko czekający w interakcji |
| Na węźle | w ticku przybycia, gdy marsz można porzucić (nie popchnięty, bez wymiany), bez bramki 6 ticków; wejście w walkę zastępuje `Walk` w tym samym przebiegu |
| Wezwanie ofiary | `fightEnemy` napastnika woła od razu `checkForEnemy` ofiary (losowanie ze strumienia napastnika) |
| Haki ruchu | `enemyBlocksPush(opponent)` = wróg-wojownik, którego `checkForEnemy` zwraca prawdę; `fightBlocksExchange` = przeciwnik `inFight` z wrogiem |

Faza `(tick + slot)`: Remake liczy `(UID + wiek) mod 6`; wspólne skutki to reakcja po 0–5 tickach i różne fazy
członków wstawionych razem (kolejne sloty jak kolejne UID). Różnica nie jest obserwowalna: rozkład opóźnień jest ten sam,
a numeru UID gracz nie widzi. Slot zostaje po zapisie i odczycie.

**Odrzucone:** `bornTick` jednostki (nowe `u32` na każdą jednostkę dla tej samej rozproszonej fazy); globalna faza
`tick mod 6` (wszyscy reagują w tym samym ticku, widoczne falowanie całej armii); skan po liście jednostek zamiast
po kaflach (kolejność losowania zależna od slotów).

**Testy:** C9 melee: wróg stojący na (1,0) i (1,1) znaleziony, na (2,0) nie; przechodzący wróg w `PositionF` 1,2 od
kafla, którego `next` nie jest po przekątnej — nie; C10 łucznik patrzący na E: (4,0) tak, (3,0) nie, (10,4) tak
(116 ≤ 120,78), (11,0), (10,5), (8,8) nie; (5,5) tak, (5,6) nie; patrzący na NE: (5,0) nie; C11 wojownik i cywil w
zasięgu → zawsze wojownik; dwóch wojowników → każdy 50 % ± 2 % na 10 000 seedów; C12 brak kandydatów = 0 losowań,
jeden kandydat = 1; C13 stojący wróg pojawiający się obok stojącego wojownika: reakcja po 0–5 tickach, w ticku
`(tick + slot) mod 6 == 0`; maszerujący melee wchodzi w walkę w ticku przybycia na węzeł; C14 łucznik w marszu i
łucznik z `faceDir ≠ direction` nie strzela; C15 drzewo blokujące przekątną: brak walki po przekątnej.

### E5. Akcja `Fight` wręcz (O)

Zachowanie: F §2 (automat), §3.1 (kroki), §3.3, §4 (obrót), §5 (walidacja, reakcja), §9 (wierzchołek); W Q4.

| Część | Projekt |
|---|---|
| Utworzenie | `fightEnemy`: nie zastępuje marszu, którego nie wolno porzucić; `direction` na przeciwnika natychmiast; `delay = −1`; `animStep = 0`; `locked = true`; przy przekątnej zajmuje wierzchołek |
| Cykl | `cycle = max(Count(Work, direction), 1)`, `step = animStep mod cycle`; kolejność w ticku: walidacja → obrót (krok 0) → wierzchołek → pauza / cios → `++animStep` (poza pauzą) |
| Pauza | kroki z `melee.pauseSteps` (0, 3, 6), raz na wizytę `below(2)`; 1 → tick bez `++animStep` |
| Cios | krok `melee.strikeStep` (5): E6; zawsze animacja, także pudło; zdarzenie `MeleeStrike` |
| Obrót | tylko na kroku 0, z `PositionF` obu stron (mapowanie wektora na 8 kierunków jak F §4) |
| Walidacja co tick | warunki F §5 1–6 (martwy/umierający, niewidoczny, sojusznik, `1 ≤ d² ≤ 2` od `next` do `logicalTile` celu, przekątna zablokowana) → `findEnemy` z chwilowo odblokowaną akcją; nowy cel: `delay = −1`, `step ≤ 5` → `animStep = 0`, inaczej dokończenie cyklu; brak → koniec |
| Wierzchołek | przy przekątnej do celu zajmuje `vertex`; niezgodne użycie (przeciwna przekątna) → koniec bez `findEnemy`; inna sytuacja → zwolnienie |
| Koniec | członek bez akcji dostaje `Stay(combat.afterFightStay = 50)`; melee zostaje w ostatnim kierunku |
| Przerwanie | `canInterruptAction`: melee tylko `!locked` (S4); `isBusy()` prawda dla `Fight` (omijanie przez chodzących) |

Pułapka F §4 (różne `Count(Work)` per kierunek): zachowujemy `animStep mod cycle` bez zerowania przy obrocie; test
importu ostrzega, gdy typ melee ma `Count(Work) ≤ 5` w którymś kierunku (nie biłby).

**Odrzucone:** osobny licznik cyklu zerowany przy obrocie (zmienia fazę, gdy `Count` różni się między kierunkami);
rezolucja ciosów na końcu fazy (obustronne zabójstwa niemożliwe w Remake'u).

**Testy:** C16 cios w ticku 5, 6 albo 7 od pierwszego ticku cyklu z częstościami 1/4, 1/2, 1/4 ± 2 % (10 000 seedów);
długość cyklu od `N` do `N + 3` (`N` z `unit.dat`); C17 cel zabity przed krokiem 5 i drugi wróg obok → cios w nowego
po 5–7 tickach; po kroku 5 → dokończenie cyklu, obrót na początku następnego; C18 kierunek zmienia się tylko w ticku
kroku 0; C19 cel odchodzi na (2,0) → walka kończy się w tym ticku, potem `Stay(50)`; C20 dwie pary walczące po
przeciwnych przekątnych tego samego wierzchołka: druga kończy walkę bez szukania celu; nikt nie przechodzi przez zajęty
wierzchołek; C21 melee w walce nie przejmuje rozkazu marszu do końca walki.

### E6. Obrażenia wręcz (O)

Zachowanie: F §6 (wzór, modyfikator kierunku, różnice typów), §12 (tabele).

Projekt: czysta funkcja `meleeDamage(attackerStats, targetType, attackerDir, targetDir, rules) → D`, całkowita:
`D = (attack + [cel konny] · attackHorse) · multipliers[m] div max(defence, 1)`, `m = |a − ((t + 4) mod 8)|` odbite
do 0..4 na kierunkach 1..8; `multipliers = [1,2,3,4,5]` z danych. Trafienie `D ≥ below(101)` → `hit(target, 1, hand)`.
„Konny” = `groupType` celu `mounted` w `units.json`. Liczby całkowite jak w Remake'u: wynik identyczny.

**Testy:** C22 `meleeDamage` (cel nie konny, x1): Militia vs obrona 1/2/3 → 35/17/11; SwordFighter → 55/27/18;
Barbarian → 75/37/25; LanceCarrier → 25/12/8; C23 przeciw konnym: Pikeman vs Knight 38, vs Scout 57, vs Vagabond 115;
LanceCarrier vs Knight 28; Rebel vs Knight 25; konny napastnik bez premii; C24 Militia vs obrona 1/2/3 przy m = 2 →
105/52/35, przy m = 4 → 175/87/58; C25 częstość trafienia Militia vs obrona 1: 36/101 ± 1,5 %; `D = 0` → 1/101;
`D ≥ 100` → zawsze; C26 obrona 0 (zwierzę) liczona jak 1.

### E7. Akcja `Fight` dystansowa (O)

Zachowanie: F §3.2, §4 (obrót, `FaceDir`), §5 (warunek 5, za blisko), W Q1 (bramki łucznika), G §1.3.

| Część | Projekt |
|---|---|
| Parametry | `combat.json` `ranged[typ]`: `aimMin`, `aimRandom`, `firingStep`, `projectile` (Bowman 6/6/0/arrow, Crossbowman 8/8/0/bolt, Rogue 0/4/15/slingRock); zasięg 4..10,99; „dystansowy” = typ ma wpis `ranged` |
| Krok 0, `delay = −1` | `delay = aimMin + below(aimRandom)`; dopóki `delay > 0`: `--delay`, bez `++animStep`; po wyzerowaniu dalej w tym samym ticku |
| Krok `firingStep` | `lastShotTick = tick`, wystrzał (E8), `delay = −1` |
| Pułapka Rogue | `delay = 0` z losowania zostaje 0 do strzału, więc jedno losowanie na cykl (F §3.2) |
| Przeładowanie | wejście w walkę, gdy `lastShotTick ≠ 0` i `tick − lastShotTick < cycle`: `animStep = (firingStep + (tick − lastShotTick)) mod cycle` |
| Walidacja | jak E5 plus kafel celu `fullyRevealed`; zasięg `16 ≤ d² ≤ 120` (kafle całkowite); zmiana celu: obrót od razu, `animStep` bez resetu, `delay = −1` |
| Koniec | powrót do `faceDir`, gdy ustawiony; `canInterruptAction(forced)` = `forced || !locked` (S5) |

**Testy:** C27 Bowman: strzał w ticku `d + 1` od pierwszego ticku na kroku 0, `d ∈ 6..11` jednostajnie; Crossbowman
`8..15`; Rogue strzał na kroku 15, `d ∈ 0..3`; C28 odstęp strzałów `N + d'` (`N` z `unit.dat`); C29 przerwanie walki
i wznowienie po 3 tickach nie skraca odstępu (start z `animStep = firingStep + 3`); C30 cel podchodzi na 3 kafle →
łucznik kończy walkę bez strzału; C31 po walce łucznik patrzy w `faceDir` rozkazu; C32 wymuszony rozkaz marszu przerywa
walkę łucznika, niewymuszony (`OrderRepeat(False)`) nie.

### E8. Pocisk: wystrzał i celowanie (O, I dla arytmetyki)

Zachowanie: P §1–§4, §7 (cel w dom), §9; F §3.2 (moment wystrzału).

Projekt w `Fixed` Q16.16 (pozycje w kaflach), bez `float`:

| Krok | Obliczenie |
|---|---|
| `P` | `PositionF(cel) − PositionF(strzelec)` |
| `V` | gdy cel idzie (`Walk`) lub szturmuje: wektor kierunku × `1/stepTotal` (`kOne / stepTotal`); składowe przekątne × `predictDiagonal = 0,70`; inaczej 0 |
| `s` | `speed[typ] + signedFixed(0,05)` |
| Przechwycenie | `A = V·V − s²`, `B' = P·V`, `C = P·P` w Q16.16 (`Fixed::mul`); wyróżnik `B'² − A·C` w int64 Q32.32 (`|P| ≤ 16` kafli, więc bez przepełnienia); `isqrt` z `core` (w dół); wybór pierwiastka jak P §4 (mniejszy dodatni, oba ujemne → 0, różne znaki → większy); `t = 0` → brak pocisku |
| Rozrzut | `j = jitter[typ] + |V|·predictJitter[typ]`; punkt `= P + V·t + (signedFixed(j), signedFixed(j))` |
| Docisk | `d = isqrt(|punkt|²)`, `d' = clamp(d, 4, 10,99)`, punkt `= strzelec + mulDiv(punkt, d', d)`; `d = 0` → kierunek strzelca |
| Ochrona sojuszników | kafel `roundHalfEven(punkt)` zajęty przez sojusznika strzelca (także własną jednostkę) → punkt = bieżąca `PositionF` celu, bez predykcji, rozrzutu i docisku |
| Łuk | `arc = (d' − 4)/(10,99 − 4) · (arcBase + signedFixed(arcRandom))`; tylko wygląd, ale w stanie (jedno losowanie, te same łuki w replayu) |
| Dom | losowa komórka stopy (`below(n)`, kolejność plan-row, kolumna) + `signedFixed(0,6)` po osiach; łuk z odległością dociśniętą, punkt bez docisku |

Gdzie dokładne odtworzenie rozkładu Remake'a jest niemożliwe i co przypinamy zamiast tego:

| Miejsce | Różnica | Przypinamy |
|---|---|---|
| `KaMRandomS2` (krok 1/10000, końce włącznie) | rozdzielczość 1/65536 | rozkład jednostajny w `[−j, j]` (test zakresu i średniej) |
| Celowanie w `Single` | błąd zaokrągleń rzędu 2⁻¹⁶ zamiast 2⁻²⁴ względnego | punkt lądowania stojącego celu w kwadracie `±j`; docisk 4 / 10,99 |
| Sekwencja losowań i kolejność slotów | inna | liczba losowań na zdarzenie (E2) |

**Odrzucone:** `__int128` w wyróżniku (Q16.16 iloczynów wystarcza przy `|P| ≤ 16`); dokładna prędkość przekątna
zamiast 0,70 (zmieniłaby wyprzedzenie celu idącego ukośnie, kandydat K7); łuk liczony w `render` z hasha slotu
(różne łuki po zapisie, zysk 1 losowanie).

**Testy:** C33 stojący cel 10 kafli na E: 10 000 strzał ląduje w `[10 ± 0,26] × [±0,26]` (Bowman), `±0,29`
(Crossbowman); C34 cel 3 kafle od strzelca (po rozkazie, bez walidacji) → lądowanie 4 kafle od strzelca na linii; cel
uciekający na 12 → 10,99; C35 cel idący (S = 24) prostopadle: rozrzut `0,26 + 0,1·2 = 0,46`, średni punkt przesunięty o
`V·t`; C36 sojusznik na przewidywanym kaflu → lądowanie dokładnie w `PositionF` celu; C37 liczba losowań: 4 na strzał w
jednostkę, 5 na strzał w dom.

### E9. Pocisk: lot i lądowanie (O)

Zachowanie: P §5 (czas, tor), §6 (trafienie), §9 (liczby), H §3 (obrażenia domu).

| Część | Projekt |
|---|---|
| Długość `L` | w przestrzeni ekranu jak P §5: start `= (sx + offsetX[dir][typ], hY(start) + offsetY[dir][typ])`, koniec `= (tx + 0,5, hY(cel) + 0,5)`, cel przycięty do mapy; `hY(p) = p.y − wysokość(p)` w kaflach, wysokość dwuliniowo z wierzchołków, przelicznik skali jak render (TODO w ADR-ze: stała dla wysokości 0..255) |
| Czas lotu | `flightTicks = max(⌈L/s⌉, 1)` całkowicie na surowych `Fixed`; lądowanie w ticku `T_strzału + flightTicks − 1` |
| Lądowanie | jednostka najbliższa punktowi (dowolny właściciel, także zwłoki i zwierzę) z `|PositionF − punkt|² ≤ 1` w kaflach 4×4 `⌊x⌋−1..+2` według `UnitOccupancy`; remis: pierwszy w skanie Y, X (TODO research) |
| Bliskość | jednostka znaleziona: dalej tylko, gdy `belowFixed(1) < 1 − min(d, 1)`; inaczej pocisk znika |
| Jednostka ważna | nie umierająca, `isVisible`, nie zwierzę, `|from − PositionF|² ≤ 10,99²` |
| Obrażenia | `dmg = roundHalfEven(2·attack, 2·(defence + shield))` z `shield` 1 (strzała, kamień) lub 0,5 (bełt) dla Axe/Sword/Scout/Knight, mianownik ≥ 1; `attack` typu jednostki pocisku; `friendlyFire` (prawda) → także sojusznik; `dmg ≥ below(101)` → `hit(1)` |
| Bez ważnej jednostki | dom na kaflu `roundHalfEven(punkt)` i (`friendlyFire` lub wróg) → `damageHouse(1)` (E14) |
| Zawsze | pocisk usuwany w sweepie; brak śladu chybienia |

Wzór obrażeń jest wymierny, więc `roundHalfEven` daje dokładnie wynik Remake'a (dzielenie w `Single` małych liczb
całkowitych nie ma tu błędu). `⌈L/s⌉` w arytmetyce dokładnej może różnić się o 1 tick od akumulacji `Single` przy
`L/s` bliskim całkowitej: przypinamy wzór, nie bity.

**Odrzucone:** kolizja w locie (Remake jej nie ma); trzymanie pozycji akumulowanej `pos += s` (wystarczy `elapsed`).

**Testy:** C38 płaski teren, strzelec patrzy na E, strzała: (4,0) → 5–6 ticków, (10,0) → 13–15, 10,99 → 14–16;
kamień procarza (10,0) → 16–18; C39 `dmg`: Bowman vs Militia 60 (61/101), vs AxeFighter 20, Crossbowman vs AxeFighter
48, vs SwordFighter 34, vs Militia 120 (pewne trafienie), Rogue vs Knight 15; C40 trafienie jednostki w odległości `d` od punktu:
częstość `(1 − d)·(dmg + 1)/101` ± 2 % dla `d ∈ {0; 0,5}`; C41 własna jednostka w punkcie lądowania traci HP;
C42 strzała przy domu bez jednostek w promieniu 1 → dom −1; zwierzę w promieniu 0,5 pochłania ok. 50 % strzał;
C43 strzała, która przeszła bliskość, a nie rzut obrażeń przy ważnej jednostce, nie rani domu.

### E10. HP i regeneracja (O)

Zachowanie: F §7.

Projekt: `hit(unit, amount, hand)`: przy pełnym HP `hpRegenFrom = tick`; `HP = max(HP − amount, 0)`; HP 0 i nie
umiera → `kill(unit, hand)`. Regeneracja na początku aktualizacji jednostki (także zwłok, cywilów, w walce):
`HP < max ∧ tick > hpRegenFrom ∧ (tick − hpRegenFrom) mod restorePace == 0` → `HP + 1`; `restorePace = 0` wyłącza.
Wstawienie jednostki: `hpRegenFrom = tickCount()`.

**Odrzucone:** licznik inkrementowany co tick (`fHitPointCounter`: zapis co tick, faza zależna od kolejności).

**Testy:** C44 trafienie przy pełnym HP w ticku T → +1 HP w T+100, T+200; C45 trafienie przy HP < max nie przesuwa
fazy; C46 cywil (HP 2) się regeneruje; zwłoki (`Count(Die) ≤ 30`) nie zdążą.

### E11. Śmierć (O)

Zachowanie: F §8 (kolejność, czasy, kafel zwłok), G §6 (usunięcie z grupy, chorąży, szyk, koniec grupy), W Q1.

| Krok w ticku T | Projekt |
|---|---|
| `kill(unit, hand)` | wychodzi, gdy już umiera; zdarzenie `UnitDied{unit, type, owner, killerHand, tile}` |
| Wymiana w toku | `exchanging` → `DieTask{PendingExchange}`; `isDeadOrDying` prawda od razu; właściwa śmierć po końcu kroku wymiany |
| Inaczej | akcja → `StayAction{ticksLeft = Count(Die, direction), locked, anim = Die, animate}`, zadanie → `DieTask{Animating, startTick = T}`; wierzchołek walki zwolniony |
| Grupa (w T) | usunięcie z `members`; gdy padł indeks 0 — najbliższy żywy członek (kwadrat odległości od miejsca śmierci; remis: niższy indeks, TODO research) zamieniany z indeksem 0; `unitsPerRow` przycięte do `1..Count`; ponowny przydział miejsc (chorąży stały); `OrderRepeat(False)` tylko gdy bramka przepuszcza i grupa nie walczy; pusta → `GroupDied`, slot w sweepie |
| T+1 … T+Count | `animStep` rośnie; kafel `next` zajęty przez zwłoki |
| T+Count | zamknięcie: zwolnienie kafla od razu (jak `vanish`), zdarzenie `UnitRemoved{unit, type, owner, tile}`, slot w sweepie |

**Testy:** C47 zwłoki znikają dokładnie `Count(Die, kierunek)` ticków po ticku zabójstwa, kafel zajęty do tego ticku;
C48 liczba członków maleje w ticku zabójstwa; śmierć chorążego → flaga u najbliższego członka; C49 ostatni członek →
grupa nieżywa po ticku; C50 zabójca w ticku T+1 widzi umierającego i bierze nowy cel albo kończy walkę; C51 ofiara w
wymianie: `isDeadOrDying` prawda w T, animacja po końcu wymiany.

### E12. Oddział w walce (O)

Zachowanie: G §4 (predykaty, wejście, wyjście, `OffendersPrune`, pomoc, częstotliwości), §5 (reakcja), §6; W Q2 (wybór
przez grupę), Q4 (powrót do formacji); [rozkazy grupy](../research/kam-remake/group-orders.md) Q4.

| Część | Projekt |
|---|---|
| Predykaty | `memberInFight` (akcja `Fight`, przeciwnik żywy wojownik); `groupInFight` = któryś; `allMembersInFight`; `GroupOrderContext::inFight` = `groupInFight` |
| Co 5 ticków od `bornTick` | czyszczenie napastników (S12), potem pomoc: melee — każdy niewalczący członek (także idący, także bijący dom): przypisany napastnik (`attackingUnit` / rozkaz walki z nim) albo `below(n)`; `orderWalk(napastnik.next, exact = false)` + `attackingUnit`. Łucznik — każdy niewalczący: dla każdego napastnika w zasięgu `OrderFight`, wygrywa ostatni; brak walczących i brak w zasięgu → wyczyszczenie listy + `OrderRepeat` |
| Czyszczenie | zawsze: umierający, sojusznik; grupa melee, gdy choć jeden napastnik melee: łucznik zostaje tylko, gdy członek teraz z nim walczy; melee — gdy członek teraz walczy z kimś z jego grupy; ostatni usunięty → `OrderRepeat(forced)` |
| `OrderRepeat` | `WalkTo` → marsz na `orderTile`; `AttackUnit/House` → ponowny atak, gdy cel żyje; `None` → postój (`orderTileSet` fałsz → kafel `next` dowódcy); `Storm` → nic |
| `CheckOrderDone` (co 7) | pomijane: melee przy `groupInFight`, łucznicy przy `allMembersInFight` |
| Członek | `MemberOrderTask::forced`; rozkaz przejmowany co tick, gdy `canInterruptAction(forced)`; `Fight` członka (łucznik) bez sprawdzenia zasięgu, walidacja w akcji |

**Testy:** C52 jeden członek oddziału 9 melee zaatakowany: pozostali ruszają w ciągu ≤ 5 ticków na kafel napastnika;
C53 po zabiciu jedynego napastnika oddział wznawia przerwany marsz na `orderTile`; C54 gracz nie może wydać rozkazu
oddziałowi melee w walce z wojownikiem, łucznikom tak; walka z cywilem nie blokuje; C55 pomocnicy idący do drugiego
wroga zawracają, gdy w chwili czyszczenia nikt z oddziału nie walczy; C56 łucznicy strzelają do ostatniego napastnika
w zasięgu z listy; C57 pierwszy `CheckForFight` w ticku `bornTick + 5`.

### E13. Rozkaz ataku jednostki (O)

Zachowanie: G §1 (bramki, melee, śledzenie, ranged), W Q2–Q3, W Q5.

| Część | Projekt |
|---|---|
| Bramki | cel umierający lub nie-wróg → bez zmian; `clearOffenders` gdy bramka przepuszcza; licznik korekt zerowany |
| Melee | `issueGroupWalk(target.next, kierunek = orderFacing ? direction : direction dowódcy)`, potem `order = AttackUnit`, `orderTile = target.next`, `orderFacing = false`, `targetUnit`, `targetGroup` (cel wojownik w grupie), `attackingUnit` u członków |
| Śledzenie (co 7, poza walką) | cel `next ≠ orderTile` → `++followTicker`; powtórzenie, gdy `followTicker mod max(roundHalfEven(octile(dowódca, cel)) div 4, 1) == 0`, `octile = max + 0,41·min` w `Fixed`; bezczynni członkowie → swoje miejsca |
| Cel zniknął | `targetUnit` czyszczony co tick (martwy, umierający, niewidoczny); żywa `targetGroup` → atak członka najbliższego dowódcy (kwadrat odległości, bez umierających); brak → `None` bez obrotu |
| Ranged | dowódca dalej niż 10,99: trasa z `walkUnitTo` do `target.next` z `distance100 = 1099`; ostatni węzeł = stanowisko, kierunek na cel; brak trasy → `None` po cichu (S15). Członkowie: poza miejscem i zasięgiem → marsz; w zasięgu, zajęci → marsz w miejscu tylko gdy `faceDir` inny lub nie walczy; bezczynni → obrót na cel + `checkForEnemy`, nic → `Stay(10)`; bez `targetGroup` |
| Ranged co 7 | koniec przy celu nieżywym; cel dalej niż 10,99 od stanowiska → powtórzenie; bezczynni jak wyżej; pomijane, gdy wszyscy walczą |

**Testy:** C58 okres powtórzenia przy celu ciągle w ruchu: 7 ticków dla odległości 0–7, 14 dla 8–11, 21 dla 12–15;
C59 zabity cel z oddziału 3 → atak najbliższego z tego oddziału, po ostatnim rozkaz `None`, członkowie bez obrotu;
C60 cel cywil po śmierci → koniec rozkazu od razu; C61 łucznicy: cel za rzeką bez trasy → rozkaz `None`, bez ruchu;
C62 łucznicy z rozkazem ataku strzelają do losowego wroga w sektorze, nie tylko w kliknięty cel; za blisko → `Stay(10)`.

### E14. Atak domu i zniszczenie (O)

Zachowanie: G §2, H §1–§5; W Q3 (`AbandonWalk`), [chód](../research/kam-remake/unit-walk.md) Q3 §AbandonWalk.

| Część | Projekt |
|---|---|
| Rozkaz grupy | tylko wrogi dom; `order = AttackHouse`, `orderTileSet = false`, `targetHouse`; wszyscy członkowie od razu, bez szyku i przydziału |
| Członek | ten sam dom w `current = AttackHouse` → nic; inaczej `AbandonWalkAction` (poza wymianą i popchnięciem), potem przy `canInterruptAction` faza 0, `orderTile = tile` |
| `AbandonWalkAction` | dokańcza bieżący krok do `next`, koniec po przybyciu; przerywalna przy `step` zakończonym i `!locked` |
| Cel trasy „dom” | nowy wariant `RouteGoal`: osiągnięty, gdy odległość do najbliższej komórki stopy ≤ r (odległość euklidesowa w kwadratach); A* z heurystyką do najbliższej komórki; ponowna trasa co `walk.attackHouseRetry` |
| Melee | faza 0 marsz do r = 1; faza 1: `d > 1,42` → koniec zadania, inaczej `Stay(0, Work)` + obrót do najbliższej komórki; faza 2 `Stay(6, Work)`; faza 4 `Stay(6, Work, od klatki 6)` + `damageHouse(2)` + `HouseStruck`; powrót do fazy 2 |
| Ranged | faza 0: `d < 4` → `Stay(20)`, `d > 10,99` → marsz do r = 10,99; faza 1: poza `[4; 10,99]` → koniec; `delay = aim + przeładowanie`, `Stay(delay, Work)`, obrót na wejście; faza 2 `Stay(firingStep)` (Rogue `Stay(2)`, faza 3 `Stay(13)`); faza 4 wystrzał w dom (E8), `lastShotTick`, `Stay(AnimLen − firingStep)`, powrót do fazy 1 |
| Przerwanie | wróg-wojownik w zasięgu melee → zadanie usuwane (wznowi je `OrderRepeat`); cywil → faza 0; strzelcy ignorują wrogów; nowy rozkaz → usuwane |
| `damageHouse(n, hand)` | zniszczony → nic; `damage = min(damage + n, maxHealth)`, `maxHealth = (woodCost + stoneCost)·50` z `houses.dat`; `HouseDamaged`; zdrowie 0 → `destroyHouse(hand)` |
| `destroyHouse` | `HouseDestroyed{house, type, owner, byHand, tiles}`; zdjęcie blokad kafli, przeliczenie przechodniości i `WalkConnect`, brudne kafle terenu; slot w sweepie. Wpływ na marsz do domu: przerwany od razu |
| Grupa | co 7: dom nieżywy lub sojuszniczy → `None` (bez szyku, żołnierze stoją); bez ponawiania zadań członkom (S16) |

**Testy:** C63 jeden melee, zdrowie `M`: ciosy w `t_a + 7 + 12·(k − 1)`, dom pada w ciosie `⌈M/2⌉` (`M` z `houses.dat`;
rynek 550); C64 łucznik w zasięgu: pierwszy strzał `D + 1` ticków od fazy 1 (7..12), kusznik 9..16, procarz
`max(D,1) + 15`; C65 strzelec 3 kafle od domu odchodzi na `d >= 4` i strzela (ADR-0011 #19; r16397 stoi 20 ticków i kończy zadanie, K3); C66 po zniszczeniu członkowie stoją, rozkaz
grupy `None` w ≤ 7 tickach, kafle stopy przechodnie; C67 wróg-wojownik przerywa bijących, po walce atak wraca; cywil nie
przerywa; łucznicy strzelają mimo wroga; C68 drugi rozkaz ataku tego samego domu nie zmienia faz.

### E15. Szturm (O)

Zachowanie: G §3.

| Część | Projekt |
|---|---|
| Bramka | `acceptsGroupOrder(context, source, OrderKind::Storm)`: grupa `melee` (`storm.groupTypes`) i reguła walki (melee w walce odrzuca) |
| Rozkaz | `order = Storm`, `orderTileSet = false`, cele i napastnicy wyczyszczone; członek `i`: `stormDelay = (i div unitsPerRow)·5` |
| Członek | `AbandonWalkAction` przy marszu; potem `StormAction{delayLeft, stamina = 12 + below(2)}`; członek w szturmie ignoruje nowy szturm |
| Bieg | prosto w `direction` ze startu; kafle `0..stamina−2` w tickach szturmu (`Ns`, `Ds` z ADR-0009 pkt 1), ostatni w tickach chodu; na każdym kaflu `findEnemy` z 1,42 → `Fight` |
| Koniec | wytrzymałość, następny kafel nie do wejścia (jednostka, teren, wierzchołek, przekątna) albo walka → bezczynny |
| Blokada | `locked` przez cały bieg; rozkazy czekają w `pending`; `CheckOrderDone` dla `Storm` nigdy nie kończy rozkazu |

**Testy:** C69 oddział 20 po 10 w rzędzie: rząd 2 rusza 5 ticków po rzędzie 1; C70 S = 24: bieg 12 kafli = 87 ticków,
13 = 94; wytrzymałość 12/13 po 50 % ± 2 %; C71 wróg po przekątnej na trasie → walka na tym kaflu; C72 rozkaz marszu w
trakcie biegu wykonuje się po jego końcu (Q13); C73 po biegu żołnierze stoją, `order == Storm`, `OrderRepeat` nic nie
zmienia; C74 przycisk szturmu i komenda odrzucone dla piki, konnych, łuczników.

### E16. Komendy, zdarzenia, snapshot, wymagania wobec `game`/`ui`/`render` (O, I)

Komendy (append do `sim::Command`): `OrderGroupAttackUnit{group, unit}`, `OrderGroupAttackHouse{group, house}`,
`OrderGroupStorm{group}`. Wykonanie jak `OrderGroupWalk`: żywa grupa ręki, `acceptsGroupOrder` (wg #13 rozkaz po wejściu
w walkę odrzucany w całości), uchwyty walidowane w O(1). Komendy nie losują.

Zdarzenia ostatniego ticku (`World::lastEvents()`, nie stan, jak `lastTerrainDirty`):

| Zdarzenie | Pola | Odbiorca |
|---|---|---|
| `UnitDied` | unit, type, owner, killerHand, tile | audio (`spDeath`, gdy kafel odsłonięty), UI (zaznaczenie), skrypty, statystyki |
| `UnitRemoved` | unit, type, owner, tile | skrypty (`EventUnitAfterDied`) |
| `UnitHit` | unit, attackerHand | AI, UI |
| `MeleeStrike` | attacker, hit, tile | audio (cios / pudło, okrzyk 1/20) |
| `RangedAim` | unit, type | audio (naciąg; Rogue `sfxSlingerShoot`) |
| `ProjectileFired` | projectile, type | audio (`sfxBowShoot`, `sfxCrossbowShoot`) |
| `HouseStruck` | unit, house | audio (`sfxMelee37..57`) |
| `HouseDamaged` | house, amount, byHand | AI, UI |
| `HouseDestroyed` | house, type, owner, byHand, tiles | audio (`sfxHouseDestroy`), statystyki, skrypty |
| `GroupDied` | group, owner | UI, AI |

Dźwięk trafienia strzały (`sfxArrowHit`, 6 ticków przed lądowaniem) wylicza `game` z widoku pocisków
(`flightTicks − elapsed == 6`), bez zdarzenia.

Snapshot (ADR-0002 pkt 8): `animId` z akcji (`Fight` → Work, `StayAction::anim`, szturm → Walk); nowy
`ProjectileSnapshot` SoA po slotach: `generation`, `type`, `screenStart`, `screenEnd`, `arc`, `progress = elapsed·s/L`
(obcięte do 1). Render liczy tor (`sin`/`cos` w `float` tylko w renderze) według P §5 i przesunięć startu z danych.

| Moduł | Wymaganie |
|---|---|
| `game` | PPM zwolniony z zaznaczonym własnym oddziałem: wróg-jednostka (nie zwierzę, nie umierająca) pod kursorem → `OrderGroupAttackUnit`; inaczej wrogi dom → `OrderGroupAttackHouse`; jednostka ma pierwszeństwo; przy wciśnięciu na wrogu brak wyboru kierunku; głos `spAttack` lokalnie |
| `game` | kursor `Attack` (reguła 8 [zaznaczania](../research/kam-remake/gui-selection-orders.md) Q3): własna zaznaczona grupa, kafel odkryty, wróg pod kursorem; także dla melee w walce |
| `game` | śmierć zaznaczonego członka → zaznaczenie na najbliższego żywego (`UnitDied`) |
| `ui` | przycisk Szturm aktywny przy `acceptsGroupOrder(…, Storm)`; skrót klawisza; głos `spStormAttack` lokalnie |
| `ui` | aktywność członka (`World::warriorActivity`): Firing / Fighting / Storm attack / Attacking house / Moving / Attacking (marsz przy ataku jednostki) / Idle, kolejność z [panelu](../research/kam-remake/gui-unit-panel.md) Q3 |
| `ui` | pasek HP (`hitPoints / max`; wygląd: TODO research); podpowiedź flagi „Owner: %s” (nazwa ręki: TODO źródło) |
| `render` | klatki `Work`/`Die`, zwłoki, pociski z `ProjectileSnapshot`, przesunięcia startu per kierunek i typ |

**Testy:** C75 kodek: zapis → odczyt trzech nowych komend; C76 komenda ataku cudzej grupy lub sojusznika ignorowana;
C77 `warriorActivity` dla każdej gałęzi; C78 zdarzenia `UnitDied` i `UnitRemoved` w tickach T i T+Count.

## 4. Miękkie reguły

Każda reguła to jedna funkcja w `src/sim/src/combat_policy.cpp` (nagłówek `kr/sim/combat_policy.hpp`) albo parametr
`combat.json`; bramka rozkazów zostaje w `group_order_gate.cpp`. Haki `World` (`checkForFight`, `checkForEnemy`,
`fightBlocksExchange`, `enemyBlocksPush`) tylko wołają te funkcje.

| # | Reguła | Warunek r16397 | Miejsce |
|---|---|---|---|
| S1 (M1) | wejście melee w walkę w marszu | przybycie na węzeł ∧ marsz porzucalny ∧ `findEnemy` ≠ brak | `meleeChecksOnArrival()` |
| S2 (M2) | wejście ze stania | co 6 ticków ∧ ¬`inFight` ∧ `canInterruptAction` | `periodicEnemyCheck()`, `enemyCheckEvery` |
| S3 (M3) | histereza zasięgu | wejście 1 / 1,42 (przekątna, szturm), utrzymanie 1,42, min 0,5 | `melee.searchRange100`, `diagonalSearchRange100`, `keepRange100`, `minRange100` |
| S4 (M4) | wyjście melee | tylko przez unieważnienie celu i brak nowego; `locked` | `canInterruptAction()` |
| S5 (M5) | wyjście łucznika | rozkaz wymuszony albo jak S4 | `canInterruptAction()` |
| S6 (M6) | cywil nie jest walką | `inFight` wymaga przeciwnika-wojownika | `countsAsFight()` |
| S7 (M7) | grupa melee w walce | któryś członek → brak `CheckOrderDone` i rozkazów; łucznicy: wszyscy | `groupInFight()`, `acceptsGroupOrder()` |
| S8 (M8) | cel losowy, nie najbliższy | `FEAT_ARCHER_RANDOM_TARGETS` | `targets.random` |
| S9 (M9) | łucznik nie szuka w marszu ani odwrócony | `¬idle ∨ faceDir ≠ direction` | `rangedMaySearch()` |
| S10 (M10) | wróg znaleziony poza zasięgiem walki | `checkForEnemy` prawda bez walki | `checkForEnemy` (jedno miejsce) |
| S11 | AI atakuje mijających (tylko AI) | AI, melee, bezczynny, co 6 ticków, promień `AutoAttackRange` | `passingByRange()` = 0 do ADR-u AI |
| S12 | zapominanie drobnych napastników | grupa melee, któryś napastnik melee | `pruneOffender()` |
| S13 | pomoc losowa w grupie | `below(n)` na członka bez przypisania | `pickOffender()` |
| S14 (M11) | walka przez drzewo | `canStepDiagonal` blokuje wejście i utrzymanie; pomoc idzie na kafel | `canFightDiagonal()` |
| S15 | łucznicy porzucają atak bez trasy po cichu | brak trasy do 10,99 | `onRangedAttackNoRoute()` |
| S16 | brak ponawiania zadań ataku domu | `CheckOrderDone` nie odnawia zadań | `houseAttackRetry()` = nic |
| S17 | bijący dom reagują tylko na wojowników; strzelcy na nikogo | `W:716-717`, `W:695-696` | `houseAttackerReactsTo()` |
| S18 | szturm nieprzerywalny | `locked` przez bieg | `canInterruptAction()` |
| S19 | szturm tylko `melee` | UI i skrypt | `storm.groupTypes`, `acceptsGroupOrder()` |
| S20 | łucznik bez wymuszonego celu | rozkaz ataku = obrót + losowy cel | `rangedAttackForcesTarget()` = fałsz |
| S21 | powrót do szyku po śmierci członka | `OrderRepeat(False)` tylko poza walką | `repeatAfterMemberDied()` |
| S22 | mnożnik ciosu w plecy | x1..x5 od kierunków | `melee.directionMultipliers` |
| S23 | friendly fire | pocisk rani każdego | `projectiles.friendlyFire` |

Odstępstwo „wyjście z wymuszonej walki” zmieniłoby S4, S7 i S2 (jak przewiduje ADR-0009 pkt 7).

## 5. Dane: `assets_src/units/combat.json`

Czyta `data::readCombatRules` z walidacją zakresów (wzór: [`movement.json`](../../assets_src/units/movement.json));
odległości ×100, ułamki ×10000. Statystyki z `unit.dat` (z `statPatches`); `Count(Work, dir)` i `Count(Die, dir)` z pętli
animacji `unit.dat`; `woodCost`/`stoneCost` z `houses.dat`; ticki kroku szturmu i okresy 5/7 już w `movement.json`.

| Sekcja | Klucze (wartości r16397) | Zakresy walidacji |
|---|---|---|
| `detect` | `enemyCheckEvery 6`, `randomTargets true`, `passingByRange100 0` | 1..60; —; 0..2000 |
| `melee` | `strikeStep 5`, `pauseSteps [0,3,6]`, `pauseRandom 2`, `hitRoll 101`, `damagePerHit 1`, `directionMultipliers [1,2,3,4,5]`, `searchRange100 100`, `diagonalSearchRange100 142`, `keepRange100 142`, `minRange100 50`, `stormSearchRange100 142` | krok < 32; kroki rosnąco < 32; 1..10; 1..1000; 1..10; 5 wartości 1..20; zasięgi 0..2000, min ≤ max |
| `ranged` | `minRange100 400`, `maxRange100 1099`; `types`: `bowman {aimMin 6, aimRandom 6, firingStep 0, aimSoundStep 0, projectile arrow}`, `crossbowman {8, 8, 0, 0, bolt}`, `rogue {0, 4, 15, 2, slingRock}` | klucz typu z `units.json` `warrior`; 0..100; 1..100; < 32 |
| `projectiles` | `friendlyFire true`, `predictDiagonal100 70`, `hitSoundLead 6`, `maxHitRadius100 100`; `types`: `arrow {speed1e4 7500, speedJitter1e4 500, arcBase1e4 16000, arcRandom1e4 5000, jitter1e4 2600, houseJitter1e4 6000, predictJitter100 200}`, `bolt {7500, 500, 14000, 4000, 2900, 6000, 200}`, `slingRock {6000, 500, 25000, 10000, 2600, 6000, 200}`; `startOffset` [9 kierunków][typ] `{x1e4, y1e4}` (P §5); `shield {types [axe_fighter, sword_fighter, scout, knight], arrow1e4 10000, bolt1e4 5000, slingRock1e4 10000}` | prędkość 1000..20000 > jitter; 0..50000 |
| `hitPoints` | `restorePace 100` | 0..10000 |
| `fight` | `afterFightStay 50`, `rangedNoTargetStay 10`, `followDistanceDivisor 4`, `followOctileMinor100 41` | 1..1000 |
| `houseAttack` | `meleeDamage 2`, `swingTicks 6`, `recoverTicks 6`, `recoverStartStep 6`, `meleeReach100 100`, `meleeCheck100 142`, `rangedTooCloseStay 20`, `projectileDamage 1`, `healthPerResource 50` | 1..1000 |
| `storm` | `staminaMin 12`, `staminaRandom 2`, `rowDelay 5`, `groupTypes ["melee"]` | 1..255; 1..255; 0..100; typy z `units.json` |

Wieża (`towerRock`, zasięg 0..6,99, natychmiastowa śmierć) dojdzie jako typ w `projectiles.types` z ADR-em wież.

## 6. Zmiany w istniejących decyzjach

| Decyzja | Zmiana |
|---|---|
| ADR-0002 pkt 5 | domeny `Combat = 4`, `GroupCombat = 5`, `Projectile = 6` w `RngDomain`; reguła: losowania o innej encji ze strumienia encji aktualizowanej |
| ADR-0002 pkt 6 | „umierający” = `DieTask`/`VanishTask`; jednostka z animacją śmierci zostaje w puli do zamknięcia zwłok, potem sweep |
| ADR-0002 pkt 8–9 | snapshot pocisków (SoA); hash świata obejmuje pulę pocisków i macierz sojuszy |
| ADR-0002 pkt 10 | `kWorldSaveVersion` +1; nowy odcisk schematu |
| ADR-0007 | `House::damage`; usuwanie domu (`destroyHouse`) z przeliczeniem blokad i przechodniości |
| ADR-0008 pkt 2 | `Unit::hpRegenFrom`; `StayAction::anim`, `animate`; pasek HP z Konsekwencji realizuje E16 |
| ADR-0009 pkt 1 | `VertexOccupancy` także z wierzchołków walki wręcz |
| ADR-0009 pkt 2 | `RouteGoal` z celem „dom” (najbliższa komórka stopy) |
| ADR-0009 pkt 4 | skutki kolejności dla walki (E2) |
| ADR-0009 pkt 6 | `GroupOrder` += `AttackUnit`, `AttackHouse`, `Storm`; `orderTileSet`, `orderFacing`; `MemberOrderTask` z polami E1; `AbandonWalkAction` i śledzenie celu dostają wywołującego |
| ADR-0009 pkt 7 | `acceptsGroupOrder(context, source, kind)`; `inFight` prawdziwy; haki walki wypełnione przez `combat_policy` |
| ADR-0010 pkt 8, 10, 11 | szturm aktywny; PPM na wrogu → atak; kursor `Attack`; aktywności walki |
| `units.json` | bez zmian (typ konny i dystansowy z `groupType` i sekcji `ranged`) |

## 7. Kandydaci na odstępstwa

Zachowujemy r16397; poniższe wyglądają na błąd lub niedoróbkę oryginału. Decyzja użytkownika, wpis do
[deviations.md](deviations.md) robi orkiestrator.

| # | Zachowanie r16397 | Dlaczego kandydat | Możliwa zmiana |
|---|---|---|---|
| K1 | łucznicy porzucają rozkaz ataku bez trasy bez żadnego sygnału (G §1.3) | gracz nie wie, że rozkaz nie zadziałał | dźwięk `sfxCantPlace` / głos odmowy |
| K2 | po zakończeniu zadania ataku domu z powodu odległości nic go nie odnawia (H §5, G §2.3) | członkowie stoją bezczynnie przy żywym rozkazie | ponowienie przy `CheckOrderDone` |
| K3 | strzelec za blisko domu stoi 20 ticków i kończy zadanie zamiast się cofnąć (`todo` w kodzie, H §2.2) | niedokończony kod | krok wstecz do 4 kafli |
| K4 | `FRIENDLY_FIRE`: pociski ranią własne jednostki i domy (P §6) | może być zamierzone | bez zmiany albo opcja |
| K5 | szturm nieprzerywalny, rozkazy czekają do końca (G §3.2) | brak kontroli przez ok. 9 s | Stop przerywa |
| K6 | melee w walce z cywilem nie zmienia przeciwnika na nadchodzącego wojownika (W Q4) | wojownik bity bez odpowiedzi | `findEnemy` z pierwszeństwem wojowników w trakcie walki z cywilem |
| K7 | predykcja ruchu po przekątnej zaniża prędkość (0,70 zamiast ~1) (P §4) | błąd stałej | wektor dokładny |
| K8 | pomocnicy zawracają, gdy w chwili czyszczenia nikt nie walczy (G §4.4) | oddział porzuca drugiego wroga | zachowanie napastników przez 1 okres |
| K9 | zwierzę lub zwłoki przy punkcie lądowania „pochłaniają” strzały (P §6) | efekt uboczny hit-testu | pomijanie zwierząt i zwłok |
| K10 | `Cycle` procarza jako `Byte` może się przekręcić przy `AnimLen < 15` (H §2.2, niezweryfikowane) | błąd typu | `max(…, 0)`; zależnie od danych |
| K11 | wyjście z wymuszonej walki (już w kandydatach rejestru) | — | S2, S4, S7 |

## 8. Otwarte pytania do design review

| # | Pytanie | Propozycja |
|---|---|---|
| Q1 | Animacja śmierci zawsze od T+1 czy zależnie od slotu (T albo T+1, jak Remake)? | T+1: test bez znajomości slotów, różnica ≤ 1 tick |
| Q2 | Faza testu co 6 ticków: `(tick + slot) mod 6` czy `bornTick` jednostki? | slot: bez nowego pola, ten sam rozkład |
| Q3 | Precyzja celowania: iloczyny w Q16.16 i wyróżnik w int64 Q32.32 wystarczą? | tak, przy `|P| ≤ 16` kafli; asercja zakresu |
| Q4 | Faza ataku domu w `MemberOrderTask` czy osobne zadanie? | w `MemberOrderTask` (E1) |
| Q5 | Czy `Count(Work)` różni się między kierunkami w `unit.dat` (pułapka F §4)? | test importu na prawdziwych danych (`KR_KAM_REMAKE_DIR`) wypisuje `Count` per typ i kierunek przed ADR-em |
| Q6 | Remis „najbliższej jednostki” przy lądowaniu i przy wyborze nowego chorążego | research `UnitsHitTestF` i `Member_Died`; do tego czasu pierwszy w skanie / niższy indeks |
| Q7 | Łuk pocisku w stanie symulacji czy w prezentacji? | w stanie (1 losowanie, te same łuki w replayu) |
| Q8 | Do ADR-u mgły `fullyRevealed` zawsze prawda: łucznicy strzelają do wszystkiego w zasięgu, kursor ataku wszędzie. Akceptowalne? | tak; mgła zmieni jedną funkcję |
| Q9 | Faza 1 melee przy domu: 1 tick (H §2.1) czy 0–1 (G §8)? | 1 tick według H (dokładniejszy raport); test C63 |
| Q10 | Rozkaz wydany w trakcie szturmu wykonuje się po biegu (G, otwarte 3)? | zakładamy tak; C72 przypina po potwierdzeniu w grze |
| Q11 | Czy `isVisible` i jednostki w domach wejdą przed walką o domy z załogą? | nie: dziś w domach nie ma jednostek |
| Q12 | Kolejność regeneracji względem testu wroga i akcji w aktualizacji jednostki | na początku aktualizacji; TODO potwierdzić kolejność w `UpdateState` (F `U:2306`, `U:2615`) |

## 9. Wycinki implementacji

Szacunek: linie kodu produkcyjnego (bez testów). Wszystkie wycinki `sim` (poza C11, C12) — implementer opus.

| Wycinek | Cel | Moduły i pliki | Linie | Zależy od |
|---|---|---|---|---|
| C0 | `combat.json` + `data::readCombatRules`; `UnitDefinitions`: dystansowy, konny, `Count(Work/Die)`, `maxHealth` domów; `RngDomain` 4–6; macierz sojuszy w `World` + zapis; import sojuszy z misji (po researchu); `combat_policy` z `fullyRevealed`, `isVisible` | `data/combat_rules.hpp/.cpp`, `assets_src/units/combat.json`, `sim/combat_policy.hpp`, `src/combat_policy.cpp`, `sim/unit.hpp`, `sim/rng_domain.hpp`, `sim/world.hpp`, `src/world.cpp`, `src/world_save.cpp`, `game` import | ~380 | — |
| C1 | HP, `hit`, regeneracja, `kill`, `DieTask`, zwłoki, usunięcie z grupy (chorąży, szyk, koniec grupy), `StayAction::anim/animate`, `lastEvents`, `animId` w snapshocie, wersja zapisu | `sim/unit.hpp`, `sim/world.hpp`, `src/unit_death.cpp`, `src/world.cpp`, `snapshot` | ~420 | C0 |
| C2 | `combat_policy` (S1–S23 jako funkcje), `findEnemy`, `checkForEnemy` (faza 6, węzeł, wezwanie ofiary), sektor, `enemyBlocksPush`, `fightBlocksExchange` | `sim/combat_policy.hpp`, `src/combat_policy.cpp`, `src/combat_detect.cpp`, `src/unit_walk.cpp`, `src/unit_interaction.cpp` | ~430 | C0 |
| C3 | `FightAction` wręcz: cykl, pauzy, cios, `meleeDamage`, obrót, walidacja, zmiana celu, wierzchołek w `VertexOccupancy`, `Stay(50)`, `isBusy` | `sim/unit.hpp`, `src/combat_fight.cpp`, `src/occupancy.cpp` | ~450 | C1, C2 |
| C4 | Oddział w walce: `offenders`, czyszczenie, pomoc melee i łuczników, `OrderRepeat`, `inFight` w bramce, pomijanie `CheckOrderDone`, `MemberOrderTask` (`Fight`, `forced`, `attackingUnit`) | `sim/group.hpp`, `src/group_combat.cpp`, `src/group_order.cpp`, `src/group_order_gate.cpp` | ~400 | C3 |
| C5 | Pociski: `Pool<Projectile>`, celowanie w jednostkę i dom (Fixed, `isqrt`), lot, lądowanie, obrażenia, faza 7, `ProjectileSnapshot`, zapis | `sim/projectile.hpp`, `src/projectile.cpp`, `core` (`isqrt`, `roundHalfEven`, jeśli brak), `snapshot` | ~480 | C1 |
| C6 | `FightAction` dystansowa: celowanie, strzał, przeładowanie, `lastShotTick`, `faceDir`, bramki łucznika | `src/combat_fight.cpp`, `src/combat_detect.cpp` | ~220 | C3, C5 |
| C7 | Rozkaz ataku jednostki: komenda + kodek, melee (śledzenie, łańcuch grupy celu), ranged (stanowisko, porzucenie), `Stay(10)` | `sim/command.hpp`, `src/command_codec.cpp`, `src/group_attack.cpp` | ~380 | C4, C6 |
| C8 | Atak domu wręcz: komenda + kodek, `AbandonWalkAction`, `RouteGoal` dom, fazy melee, `damageHouse`, `destroyHouse`, koniec rozkazu | `sim/house.hpp`, `sim/pathfinder.hpp`, `src/house_attack.cpp`, `src/abandon_walk.cpp`, `src/pathfinder.cpp`, `src/world.cpp` | ~480 | C4 |
| C9 | Atak domu strzelców: fazy 0–4, wystrzał w dom | `src/house_attack.cpp` | ~180 | C5, C6, C8 |
| C10 | Szturm: komenda + kodek, bramka `Storm`, opóźnienie rzędów, `StormAction`, bieg, test 1,42 na kaflu, koniec | `sim/command.hpp`, `src/storm.cpp`, `src/group_order_gate.cpp` | ~320 | C4, C8 (`AbandonWalkAction`) |
| C11 | `game`/`ui`: PPM atak, kursor `Attack`, przycisk i skrót szturmu, aktywności, zaznaczenie po śmierci, pasek HP i „Owner” (po researchu) | `game`, `ui` | ~350 | C7, C8, C10; research HP |
| C12 | `render`: klatki `Work`/`Die`, zwłoki, pociski (tor, przesunięcia, widoczność) | `render`, `game` | ~300 | C1, C5 |

Równolegle: C1 ∥ C2 (po C0); C5 ∥ C3 (po C1); C12 ∥ C3–C10 (po C1 i C5); C8 ∥ C6/C7 (po C4); C9 ∥ C10. Ścieżka
krytyczna: C0 → C1 → C3 → C4 → C8 → C10 → C11. Research przed C0 i C11: komenda sojuszu w skrypcie misji, wygląd
paska HP, źródło nazwy ręki, remisy z Q6.
