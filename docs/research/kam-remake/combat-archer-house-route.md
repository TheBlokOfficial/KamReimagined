# Cel marszu strzelca atakującego dom (Route_Make)

Uzupełnia [combat-house-attack.md](combat-house-attack.md) §2 (luka z jego ostatniej listy: „`Route_Make` nie była
czytana”). Kopia: `D:\Projekty\kam_remake_ref` (`c24539f`). Skróty: `PF` = `src/pathfinding/KM_PathFinding.pas`,
`AS` = `KM_PathFindingAStarNew.pas`, `WT` = `src/units/actions/KM_UnitActionWalkTo.pas`, `U` = `src/units/KM_Units.pas`,
`TA` = `src/units/tasks/KM_UnitTaskAttackHouse.pas`, `H` = `src/houses/KM_Houses.pas`, `W` = `src/units/KM_UnitWarrior.pas`.
Wpisów `Changelog.txt` po r16397 pod kątem tych funkcji nie sprawdzano (**niezweryfikowane**).

## 1. Parametry przy ataku domu przez strzelca

Łańcuch: `TA` faza 0 → `SetActionWalkToHouse(fHouse, GetFightMaxRange)` → `TKMUnitActionWalkTo.Create` →
`AssembleTheRoute` → `Route_Make`.

| Parametr | Wartość | Źródło |
|---|---|---|
| `aDistance` / `fDistance` | `GetFightMaxRange` = `RangeMax` = **10,99** (łucznik, kusznik, procarz; bez `DBG_REDUCE_SHOOTING_RANGE`) | `TA:103-104`, `W:413-418`, `W:855-857` |
| `aTargetHouse` / `fTargetHouse` | atakowany dom (`fHouse`) | `U:1894-1901`, `WT:165-166` |
| `aLocB` / `fWalkTo` / `fLocB` | `aHouse.GetClosestCell(Self.Position)`: komórka domu najbliższa **pozycji strzelca w chwili startu** (nie wejście, nie środek). Komentarz w kodzie: „only used for estimating in path finding” | `U:1895-1896`, `H:1029-1042`, `WT:177-178` |
| `aPass` | `fUnit.DesiredPassability` (dla wojownika `tpWalk`) | `WT:170`, `WT:483` |
| `aAvoidLocked` | wojownik z zadaniem `uttAttackHouse`: `palAvoidByMovementCost` (domyślnie, `aAvoidLockedByMovementCost = True`) | `WT:468-477`, `WT:145` |
| Wariant | `Route_Make` (nie `Route_MakeAvoid`) przy planowaniu; `Route_MakeAvoid` z tymi samymi `fDistance`/`fTargetHouse` tylko przy przeplanowaniu po zablokowaniu przez zajętego przeciwnika | `WT:483`, `WT:935` |

Ten sam wariant dla wręcz: `SetActionWalkToHouse(fHouse, 1)` (`TA:108`); różni się tylko `aDistance`.
**Internal.** Trasa dłuższa niż jeden odcinek jest doklejana (`Route_Make` od `fNodeList.Last`, `WT:490-491`).

## 2. Warunek końca w `TKMPathFinding`

| Element | Zachowanie | Źródło |
|---|---|---|
| Tryb celu | `aTargetHouse <> nil` → `pdHouse`, inaczej `pdLocation` | `PF:146-149` |
| `pdHouse` | `fTargetHouse.InReach(Point(x,y), fDistance)` | `PF:330` |
| `InReach` | `GetLengthDiag(fPosition) >= d + 6` → `False` (odcięcie), inaczej `GetDistance(aPos) <= d` | `H:1065-1073` |
| `GetDistance` | **minimum po wszystkich komórkach `BuildArea` domu** z `KMLength` = Euklides `Sqrt(dx²+dy²)` między całkowitymi współrzędnymi kafli; niezależne od `fLocB` | `H:1046-1060`, `Points.pas:1129-1132` |
| Porównanie | `<=` (nie `<`) na `Single` | `H:1072` |
| `pdLocation` (nie dla domu) | `fLocB.GetLengthDiag(x,y) <= d`: inna metryka (`max + 0,41·min`) | `PF:328`, `Points.pas:273-` |
| Kiedy test | w pętli A\*: `while not DestinationReached(fMinN)` na węźle zdjętym z kopca; trasa kończy się na **pierwszym zdjętym węźle spełniającym warunek**, nie na najlepszym w regionie | `AS:116`, `AS:164`, `AS:170`, `AS:181-189` |
| Koszt kroku | oktylowy: `10·dłuższa + 4·krótsza` (prosto 10, skos 14); +15 jednostka w drodze; +200 kafel „locked” (poza `fLocB`) | `PF:283-306` |
| Heurystyka | ta sama formuła do `fLocB` (jedna komórka, stała); przy `d > 0` nieadmisyjna (cel to region), więc A\* idzie zachłannie ku `fLocB` | `PF:310-322` |
| Start już w zasięgu | pętla nie wchodzi: trasa 1-węzłowa (sam start) | `AS:114-116`, `AS:170` |

- **Observable.** Strzelec zatrzymuje się na pierwszym kaflu drogi, z którego dowolna komórka domu jest w odległości
  euklidesowej ≤ 10,99; dla kafli całkowitych równoważne `dx²+dy² ≤ 120` (np. (10,4) tak, bo 116; (11,0) nie, bo 121).
- **Observable.** Sam marsz też kończy się wcześniej, jeśli `fTargetHouse.GetDistance(Position) <= fDistance`
  (`WT:658`), czyli ten sam warunek `<=` co w A\*, sprawdzany na pozycji jednostki.
- **Observable.** Kafel końcowy zajęty („locked”) przez innego atakującego: wojownik przeplanowuje trasę, chyba że
  wszystkie kafle wokół domu są zajęte (wtedy idzie dalej „zachłannie”) (`WT:613-644`); koszt +200 odpycha trasę od
  zajętych kafli (`PF:304-305`). Strzelcy rozkładają się więc na obwodzie zasięgu.
- **Internal.** Pre-sprawdzenie osiągalności: `CanWalkTo(from, house, pass, d)` iteruje komórki domu i woła
  `RouteCanBeMade(.., d)` (`U:2126-2137`, `WT:1007-1008`); wynik fałszywy → trasa nie powstaje.
- **Internal.** Cache tras: `Route_Make` może oddać trasę z cache, gdy `fLocA.GetLengthDiag(fLocB) - fDistance >
  PATH_CACHE_MIN_DIST_TO_USE` (`PF:161-163`); zasad klucza cache nie czytano (**niezweryfikowane**).

## 3. Strzelec już w zasięgu albo za blisko (odstępstwo #19)

Decyzja przed marszem, w `TA` fazie 0 (miara: `fHouse.GetDistance(Position)`, ten sam Euklides):

| Odległość `dist` | Akcja | Źródło |
|---|---|---|
| `< 4` (`RangeMin`) | `SetActionWalkFromHouse` = **`SetActionStay(20)`**; „todo: Make unit walk away from House”, brak marszu | `TA:99-101`, `U:1906-1913` |
| `4 ≤ dist ≤ 10,99` | `SetActionStay(0)`, bez trasy, od razu faza 1 | `TA:106` |
| `> 10,99` | `SetActionWalkToHouse(fHouse, 10.99)` jak w §1 | `TA:103-104` |

- **Observable.** Faza 1 sprawdza zasięg ponownie: `dist < 4` lub `dist > 10,99` → `Stay(0)` i `trTaskDone` (zadanie się
  kończy bez strzału, grupa nadaje je od nowa) (`TA:113-118`).
- **Internal.** Strzelec dochodzący z zewnątrz zatrzymuje się na pierwszym kaflu z `dist ≤ 10,99`; krok ma ≤ √2, więc
  `dist` przy zatrzymaniu jest zwykle w (9,5; 10,99], daleko od `RangeMin` (**wnioskowanie**, dla trasy bez
  nietypowych objazdów). Zbyt bliski strzelec (np. po utracie formacji, rozbudowie domu) nie jest cofany.
- Atak nieukończonego domu: strzelec może stać wewnątrz jego obszaru (`TA:130`, komentarz „Unbuilt houses can be
  attacked from within”).

## 4. Czy strzelec używa tego samego wariantu

Tak: ta sama funkcja `Route_Make` i ten sam `pdHouse`, jedyna różnica to `aDistance` (10,99 zamiast 1 dla wręcz) i
pre-krok w fazie 0 (zasięg min/max). Brak osobnej ścieżki dla strzelców w `PF`.

## Werdykt względem decyzji domyślnej ADR-0011

Decyzja domyślna: „A\* do regionu `d ≤ r` od najbliższej komórki domu” — **zgodna**, z czterema doprecyzowaniami do przyjęcia
w C9:

| # | Doprecyzowanie | Obserwowalne? |
|---|---|---|
| 1 | `d` = minimum po **wszystkich** komórkach domu (nie po jednej „najbliższej na starcie”), Euklides, `<=`, `r = 10,99` | tak |
| 2 | Trasa kończy się na **pierwszym** węźle w regionie z kolejności A\*, nie na najtańszym; przy takim samym koszcie kroków oktylowych (10/14) i heurystyce do jednej komórki wynik bywa nieoptymalny. Test: strzelec zatrzymuje się na ~9,5..10,99 od domu | tak |
| 3 | Kafle zajęte przez innych atakujących: +200 kosztu i przeplanowanie, gdy kafel końcowy zajęty | tak |
| 4 | Metryka `d` jest euklidesowa (`GetDistance`), a nie `GetLengthDiag` jak w `pdLocation` | tak (granica zasięgu) |

Wniosek: ADR-0011 może zostać; w specyfikacji C9 zamienić „najbliższa komórka” na „dowolna komórka domu (min)”.
