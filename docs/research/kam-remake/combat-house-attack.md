# Atak domu przez jednostkę

Źródło: kopia referencyjna `D:\Projekty\kam_remake_ref` (checkout `c24539f`, wzorzec: wydanie r16397). Zakres: zadanie
`TKMTaskAttackHouse`, obrażenia i zniszczenie domu. Lot pocisku strzelca: [combat-projectiles.md](combat-projectiles.md).
Wybór celu i walka z jednostkami to inne wycinki (wspomniane tu tylko jako warunki przerwania).

Skróty ścieżek (repo Remake'a, `src/`): `TA` = `units/tasks/KM_UnitTaskAttackHouse.pas`, `H` = `houses/KM_Houses.pas`,
`W` = `units/KM_UnitWarrior.pas`, `U` = `units/KM_Units.pas`, `AS` = `units/actions/KM_UnitActionStay.pas`,
`AW` = `units/actions/KM_UnitActionWalkTo.pas`, `RH` = `res/KM_ResHouses.pas`, `PR` = `KM_Projectiles.pas`,
`HA` = `hands/KM_Hand.pas`.

## Zmiany po r16397 (`Changelog.txt:17-21`)

Wpisy sekcji `KaM Remake Beta r_____`: teren po pędzlach ze skryptu, replaye bez AI, zwierzęta blokujące jednostki na
przekątnej. Nie dotykają zadania ataku domu ani `AddDamage`/`Demolish`. Jedyny pośredni wpływ: ruch jednostek w
podejściu do domu (zwierzęta na przekątnej). Wpisy r16397 `Fixed archers taking long detours in front of their group` i
`melee units will chase passing by units while their group is in a fight` (`Changelog.txt:41, 45`) należą do wzorca i
dotyczą marszu/walki grupy, nie samego zadania. **Niezweryfikowane:** brak diffa `c24539f` ↔ r16397.

## 1. Przydział zadania

| Fakt | Źródło | Typ |
|---|---|---|
| Rozkaz `woAttackHouse` tworzy `TKMTaskAttackHouse(Self, dom)` dla **każdego** członka grupy osobno; poprzednie zadanie jest zwalniane | `W:940-963` | Internal |
| Jeśli wojownik już ma zadanie ataku tego samego domu (`fOrder = woAttackHouse`), rozkaz nic nie zmienia | `W:942-945` | Observable |
| Ruch (`WalkTo`) jest porzucany (`AbandonWalk`), o ile nie trwa wymiana miejsc ani nie został popchnięty; potem `CanInterruptAction`: akcja `Stay` z zadaniem ataku domu zawsze przerywalna | `W:947-955, 761-768` | Internal |
| `fOrderLoc := Position` w chwili przydziału: po zburzeniu domu jednostka zostaje tam, gdzie stoi | `W:959` | Observable |
| Rozkaz traci ważność, gdy cel zniknął (`GetOrderHouseTarget = nil`); rozkaz atakowania zniszczonego domu jest odrzucany | `W:389-398, 619, 893-895` | Observable |
| Strzelec = `FightType = ftRanged` (łucznik, kusznik, procarz); reszta to melee | `W:504-507` | Observable |

## 2. Automat zadania

Zadanie ma pole `fPhase` (bajt). Każde wywołanie `Execute` (`TA:81-204`) wykonuje bieżącą fazę, a na końcu `Inc(fPhase)`.
`Execute` jest wywoływany w tym samym tiku, w którym skończyła się poprzednia akcja jednostki (`U:2652-2678`); nowa
akcja pierwszy raz wykonuje się w następnym tiku. Akcja `Stay(N)` trwa `max(N,1)` ticków (`AS:117-121`: `Dec`, koniec
przy `≤ 0`). Zatem okres między kolejnymi `Execute` = `max(N,1)`.

Na początku każdego `Execute`: jeśli `dom.IsDestroyed` → `trTaskDone` (`TA:90-94`).

### 2.1 Melee (wszystkie jednostki wojskowe nie-strzelcy)

| Faza (wejście) | Działanie | Czas następnej akcji |
|---|---|---|
| 0 | `WalkToHouse(dom, 1)`: marsz, aż `dom.GetDistance(Position) ≤ 1` (najbliższy kafel stopy domu, odległość euklidesowa) lub koniec trasy | do końca marszu (`AW:654-661`) |
| 1 | kontrola: `GetDistance(Position) > 1,42` → `Stay(0)` i **koniec zadania** (marsz nieudany); inaczej `LockedStay(0, uaWork)`, obrót twarzą do najbliższej komórki domu (`GetClosestCell(PositionNext)`), pomijany gdy stoi już na niej | 1 tik |
| 2 | (faza 2 dla nie-Rogue przeskakuje do 3) `LockedStay(6, uaWork)`: „zamach” | 6 ticków |
| 4 | `LockedStay(6, uaWork, krok 6)`; **w tym tiku** `dom.AddDamage(2, jednostka)`; dźwięk uderzenia; `fPhase := 1` (→ po `Inc` = 2) | 6 ticków |
| 2 (kolejne) | j.w. zamach 6 ticków, potem faza 4 | — |

(`TA:98-108, 109-155, 157-169, 174-200`.) Liczenie ticków od `t_a` = tik, w którym `Execute` wchodzi w fazę 1:

| Zdarzenie | Tik |
|---|---|
| Faza 1 (kontrola, pauza 1) | `t_a` |
| Faza 2 (zamach 6) | `t_a + 1` |
| 1. uderzenie (`AddDamage(2)`) | `t_a + 7` |
| 2. uderzenie | `t_a + 19` |
| k-te uderzenie | `t_a + 7 + 12·(k−1)` |

- **Observable.** Uderzenie co 12 ticków (6 zamach + 6 pauza), 2 punkty obrażeń na uderzenie, bez rzutu na trafienie i bez
  udziału `Attack`/obrony: „All melee units do 2 damage per strike” (`TA:191-192`). Dotyczy każdego typu wojownika
  nie-strzelca (w tym kawalerii).
- **Observable.** Dźwięk uderzenia wybierany losowo z 13 próbek `sfxMelee37..57` funkcją `Random` (nie `KaMRandom`, bo
  odtwarzanie zależy od mgły wojny i jest indywidualne dla gracza) (`TA:36-41, 194-196`). **Internal:** poza RNG
  symulacji.
- **Observable.** Po zadaniu zniszczącego uderzenia jednostka kończy 6-tikową pauzę, a następny `Execute` kończy
  zadanie (`TA:90-94`).

### 2.2 Strzelcy (łucznik, kusznik, procarz)

| Faza (wejście) | Działanie | Czas następnej akcji |
|---|---|---|
| 0 | jeśli `GetDistance(Position) < RangeMin (4)`: `SetActionWalkFromHouse` = **stoi 20 ticków** (nie cofa się: `todo` w kodzie); jeśli `> GetFightMaxRange (10,99)`: `WalkToHouse(dom, 10,99)`; inaczej `Stay(0)` | 20 / do końca marszu / 1 tik |
| 1 | kontrola: odległość poza `[4; 10,99]` → `Stay(0)` i **koniec zadania**; inaczej `Delay := AimingDelay`; gdy `NeedsToReload(Cycle)` → `Delay += Cycle − (Tick − OstatniStrzał)`; `LockedStay(Delay, uaWork)` („celuje”, stoi nieruchomo); obrót twarzą do **wejścia** domu (`dom.Entrance`), jeśli nie stoi na komórce domu; dźwięk naciągu (kusznik/łucznik) | `max(Delay,1)` |
| 2 (łucznik, kusznik) | `LockedStay(FiringDelay=0, uaWork)` | 1 tik |
| 2 (procarz) | `LockedStay(AimSoundDelay=2)` | 2 ticki |
| 3 (tylko procarz) | dźwięk `sfxSlingerShoot`; `LockedStay(FiringDelay − AimSoundDelay = 13)` | 13 ticków |
| 4 | `AimTargetHouse(PositionF, dom, typ_pocisku, jednostka, RangeMax, RangeMin)`; `SetLastShootTime`; `LockedStay(AnimLen − FiringDelay, uaWork)`; `fPhase := 0` (→ po `Inc` = 1, **bez** ponownego marszu) | `max(AnimLen − FiringDelay, 1)` |

(`TA:98-140, 157-185`.) `Cycle = max(AnimLen,1) − FiringDelay`, gdzie `AnimLen` = liczba klatek animacji `uaWork` w bieżącym
kierunku (`TA:124`).

Stałe strzelców (`W:771-868`):

| Parametr | Łucznik | Kusznik | Procarz |
|---|---|---|---|
| `AimingDelay` | `6 + KaMRandom(6)` = 6..11 | `8 + KaMRandom(8)` = 8..15 | `0 + KaMRandom(4)` = 0..3 |
| `FiringDelay` | 0 | 0 | 15 |
| `AimSoundDelay` | 0 | 0 | 2 |
| `RangeMin` / `RangeMax` | 4 / 10,99 | 4 / 10,99 | 4 / 10,99 |
| Pocisk | strzała | bełt | kamień |

Rytm strzału (`L` = tik wystrzału, `t1` = tik wejścia w fazę 1, `D` = wylosowane `AimingDelay`):

| Zdarzenie | Łucznik / kusznik | Procarz |
|---|---|---|
| Wystrzał po wejściu w fazę 1 | `t1 + D + 1` | `t1 + max(D,1) + 15` |
| Odstęp między kolejnymi wystrzałami (stan ustalony, bez przeładowania) | `AnimLen + D + 1` | `AnimLen + max(D,1)` (dla `AnimLen ≥ 16`) |
| Zakres odstępu | łucznik `AnimLen + 7..12`, kusznik `AnimLen + 9..16` | `AnimLen + 1..3` |

- **Observable.** Strzelec ląduje w zasięgu (4..10,99 do najbliższej komórki domu) i strzela, aż dom padnie. Pierwszy
  wystrzał po `D + 1` ticków od wejścia w zasięg (łucznik 7..12, kusznik 9..16 ticków).
- **Observable.** Strzelec zbyt blisko domu (< 4 kafle) stoi 20 ticków i kończy zadanie bez strzału; nie odchodzi.
  Strzelec za daleko idzie do domu, aż odległość ≤ 10,99 (zatrzymuje się na **pierwszym** kaflu trasy w zasięgu, nie na
  optymalnym).
- **Internal.** `NeedsToReload` zapobiega „exploitowi” szybkostrzelności: jeśli ostatni strzał (także w walce
  z jednostką, ten sam `fLastShootTime`) był krócej niż `Cycle` ticków temu, opóźnienie celowania rośnie o brakującą
  różnicę (`W:458-468`). Parametr `Cycle` przekazywany jako `Byte` (`W:118`): dla procarza przy `AnimLen < 15` wartość ujemna
  przechodzi w liczbę dużą (**niezweryfikowane**, zależy od długości animacji z danych).
- **Observable.** Kierunek strzelca (a przez niego punkt startu pocisku, `OFFSET_*` w combat-projectiles.md §5) wynika z
  obrotu na wejście domu, nie na najbliższą komórkę (`TA:130-131`).
- **Observable.** Po pierwszym strzale kolejne strzały przechodzą fazy 1 → 2 → 4 → 1 bez ponownego marszu; faza 1
  sprawdza zasięg przy każdym strzale (poza zasięgiem zadanie się kończy, strzelec nie podchodzi ani nie cofa).
- **Internal.** `AimingDelay` wywoływane raz na strzał (faza 1), jedno losowanie `KaMRandom` na strzał (`W:800-802`).

## 3. Obrażenia domu

| Źródło | Obrażenia domu | Warunek | Linia |
|---|---|---|---|
| Uderzenie melee | 2 | każde uderzenie (bez rzutu) | `TA:191-192` |
| Strzała / bełt / kamień procarza | 1 | pocisk lądujący na kaflu stopy domu (Round kafla), brak ważnej jednostki w promieniu 1 (patrz combat-projectiles.md §6, §7) | `PR:324-331` |
| Kamień z wieży | 0 | nie rani domów | `PR:332-336` |

`AddDamage(aAmount, atakujący)` (`H:1296-1330`):

| Krok | Reguła |
|---|---|
| 1 | `IsDestroyed` → bez skutku |
| 2 | `fDamage := min(fDamage + aAmount, MaxHealth)` |
| 3 | jeśli dom ukończony: dopisanie do listy napraw (gdy `BuildingRepair`), `UpdateDamage` (ogień) |
| 4 | poza edytorem: `AI.HouseAttackNotification(dom, atakujący)` (AI/skrypt może już zburzyć dom: wtedy wyjście) |
| 5 | `GetHealth = 0` → `Demolish(właściciel_atakującego)` |

- `GetHealth = max(fBuildingProgress − fDamage, 0)` (`H:1173-1176`). Dla ukończonego domu `fBuildingProgress = MaxHealth`
  (`H:562-566`; budowa dodaje 5 za krok do `(Drewno+Kamień)·50`, `H:1251-1259`).
- `MaxHealth = (WoodCost + StoneCost)·50` (`RH:629-633`), dla domu w stanie `hbsNoGlyph` = 0 (zniszczony przy pierwszym
  trafieniu) (`H:1274-1280`). Koszty z `houses.dat` (binarny, **nie odczytany**); rynek ma syntetycznie 5+6, czyli 550
  (`RH:822-823, 834`).
- **Observable.** Dom w budowie (`fBuildingProgress < MaxHealth`) pada, gdy `fDamage ≥ fBuildingProgress`, czyli szybciej niż
  ukończony. Postęp budowy rośnie niezależnie od obrażeń, naprawa (5 za akcję robotnika) zmniejsza `fDamage` o 5
  (`H:1334-1344`).
- **Observable.** Ogień: poziomy 1..8; `dmgLevel = MaxHealth div 8`; ognisko `N` jest widoczne, gdy `fDamage > (N−1)·dmgLevel`
  (`H:1348-1363`). Ogień jest wyłącznie wizualny (nie zadaje dalszych obrażeń: `UpdateState` domu, `H:2334-2392`, nie
  odejmuje zdrowia).
- Liczba trafień do zburzenia: melee `ceil(Zdrowie/2)` uderzeń (ostatnie może zostać „zmarnowane” o 1); strzały
  `Zdrowie` trafień.
- Przykład: jedna jednostka melee, dom o zdrowiu `M`: dom pada w tiku `t_a + 7 + 12·(ceil(M/2) − 1)` (wnioskowane).

## 4. Zniszczenie domu (`Demolish`, `H:730-786`)

Kolejność zdarzeń w `Demolish(aFrom)`:

| # | Zdarzenie | Linia | Typ |
|---|---|---|---|
| 1 | wyjście, gdy już zniszczony lub w trakcie burzenia | `H:735` | Internal |
| 2 | `OnDestroyed` → `TKMHand.HouseDestroyed`: usunięcie ofert/zapotrzebowań dostaw (stany Wood..Done); statystyki: ukończony dom: `HouseLost` (właściciel) lub `HouseSelfDestruct` (gdy burzy właściciel), `HouseDestroyed` u gracza atakującego (gdy `aFrom ≠ HAND_NONE`); zdarzenie skryptu `ProcHouseDestroyed` (ZANIM `IsDestroyed = True`) | `H:737-739`, `HA:1562-1601` | Observable (statystyki), Internal (reszta) |
| 3 | `fIsDestroyed := True` | `H:742` | Internal |
| 4 | dźwięk `sfxHouseDestroy` (gdy stan budowy > `NoGlyph`, nie cichy, kafel w pełni odkryty) | `H:745-748` | Observable |
| 5 | towary w domu liczone jako zużyte w statystykach; same nie wypadają | `H:753-761` | Observable |
| 6 | `Terrain.SetHouse(none)`: stopa domu staje się wolnym terenem; `AddHouseRemainder`: zostawiona ruina (nie przy trybie cichym) | `H:763-767` | Observable |
| 7 | `BuildingRepair := False` (budowniczowie nie wracają) | `H:769` | Observable |
| 8 | dla stanu `NoGlyph/Wood`: usunięcie drogi na wejściu i wykopana ziemia (tylko jeśli dom nie stał na drodze) | `H:770-778` | Observable |
| 9 | zwolnienie `CurrentAction` domu (ogień, animacja) | `H:780` | Internal |
| 10 | „zostawiamy likwidację jednostek w domu im samym” | `H:782` | Internal |
| 11 | zdarzenie skryptu `EventHouseAfterDestroyed` | `H:785` | Internal |

Nadpisania `Demolish` w podklasach: koszarnia czyści listę rekrutów (statystyka zużycia sprzętu wojennego),
magazyn i rynek liczą towary jako zużyte, szkoła opróżnia kolejkę i usuwa jednostkę w toku (`RemUnitFromQueue(0)`)
(`houses/KM_HouseBarracks.pas:143-155`, `KM_HouseStore.pas:137-145`, `KM_HouseMarket.pas:98-107`,
`KM_HouseSchool.pas:89-100`). Skutek dla usuniętej jednostki w toku szkolenia **niezweryfikowany**.

### Mieszkańcy i atakujący

| Kto | Co się dzieje | Linia | Typ |
|---|---|---|---|
| Jednostka w środku (robotnik, rekrut, jednostka w wejściu/wyjściu) | Przy następnym `UpdateState` staje się widoczna i jest ustawiana spiralą w najbliższym wolnym miejscu przy wejściu domu (`FindPlaceForUnit`). Brak miejsca → jednostka ginie (`OnUnitDied`, `fKilledBy = HAND_NONE`) | `U:2176-2208` | Observable |
| Jednostka w trakcie wchodzenia/wychodzenia | Pozycję ustala akcja `GoInOut`; wojownik wychodzący dostaje `WalkedOut` (przydział do grupy) | `U:2188-2229` | Internal |
| Mieszkaniec z `Home` = zburzony dom | Przerywa marsz (o ile nie wymiana miejsc), zwalnia zadanie, zapomina dom; wyjątek: umiera lub je | `U:610-621` | Observable (przerwanie zadania) |
| Dalszy los „bezdomnego” mieszkańca | **niezweryfikowane** (poza zakresem) | — | — |
| Atakujący melee | Kończy 6-tikową pauzę, `Execute` widzi `IsDestroyed` → `trTaskDone`; stoi tam, gdzie stał | `TA:90-94`, `W:959` | Observable |
| Atakujący strzelec | Przy następnym `Execute` zadanie kończy się; pociski w locie lądują na rozebranym terenie i nie dają skutku (dom już nie jest na `HousesHitTest`) | `TA:90-94`, `PR:326` | Observable |
| Marsz do domu | `WalkShouldAbandon` (= `dom.IsDestroyed`) przerywa marsz | `TA:75-78`, `AW:660` | Observable |

## 5. Warunki przerwania zadania

| Warunek | Skutek | Linia |
|---|---|---|
| Dom zniszczony | zadanie kończy się przy następnym `Execute`; marsz przerwany od razu | `TA:75-78, 90-94` |
| Faza 1: melee `GetDistance > 1,42` | `Stay(0)`, zadanie skończone | `TA:143-149` |
| Faza 1: strzelec poza `[4; 10,99]` | `Stay(0)`, zadanie skończone | `TA:112-118` |
| Wróg-wojownik w zasięgu walki (melee, akcja `Stay`) | `FightEnemy`: zadanie zwalniane; po walce rozkaz grupy nadaje je od nowa | `W:716-717, 744-750` |
| Wróg niebędący wojownikiem (np. cywil) | `FightEnemy` ustawia `Phase := 0`, zadanie **zostaje** i wznawia od marszu po walce | `W:746-747` |
| Strzelec z zadaniem ataku domu | `FindEnemy` zwraca `nil`: ignoruje wrogów, nie przerywa strzelania | `W:695-696` |
| Nowy rozkaz (marsz, atak jednostki, szturm, atak innego domu) | zadanie zwalniane | `W:899-978` |
| Rozkaz ataku tego samego domu | bez zmian | `W:942-945` |

- **Observable.** Strzelców w trakcie ataku domu nie przerywają wrogowie; melee przerywają tylko wrogi wojownicy.
- **Nie ustalono:** co ponownie tworzy zadanie po `trTaskDone` z powodu odległości (zbyt blisko / marsz nieudany), skoro
  `fOrder` zostaje `woAttackHouse` (`W:940-963` tworzy zadanie tylko z `fNextOrder`). Wymaga czytania `KM_UnitGroup.pas`
  (poza zakresem briefu).

## 6. Liczby do testów

| Wielkość | Wartość | Typ |
|---|---|---|
| Obrażenia melee na uderzenie | 2 (stałe, bez rzutu, bez obrony) | Observable |
| Okres uderzeń melee | 12 ticków (zamach 6 + pauza 6) | Observable |
| 1. uderzenie melee | `t_a + 7` (`t_a` = tik wejścia w fazę 1 po dojściu) | Observable |
| Zasięg podejścia melee | marsz do `GetDistance ≤ 1`; kontrola `≤ 1,42` | Observable |
| Obrażenia pocisku w dom | 1 HP | Observable |
| `MaxHealth` | `(WoodCost + StoneCost)·50` (rynek 550) | Observable |
| Zdrowie | `max(Postęp − Obrażenia, 0)`; zburzenie przy 0 | Observable |
| Ogień | próg `(N−1)·(MaxHealth div 8)`, `N = 1..8`, warunek `>` | Observable |
| Naprawa | `−5` obrażeń za akcję | Observable |
| `AimingDelay` | łucznik 6..11, kusznik 8..15, procarz 0..3 | Observable |
| `FiringDelay` / `AimSoundDelay` | 0 / 0 (łuk, kusza); 15 / 2 (procarz) | Observable |
| Wystrzał po wejściu w fazę 1 | łucznik/kusznik `D + 1`; procarz `max(D,1) + 15` | Observable |
| Odstęp strzałów | łucznik `AnimLen + D + 1`; kusznik j.w.; procarz `AnimLen + max(D,1)` | Observable |
| Strzelec za blisko | stoi 20 ticków, potem koniec zadania | Observable |
| Zasięg strzelca | 4 ≤ odległość do najbliższej komórki domu ≤ 10,99 | Observable |
| Dom w `NoGlyph` | `MaxHealth = 0`: pierwsze trafienie burzy | Observable |
| `AnimLen`, `Attack`, koszty domów | z danych (`unit.dat`, `houses.dat`), nie odczytane | — |

Tiki: założenie `1 tik = 1 wywołanie UpdateState` gry (`G:3106-3112`); przeliczenia na sekundy nie weryfikowano.

## 7. Liczby zmiennoprzecinkowe wpływające na wynik

| Miejsce | Typ | Obserwowalne | Linia |
|---|---|---|---|
| `GetDistance` (`KMLength` → `Sqrt`) porównywane z 1, 1,42, 4, 10,99 | Single | kto stoi w zasięgu, kiedy się zatrzymuje marsz | `H:1046-1060`, `PT:1129-1132` |
| `RangeMin/Max` jako `Single` (4, 10,99) | Single | progi zasięgu | `W:835-868` |
| Trafienie strzały w dom (rozrzut ±0,6, `Round`) | Single | czy strzała zadaje obrażenie | `PR:203-204, 326` (combat-projectiles.md §7) |
| Czas lotu pocisku | Single | tik obrażenia domu | combat-projectiles.md §5 |
| Melee: brak liczb zmiennoprzecinkowych w obrażeniach i czasie | — | całkowite 2 i 12 ticków | `TA:189-192` |

Atak melee jest w pełni całkowitoliczbowy (czas, obrażenia); zmiennoprzecinkowe są tylko progi odległości i, dla strzelców,
lot pocisku.

## Niezweryfikowane / otwarte

- `AnimLen` (długość animacji `uaWork` w kierunku), `Attack`, koszty domów: dane binarne.
- Skutek `RemUnitFromQueue(0)` dla szkolonej jednostki; los mieszkańca bez domu.
- Ponowne tworzenie zadania po `trTaskDone` z powodu odległości (grupa).
- Dokładna liczba ticków marszu: `Route_Make` z `fDistance` i `fTargetHouse` (`AW:483-491`) nie była czytana.
