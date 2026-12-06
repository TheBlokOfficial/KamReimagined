# Wojownik w walce: wykrywanie, cel, śledzenie, wyjście (KaM Remake)

Repo referencyjne: `D:\Projekty\kam_remake_ref\src` (checkout `c24539f`, tylko do odczytu). Status: kompletne (luki w "Otwarte pytania"). Znaczniki: **Observable** = widoczne dla gracza, **Internal** = jak robi to Remake.
Zakres: poziom pojedynczego wojownika i jego styk z grupą. Fazy ciosu i obrażenia (`KM_UnitActionFight.pas`), rozkazy ruchu grupy (`unit-group-orders.md`) i fizyka chodu (`unit-walk.md`) to osobne raporty; tu tylko odsyłacze.

Skróty ścieżek: `W` = `units/KM_UnitWarrior.pas`, `G` = `units/KM_UnitGroup.pas`, `U` = `units/KM_Units.pas`, `WT` = `units/actions/KM_UnitActionWalkTo.pas`, `AF` = `units/actions/KM_UnitActionFight.pas`, `AW` = `units/actions/KM_UnitActionAbandonWalk.pas`, `T` = `terrain/KM_Terrain.pas`, `H` = `hands/KM_HandsCollection.pas`, `AI` = `ai/KM_AISetup.pas`, `TA` = `units/tasks/KM_UnitTaskAttackHouse.pas`.

## Wersja wzorcowa (r16397) a changelog

`Changelog.txt` (kopia ref.) ma dwie sekcje na górze: `KaM Remake Beta r_____` (linie 17-22: zmiany **po** r16397) i `KaM Remake Beta r16397 [2026.09.19]` (od linii 24: zmiany **wchodzące** do r16397). Wpisy o walce z linii 27, 41, 45, 46 leżą w sekcji r16397, więc kod `c24539f` opisuje ich zachowanie **po** poprawce = zachowanie wzorcowe. Zachowanie sprzed poprawek (r16020) nie wynika z kodu i nie jest odtwarzane.

| Wpis (linia) | W r16397? | Dotyka ustalenia | Powiązanie z kodem (wniosek z czytania, unverified) |
|---|---|---|---|
| 27: melee walczące z dystansowymi i wręcz nie wspierały się przeciw pobliskim dystansowym | tak | Q2 (lista napastników, `OffendersPrune`) | `G:861-866, 884-902` (`fDontPruneRanged`, `forgetMinorOffenders`) |
| 41: łucznicy robili długie objazdy przed grupą | tak | Q3 (łucznik: ruch na pozycję) | prawdopodobnie `G:1368-1396` (trasa do `RangeMax` od celu); brak pewności |
| 45: melee gonią mijające jednostki, gdy ich grupa walczy | tak | Q1 (`CheckForEnemyPassingBy`) | `W:1110-1117` (bramka `not InFight` + `IsIdle`, tylko AI); brak pewności |
| 46: melee nie wchodzą w walkę przez drzewa między nimi a wrogiem | tak | Q1, Q2, Q5 (`CanWalkDiagonally`) | `G:979-981` (komentarz "take care of trees"), `T:1953-1988`, `AF:201` |
| 21 (po r16397): zwierzęta blokujące jednostki przy chodzie ukośnym tam i z powrotem | **nie** | tylko chód (`unit-walk.md`) | zwierzęta nie są wrogami (Q1), więc wykrywanie i wybór celu bez zmian |

Poza changelogiem: `c24539f` może zawierać commity po r16397 bez wpisu; nie da się tego sprawdzić bez historii git (kopia tylko do odczytu, brak narzędzia).

## Q1 Wykrywanie wrogów

### Kiedy wojownik szuka (`CheckForEnemy`, `W:660-679`)

| Wyzwalacz | Warunek | Źródło | Tag |
|---|---|---|---|
| Cykliczny | `fTicker mod 6 = 0` i nie `InFight` (cywile nie liczą się do `InFight`, więc walka z cywilem nie wyłącza testu) | `W:1110-1112`, `W:472-477` | Observable |
| Faza cyklu | `fTicker` startuje od **UID jednostki** (`fTicker := aID`) i rośnie o 1 na tick; w `W:1110` odczyt jest przed `Inc` (`U:2597`), więc test w ticku `k` od utworzenia zachodzi, gdy `(UID + k) mod 6 = 0`; fazy jednostek są rozproszone | `U:1241, 2597` | Internal (efekt: wojownik reaguje po 0-5 tickach) |
| Dojście do kafla w marszu | w ticku przybycia na węzeł trasy, gdy `CanAbandonInternal` (nie popchnięty, nie w wymianie): bezpośrednie `CheckForEnemy`, **bez bramki 6 ticków** | `WT:1213-1218`, `WT:334-338` | Observable |
| Po zabiciu / utracie przeciwnika | `FindEnemy` natychmiast w `ExecuteValidateOpponent` | `AF:205-207` | Observable |
| Zaatakowany | agresor woła `CheckForEnemy` ofiary od razu (ofiara wybiera **własny** cel losowo z zasięgu, niekoniecznie agresora) | `W:755-756` | Observable |
| Łucznik na rozkaz ataku jednostki | członek w pozycji i zwrócony w stronę celu woła `CheckForEnemy` (nie atakuje wskazanego celu, "zbyt łatwe do nadużycia w MP") | `G:1061-1063, 1428-1433` | Observable |
| AI, melee, bezczynny | dodatkowo `CheckForEnemyPassingBy` w tym samym ticku (promień `AutoAttackRange`, zob. niżej) | `W:1115-1116` | Observable (tylko AI) |

Bramki `FindEnemy` (`W:682-718`): `CanInterruptAction` musi być prawdą, inaczej brak wyniku (`W:688`). Dla łuczników dodatkowo: `Action.Locked` → wyjście; trwa `TaskAttackHouse` → wyjście; akcja `WalkTo` bez ważnego celu rozkazu w zasięgu → wyjście (łucznik szuka tylko bezczynny albo kończąc walkę) (`W:690-703`); a w `CheckForEnemy`: łucznik nie szuka, gdy nie jest bezczynny albo `FaceDir <> Direction` (i `FaceDir <> dirNA`) (`W:667`). **Observable**: łucznicy w marszu nie strzelają; melee w marszu wchodzą w walkę na każdym kaflu, na którym stanęły.

`CanInterruptAction` (`W:761-768`): `Stay` + zadanie ataku domu → prawda; inaczej `Action.CanBeInterrupted`. Dla `WalkTo` = `CanAbandonExternal and StepDone` (stoi dokładnie na kaflu, bez wymiany, krok skończony) (`WT:342-346, 1377-1380`); dla `Fight` melee = `not Locked`, łucznik = `aForced or not Locked` (`AF:388-391`).
**Observable (miękka reguła)**: `StepDone` jest prawdą tylko w ticku przybycia na węzeł (ustawiane `WT:1190`, zerowane `WT:1154`, `WT:1324`), a `CheckForEnemy` w `WT:1214` biegnie w tym samym przebiegu, więc maszerujący melee reaguje na wroga wyłącznie **na środku kafla**, w chwili przybycia, albo gdy czeka w interakcji. Test co 6 ticków (`W:1110`) biegnie przed `Execute` akcji w ticku, więc widzi `StepDone` z poprzedniego ticku: przechodzi `CanInterruptAction` tylko gdy jednostka stoi albo czeka w interakcji (wniosek z czytania kodu, unverified w grze).

### Co jest wrogiem (`UnitsHitTestWithinRad`, `T:1917-2102`)

| Pytanie | Odpowiedź | Źródło | Tag |
|---|---|---|---|
| Jednostki wojskowe wroga | tak, priorytet 1 | `T:2071-2082, 2097-2100` | Observable |
| Obywatele / robotnicy wroga | tak, ale tylko gdy w zasięgu **nie ma** wroga-wojownika (osobna lista `C`) | `T:2074, 2087-2093` | Observable |
| Zwierzęta | **nie**: `CheckAlliance` zwraca `atAlly`, gdy którakolwiek strona to `HAND_ANIMAL` | `H:867-872` | Observable |
| Domy | **nie** w `FindEnemy`. Dom jest celem tylko po jawnym rozkazie (`TaskAttackHouse`); wróg-wojownik przerywa atak domu, cywil nie (`Result := nil`, gdy nie wojownik) | `W:716-717`, `W:746-749` | Observable |
| Kto jest wrogiem | `CheckAlliance(Owner, cel.Owner) = atEnemy`; relacja liczona z perspektywy szukającego ("how do WE feel"), może być asymetryczna | `T:2036-2037` | Observable |
| Jednostka martwa/umierająca | pomijana | `T:2036` | Observable |
| Jednostka w domu | pomijana (`not Visible`) | `T:2038` | Observable |
| Mgła wojny | kafel jednostki (kafel `IsUnit` = `PositionNext` celu) musi mieć pełne odsłonięcie `CheckTileRevelation = 255` dla ręki szukającego, także dla melee | `T:2046-2049` | Observable |
| Dyskretny kafel skanu | `Land[..].IsUnit` = kafel, **do którego** jednostka idzie (`PositionNext`), nie zaokrąglona pozycja | `T:1872-1873, 2018` | Internal |

### Zasięg i geometria

| Parametr | Wartość | Źródło | Tag |
|---|---|---|---|
| Melee, szukanie (`GetFightMaxRange(True)`) | 1 (odległość euklidesowa `PositionF` celu od **całkowitego** kafla szukającego, domknięty przedział) | `W:413-426, 710`; `T:2067` | Observable |
| Melee: cel krokiem po przekątnej | gdy `aMaxRad = 1` i `PositionNext` celu leży po przekątnej od szukającego → próg 1.42 | `T:2060-2062` | Observable |
| Melee w szturmie (`StormAttack`) | 1.42 dla wszystkich (bez rozróżnienia przekątnej) | `W:419-424` | Observable |
| Melee, utrzymanie walki (`WithinFightRange`, `GetFightMaxRange(False)`) | 1.42, liczone od `PositionNext` szukającego do **zaokrąglonej** pozycji przeciwnika | `W:442-445`; `AF:198` | Observable |
| Melee, minimum | 0.5 (ten sam kafel wyklucza cel) | `W:430-439` | Observable |
| Łucznik/kusznik/łotrzyk: minimum | 4 ("strzela do jednostki w odległości 4, nie 3") | `W:837-846` | Observable |
| Łucznik/kusznik/łotrzyk: maksimum | 10.99 ("10 kafli tak, 11 nie") | `W:855-864` | Observable |
| `DBG_REDUCE_SHOOTING_RANGE` | `False` (dzielnik 1) | `Defaults.pas:280`, `W:418` | Internal |
| Sektor łuczników | skan ograniczony do 90° wokół `Direction` łucznika, względem kafla `IsUnit` celu; osie dla N/E/S/W: `|dX| <= -dY`, `dY < 0` itd.; dla NE/SE/SW/NW kwadrant ścisły (`dX>0, dY<0` itd.). Melee: `dirNA` = pełny krąg | `T:2024-2033`, `W:705-708` | Observable |
| Prostokąt skanu | `Round(aMaxRad + 1)` kafli w każdą stronę (melee 2; łucznik 12; z AutoAttackRange 4 → 5), przycięty do mapy; dla sektora pomija połowę za plecami | `T:1930-1951` | Internal |
| Odległość ukośna zablokowana | `CheckVertex`: `CanWalkDiagonally(aLoc, PositionNext)` oraz, gdy krok po przekątnej, `VertexUsageCompatible`; drugi test dla zaokrąglonej pozycji celu | `T:1953-1988, 2065-2066` | Observable |
| `CanWalkDiagonally` | dla kafli styczących się rogiem sprawdza `DiagonalBlocked` obiektu na jednym z 2 kafli pośrednich (`Land.Obj`) zależnie od kierunku; kafle nieprzekątne → prawda | `T:2150-2169` | Observable (drzewa itp. blokują walkę po przekątnej) |

### Kolejność przeszukiwania

- **Internal**: pętla `I` (Y) od góry do dołu, wewnątrz `K` (X) od lewej do prawej, po prostokącie skanu (`T:2015-2016`). Kafle bez jednostki są pomijane od razu (`T:2019`).
- Kolejność ma znaczenie tylko dla losowania (Q2), bo `FEAT_ARCHER_RANDOM_TARGETS = True` (`Defaults.pas:88`) jest przekazywane przez **wszystkie** wywołania wojownika (`W:653, 713`), także melee.
- Gałąź "najbliższy" (`aChooseRandom = False`, `T:2041-2044, 2076-2082`) jest martwa dla wojowników; zob. Q2.

### AI: `AutoAttackRange` (`CheckForEnemyPassingBy`, `W:648-657`)

| Ustalenie | Wartość | Źródło | Tag |
|---|---|---|---|
| Kto | tylko ręce komputerowe, melee, `CanInterruptAction`, bezczynny, test co 6 ticków, nie `InFight` | `W:1110-1116` | Observable (tylko AI) |
| Promień | `AI.Setup.AutoAttackRange` (domyślnie 4 w `AI:82`, 6 w `AI:151`, 0 dla Advanced AI `AI:160`; mapa może nadpisać `cptAutoAttackRange`) od `GetFightMinRange` (0.5) | `AI:34, 82, 151, 160`; `KM_MissionScript_Standard.pas:659` | Observable (tylko AI) |
| Skutek | `Group.OrderAttackUnit(wróg, False)`: **cała grupa** dostaje rozkaz ataku jednostki (Q3) | `W:655-656` | Observable (tylko AI) |
| Uwaga | `CheckForEnemy` zwykłego gracza używa promienia 1, więc komentarz o "melee wybierającym walkę poza zasięgiem" (`W:674`) dotyczy tylko tej ścieżki | `W:673-676` | Internal |

## Q2 Wybór celu

### Wręcz i dystansowy: ta sama funkcja, losowanie

| Reguła | Szczegół | Źródło | Tag |
|---|---|---|---|
| Kandydaci | wszyscy wrogowie spełniający Q1 | `T:2036-2075` | Observable |
| Pierwszeństwo | lista wojowników `W`, a gdy pusta - lista cywili `C` | `T:2087-2093` | Observable |
| Wybór | `KaMRandom(licznik)` z listy w kolejności skanu (Y rosnąco, X rosnąco): **jednakowe prawdopodobieństwo**, bez preferencji bliskości, typu ani aktualnego celu | `T:2085-2091` | Observable |
| RNG | jedno losowanie `KaMRandom(n)` = `Trunc(KaMRandom() * n)` (przy `FEAT_CUSTOM_RANDOM`, `KM_CommonUtils.pas:1488-1489`) **tylko** gdy lista niepusta, **także dla n = 1**; zero kandydatów = zero losowań | `T:2087-2093` | Internal (dla determinizmu/replayów) |
| Remisy | nie istnieją: losowanie spośród wszystkich, kolejność listy zależy od skanu | j.w. | Internal |
| Rozmiar listy | brak limitu (bufor rośnie co 32) | `T:1921-1928` | Internal |
| Sprzężenie z grupą | atak melee na wskazany cel nie wywołuje `FindEnemy`; melee idzie do `PositionNext` celu i wchodzi w walkę dopiero przez `CheckForEnemy` (losowy cel w zasięgu 1) | `G:1441-1450`, `W:660-679` | Observable |

- **Observable**: melee stojące obok kilku wrogów trafia losowo, nie "najbliższego"; wojownik ma pierwszeństwo przed cywilem, nawet gdy cywil jest bliżej.
- **Internal**: gałąź `aChooseRandom = False` (najbliższy wojownik, przy remisie ostatni w skanie, `>=` w `T:2043`) jest martwa: wszystkie trzy wywołania (`W:653`, `W:713`, wieża `U:767`) przekazują `FEAT_ARCHER_RANDOM_TARGETS = True`. Nie odtwarzać.

### Wybór celu przez grupę (kiedy wojownik nie sam)

| Sytuacja | Reguła | Źródło | Tag |
|---|---|---|---|
| Melee, `CheckForFight` (co 5 ticków grupy) | każdy członek nie w walce: jeśli już atakuje któregoś napastnika (`IsAttackingUnit`) → ten (pierwszy z listy); inaczej `KaMRandom(Count napastników)`; potem `OrderWalk(offender.PositionNext, False)` + `SetAttackingUnit`. Losowanie przez członków w kolejności indeksu 0..n-1, jedno na członka bez przypisanego celu, także przy Count = 1 | `G:963-985` | Observable |
| Łucznik, `CheckForFight` | każdy członek nie w walce, dla każdego napastnika w zasięgu `OrderFight(napastnik)`; **kolejne nadpisują**, więc wygrywa ostatni w zasięgu (kolejność listy, bez losowania). Brak walczących i brak w zasięgu → `ClearOffenders` + `OrderRepeat` | `G:937-958` | Observable |
| Wskazany cel (gracz/AI, `OrderAttackUnit`) | melee: grupa idzie do `cel.PositionNext`; członkowie dostają `SetAttackingUnit(cel)` (zob. Q3). Łucznik: zob. Q3 | `G:1344-1451` | Observable |
| `woAttackUnit` członka (`OrderFight`, łucznicy) | `TakeNextOrder` bezpośrednio `FightEnemy(cel)` bez sprawdzenia zasięgu, jeśli `CanInterruptAction(fNextOrderForced)`; walidacja zasięgu następuje w pierwszym przebiegu akcji (Q4) | `W:930-938`, `W:634-638` | Observable |
| Rozkaz ataku wygasły | `fNextOrder = woAttackUnit` z martwym celem jest zerowany w `TakeNextOrder` | `W:893-895` | Internal |

- **Observable**: "pomoc towarzyszom" jest losowa w obrębie grupy (po jednym losowaniu na bezczynnego członka co 5 ticków, o ile nie ma jeszcze przypisanego napastnika); nie ma preferencji najbliższego.
- Lista napastników: dopisywanie (`Member_PickedFight`) tylko wojowników i bez duplikatów (`G:840-849`); czyszczenie (`OffendersPrune`) - `unit-group-orders.md` Q4, plus szczegóły `G:874-889` (martwy / sojusznik zawsze; łucznicy, gdy grupa walczy wręcz z melee i nikt z grupy nie walczy z tym łucznikiem; melee-grupy, z którymi nikt nie walczy).

## Q3 Śledzenie poruszającego się celu

### Poziom grupy: melee `goAttackUnit` (`CheckOrderDone`, `G:1076-1114`)

| Krok | Zachowanie | Źródło | Tag |
|---|---|---|---|
| Częstość | co 7 ticków grupy, **pomijane, gdy dowolny członek `InFight`** (melee) | `G:2273-2285` | Observable |
| Warunek przeliczenia | `cel.PositionNext <> fOrderLoc.Loc` (cel ruszył od ostatniego rozkazu) → `Inc(fTargetFollowTicker)` | `G:1086-1088` | Observable |
| Częstotliwość | rozkaz powtarzany (`OrderAttackUnit(cel, False)`), gdy `fTargetFollowTicker mod Max(Round(GetLengthDiag(pozycja grupy, cel.Position)) div 4, 1) = 0`; `GetLengthDiag = max(|dx|,|dy|) + 0.41*min` | `G:1091-1092`, `common/KM_Points.pas:273-284` | Observable |
| Skutek powtórzenia | `OrderWalk(cel.PositionNext, False)` całej grupy (nowe miejsca, Hungarian od bieżących pozycji), `fOrderLoc := cel.PositionNext`, `SetAttackingUnit` dla każdego | `G:1441-1450` | Observable |
| Bezczynni członkowie | w każdym przebiegu (co 7 ticków) idle członek dostaje `OrderWalk(slot.Loc, slot.Exact)` względem bieżącego `fOrderLoc` | `G:1095-1100` | Observable |
| Cel zginął, grupa celu żyje | `OrderAttackUnit(najbliższy członek grupy celu względem dowódcy)`; brak członka → rozkaz wykonany | `G:1105-1113` | Observable |
| Rozkaz wykonany | cel i jego grupa martwe/sojusznicze → `orderExecuted` → `OrderNone`, bezczynni dostają kierunek `fOrderLoc.Dir` (jeśli ≠ `dirNA`; przy ataku jest `dirNA`, więc bez obrotu) | `G:1078-1081, 1119-1125` | Observable |
| Cel nigdy nie ruszył | tylko członkowie bezczynni są odsyłani na sloty, ticker stoi | `G:1086-1100` | Internal |

Przeliczone okresy (komentarz w kodzie `G:1089-1090` mówi "w 4 kaflach co krok, w 8 co 2", ale wzór daje poniższe; liczy się wzór): `Round` (Delphi: do parzystej przy .5) z odległości `GetLengthDiag`, `div 4`:

| `Round(dystans)` | 0-7 | 8-11 | 12-15 | 16-19 | n |
|---|---|---|---|---|---|
| Co którą zmianę pozycji celu (przy zmianach liczonych w `fTargetFollowTicker`) | 1 (każde sprawdzenie) | 2 | 3 | 4 | `n div 4` |

Ticker zwiększa się tylko w sprawdzeniach, w których cel jest poza `fOrderLoc`, a po powtórzeniu rozkazu `fOrderLoc` dogania cel; nie jest zerowany w trakcie rozkazu. Okres w tickach to zatem `7 * k`, o ile cel ciągle się rusza.

### Poziom członka: pościg i przeliczenie trasy

| Mechanizm | Zachowanie | Źródło | Tag |
|---|---|---|---|
| Członek melee z `CheckForFight` | co 5 ticków powtarza `OrderWalk(offender.PositionNext, False)`: **cel marszu odświeżany co 5 ticków**, bo napastnik się porusza | `G:963-985` | Observable |
| Przejęcie rozkazu marszu w trakcie chodu | bez nowej akcji: `GetClosestTile(cel, Position, passability, exact=False, True)` + `ChangeWalkTo(loc, 0)`; trasa przeliczana po dojściu do bieżącego węzła (`unit-walk.md` Q1 "Nowy rozkaz w trakcie kroku") | `W:899-911` | Observable |
| `Exact = False` | cel zajęty przez wroga → najbliższy wolny kafel w spirali (256 indeksów, `unit-group-orders.md` Q1): melee staje obok wroga, nie na nim | `W:906`, `T:4171-4208` | Observable |
| Przeliczanie trasy w `WalkTo` do `fTargetUnit` | ten mechanizm istnieje (`WT:1196-1207`, okres `Round(odl) div 8`), ale walka go **nie używa**: wojownik nie wywołuje `SetActionWalkToUnit` (kod pościgu `ChaseTargetUnit` jest zakomentowany `W:992-1029`) | `unit-walk.md` Q2 | Internal |
| Łucznik, `goAttackUnit` | co 7 ticków: dowódca dalej niż `RangeMax` od celu → `OrderAttackUnit(cel, False)` (nowa trasa do kafla w zasięgu 10.99 od `cel.PositionNext`, kierunek w stronę celu); inaczej każdy bezczynny członek: na slocie lub w zasięgu → obrót w stronę celu + `CheckForEnemy`, w przeciwnym razie `OrderWalk(slot)`. Brak trasy → rozkaz porzucony (`goNone`) | `G:1041-1074, 1361-1396` | Observable |
| Łucznik w sekwencji | bez ticker follow; sprawdzenie zasięgu co 7 ticków (pomijane, gdy **wszyscy** łucznicy walczą) | `G:2276-2279` | Observable |

### `AbandonWalk` po stronie wojownika

`AbandonWalk` (`U:2001-2007`, `AW:77-112`, szczegóły ruchu: `unit-walk.md` "AbandonWalk"): dokańcza bieżący krok do `PositionNext`, po przybyciu akcja się kończy; `CanBeInterrupted = StepDone and not Locked` (`AW:125-128`), `StepDone` startuje `False` (`U:2827`).

| Wywołanie | Warunek | Skutek | Źródło | Tag |
|---|---|---|---|---|
| Rozkaz ataku domu (`woAttackHouse`) | nowy cel domu (nie ten sam atakowany) i akcja `WalkTo`, nie w wymianie, **nie popchnięta** | `AbandonWalk`, potem (gdy `CanInterruptAction`) zadanie ataku domu i `fOrderLoc := Position` | `W:942-962` | Observable |
| Rozkaz szturmu (`woStorm`) | akcja `WalkTo`, nie w wymianie | `AbandonWalk`, potem `SetActionStorm(fStormDelay)` | `W:964-977` | Observable |
| Rozkaz marszu / ataku jednostki | **nie** woła `AbandonWalk`: marsz → `ChangeWalkTo`, atak → `FightEnemy` wprost; w trakcie `WalkTo` (poza wymianą) nie ma tu ścieżki `AbandonWalk` | `W:899-911, 930-938` | Observable |
| Wejście w walkę na przybyciu | nie przez `AbandonWalk`: `SetAction(Fight)` zastępuje `WalkTo` w tym samym przebiegu | `W:721-736`, `WT:1213-1218` | Internal |
| Ogólne (poza walką) | zwolnienie z armii, anulowanie, `CancelTask` | `U:1476, 1513, 1682` | Observable |

- **Observable**: rozkaz po `AbandonWalk` jest przejmowany w pierwszym ticku, w którym `StepDone` jest prawdą (`fNextOrder` zostaje do skutku i `TakeNextOrder` jest ponawiane co tick, `W:1107-1108`); opóźnienie = dokończenie bieżącego kroku (<= 1 kafel).
- **Internal**: ADR-0009 wskazuje, że śledzenie celu i `AbandonWalk` nie mają dziś wywołującego; z walki wywołują je tylko `woAttackHouse` i `woStorm`.

## Q4 Wyjście z walki i powrót do formacji

### Warunki wyjścia (pojedynczy wojownik)

Walka trwa do `ExecuteValidateOpponent` (`AF:190-229`; sprawdzane w kroku akcji, szczegóły faz: raport o akcji walki). Wyjście z jednego przeciwnika następuje, gdy spełniony jest którykolwiek warunek:

| Warunek | Źródło | Tag |
|---|---|---|
| przeciwnik martwy lub umierający | `AF:195` | Observable |
| przeciwnik niewidoczny (wszedł do domu) | `AF:196` | Observable |
| przeciwnik został sojusznikiem (skrypt) | `AF:197` | Observable |
| `WithinFightRange(opponent.Position)` fałszywe: melee > 1.42 lub < 0.5; łucznik < 4 lub > 10.99 | `AF:198`, `W:442-445` | Observable |
| łucznik: kafel przeciwnika pod mgłą (`<> 255`) | `AF:199-200` | Observable |
| `not CanWalkDiagonally(Position, opponent.Position)` (np. drzewo) | `AF:201` | Observable |

Wtedy akcja się **odblokowuje** i woła `FindEnemy` (te same reguły Q1, bez bramki 6 ticków): znaleziony → kontynuacja tą samą akcją (melee: reset animacji, jeśli cios jeszcze nie zadany, `AnimStep <= MELEE_STRIKE_STEP`; łucznik: natychmiastowy obrót), nieznaleziony → `arActDone` (`AF:205-228`). Po `arActDone` jednostka bez akcji dostaje `SetActionStay(50, uaWalk)` (`W:1123-1126`).

| Pytanie | Odpowiedź | Źródło | Tag |
|---|---|---|---|
| Czy melee może wyjść z walki wbrew woli (rozkaz, wycofanie)? | **nie**: akcja `Locked`, `CanBeInterrupted = not Locked`; rozkaz wisi w `fNextOrder` i jest przejęty dopiero po końcu walki (`TakeNextOrder` ponawiane co tick) | `AF:66, 388-391`; `W:914, 1107-1108` | Observable (miękka reguła) |
| Łucznik? | tak, gdy rozkaz jest wymuszony (`fNextOrderForced`; `OrderWalk` domyślnie `aForced = True`); rozkaz niewymuszony (`OrderRepeat(False)`) nie przerywa | `AF:390`; `W:587`; `unit-group-orders.md` Q4 | Observable |
| Melee walczące z **cywilem** | dla grupy jest "nie w walce" (`InFight` bez cywili), więc `CheckForFight` wysyła je na napastnika, ale akcja jest `Locked` → rozkaz czeka do końca walki z cywilem. `FindEnemy` w trakcie takiej walki zwraca `nil` (bramka `CanInterruptAction`), więc wojownik, który nadejdzie, nie zmienia przeciwnika | `G:963-985`; `W:472-477, 688` | Observable (miękka reguła) |
| Przejście do następnego wroga bez pauzy | tak, tą samą akcją, o ile `FindEnemy` coś znajdzie | `AF:205-223` | Observable |
| Zmiana przeciwnika w trakcie walki, gdy cel nadal ważny | **nie** | `AF:190-229` | Observable |

### Powrót do formacji (po zakończeniu walki)

| Etap | Zachowanie | Źródło | Tag |
|---|---|---|---|
| Poziom wojownika | brak automatycznego powrotu: `fOrder`/`fOrderLoc` zostają, ale `UpdateState` nie wznawia marszu; jednostka stoi w `Stay(50)` | `W:1086-1127` | Internal |
| Grupa wraca do rozkazu | `CheckOrderDone` co 7 ticków (znów aktywne, gdy żaden członek melee nie walczy) odsyła bezczynnych na sloty (`goWalkTo`); `OffendersPrune` co 5 ticków; ostatni napastnik usunięty → `OrderRepeat` | `G:2273-2285`, `G:905-916`; `unit-group-orders.md` Q2, Q4 | Observable |
| Rozkaz ataku jednostki | melee kontynuuje pościg według Q3 (rozkaz grupy się nie zmienia) | `G:1076-1114` | Observable |
| Łucznik | bez napastników w zasięgu → `ClearOffenders` + `OrderRepeat` | `G:952-958` | Observable |

## Q5 Interakcja z rozkazem grupy: co przerywa walkę, co jest ignorowane

| Sytuacja | Wynik dla wojownika w walce melee | Wynik dla łucznika w walce | Źródło | Tag |
|---|---|---|---|---|
| Rozkaz marszu (gracz, skrypt) | ignorowany do końca walki (wisi w `fNextOrder`); UI i skrypt go nie wydają dla grupy w walce | przerywa walkę (wymuszony) | `AF:388-391`; `unit-group-orders.md` Q4 | Observable |
| `CheckForFight`: marsz do napastnika (melee) | j.w. dla walczących; niewalczący idą | n/d (łucznicy dostają `OrderFight`) | `G:963-985` | Observable |
| Rozkaz ataku jednostki / `OrderFight` | melee: wisi do końca walki; łucznik: `FightEnemy(cel)` przerywa bieżącą walkę | tak | `W:930-938`; `AF:390` | Observable |
| Rozkaz ataku domu / szturm | wisi do końca walki (`CanInterruptAction` fałszywe); przy akcji `WalkTo` najpierw `AbandonWalk` | wymuszony przerywa | `W:940-978` | Observable |
| Śmierć członka w walce | `OrderRepeat(False)` tylko gdy `CanTakePlayerOrders and not InFight` | j.w. | `G:803-833`; `unit-group-orders.md` Q3-Q4 | Observable |
| Wróg wchodzi w zasięg, gdy wojownik idzie | melee: walka na najbliższym kafelku przybycia (Q1); łucznik: nie reaguje w marszu | j.w. | `WT:1213-1218`; `W:667` | Observable |
| Nowy rozkaz grupy bez walki | `ChangeWalkTo` bez zatrzymania, jeśli już idzie; inaczej `CanInterruptAction` | j.w. | `W:899-927` | Observable |

## Q6 Miękkie reguły (dokładny warunek)

| # | Reguła | Dokładny warunek | Źródło |
|---|---|---|---|
| M1 | Wejście melee w walkę w marszu | `CanAbandonInternal` ∧ przybycie na węzeł ∧ `FindEnemy` ≠ nil, gdzie wróg w ≤ 1 (≤ 1.42 przy kroku po przekątnej) od kafla, widoczny, odsłonięty, bez zablokowanej przekątnej | `WT:1213-1218`; `T:2036-2075` |
| M2 | Wejście melee w walkę ze stania | `fTicker mod 6 = 0` ∧ `¬InFight` ∧ `CanInterruptAction` (Stay: tak, Walk: czekanie w interakcji) | `W:1110-1112` |
| M3 | Histereza zasięgu | wejście: 1 / 1.42 (przekątna) / 1.42 (szturm); utrzymanie: 1.42 od `PositionNext` do zaokrąglonej pozycji celu | `W:413-445`; `AF:198` |
| M4 | Wyjście melee | tylko gdy `ExecuteValidateOpponent` unieważni przeciwnika i `FindEnemy` zwróci nil; w międzyczasie `Locked` | `AF:190-229, 388-391` |
| M5 | Wyjście łucznika | rozkaz wymuszony albo jak M4 | `AF:390` |
| M6 | Cywil nie jest "w walce" | `InFight(False)` wymaga przeciwnika `TKMUnitWarrior` | `W:472-477` |
| M7 | Grupa melee "w walce" | dowolny członek `InFight` → brak `CheckOrderDone` i brak rozkazów gracza; łucznicy: wszyscy `InFight` | `G:2273-2285`; `unit-group-orders.md` Q4 |
| M8 | Przeciwnik wybrany losowo (a nie najbliższy) | `FEAT_ARCHER_RANDOM_TARGETS = True` | `Defaults.pas:88` |
| M9 | Łucznik nie szuka w marszu ani odwrócony | `IsRanged ∧ (¬IsIdle ∨ (FaceDir ≠ Direction ∧ FaceDir ≠ dirNA))` | `W:667` |
| M10 | `CheckForEnemy` zwraca prawdę mimo braku walki | wróg znaleziony, ale `WithinFightRange` fałszywe (rzadko, np. zaokrąglenie); w `WalkTo` przerywa przebieg ticka | `W:670-677`; `WT:1215-1218` |
| M11 | Walka przez drzewo | `CanWalkDiagonally` blokuje wejście i utrzymanie; melee nie wchodzą, ale `CheckForFight` odsyła je `OrderWalk(napastnik.PositionNext, False)`, aby obeszły przeszkodę (wpis r16397 nr 46) | `T:1953-1988`; `AF:201`; `G:979-981` |

## Q7 Liczby do testów

| Wielkość | Wartość | Źródło |
|---|---|---|
| Okres `CheckForEnemy` wojownika | 6 ticków, faza `(UID + k) mod 6 = 0` (k = liczba ticków od utworzenia) | `W:1110`; `U:1241, 2597` |
| Okres `CheckForFight` grupy | 5 ticków | `G:2270` |
| Okres `CheckOrderDone` grupy | 7 ticków | `G:2273` |
| Zasięg szukania melee | 1.0 (1.42 przy kroku celu po przekątnej i w szturmie) | `W:421-424`; `T:2060-2062` |
| Zasięg utrzymania walki melee | 1.42 (min 0.5) | `W:424, 437` |
| Zasięg łucznika | min 4.0, max 10.99 (odległość euklidesowa, np. przesunięcie (8,8) = 11.31 poza zasięgiem) | `W:837-864` |
| Sektor łucznika | 90° wokół `Direction`, osie włączone dla N/E/S/W, ścisłe kwadranty dla NE/SE/SW/NW | `T:2024-2033` |
| Prostokąt skanu | `Round(max + 1)`: melee 2, szturm 2, łucznik 12, `AutoAttackRange` 4 → 5 | `T:1935` |
| `AutoAttackRange` AI | 4 (`AI:82`), 6 (`AI:151`), 0 dla Advanced AI (`AI:160`) | `AI:82, 151, 160` |
| Pierwszeństwo | wojownik przed cywilem, losowo w obrębie kategorii | `T:2085-2101` |
| Zwierzęta | nigdy cel | `H:869-870` |
| Losowania RNG | 1 na `FindEnemy` z ≥ 1 kandydatem (n = 1 też); 1 na bezczynnego członka melee bez przypisanego napastnika w `CheckForFight` | `T:2087-2093`; `G:976-977` |
| Okres śledzenia celu przez grupę melee | `fTargetFollowTicker mod Max(Round(GetLengthDiag) div 4, 1)`: 1 dla odległości (zaokrąglonej) 0-7, 2 dla 8-11, 3 dla 12-15 | `G:1091` |
| Odświeżenie celu marszu członka melee (pomoc towarzyszom) | co 5 ticków, `OrderWalk(offender.PositionNext, False)` | `G:963-985` |
| Pauza po końcu walki | `SetActionStay(50, uaWalk)` | `W:1126` |
| Pauza łucznika bez możliwości strzału (rozkaz ataku) | `SetActionStay(10, uaWalk)` | `G:1065, 1433` |
| `FightEnemy` wzywa przeciwnika | `CheckForEnemy` ofiary natychmiast | `W:755-756` |
| Atak domu: warunek przerwania | wróg-wojownik przerywa i zwalnia zadanie; cywil resetuje fazę zadania do 0 (wznowienie po walce) | `W:716-717, 746-749` |

## Otwarte pytania

- Dokładne `WalkTo.CheckForNewDestination` i `CheckWalkComplete` przy pościgu za celem - zakres `unit-walk.md` / `pathfinding.md`.
- Kolejność aktualizacji grupy względem jednostek w ticku (wpływa na to, czy rozkaz grupy z `CheckForFight` jest przejęty w tym samym ticku) - nie ustalono (`UnitsCollection.UpdateState` idzie od końca listy, `KM_UnitsCollection.pas:360`; kolejność grup i rąk nie czytana).
- Początkowa wartość `fTicker` grupy (faza `mod 5` / `mod 7`) - nie sprawdzano; `unit-group-orders.md` Q5 podaje tylko okresy.
- Powiązanie wpisów 41 i 45 z konkretnym fragmentem kodu - niepewne (oznaczone "unverified" w tabeli).
- `TaskAttackHouse` (fazy, zasięg domu, `GetDistance`) - poza tym raportem (`TA:81-190` tylko poglądowo).
- Wartości `GetEffectiveWalkSpeed` (prędkość) - poza zakresem.
