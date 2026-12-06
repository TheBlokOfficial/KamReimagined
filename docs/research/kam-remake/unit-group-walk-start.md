# Start marszu grupy i kształt tras członków (KaM Remake r16397)

Cel: dlaczego w Remake'u po rozkazie ruchu każdy żołnierz idzie "po swojemu", a nie jednym szeregiem w tym samym kierunku. Źródło: wcześniejsze raporty (nie powtarzam szczegółów) + punktowe uzupełnienia w `D:\Projekty\kam_remake_ref\src` (tylko odczyt). Skróty: `U` = `units\KM_UnitGroup.pas`, `W` = `units\KM_UnitWarrior.pas`, `WT` = `units\actions\KM_UnitActionWalkTo.pas`, `PF` = `pathfinding\KM_PathFinding.pas`, `T` = `terrain\KM_Terrain.pas`. Raporty: [unit-group-orders.md](unit-group-orders.md), [unit-walk.md](unit-walk.md), [pathfinding.md](pathfinding.md), [unit-placement.md](unit-placement.md). Znaczniki: **Observable** / **Internal**; "wniosek" = moje wyprowadzenie z kodu, nie obserwacja w grze (nie uruchamiamy Remake'a).

## Q1 Cel, trasa i moment startu członka

| # | Ustalenie | Tag | Źródło |
|---|---|---|---|
| 1 | Cel członka = **jego własne miejsce w szyku** `GetPositionInGroup2(punkt rozkazu, kierunek, indeks, kolumny)`; miejsca są stałe względem **punktu rozkazu** (nie względem ruchu dowódcy). Dowódca = miejsce 0 = dokładnie punkt rozkazu | Observable | `U:1928-1935`, unit-group-orders Q1 |
| 2 | Przydział członek-miejsce: Hungarian na bieżących pozycjach, koszt `(10*GetLengthDiag)²`, cel "20 członków robi 1 krok zamiast 1 członka 10 kroków". Przesunięcie całego szyku o wektor => przydział zbliżony do tożsamościowego (powyżej 25 członków wprost preferowany tożsamościowy, "neater when whole group moves 1 tile") | Observable (efekt), Internal (algorytm) | `U:2071-2115`, `H:143-147`, unit-group-orders Q1 |
| 3 | Trasa = **własne A\* z własnego kafla do dokładnego kafla miejsca** (`GetClosestTile` tylko gdy miejsce nieosiągalne/poza mapą); liczone raz, przy utworzeniu akcji `WalkTo`, nie okresowo | Internal | `W:906-923`, `WT:213`, pathfinding Q5 |
| 4 | Rozkaz jest wydany **wszystkim w jednej pętli, w jednym ticku**: brak opóźnienia per rząd, brak losowego opóźnienia, brak "dowódca pierwszy" (dowódca tylko pierwszy w pętli, a ta nie czeka). Opóźnienie rzędami istnieje tylko w `OrderStorm` | Observable | `U:1930-1935` vs `U:1894-1895` |
| 5 | Członek przejmuje rozkaz w własnym `UpdateState` (`TakeNextOrder` przed `inherited`), więc bezczynny członek rusza `PositionF` **w tym samym ticku**, w którym jego `UpdateState` jest wywołane po rozkazie. Kolejność aktualizacji jednostek w ręce: indeksy kolekcji **od końca do początku** (nowsze jednostki pierwsze), więc różnice startu to co najwyżej 1 tick i zależą od indeksu w kolekcji, nie od rzędu w szyku | Observable (kolejność), Internal | `W:1098-1120`, unit-walk L4(b) i Q5 (`KM_UnitsCollection.pas:360-365`) |
| 6 | Członek **już idący** nie dostaje nowej akcji: tylko `ChangeWalkTo(nowy cel)`, nowa trasa liczona dopiero po dojściu do bieżącego węzła ("let the unit arrive on next tile first"). Nowy rozkaz w marszu daje więc rozproszone momenty zakrętu | Observable | `W:901-911`, `WT:509-524`, unit-walk Q3 |

**Wniosek 1 (Internal, nie przypisywać do Remake'a "celowego rozproszenia"):** Remake **nie ma** żadnego mechanizmu rozsynchronizowującego start. Naturalność nie bierze się z opóźnień ani losowości w rozkazie.

## Q2 Kształt A\* (co robią pierwsze kroki)

Pełne reguły: pathfinding Q2 i L1. Streszczenie dla pierwszego kroku:

| Element | Zachowanie | Tag | Źródło |
|---|---|---|---|
| Koszt/heurystyka | proste 10, ukośne 14, heurystyka oktylna dokładna; brak kosztu wysokości/terenu | Internal | `PF:274-322` |
| Remisy | brak drugiego klucza; kolejność sąsiadów NW,N,NE,W,E,SW,S,SE; kopiec: nowy remisowy nie wyprzedza starszego, przy zdjęciu wygrywa prawe dziecko | Internal | `AN:77-80, 121-137`, `BH:55-144` |
| Kształt (ręczny ślad, bez uruchomienia) | cel (5,2): E,E,E,SE,SE; cel (2,5): S,S,S,SE,SE. Czyli **najpierw prosto po dłuższej osi, ukośne na końcu**; dla celów "w górę" nieustalone (L1) | Observable (z zastrzeżeniem) | pathfinding L1 |
| Liczba ukośnych | zawsze `min(|dx|,|dy|)`, koszt optymalny, kształt deterministyczny (bez RNG) | Observable | pathfinding L1 |
| Kara za jednostkę | +15 na kaflu z **stojącą** jednostką (nie dla chodzących; wojownik z `fNextOrder` liczy się jak chodzący); **kafel docelowy bez kar** | Internal | `PF:290-302`, `W:641-645` |
| Wygładzanie | brak w A\*; tylko `SmoothDiagSideStep` prostuje uskoki po omijaniu | Internal | `WT:415-451` |
| Cache tras | trasy > 30 węzłów, dystans > 3: wpis z trasy innej jednostki jest użyty, gdy **start leży dokładnie na kaflu zapisanej trasy** (indeksy 0..max(10, Count-31)); cel komentarza: "oddział idzie za liderem po tej samej trasie", wpływa na kształt | Internal | `PF:14-16, 161-163, 416-449` |

**Wniosek 2:** dwóch członków o **tym samym przesunięciu (dx,dy)** do swoich miejsc (typowe przy przesunięciu całego szyku) dostaje A\* o identycznym kształcie i tym samym pierwszym kroku. Remake więc **też** porusza je zgodnie na pustym terenie; różnice dają dopiero (a) różne przesunięcia (obrót szyku, przydział Hungarian), (b) kolizje i ich rozwiązania, (c) przeszkody. Pierwszy krok to zwykle prosty (po dłuższej osi), nie ukośny, o ile `|dx| != |dy|`.

## Co w Remake'u rozprasza i rozciąga ruch (kolizje na kaflach)

| Mechanizm | Skutek dla wyglądu | Tag | Źródło |
|---|---|---|---|
| `Walk` rezerwuje następny kafel i **w tym samym wywołaniu zwalnia poprzedni** (`UnitWalk`: `IsUnit` poprzedniego := nil, następnego := jednostka) | tył wchodzi na kafel opuszczony przez przód bez przerwy, jeśli przód był aktualizowany w ticku **wcześniej**; jeśli później, tył widzi zajęty kafel i czeka co najmniej 1 tick | Observable (efekt), Internal | `T:4266-4274`, `WT:1303` |
| Trasa przechodzi "przez" członka, który jeszcze nie ruszył (jednostki nie blokują A\*; wojownik z `fNextOrder` bez kary +15) | tył planuje wprost przez kafel przodu i czeka tick lub dwa aż przód ruszy: to wygląda jak "przód startuje odrobinę wcześniej" (**wniosek**, zgodny z obserwacją gracza; nie zmierzone) | Observable (wniosek) | `W:641-645`, `PF:293-302`, `WT:1012-1076` |
| Czekanie za idącym w tym samym kierunku (bez wymiany), pchnięcie stojącego po 1 ticku, wymiana z idącym na przeciw od razu, unik po 5, krok boczny po 10 (co 15) ticków licznika | rozchodzenie się w bok z losowym wyborem pola (`KaMRandom`) | Observable | unit-walk Q2, `WT:1065-1079`, `T:4051-4085` |
| Brak synchronizacji prędkości i szyku w marszu | kolumna rozciąga się zgodnie z prędkością typu; szyk dopiero na miejscach | Observable | unit-group-orders Q2 |

## Q3 Utrzymywanie grupy i przeciwdziałanie kolumnom

| Pytanie | Ustalenie | Tag | Źródło |
|---|---|---|---|
| Czy członkowie idą do pozycji względnej względem dowódcy w marszu? | **Nie.** Miejsca są liczone raz względem punktu rozkazu; dowódca idzie do punktu 0 jak reszta do swoich | Internal | `U:1928-1935`, `U:593-599` |
| Czy ruch dowódcy przelicza miejsca? | **Nie.** Przeliczenie (Hungarian + nowe `OrderWalk`) tylko przy: nowym rozkazie, `OrderRepeat` (obrót, zmiana kolumn, koniec walki), śmierci członka, dołączeniu (`OrderLinkTo`) | Observable | unit-group-orders Q1/Q2 |
| Korekta co 7 ticków (`CheckOrderDone`) | wysyła ponownie `OrderWalk` na miejsce tylko członkowi **bezczynnemu** lub wypchniętemu, który nie jest na miejscu; limit `Round(Count^1.07 * 2.5)` na rozkaz | Observable | `U:1006-1035, 671-680` |
| Obchodzenie dużych przeszkód | każdy członek ma własne A\* do własnego miejsca, więc grupa może się **rozdzielić** po obu stronach przeszkody i zebrać na miejscach; brak czekania na wolniejszych. Brak mechanizmu "trzymaj się razem" w marszu | Observable | unit-group-orders Q2 |
| Co zapobiega pojedynczej kolumnie | (1) każdy cel to **inny kafel prostokątnego szyku**, więc trasy kończą się w szerokim froncie, a nie za liderem; (2) Hungarian z kwadratem kosztu minimalizuje długie marsze pojedynczych członków; (3) kara +15 za stojących i brak "kolejki za liderem" (trasa nie jest liderowa); (4) wyjątek: cache tras może prowadzić **za cudzą trasą** z rzadkiego zbiegu warunków (start dokładnie na trasie, trasa > 30 węzłów) | Internal | `U:2071-2115`, `H:457-462`, `PF:14-16, 416-449` |
| Łucznicy | poprawka r16397: "archers taking long detours in front of their group" | Observable (zmiana w r16397) | `Changelog.txt:41` |

**Wniosek 3:** "naturalność" Remake'a to złożenie: cele rozłożone po całym szyku + trasy A\* z własnych pozycji + kolizje rozwiązywane lokalnie (wymiana, pchnięcie, unik, krok boczny z RNG) + 1-tickowe różnice z kolejności aktualizacji. Kolumna powstaje u nas najpewniej wtedy, gdy członkowie idą za liderem po wspólnej trasie lub do wspólnego celu, a nie do własnych miejsc.

## Zmiany po r16397

Sekcja `KaM Remake Beta r_____` (`Changelog.txt:17-21`) ma 3 wpisy: łączność terenu po pędzlach skryptu, błąd replay bez AI, **"animals blocking units when walking back and forth diagonally"** (zwierzęta, nie żołnierze). Nic nie zmienia rozkazu ruchu grupy ani A\* wojowników. Brak ustaleń dotkniętych changelogiem.

## Nie ustalono

- Czy `TKMUnitActionStay.CanBeInterrupted` zawsze zwraca True dla niezablokowanego Stay (od tego zależy, że bezczynny członek przyjmuje rozkaz w pierwszym ticku): przyjęte z `unit-walk.md` L4(b), nie sprawdzone w tym przebiegu.
- Dokładne różnice startu w tickach między sąsiadami (zależą od indeksów w kolekcji jednostek ręki, nie od szyku) i ich widoczność w grze: wniosek z kodu, bez pomiaru.
- Kształt tras A\* dla celów "w górę" (pathfinding L1) i remisy w `THungarianSolver` (unit-group-orders, otwarte pytania).
