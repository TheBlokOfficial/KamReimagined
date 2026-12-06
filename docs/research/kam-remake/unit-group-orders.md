# Rozkazy ruchu oddziału (KaM Remake)

Źródło: `D:\Projekty\kam_remake_ref\src` (tylko do odczytu). Status: kompletne (luki w "Otwarte pytania"). Znaczniki: **Observable** = widoczne dla gracza, **Internal** = implementacja Remake'a. Rozstawienie początkowe i `GetPositionInGroup2`: `unit-placement.md`.

## Q1 Rozkaz ruchu grupy

Ścieżki: `U` = `units\KM_UnitGroup.pas`, `W` = `units\KM_UnitWarrior.pas`, `H` = `utils\algorithms\KM_Hungarian.pas`, `P` = `common\KM_Points.pas`.

### Wejście: `TKMUnitGroup.OrderWalk(aLoc, aClearOffenders, aOrderWalkKind, aDir = dirNA, aForced = True)` (U:1899-1939)

| Krok | Zachowanie | Źródło |
|---|---|---|
| 1 | Grupa martwa (0 członków) → wyjście | U:1906 |
| 2 | Zapamiętuje rodzaj rozkazu `fOrderWalkKind` (`wtokPlayerOrder`, `wtokHaltOrder`, `wtokMissionScript`, ...) | U:1908, `UnitGroupTypes.pas:11-17` |
| 3 | `aClearOffenders` i `CanTakePlayerOrders` → czyści listę „napastników” | U:1910-1911 |
| 4 | Kierunek końcowy: `aDir`, a gdy `dirNA`: poprzedni `fOrderLoc.Dir`, a gdy też `dirNA`: kierunek dowódcy (członek 0) | U:1913-1919 |
| 5 | `fOrderLoc := (aLoc, kierunek)`; kasuje cel ataku | U:1921-1922 |
| 6 | **Jeśli `IsPositioned`** (każdy członek bezczynny, stoi na swoim miejscu i ma ten kierunek) → wyjście: żaden rozkaz nie jest wydany, `fOrder` bez zmian | U:1924-1925, 1233-1249 |
| 7 | `SetGroupOrder(goWalkTo)` (zeruje licznik cofnięć `fMembersPushbackCommandsCnt`) | U:1927, 628-632 |
| 8 | `HungarianReorderMembers` (przydział członków do miejsc, niżej) | U:1928 |
| 9 | Pętla `I = 0..Count-1` (dowódca pierwszy): `P = GetMemberLocExact(I)`; `członek.OrderWalk(P.Loc, P.Exact, aForced)`; `członek.FaceDir := kierunek` | U:1930-1935 |
| 10 | Zdarzenie skryptu `ProcGroupOrderMove` | U:1938 |

- **Observable**: wszyscy członkowie dostają rozkaz w tej samej chwili, bez opóźnień per rząd (opóźnienie rzędami jest tylko w `OrderStorm`: `I div fUnitsPerRow`, U:1894-1895). Członek tylko ustawia `fNextOrder`/`fOrderLoc`/`fUseExactTarget` (W:587-595); rozkaz przejmuje we własnym `UpdateState` (W:1107-1108) - w tym samym ticku lub następnym zależnie od kolejności aktualizacji (unverified).
- **Observable**: dowódca (chorąży, `fMembers[0]`, U:513-518) zawsze dostaje miejsce 0 = dokładnie punkt rozkazu (`GetPositionInGroup2`, i=0; patrz `unit-placement.md` §4). Pozycja grupy = pozycja chorążego (U:593-599). Chorąży nie jest przestawiany przy przydziale (flaga: „tossing flag around ... looks unnatural”, U:2089-2090). Gdy chorąży ginie, najbliższy żywy członek zamienia się z indeksem 0 (U:812-817).

### Miejsca członków (wyliczenie)

- `GetMemberLocExact(I)` = `GetPositionInGroup2(fOrderLoc.Loc, fOrderLoc.Dir, I, fUnitsPerRow, MapX, MapY)` - formuła w `unit-placement.md`; pozycje poza mapą są dozwolone na tym etapie (U:529-536).
- Flaga `Exact` miejsca = mieści się na mapie **i** kafel ma `tpWalk` **i** `WalkConnectID` kafla = `WalkConnectID` obecnej pozycji tego członka (U:540-549). Zajęcie kafla przez inną jednostkę **nie** zmienia `Exact`.
- `Exact = True`: członek idzie dokładnie na kafel (`GetClosestTile` zwraca cel, o ile przechodni i ta sama spójność - nawet zajęty, jednostki negocjują ruch). `Exact = False` (poza mapą, nieprzechodni, inna „wyspa”): członek idzie na **najbliższy wolny** kafel w spirali `GetPositionFromIndex` indeksy 0..255 wokół miejsca (przechodni, ta sama spójność, `CanWalkDiagonally` od celu, bez jednostki; własny kafel dozwolony); brak → zostaje na miejscu (`Terrain.pas:4171-4208`, `W:906,918`). **Observable**.
- Takie członkostwo „nie-exact” kończy rozkaz natychmiast po zatrzymaniu: `OrderDone` zwraca True, gdy `not fUseExactTarget` (W:607).

### Przydział członków do miejsc (`HungarianReorderMembers`, U:2071-2115)

- **Observable**: gdy `FEAT_HUNGARIAN_GROUP_ORDER = True` (`Defaults.pas:89`) i grupa ma >1 członka, lista członków jest permutowana tak, by każdy członek stanął na miejscu bliskim jego obecnej pozycji (cel: „20 członków robi 1 krok zamiast 1 członka 10 kroków”, U:2097). Index na liście = numer miejsca.
- Algorytm: agenci = miejsca 1..n-1 (`GetMemberLoc(I)`, wyliczone dla bieżących indeksów), zadania = obecne pozycje (`Position`) członków 1..n-1; wywołanie `HungarianMatchPoints(tasks, agents, huIndividual)` (parametry nazwane odwrotnie, ale wynik: `Result[miejsce] = indeks członka`); nowa lista = `[dowódca] + fMembers[Result[i-1]+1]` (U:2091-2106).
- Koszt pary (`H:457-462`): `Round(Sqr(10 * GetLengthDiag(miejsce, pozycja)))`, gdzie `GetLengthDiag = max(|dx|,|dy|) + 0.41 * min(|dx|,|dy|)` (`P:273-284`). Kwadrat = jeden długi marsz jest znacznie gorszy niż wiele krótkich.
- ≤ 25 agentów (`HUNGARIAN_MAX = 25`, H:77, 449): dokładny algorytm węgierski (`THungarianSolver`). Powyżej: `TSimpleSolver` („Lewin”, H:89-188): zachłannie od ostatniego agenta, każdy zajmuje najtańsze wolne zadanie (pętle malejące, ścisłe `<`), potem do `SWAP_COUNT_DEFAULT = 4` przebiegów zamian par (zamiana tylko gdy ściśle taniej, przerwanie gdy nic nie zamieniono), na koniec: jeśli przydział „i-ty do i-tego” (tożsamościowy) kosztuje ≤ obecny, wybierany jest tożsamościowy („neater when whole group moves 1 tile”, H:143-147).
- Remisy w `THungarianSolver` (H:195-436): **nie ustalono** - nie czytane (nie wpływa na obserwowalne reguły, tylko na wybór przy równym koszcie; do ustalenia, jeśli mają być odtworzone bit w bit).
- Grupy mieszane (np. różne typy): przydział ignoruje typy jednostek (TODO w U:2087).
- Przydział jest ponawiany: przy `OrderAttackUnit` łuczników (U:1376, 1395), po śmierci członka (U:824-825), przy każdym `OrderRepeat` (bo ten woła `OrderWalk`).

## Q2 W trakcie ruchu

### Brak synchronizacji marszu

- **Observable**: grupa **nie czeka na wolniejszych i nie utrzymuje szyku w marszu**. Grupa nie ma żadnej logiki prędkości (Grep `Speed` w `KM_UnitGroup.pas` i `KM_UnitWarrior.pas`: brak trafień); każdy członek idzie własną trasą z prędkością swojego typu (prędkość chodu jednostki - zakres innego agenta). Szyk powstaje dopiero na miejscach docelowych. Wyjątek: członek wypchnięty z trasy jest odsyłany na miejsce (niżej).
- Rozkaz jest „wykonany”, gdy wszyscy członkowie są bezczynni i każdy ma `OrderDone` (albo wyczerpano limit cofnięć). Nie ma bariery „wszyscy wyruszają razem”.

### Cykl aktualizacji grupy (`TKMUnitGroup.UpdateState`, U:2258-2286)

| Co | Kiedy | Źródło |
|---|---|---|
| `fTicker++`, `UpdateOrderTargets` | każdy tick | U:2262-2265 |
| `CheckForFight` | co 5 ticków (`fTicker mod 5 = 0`) | U:2270-2271 |
| `CheckOrderDone` | co 7 ticków, **pomijane gdy grupa w walce** (melee: dowolny członek `InFight`; łucznicy: wszyscy `InFight`) | U:2273-2285 |

### `CheckOrderDone` dla `goWalkTo` (U:1006-1035)

Dla każdego członka (co 7 ticków):
1. `orderExecuted &= IsIdle and (OrderDone or pushbackLimitReached)`, gdzie `pushbackLimitReached = fMembersPushbackCommandsCnt > pushbackLimit` (U:1011-1012).
2. Jeśli członek `OrderDone`: gdy bezczynny i `Direction ≠ fOrderLoc.Dir` → ustawia kierunek, `SetActionStay(50, uaWalk)` („żeby klatka animacji się odświeżyła”) (U:1014-1022). **Observable**: **każdy członek obraca się zaraz po dojściu na swoje miejsce** (opóźnienie ≤ 7 ticków), bez czekania na resztę.
3. Jeśli nie `OrderDone` i `not pushbackLimitReached` i (członek bezczynny **lub** jego `WalkTo` ma `WasPushed`): odsyła go na miejsce `OrderWalk(P.Loc, P.Exact)` z `GetMemberLocExact(I)` i `Inc(licznik)` (do `High(Word)`) (U:1024-1033). **Observable**: wypchnięci (np. przez przechodzące jednostki) i zablokowani wracają na slot, ale łączna liczba takich korekt jest ograniczona.
4. `pushbackLimit = Round(Count^1.07 * 2.5)` (U:671-680; „wartości z testów”). Przykłady: 10 członków → 29; 20 → 62; 100 → 345 (moje obliczenie). Uwaga Delphi: `Round` zaokrągla .5 do parzystej (1 członek: 2,5 → 2). Licznik jest zerowany przy każdym nowym rozkazie grupy (`SetGroupOrder`, U:631) oraz zapisywany w save.
5. Gdy `orderExecuted`: każdy bezczynny członek dostaje `Direction := fOrderLoc.Dir` (jeśli ≠ `dirNA`), potem `OrderNone` (`fOrder = goNone`, członkowie `OrderNone`; `fOrderLoc` zostaje) (U:1119-1125, 1562-1572). **Observable**: po rozkazie grupa stoi w szyku, wszyscy zwróceni w kierunek docelowy.

### Rozkaz członka (`TKMUnitWarrior`)

- `OrderDone` (W:598-622): `False` gdy `fNextOrder` oczekuje; dla `woWalk`: `True` gdy `not fUseExactTarget` albo `Position = fOrderLoc`.
- Przejęcie rozkazu `TakeNextOrder` (W:888-927): jeśli członek już idzie (`WalkTo`, bez `DoingExchange`) → tylko `ChangeWalkTo(nowy cel)` bez zatrzymania (W:901-911); inaczej wymaga `CanInterruptAction` (W:914), potem `SetActionWalkToSpot` o ile cel ≠ obecny kafel (dla łuczników zawsze) (W:922-923). Fizyka kroku (wymiana miejsc, wypychanie, `CanAbandonExternal`, szukanie ścieżki): poza zakresem.

### Nowy rozkaz w trakcie ruchu

- **Observable**: nowy `OrderWalk` (gracz/skrypt) zastępuje stary natychmiast: nowy cel, przydział miejsc liczony od **bieżących** pozycji członków (Hungarian), marsz idących członków jest tylko przekierowany (bez zatrzymania w miejscu) (W:901-911). Jeśli grupa już stoi idealnie na celu - nic się nie dzieje (U:1924).
- `Halt` (przycisk Stop): `OrderHalt` = nie prawdziwy rozkaz, tylko `OrderWalk` (`wtokHaltOrder`) na **następny kafel dowódcy** (`fMembers[0].PositionNext`) dla `goWalkTo`/ataków/storm; dla `goNone`: na stary `fOrderLoc.Loc` (a gdy zerowy - na `PositionNext` dowódcy) (U:1494-1511). Kierunek zostaje poprzedni (`dirNA` → `fOrderLoc.Dir`). **Observable**: grupa zatrzymuje się i formuje wokół chorążego, w obecnym kierunku.

### Obrót bez ruchu i zmiana liczby w rzędzie (`OrderFormation`, U:1472-1490)

- `aTurnAmount` kroków po 45° (`KMAddDirection`, 8 kierunków; jeśli `fOrderLoc.Dir = dirNA` - start od kierunku dowódcy), `aColumnsChange` dodaje do `fUnitsPerRow`, które jest przycinane do `1..Count` (`SetUnitsPerRow`, U:661-667; `Max(...,0)` przed tym). `ManualFormation := True` (nowo wyszkoleni nie zmienią już szyku, patrz Q5/Q6), potem `OrderRepeat`.
- `OrderRepeat` (U:1606-1617): `goNone` → `OrderHalt(False)` (czyli ruch na stary `fOrderLoc.Loc` z nowym kierunkiem/liczbą w rzędzie); `goWalkTo` → `OrderWalk(fOrderLoc.Loc, False, fOrderWalkKind)`; ataki → powtórzenie ataku (jeśli cel istnieje). **Observable**: obrót/zmiana szyku = przeliczenie wszystkich miejsc wokół **tego samego** punktu rozkazu (zwykle pozycji chorążego) + Hungarian + marsz członków na nowe miejsca; chorąży stoi.
- Przyciski UI (poza zakresem, informacyjnie): obrót ±1 krok (LPM) / ±2 (PPM) / ±4 (Shift) (`GUIGameUnit.pas:454-468`); wiersze ±1/±5/±25/±125 zależnie od klawiszy (`UtilsExt.pas:80-83`, `InterfaceTypes.pas:49`), przycisk „ForDown” dodaje, „ForUp” odejmuje (`GUIGameUnit.pas:482-490`).

### Zmiana składu w trakcie rozkazu

- Śmierć członka: lista kurczy się, `SetUnitsPerRow(fUnitsPerRow)` ponownie przycina, Hungarian dla ocalałych; potem `OrderRepeat(False)` (nie-wymuszony) **tylko jeśli grupa nie jest w walce** (U:803-833). **Observable**: szyk „zasklepia” się - miejsca ocalałych liczone dla mniejszej grupy.
- Dołączenie (`OrderLinkTo`, nowo wyszkolony): `aTargetGroup.OrderRepeat(False)`; nowo wyszkoleni do grupy gracza: `UnitsPerRow := Ceil(Sqrt(Count))` (kwadrat) o ile `not ManualFormation` (U:1555, 2470-2473).

### Członek, który nie może dojść

- Miejsce nieosiągalne (`Exact = False`) → najbliższy wolny kafel i rozkaz uznany za wykonany po zatrzymaniu (Q1).
- Miejsce `Exact`, ale członek stoi bezczynnie nie na miejscu (np. zablokowany): co 7 ticków dostaje ponowny `OrderWalk` aż do limitu `pushbackLimit`; po przekroczeniu limitu rozkaz grupy kończy się mimo to, gdy wszyscy są bezczynni (U:1011-1033). To jedyny mechanizm „poddania się” - nie ma limitu czasu.
- Co robi sama akcja chodu, gdy trasy nie ma: **nie ustalono** (zakres szukania ścieżki/chodu - inni agenci).

## Q3 SEND_GROUP

Ścieżki: `M` = `mission\KM_MissionScript_Standard.pas`.

| Aspekt | Ustalenie | Źródło |
|---|---|---|
| Składnia | `!SEND_GROUP x y dir` (komenda `ctSendGroup`, nazwa `'SEND_GROUP'`) | `mission\KM_MissionScript.pas:60,127`; `M:614-620` |
| Współrzędne | `x`, `y` liczone od 0; kafel = `(x+1, y+1)`. Poza mapą (`1..MapX`, `1..MapY`) lub brak ręki → komenda ignorowana bez błędu | `M:187-190, 614` |
| Kierunek | `TKMDirection(dir+1)`; enum `dirNA, dirN, dirNE, dirE, dirSE, dirS, dirSW, dirW, dirNW` → `0=N,1=NE,2=E,3=SE,4=S,5=SW,6=W,7=NW`, `-1 = dirNA` (zachowaj poprzedni kierunek). Wartości poza -1..7: nie ustalono (brak walidacji w kodzie, unverified) | `P:8`; `M:620, 627` |
| Adresat | ostatnio zadeklarowana grupa (`fLastTroop` z `!SET_GROUP`); bez niej błąd `'ct_SendGroup without prior declaration of Troop'` | `M:597-606, 616, 630-631` |
| Zapis | w trybie gry: do listy `fGroupOrders` (grupa, rodzaj, cel, kierunek); w edytorze: `MapEdOrder` grupy (zapisywane z powrotem jako `x-1`, `y-1`, `dir-1`) | `M:619-628, 1174-1177` |
| Wykonanie | `PostLoadMission` → `HandleGroupOrders` → dla każdego wpisu **w kolejności pliku**: `Group.OrderWalk(Target, True, wtokMissionScript, Dir)` | `M:144-148, 161-166` |
| Moment | podczas ładowania misji (`TKMGame` → `parser.PostLoadMission`, po `MultiplayerRig`), **przed pierwszym tickiem symulacji**. Członkowie mają wtedy tylko oczekujący `fNextOrder`; ruszają od własnego pierwszego `UpdateState` (tick 1) | `game\KM_Game.pas:750-754`; `W:587-595, 1107-1108` |
| Parametry `OrderWalk` | `aClearOffenders = True` (lista napastników pusta przy starcie), `aForced = True` (domyślnie) | `U:1899-1900` |

### Różnica wobec rozkazu gracza

| | `SEND_GROUP` (skrypt misji) | Gracz (prawy klik / minimapa) |
|---|---|---|
| Droga | bezpośrednio `OrderWalk` przy ładowaniu | `CmdArmy(gicArmyWalk)` → kolejka komend → wykonanie w ticku komendy `srcGroup.OrderWalk(pt, True, wtokPlayerOrder, dir)` (`gip\KM_GameInputProcess.pas:1012`) |
| Bramki | żadnych (brak `CanWalkTo`, brak `CanTakePlayerOrders`; brak walki przy starcie) | UI sprawdza `CanTakePlayerOrders` i `CanWalkTo(cel,0)` (dowódca: `RouteCanBeMade`) (`gui\KM_InterfaceGamePlay.pas:759-760, 4099, 4117`; `U:728-731`); egzekutor sprawdza tylko istnienie/właściciela grupy i pokój (`GameInputProcess.pas:941-944, 987`) |
| Kierunek | z pliku (`dirNA` możliwy) | przeciągnięcie myszą wybiera kierunek (`fSelectedDirection`); minimapa zawsze `dirNA` (`InterfaceGamePlay.pas:762, 4119`) |
| Rodzaj rozkazu | `wtokMissionScript` | `wtokPlayerOrder`; różnica widoczna tylko dla AI (`IsIdleToAI`, `U:1218-1230`) |

- **Observable**: nieosiągalny cel w `SEND_GROUP` nie jest odrzucany: miejsca `Exact=False` idą na najbliższy wolny kafel (Q1).
- Komendy `SET_GROUP` / `SEND_GROUP` / `ATTACK_POSITION` mają nazwy w `mission\KM_MissionScript.pas:125-128`. Akcje skryptów Lua w trakcie gry (osobny mechanizm, nie `SEND_GROUP`) używają bramki `CanTakeOrdersByScript` (+ `CanWalkTo` dla ruchu) (`scripting\KM_ScriptingActions.pas:5178-5406`, nazw funkcji nie sprawdzano) - poza zakresem tego pytania.

## Q4 Wymuszona walka

Zachowanie „oddział, który wszedł w walkę, walczy do końca” **nie jest jedną regułą**, tylko złożeniem czterech miejsc. Ścieżki: `AF` = `units\actions\KM_UnitActionFight.pas`.

### Jak grupa wchodzi w walkę (**Observable** + wskazanie miejsca)

| Wyzwalacz | Zachowanie | Źródło |
|---|---|---|
| Wróg w zasięgu | Każdy członek co 6 ticków, o ile nie `InFight`, wykonuje `CheckForEnemy` → `FindEnemy` (wrogie jednostki w promieniu `GetFightMaxRange(True)`: melee **1 kafel** (1.42 podczas szarży `StormAttack`), łucznicy `RangeMax`; min. zasięg melee 0.5, łuczników `RangeMin`; walka już trwającą utrzymuje zasięg 1.42 - `W:413-445`; dokładna semantyka promienia w `UnitsHitTestWithinRad` - unverified; wymaga `CanInterruptAction`). Znaleziony wróg → `OnPickedFight` (grupa dopisuje go do `fOffenders`), a jeśli w zasięgu walki → `FightEnemy` (akcja `Fight`) | `W:1110-1112, 660-679, 682-718`; `U:840-849` |
| Członek zaatakowany | `FightEnemy` agresora woła na ofierze `CheckForEnemy` („let opponent know he is attacked ASAP”), więc ofiara od razu podejmuje walkę (o ile da się przerwać jej akcję) | `W:755-756` |
| Przerwanie marszu | Członek idący może wejść w walkę tylko gdy `WalkTo.CanBeInterrupted` (= `CanAbandonExternal and StepDone`: bez wymiany miejsc, w pełni na kaflu, między krokami) | `actions\KM_UnitActionWalkTo.pas:342-346, 1377-1379` |
| Pomoc towarzyszom (melee) | Co 5 ticków `CheckForFight`: każdy członek **nie w walce** (także idący na miejsce) dostaje `OrderWalk(offender.PositionNext)` do wybranego napastnika (poprzednio atakowanego, inaczej losowego `KaMRandom`) i `SetAttackingUnit` | `U:925-987` (losowanie 977) |
| Łucznicy | Każdy nie-walczący członek z napastnikiem w zasięgu dostaje `OrderFight`; brak walczących i napastnicy poza zasięgiem → `ClearOffenders` + `OrderRepeat` | `U:937-958` |

Rozkaz grupy `fOrder` **nie zmienia się** w wyniku wejścia w walkę (`Member_PickedFight` tylko dopisuje napastnika) - grupa nadal ma `goWalkTo`/inny rozkaz i wraca do niego po walce.

### Predykaty „w walce” (**Internal**)

- `Warrior.InFight(aCountCitizens=False)`: akcja jest `Fight`, przeciwnik jest wojownikiem (cywile nie liczą się domyślnie) i nie umiera (`W:472-477`).
- `Group.InFight` = **którykolwiek** członek `InFight` (U:1131-1140); `InFightAllMembers` = wszyscy (U:1145-1154).
- `CanTakePlayerOrders = (IsRanged or not InFight) and not fBlockPlayerOrders` (U:715-718). `CanTakeOrdersByScript = IsRanged or not InFight` (U:722-725). **To jest główna bramka**: grupa melee, w której choć jeden członek walczy z wojownikiem, **nie przyjmuje rozkazów gracza ani skryptu**; łucznicy zawsze przyjmują.

### Czy gracz może wycofać grupę rozkazem ruchu?

- **Observable**: **melee - nie, dopóki ktokolwiek z grupy walczy**: UI nie wysyła rozkazu (`InterfaceGamePlay.pas:759, 4099`; przyciski wyszarzone `GUIGameUnit.pas:308, 523`), skrypt też odrzuca (`ScriptingActions.pas:5178-5406`). Łucznicy: tak (ich walka jest przerywalna: `AF:390` `IsRanged and aForced`).
- **Internal**: egzekutor komendy NIE sprawdza `CanTakePlayerOrders` (`GameInputProcess.pas:1002-1012`; sprawdza tylko pokój/porażkę/kinematykę). Komenda wydana tuż przed wejściem w walkę (opóźnienie sieciowe) zostanie więc wykonana: `OrderWalk` pominie `ClearOffenders` (U:1910), ustawi `fNextOrder` członkom, ale członek w walce melee ma akcję `Locked` (konstruktor `AF:66`; `CanBeInterrupted = not Locked` dla melee, `AF:388-391`), więc `TakeNextOrder` nie przejmie rozkazu (W:914) do końca jego walki. Niewalczący członkowie dostaną rozkaz, ale co 5 ticków `CheckForFight` może ich znów przekierować do napastników (U:963-985). (Wniosek z czytania kodu, nie testowany - unverified.)

### Co dzieje się z członkami w walce

- Członek walczy dopóty, dopóki `ExecuteValidateOpponent` nie uzna przeciwnika za nieważnego (martwy, niewidoczny/w budynku, sojusznik, poza zasięgiem walki, brak `CanWalkDiagonally`; łucznik: przeciwnik pod mgłą). Wtedy **odblokowuje** akcję i szuka nowego wroga (`FindEnemy`); jest - kontynuuje walkę (reset animacji), brak - akcja się kończy (`AF:190-229`). Dlatego walka trwa „do końca”: do wyczerpania wrogów w zasięgu.
- Gdy walka się kończy, członek jest wolny; `CheckOrderDone` (pomijane przy `InFight`, U:2273-2285) znów działa, a `OffendersPrune` co 5 ticków usuwa napastników martwych/sojuszniczych oraz (melee vs melee) łuczników i melee-grupy, z którymi nikt nie walczy (U:852-921). Gdy lista napastników się opróżni, grupa robi `OrderRepeat` (U:913-915) = wznawia wcześniejszy rozkaz (np. marsz do `fOrderLoc`), niewymuszony.
- Śmierć członka w walce: `OrderRepeat(False)` tylko gdy `CanTakePlayerOrders and not InFight` (U:832-833).

### Miejsca na podmianę reguły (dla ewentualnego odstępstwa „wyjście z wymuszonej walki”)

| # | Miejsce | Co robi | Źródło |
|---|---|---|---|
| 1 | `CanTakePlayerOrders` / `CanTakeOrdersByScript` | jedyna bramka rozkazów gracza/skryptu (+ `ClearOffenders` tylko gdy bramka otwarta) | U:715-725, 1910 |
| 2 | blokada akcji walki członka (`Locked` / `CanBeInterrupted`) | trzyma pojedynczego żołnierza w walce mimo rozkazu | AF:66, 388-391; W:761-768 |
| 3 | `CheckForFight` + lista napastników + `OffendersPrune` | grupa „ciągnie” bezczynnych do walki i wznawia rozkaz po walce | U:852-987 |
| 4 | `CheckForEnemy` członka co 6 ticków | po wycofaniu członek natychmiast wszedłby znów w walkę, jeśli wróg w zasięgu | W:1110-1112 |
| 5 | Bramki UI (wyszarzanie przycisków, kursor) | tylko prezentacja | GUIGameUnit:308, 523 |

- Użycie `CanTakePlayerOrders` jako „w walce” przez AI/pole wektorowe (`navmesh\KM_NavMeshArmyVectorField.pas:1100`, `ai\newAI\KM_ArmyAttackNew.pas:292`): zmiana semantyki bramki dotknie AI.
- Nasz silnik: przy podmianie reguły trzeba rozdzielić „czy rozkaz przyjęty” od „czy żołnierz może przerwać walkę” i od „czy wróg w zasięgu wciąga z powrotem” (3 niezależne mechanizmy powyżej).

## Q5 Stałe

| Stała | Wartość | Znaczenie | Źródło |
|---|---|---|---|
| `fTicker mod 5` | 5 ticków | częstość `CheckForFight` grupy | `U:2270` |
| `fTicker mod 7` | 7 ticków | częstość `CheckOrderDone` | `U:2273` |
| `fTicker mod 6` | 6 ticków | częstość `CheckForEnemy` członka (gdy nie `InFight`) | `W:1110` |
| `ORDERWALK_PUSHBACK_PER_MEMBER_MAX_CNT` | 2.5 | mnożnik limitu cofnięć na członka | `U:674` |
| `COUNT_POWER_COEF` | 1.07 | wykładnik `Count^1.07` w limicie cofnięć | `U:675` |
| limit cofnięć | `Round(Count^1.07 * 2.5)`; 10→29, 20→62, 100→345 | po przekroczeniu rozkaz kończy się, gdy wszyscy bezczynni | `U:679, 1011` |
| `SetActionStay(50, uaWalk)` | 50 | pauza po obrocie członka na miejscu | `U:1021` |
| `SetActionStay(10, uaWalk)` | 10 | łucznik za blisko do strzału (atak, nie ruch) | `U:1065, 1433` |
| `HUNGARIAN_MAX` | 25 | maks. liczba agentów dla dokładnego algorytmu | `H:77, 449` |
| `SWAP_COUNT_DEFAULT` | 4 | maks. przebiegów zamian w `TSimpleSolver` | `H:10, 128` |
| mnożnik kosztu | `Round(Sqr(10*dist))` | koszt pary miejsce-członek (`huIndividual`) | `H:462` |
| `GetLengthDiag` | `max + 0.41*min` | metryka odległości kafli | `P:273-284` |
| `FEAT_HUNGARIAN_GROUP_ORDER` | True | włącza przydział Hungarian | `Defaults.pas:89` |
| `TEST_DEPTH` (`GetClosestTile`) | 255 | liczba indeksów spirali do sprawdzenia | `Terrain.pas:4173` |
| początkowy `UnitsPerRow` grupy z jednego wojownika | 1 | pojedynczy żołnierz po szkole/koszarach | `U:273` |
| dołączenie wyszkolonego | `UnitsPerRow = Ceil(Sqrt(Count))` o ile `not ManualFormation` | automatyczny „kwadrat” | `U:2470-2473` |
| `RMB_ADD_ROWS_CNT` | 5 | PPM na przycisku liczby w rzędzie | `InterfaceTypes.pas:49` |
| `HUNGER_CHECK_FREQ` | 10 | (poza tematem) częstość kontroli głodu | `U:253` |

## Q6 Stan rozkazu grupy (Internal)

### Grupa (`TKMUnitGroup`, U:17-44; zapis `Save` U:439-467, odczyt `Load` U:341-383)

| Pole | Typ / znaczenie | W zapisie? |
|---|---|---|
| `fOrder` | `goNone / goWalkTo / goAttackHouse / goAttackUnit / goStorm` (`UnitGroupTypes.pas:21-27`) | tak |
| `fOrderLoc` | punkt + kierunek końcowy (`TKMPointDir`); po `OrderNone` zostaje; dla ataku domu `(0,0,dirNA)`, dla ataku jednostki `(pozycja celu, dirNA)` | tak |
| `fOrderWalkKind` | `wtokNone, PlayerOrder, HaltOrder, FlagPoint, AISquad, AIGotoDefencePos, AIAttackCustomPos, MissionScript, Script` | tak |
| `fOrderTargetUnit/Group/House` | wskaźniki → UID | tak (UID) |
| `fMembers` | **uporządkowana** lista; indeks = numer miejsca w szyku, 0 = chorąży | tak (UID po kolei) |
| `fOffenders` | napastnicy (wrogie wojska) | tak (UID) |
| `fUnitsPerRow` | liczba w rzędzie | tak |
| `fManualFormation` | gracz sam ustawił szyk | tak |
| `fBlockPlayerOrders` | skrypt blokuje rozkazy gracza | tak |
| `fMembersPushbackCommandsCnt` | licznik korekt (cofnięć) bieżącego rozkazu | tak |
| `fTicker`, `fTargetFollowTicker` | liczniki faz (mod 5 / 7; podążanie za celem) | tak |
| `fGroupType`, `fTimeSinceHungryReminder`, `fDisableHungerMessage` | typ, komunikat głodu | tak |
| `fMapEdCount`, `fSelectedInUI`, `fDontPruneRanged/Groups`, `MapEdOrder` | edytor / UI / pomocnicze | nie (U:40-44; `MapEdOrder` zapisywane w pliku misji) |

### Członek (`TKMUnitWarrior`, W:25-70; `Save` W:204-221)

Zapisywane: UID grupy, `fNextOrder`, `fNextOrderForced`, `fOrder` (`woNone/Walk/WalkOut/AttackUnit/AttackHouse/Storm`), `fOrderLoc`, cele (dom, jednostka), `fAttackingUnit`, `fRequestedFood`, `fStormDelay`, `fUseExactTarget`, `FaceDir`, `fLastShootTime`.

### Wnioski dla projektu

- Kolejność członków jest stanem symulacji (decyduje o miejscach) - musi być w zapisie i deterministyczna.
- Wystarczy: rozkaz (rodzaj, punkt, kierunek), liczba w rzędzie, licznik korekt, flaga ręcznego szyku, lista napastników; per członek: oczekujący rozkaz + flaga dokładnego celu + kierunek twarzy. Stan nieobserwowalny (`fSelectedInUI`, listy pomocnicze) pominąć.
- Przydział miejsc to funkcja czysta (pozycje członków, miejsca) - można podmienić na dowolny deterministyczny minimalizator sumy kwadratów odległości, zachowując obserwowalny efekt „najmniej kroków per członek”.

## Otwarte pytania

- Remisy w `THungarianSolver` (H:195-436) - nie ustalono, nie czytano.
- Kolejność aktualizacji jednostek w ticku (czy rozkaz członka jest przejęty w tym samym ticku, co wydany) - nie ustalono, poza zakresem (pętla `UpdateState` jednostek).
- Zachowanie akcji chodu, gdy trasy nie ma / cel zajęty na stałe (`TKMUnitActionWalkTo`) - nie ustalono, zakres innych agentów.
- Dokładny promień `UnitsHitTestWithinRad` dla melee (1 kafel: tylko ortogonalnie?) - nie ustalono, szczegół walki.
- Wartość `dir` spoza -1..7 w `SEND_GROUP` - brak walidacji, skutek nie ustalony.
- Wniosek o wykonaniu komendy ruchu wydanej tuż przed walką (Q4) pochodzi z czytania kodu, niezweryfikowany.
- Znaczenie parametru czasu `SetActionStay(50, ...)` (ticki) przyjęto z nazwy parametru `aTimeToStay` - unverified.

## Uzupełnienia (sesja 12)

### L6 Członek w Stay(50) po obrocie a CheckOrderDone

**Tak, jest bezczynny.** `IsIdle = (fTask = nil) and (fAction is TKMUnitActionStay) and not Stay.Locked` (`units\KM_Units.pas:2428-2431`); obrót robi `SetActionStay(50, uaWalk)`, a to `Create(..., aLocked=False)` (`units\KM_Units.pas:1806-1814`, `units\KM_UnitGroup.pas:1017-1022`). Pętla `goWalkTo` liczy `orderExecuted := orderExecuted and IsIdle and (OrderDone or pushbackLimitReached)` (`KM_UnitGroup.pas:1012`), więc **rozkaz grupy kończy się, gdy ostatni członek dojdzie na miejsce**, bez czekania na koniec 50 ticków pauzy. **Observable**: moment zakończenia rozkazu = dojście ostatniego członka, nie +50 ticków. Po wygaśnięciu `Stay(50)` `TKMUnitWarrior.UpdateState` zakłada kolejne `SetActionStay(50, uaWalk)` (`units\KM_UnitWarrior.pas:1123-1126`), a kierunek już się zgadza, więc nie ma ponownego obrotu.

### L12 SEND_GROUP z dir poza -1..7

Brak walidacji. Parser robi `groupOrder.Dir := TKMDirection(P[2]+1)` (zwykłe rzutowanie liczby na typ wyliczeniowy) i `Group.OrderWalk(Target, True, wtokMissionScript, Dir)` (`mission\KM_MissionScript_Standard.pas:627, 166`). `TKMDirection = (dirNA, dirN, dirNE, dirE, dirSE, dirS, dirSW, dirW, dirNW)` (`common\KM_Points.pas:8`), więc `dir` -1..7 daje 0..8 (-1 = `dirNA` = bez obrotu), a `dir` >= 8 lub < -1 daje wartość spoza typu. Dalszy skutek (indeks `UNIT_STILL_FRAMES[Direction]`, porównania `Direction <> Dir`, `SetDirection` ma `Assert(aValue <> dirNA)`) zależy od kontroli zakresu w kompilacji i **nie został ustalony** (unverified). **Zalecenie dla importu [Observable decyzja]**: odrzucić lub zacisnąć `dir` poza -1..7 z komunikatem; wierne zachowanie oryginału nie jest zdefiniowane.

