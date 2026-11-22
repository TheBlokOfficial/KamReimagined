# Ruch oddziałów: logika dziś (sim) a KaM Remake

Stan: kod `src/sim` na dzień sesji, ADR-0009. Strona Remake'a wyłącznie z `docs/research/kam-remake/group-orders.md` (dalej **GO**, numery linii Remake'a stamtąd). Kod Remake'a niedostępny. Znaczniki: **Obs** = widoczne dla gracza, **Int** = wnętrze. Rzeczy nieweryfikowane są nazwane.

## 1. Model ruchu w skrócie

| Element | Jak jest | Źródło |
|---|---|---|
| Jednostka ruchu | krok kafel-kafel; `next` rezerwowany na początku kroku, `tile` zwolniony od razu; 8 sąsiadów; ticki kroku z `Speed` (10/14 przy S=24) | `unit_walk.cpp:276-289`, ADR-0009 pkt 1 |
| Decyzje | tylko na węźle (`isStepping()` → return); nowy cel przyjmowany na węźle, nie przy wymianie ani pchnięciu | `unit_walk.cpp:222-231` |
| Pathfinder | jeden A* za `Pathfinder`; sąsiedzi 8; koszty 10 prosto / 14 ukośnie; kara za kafel ze **stojącą** jednostką +15 (chodząca 0); +200 za zajętą pracą tylko w trybie omijania; kafla celu bez kar; heurystyka oktylna | `pathfinder.cpp:53-66, 109-191`, `movement.json:3` |
| Co blokuje trasę | tylko statyczna przechodność kafla: blokada kafla (dom), obiekt `allBlocked`, rodzaj terenu bez `kKindWalkable`, zbyt stromy kafel (krawędzie <25, szerokie przekątne <50 w jednostkach Remake'a), `DiagonalBlocked` obiektu na wspólnym rogu. **Jednostki nie blokują trasy**, tylko ją lekko zniechęcają | `passability.cpp:10-11, 101-126`, `walk_connect.hpp:25-31`, `pathfinder.cpp:161-164` |
| Przekątna | zabroniona tylko przez `DiagonalBlocked` obiektu na rogu; sąsiednie kafle ortogonalne nie są sprawdzane (można przeciąć róg między dwiema skałami) | `walk_connect.hpp:25-31` |
| Osiągalność | przed A* dokładny test obszaru `WalkConnect`; cel w innym obszarze → brak trasy | `pathfinder.cpp:120-141` |
| Rezerwacja | `UnitOccupancy` pochodna od `next`; wierzchołek przekątnej osobno (`VertexOccupancy`) | `unit_walk.cpp:166-171, 284-288` |
| Kolejność ticku | `updateGroups()` → `updateUnits()` (osoby wg slotu puli rosnąco, potem zwierzęta) → komendy gracza na końcu; rozkaz wydany komendą jest więc przyjęty przez członków na początku **następnego** ticku | `world.cpp:318-335`, `unit_walk.cpp:139-147` |
| Remis o kafel | wygrywa niższy slot puli, nie członek bliższy slotu szyku | `unit_walk.cpp:137-138` |

## 2. Rozkazy grupy: krok po kroku

### 2.1 Walk (`orderGroupWalk` → `issueGroupWalk`)

| # | Krok | Źródło | Remake (GO) |
|---|---|---|---|
| 1 | Walidacja: grupa żyje, cel na wierzchołku mapy (`containsVertex`), kierunek <8 | `group_order.cpp:112-118` | U:1906; mapa 1..MapX |
| 2 | Zapis `orderKind`, `direction` (jeśli podany, inaczej **bez zmian**: brak `dirNA`), `orderTile` | `group_order.cpp:223-225` | `aDir` → poprzedni `fOrderLoc.Dir` → kierunek dowódcy (U:1913-1919). U nas ostatni krok pomijalny, bo `direction` zawsze ma wartość |
| 3 | Jeśli każdy członek: bezczynny, `tile == slot`, `direction == group.direction` → **return**, nic się nie dzieje | `group_order.cpp:226-234` | U:1924-1925 |
| 4 | `order = WalkTo`, `pushbackCount = 0` | `group_order.cpp:235-236` | `SetGroupOrder` U:628-632 |
| 5 | Pozycje członków = `logicalTile()` (zaokrąglona pozycja), sloty = `slotOf(i)` dla bieżącego porządku listy | `group_order.cpp:240-248`, `unit.hpp:324-326` | `Position` |
| 6 | Przydział (niżej 2.3), lista `members` **permutowana**, indeks = numer slotu | `group_order.cpp:249-257` | `HungarianReorderMembers` U:2071-2115 |
| 7 | Każdy członek dostaje `MemberOrderTask{pending=Walk, orderTile=slot, exact, faceDir}` | `group_order.cpp:258-277` | `OrderWalk(P.Loc, P.Exact)` U:1930-1935 |
| 8 | Na początku następnego ticku `takeMemberOrder`: idący → `newTarget` (zmiana celu bez zatrzymania, trasa liczona od następnego węzła); stojący odblokowany → `walkUnitTo` (A* od `next`); w wymianie → czeka | `group_order.cpp:283-315`, `unit_walk.cpp:54-69, 98-111` | `TakeNextOrder` W:888-927 |

**Idą za dowódcą czy wprost do slotu: wprost do slotu, każdy własnym A* i własną prędkością.** Dowódca (indeks 0) nie ma roli w marszu poza tym, że zawsze dostaje slot 0 = punkt rozkazu (`groupOffset` zwraca {0,0} dla indeksu 0, `placement.cpp:89-91`) i nie jest przydzielany (`formation_assignment.cpp:182-189`). Nie ma synchronizacji prędkości, bariery startu ani czekania na wolniejszych (jak Remake, GO Q2 „Brak synchronizacji”). Szyk powstaje dopiero na slotach. **Obs**, zgodne.

### 2.2 Sloty szyku (`groupOffset`, `placement.cpp:82-96`)

- `W = unitsPerRow`, `half = W/2`. Dla `member>0`: `slot = member <= half ? member-1 : member`; offset N-owy = `(slot % W - half, slot / W)`. Dowódca jest na środku przedniego rzędu (dla parzystego W trzeci z czterech, szyk asymetryczny: x od -half do W-half-1); kolejne rzędy dochodzą z tyłu (y rośnie na południe przy kierunku N).
- Rotacja: N/E/S/W macierzą całkowitą (`placement.cpp:54-67`); NE/SE/SW/NW: `(px-py, px+py)` i analogi, czyli sieć obrócona o 45° i rozciągnięta 1,41, a `diagonal()` ucina 0,3% (od |m|=168 o 1 kafel) (`placement.cpp:41-48`). Skutek: szyk po przekątnej zajmuje co drugi kafel szachownicy, odstęp 1,41, jednostki nie sąsiadują ortogonalnie. **Obs**, zgodne z `GetPositionInGroup2` (komentarz `placement.hpp:38-41`).
- Środek obrotu = dowódca = `orderTile`, nie środek masy szyku. Sloty poza mapą są dozwolone (`slotOf`, `group_order.cpp:72-77`).

### 2.3 Przydział członków do slotów (`formation_assignment.cpp`)

| Cecha | Wartość | Źródło |
|---|---|---|
| Koszt pary | `Round((10·octile)²)`, octile = max + 0,41·min, w całkowitych; **odległość w linii prostej, bez terenu, bez typu i prędkości jednostki** | `formation_assignment.cpp:60-65` |
| ≤ 25 członków (bez dowódcy) | dokładny solver węgierski O(n³), remis → preferuje członka na własnym indeksie | `formation_assignment.cpp:71-130`, `movement.json:22` |
| > 25 | wiernie `TSimpleSolver`: zachłanny od ostatniego wiersza + do 4 przebiegów zamian par + „tożsamość, jeśli nie gorsza” | `formation_assignment.cpp:132-170` |
| Dowódca | wykluczony z macierzy, zawsze slot 0 | `formation_assignment.cpp:182-189` |
| Remake | ten sam koszt, ten sam próg 25 i ten sam solver zachłanny; solver dokładny u nas to inny algorytm niż Remake'a (remisy Remake'a nieznane, GO „Otwarte pytania”) | GO Q1 |

Suma kwadratów odległości daje przydział bez przecięć odcinków w linii prostej, ale to przecięcia **tras** (A* z przeszkodami) decydują o ruchu, a tych koszt nie widzi.

### 2.4 Halt i Formation

| Rozkaz | Co robi | Źródło | Remake (GO) |
|---|---|---|---|
| Halt | cel = `leader->next` gdy `order == WalkTo`, inaczej `orderTile`; kierunek bez zmian; dalej jak Walk | `group_order.cpp:147-157` | `OrderHalt` U:1494-1511, tak samo |
| Formation(turnSteps, rowDelta) | `direction += turnSteps` (mod 8), `unitsPerRow` przycięte do `1..min(n,255)`, `manualFormation = true`; potem `issueGroupWalk` na **`orderTile`** (rodzaj: Halt gdy stoi, inaczej poprzedni) | `group_order.cpp:159-179` | `OrderFormation`/`OrderRepeat` U:1472-1490, 1606-1617, tak samo |

**Wniosek:** obrót i zmiana szerokości to przeliczenie wszystkich slotów wokół zapamiętanego `orderTile`, a nie wokół tego, gdzie dowódca stoi teraz. Gdy dowódca został odepchnięty albo zatrzymał się na najbliższym wolnym kaflu, cały oddział wraca na stary punkt (GO: to samo w Remake, **Obs**).

### 2.5 Kiedy rozkaz jest wykonany (`checkOrderDone`, co 7 ticków z fazy `tick - bornTick`)

Źródło: `group_order.cpp:318-336, 342-390`, `movement.json:17`.

| Warunek per członek | Efekt |
|---|---|
| `done` (bez oczekującego rozkazu i `!exact` lub `tile == slot`) i bezczynny, a kierunek ≠ docelowy | obrót od razu + `Stay(50)` niezablokowany (`turnStay`), bez czekania na resztę |
| nie `done`, bezczynny, `pushbackCount <= limit` | `orderMember` ponownie (powrót na slot), `pushbackCount++` (saturacja u16) |
| nie `done`, a limit przekroczony | uznany za „wykonany”, o ile bezczynny |
| Wszyscy bezczynni i (`done` albo limit) | zdejmuje zadania, ustawia kierunek, `order = None`; **szyk nie jest dalej pilnowany** |

`limit = Round(n^1,07 · 2,5)` w stałym przecinku, połówki do parzystej (`group_order.cpp:86-108`); n=10 → 29, 20 → 62, 40 → ok. 129 (obliczenie własne). Licznik jest **wspólny dla grupy** i zerowany przy nowym rozkazie.
Różnica względem Remake'a: GO Q2 pkt 3 odsyła też członka, którego chód ma `WasPushed`; nasz kod odsyła tylko bezczynnych (`group_order.cpp:368`), więc pchnięty członek wraca dopiero po dojściu do kafla obok (opóźnienie ≤ 1 krok + do 7 ticków). Skutek drobny, **Int**.

### 2.6 Członek, który nie może dojść

| Przypadek | Co się dzieje | Źródło |
|---|---|---|
| Slot poza mapą / nieprzechodni / inny obszar `WalkConnect` niż `unit->next` → `exact=false` | w `takeMemberOrder` `closestTile`: pierwszy kafel spirali (głębokość 256) przechodni, w obszarze członka, **wolny** (pusty lub własny); brak → zostaje. Rozkaz członka jest „done” od razu po zatrzymaniu | `group_order.cpp:265-278, 295-300`, `unit_walk.cpp:113-129`, `placement.hpp:60-72`; GO Q1, W:607 |
| Slot `exact`, ale zajęty lub droga zablokowana | chód zwykłymi interakcjami (sekcja 4); jeśli chód się skończy poza slotem (np. `ObstacleCheck::NoRoute` → `Stay`), co 7 ticków ponowny rozkaz do limitu | `unit_walk.cpp:228-252`, `group_order.cpp:368-373` |
| Limit wyczerpany | rozkaz kończy się z dziurami w szyku; nie ma limitu czasu ani innego poddania się | `group_order.cpp:355-358`; GO Q2 „Członek, który nie może dojść” |

## 3. Obrót i zmiana pozycji z obrotem

Nowe sloty = ten sam wzór z nowym `direction` wokół tego samego `orderTile` (2.2); potem przydział 2.3 od bieżących pozycji. Dowódca stoi (jego slot 0 = `orderTile`).

| Kąt | Geometria slotów (szyk W×R, wzór `rotate`) | Co przewiduje logika |
|---|---|---|
| 45° | sieć obrócona, szachownica, szyk rośnie ~1,41× i kształtem przypomina romb | wszyscy ruszają się o 1-2 kafle, część dróg przecina się lokalnie; odsunięcia przez `getOutOfTheWay` |
| 90° | `(px,py)→(-py,px)` (E): rzędy stają się kolumnami; stary i nowy prostokąt nakładają się znacznie | krótkie przesunięcia, dużo wzajemnego pchania wewnątrz bloku |
| 135° | jak 45° od przeciwnej strony; nakładanie mniejsze | średnie |
| 180° | `(px,py)→(-px,-py)`: x-y symetryczne, rzędy za dowódcą lądują **przed** nim; przedni rząd (bez dowódcy) zostaje | najgorszy przypadek: minimalizacja sumy kwadratów paruje wiersz k z wierszem -k (przesunięcie 2k), więc tylny rząd idzie 2R-2 kafle **przez** stojące rzędy; nie ma „przesunięcia całości” |

Czy się krzyżują: tak, w 180° i w W=1 dla wszystkich kątów ≥ 90°. Przydział nie widzi tras, a stojący (bezczynni, `Stay` niezablokowany) członkowie są **pchalne** (`isPushable`, `unit_interaction.cpp:75-78`, brak wyjątku dla dowódcy), więc idący przez szyk pchają stojących, ci schodzą ze slotu i dostają ponowny rozkaz (zużywają `pushbackCount`). Wniosek z kodu, nie z uruchomienia.

## 4. Przeszkody i góry

| Temat | Zachowanie | Źródło |
|---|---|---|
| Co nieprzechodnie | patrz sekcja 1 (teren, obiekty, domy/blokady, stromość). Wzgórza i „góry” to wyłącznie progi wysokości i rodzaj terenu; nie ma osobnej logiki gór | `passability.cpp:101-126` |
| Slot na nieprzechodnim / w innym obszarze | `exact=false` → najbliższy wolny w spirali 256 w obszarze **członka** (2.6) | `group_order.cpp:271-275` |
| Wszyscy `!exact` w jednym ticku | `takeMemberOrder` wszystkich członków biegnie przed `updateUnits`, a żaden jeszcze nie zarezerwował kafla, więc sąsiednie sloty często wybierają **ten sam** kafel; w spirali liczy się tylko zajętość teraz | `group_order.cpp:330-334`, `unit_walk.cpp:120-125` |
| Duża przeszkoda | każdy członek własny A* po statycznej mapie; szyk rozpada się na strumienie, scala na slotach. Żadnej wiedzy o szyku w trasie | `pathfinder.cpp:143-176` |
| Przesmyk | trasy identyczne, kolejka; kto stoi bezczynnie w przesmyku, jest pchany (`push` próg 1), spotkania czołowe → wymiana (próg 0), krok w bok od licznika 10 co 15, uniki od 5 co 8 | `movement.json:4-12`, `unit_interaction.cpp:300-410, 462-471` |
| Zajęty slot | brak kary dla celu w A*; na miejscu: bezczynny blokujący jest pchany; zablokowany/zajęty (Locked) → obejście od licznika 10 co 50, a gdy blokuje cel → czeka bez limitu | `pathfinder.cpp:158`, `unit_interaction.cpp:417-456, 126-129, 584-585` |
| Zwierzę na trasie | człowiek czeka bez licznika, aż zwierzę zejdzie | `unit_interaction.cpp:271-273` |
| Przeszkoda pojawiła się na trasie | `checkForObstacle`: krok w bok od razu, inaczej nowy A* od `tile` (reset interakcji) | `unit_interaction.cpp:519-544` |
| UI | `canGroupWalkTo` sprawdza tylko dowódcę: kafel przechodni, ten sam obszar co jego `next` | `group_order.cpp:128-145`, `group_march.cpp:83, 113` |

## 5. Parametry z `movement.json` wpływające na grupy

| Klucz | Wartość | Co robi |
|---|---|---|
| `group.orderDoneEvery` | 7 | okres `checkOrderDone` (obrót, korekty, koniec rozkazu) |
| `group.pushbackPerMember100` / `pushbackExponent100` | 250 / 107 | limit korekt `Round(n^1,07·2,5)` |
| `group.turnStay` | 50 | `Stay` po obrocie członka |
| `group.exactAssignmentMax` | 25 | próg dokładny/zachłanny przydziału |
| `group.greedySwapPasses` | 4 | przebiegi zamian w solverze zachłannym |
| `group.fightCheckEvery` | 5 | okres `checkForFight` (pusty hak do ADR walki) |
| `walk.closestTileDepth` | 256 | głębokość spirali dla slotów `!exact` |
| `pathCost` | 10 / 14 / unit 15 / locked 200 / offRoad 25 | koszty A*; `offRoad` nieużywany |
| `interaction` | exchange 0, push 1, pushed 10, dodge 5/8, avoid 10/50, sideStep 10/15, waiting 40 | progi eskalacji przy zajętym kaflu |
| `outOfTheWay` | free 40000, pushable 1000, jam 300, random 2000, badExchangeJam 50 | wagi wyboru kafla przy pchnięciu |
| `jam` | perPush 1, decay 3, period 200, max 255 | zatłoczenie kafla odstrasza następne pchnięcia |

## 6. Słabe punkty

| # | Sytuacja | Mechanizm w kodzie | Przewidywany objaw | Remake tak samo? |
|---|---|---|---|---|
| S1 | Obrót 180° lub W=1 | przydział po sumie kwadratów prostych odległości paruje wiersz k z -k (`formation_assignment.cpp:60-65`); stojący pchalni (`unit_interaction.cpp:75-78`) | tylny rząd przedziera się przez stojące, pchanie, szarpanie dowódcy, zużycie limitu | tak (ten sam koszt i solver, GO Q1), **Obs** |
| S2 | Oddział rozdzielony przeszkodą (grzbiet, jezioro) | koszt przydziału nie zna terenu; `exact` tylko wg `WalkConnect`, nie długości trasy | członek „bliski” w linii prostej idzie wielki objazd, inny stoi blisko; długie objazdy | tak, **Obs** |
| S3 | Wiele slotów `!exact` obok siebie (brzeg, krawędź mapy, grzbiet) | `closestTile` liczone w jednym ticku przed rezerwacją, bez wiedzy o innych (`group_order.cpp:295-296`, `unit_walk.cpp:120-125`) | kilku na ten sam kafel, kolejne pchają poprzednich, stos na brzegu, szyk nieczytelny | spirala tak (GO Q1); jednoczesny wybór tego samego kafla niezweryfikowany, **Obs** |
| S4 | Zatłoczenie wokół slotów | limit korekt wspólny i skończony (`group_order.cpp:355-374`); po nim rozkaz kończy się z dziurami, potem brak pilnowania | część jednostek poza slotem na stałe | tak, **Obs** (GO Q2) |
| S5 | Formation/obrót po odepchnięciu dowódcy | slot 0 = `orderTile`, nie pozycja dowódcy (`group_order.cpp:177`) | cały oddział wraca na stary punkt zamiast obrócić się w miejscu | tak, **Obs** |
| S6 | Cel zajęty przez jednostkę „busy” (Locked) lub stojące zwierzę | `blockGoal` → `Waiting` bez limitu (`unit_interaction.cpp:126-129, 584-585`), zwierzę: `waitAnimal` (`:271-273`); członek ma `WalkAction`, więc nigdy „bezczynny” | `order` zostaje `WalkTo` w nieskończoność, brak `positioned`; dziś **latentne** (jednostki busy pojawią się z ADR walki, `unit.hpp:314-320`) | niezweryfikowane (GO: chód przy braku trasy „nie ustalono”) |
| S7 | A* liczy stojące jednostki +15 w chwili rozkazu | wszyscy członkowie stoją w chwili rozkazu, choć zaraz ruszą (`pathfinder.cpp:53-66`) | trasy omijają własny szyk, który i tak się rozejdzie; zbędne objazdy ~1-2 kafle lub przeciskanie przez blok, gdy omijanie dłuższe | koszty z Remake'a (ADR-0009 pkt 2), **Int** |
| S8 | Grupa mieszana (różne prędkości/typy) | przydział ignoruje typ i prędkość (`formation_assignment.cpp:172-196`); brak synchronizacji | szyk rozciągnięty w marszu, wolni na przednich slotach przeszkadzają szybkim | tak (GO Q1, TODO U:2087), **Obs** |
| S9 | Duży oddział (100+) i rozkaz | po jednym A* na członka w jednym ticku (`group_order.cpp:258-260`, `unit_walk.cpp:60`), plus ponowne co 7 ticków dla utkniętych; budżet węzłów odrzucony (ADR-0009 pkt 2) | skok czasu ticku; na mapach 1024 ryzyko | Remake miał cache tras; u nas brak, **Int** |
| S10 | Przekątna między dwiema skałami | `canStepDiagonal` sprawdza tylko `DiagonalBlocked` (`walk_connect.hpp:25-31`) | oddział przeciska się „przez róg” przesmyku, którego szyk (ortogonalny) nie przejdzie, wąskie gardło rozciąga kolumnę | niezweryfikowane po stronie Remake'a (nasz kod odwzorowuje `UpdateWalkConnect`) |
| S11 | Dowódca bezczynny na slocie | `isPushable` bez wyjątku (`unit_interaction.cpp:75-78`) | dowódca (punkt odniesienia szyku i `Halt`) zepchnięty przez swoich lub obcych; kolejne sloty niezmienione | niezweryfikowane |
| S12 | Pchnięty członek w marszu rozkazu | brak gałęzi `WasPushed` (`group_order.cpp:368`) | korekta kilka ticków później niż w Remake'u | różnica, **Int** |
| S13 | Szyk po przekątnych | szachownica `(px-py,px+py)` (`placement.cpp:56-65`) | rozrzedzony szyk, 1,41× szerszy, wiele pchnięć przy obrocie ze 0° na 45° | tak, **Obs** |
| S14 | Obrót w czasie marszu | `OrderRepeat` = `Walk` na `orderTile` z nową rotacją (`group_order.cpp:175-177`) | idący zmieniają cel w pół kroku, nowy przydział od bieżących pozycji; może rozdzielić kolumnę | tak, **Obs** |

Dowódca nie czeka na followerów, a followerzy nie czekają na dowódcę (brak „chodzenia za dowódcą”); jedyne czekanie to czekanie `order` na ostatniego członka (`group_order.cpp:376-377`), widoczne tylko jako brak kolejnych korekt/`positioned`.

## 7. Hipotezy do sprawdzenia na poligonie

| # | Scenariusz | Spodziewany wynik |
|---|---|---|
| H1 | 20 w W=5, obrót 180° na otwartym polu | ZŁY: tylny rząd (y=3) przechodzi 6 kafli przez trzy rzędy, pchnięcia, kilka korekt, dowódca zepchnięty i wraca |
| H2 | 20 w W=1 (kolumna), obrót 180° | NAJGORSZY: każdy z 19 przechodzi przez dowódcę i resztę; limit 62 może się wyczerpać; wynik z dziurami |
| H3 | 20 w W=5, obrót 90° | UMIARKOWANY: krótkie ruchy, lokalne pchanie, szyk poprawny w < ~100 ticków |
| H4 | 20 w W=5, obrót 45° | UMIARKOWANY: sieć szachownicowa, szyk 1,41× szerszy, część przesunięć 2 kafle |
| H5 | 20 w W=5, krok o 1 kafel w bok | DOBRY: tożsamość/minimum sumy kwadratów, wszyscy 1 kafel |
| H6 | 30 w W=10 (>25, solver zachłanny), obrót 180° | gorszy niż H1: zachłanny przydział nie jest optymalny (`formation_assignment.cpp:132-170`); porównać z 24 jednostkami (dokładny) |
| H7 | Cel za jeziorem / rzeką, oddział po drugiej stronie, szyk 10 szeroki, slot wypada częściowo w wodzie | część `!exact`; sprawdzić, czy kilku staje na tym samym kaflu brzegu (S3) i jak wygląda stos |
| H8 | Przesmyk 1 kafel, 30 jednostek, rozkaz przez przesmyk, szyk 10 szeroki | DOBRY na kolejce (jedna trasa, brak pchania chodzących), szyk odtworzony po drugiej stronie; zmierzyć czas |
| H9 | Dwa oddziały idą naprzeciw przez ten sam przesmyk | wymiany (próg 0) powinny rozwiązać; obserwować zakleszczenie i kroki w bok od licznika 10 |
| H10 | Rozkaz do celu na stromym stoku / skale (z pominięciem UI; `SEND_GROUP`) | dowódca `!exact` → najbliższy wolny, ale sloty liczone wokół klikniętego punktu: dowódca nie jest w środku szyku |
| H11 | Oddział kończy marsz, potem trzy razy rzędem Formation po odepchnięciu dowódcy ręką | cały oddział wraca na stary `orderTile` (S5) |
| H12 | Oddział mieszany szybkie i wolne typy, marsz 60 kafli | szyk rozciągnięty, po dojściu poprawny; wolni na przednich slotach (S8) |
| H13 | 100 jednostek, rozkaz na odległość 200 kafli na mapie 256 i 1024 | pomiar czasu ticku rozkazu (S9) |
| H14 | Cel zajęty przez stojące zwierzę lub pracownika (Stay) na slocie | zwierzę: oczekiwanie bez limitu aż odejdzie; pracownik: pchnięty |
