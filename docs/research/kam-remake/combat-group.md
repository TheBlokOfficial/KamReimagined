# Walka na poziomie oddziału (KaM Remake)

Źródło: `D:\Projekty\kam_remake_ref\src` (checkout `c24539f`, tylko do odczytu). Wzorzec: wydanie **r16397**. Znaczniki: **Observable** = widoczne dla gracza, **Internal** = implementacja Remake'a (kontekst dla design review, nie specyfikacja). Rozkazy ruchu, `OrderWalk`, Hungarian, `CheckOrderDone` dla `goWalkTo`, bramka `CanTakePlayerOrders`, miejsca podmiany reguły „wymuszonej walki”: [unit-group-orders.md](unit-group-orders.md) (nie powtarzam). Kursory, klik PPM i dźwięk `spAttack`: [gui-selection-orders.md](gui-selection-orders.md) §Atak. Pojedynczy wojownik (wybór celu `UnitsHitTestWithinRad`, akcja `Fight`, obrażenia) i szybkość chodu: poza zakresem (`unit-walk.md`).

Ścieżki skrócone: `U` = `units\KM_UnitGroup.pas`, `W` = `units\KM_UnitWarrior.pas`, `S` = `units\actions\KM_UnitActionStormAttack.pas`, `T` = `units\tasks\KM_UnitTaskAttackHouse.pas`, `AF` = `units\actions\KM_UnitActionFight.pas`, `AW` = `units\actions\KM_UnitActionWalkTo.pas`, `UN` = `units\KM_Units.pas`, `GU` = `gui\pages_game\KM_GUIGameUnit.pas`, `GIP` = `game\gip\KM_GameInputProcess.pas`, `RU` = `res\KM_ResUnits.pas`, `H` = `hands\KM_Hand.pas`, `D` = `common\KM_Defaults.pas`.

## 0. Zmiany po r16397 a ten raport

Sekcja `KaM Remake Beta r_____` (`Changelog.txt:17-21`) ma 3 wpisy: spójność terenu po pędzlach ze skryptu, błąd oglądania powtórek bez AI, zwierzęta blokujące jednostki na ukosach. **Żaden nie dotyka rozkazów ataku, szturmu ani logiki walki grupy** → żadne ustalenie poniżej nie jest oznaczone jako zmienione po r16397; kod `c24539f` w tych procedurach = r16397 (wniosek z kompletności changeloga, nie z porównania kodu: nie ma kodu r16397 do porównania).

Wpisy samego r16397 (`Changelog.txt:24-47`) związane z tematem są **już w r16397**, więc opisane zachowanie je zawiera:

| Wpis r16397 | Gdzie widać w kodzie | Źródło |
|---|---|---|
| melee walczące z ranged i melee pomagają sobie przeciw pobliskim ranged | `OffendersPrune`: ranged napastnicy zostają, jeśli członek z nimi walczy (`fDontPruneRanged`) | U:852-921 |
| melee nie ściga mijających jednostek, gdy grupa w walce | `CheckForEnemyPassingBy` tylko dla AI (`IsComputer`), tylko `not InFight`, tylko bezczynny | W:1110-1117 |
| melee nie dołączało do walki przez drzewa między nimi a wrogiem | komentarz przy `CheckForFight` (idź na kafel napastnika) i `CanWalkDiagonally` w walidacji | U:979-981; AF:201 |

## 1. Atak na jednostkę (`OrderAttackUnit`, U:1344-1455)

### 1.1 Wspólne wejście i bramki

| Krok | Zachowanie | Źródło |
|---|---|---|
| Wywołanie gracza | Klik PPM na wroga → komenda `gicArmyAttackUnit` → `srcGroup.OrderAttackUnit(cel, True)`; egzekutor **nie** sprawdza `CanTakePlayerOrders` (tylko UI) - **Internal** | GIP:1008; unit-group-orders.md Q4 |
| Cel już umiera | `IsDeadOrDying` → rozkaz ignorowany bez śladu | U:1353 |
| Tylko wróg | `Alliances[owner celu] <> atEnemy` → ignorowany (też sojusznik, neutralny) | U:1356 |
| Napastnicy | `aClearOffenders and CanTakePlayerOrders` → `ClearOffenders` (lista napastników pusta) | U:1358-1359 |
| Rozgałęzienie | `IsRanged` (typ grupy `gtRanged`: łucznicy, kusznicy, rogue) → §1.3; reszta (melee, anti-horse, mounted) → §1.2 | U:1361, 1437 |

### 1.2 Grupa melee (**Observable**)

| Aspekt | Zachowanie | Źródło |
|---|---|---|
| Podejście | Rozkaz = marsz w szyku na **kafel, na którym cel stoi w momencie wydania** (`aUnit.PositionNext`): wywołanie `OrderWalk(.., wtokNone, dirNA)` - te same reguły co marsz: Hungarian, dowódca na punkcie celu (kafel wroga, `Exact` o ile przechodni), reszta na miejscach szyku wokół niego, każdy członek idzie własną trasą | U:1441; unit-group-orders.md Q1 |
| Kierunek szyku | Kierunek **poprzedni** `fOrderLoc.Dir` (a gdy `dirNA` - kierunek dowódcy), **nie** w stronę wroga | U:1913-1919 |
| Rozdział celów | **Brak przydziału „członek → wróg”.** Każdy członek dostaje tylko `SetAttackingUnit(cel)` (znacznik „idę do tego wroga”), a walczy z tym, kogo sam znajdzie (`CheckForEnemy`: co 6 ticków, przy każdym kroku marszu): pierwszy wróg w zasięgu 1 kafla, niekoniecznie klikniętego. Znacznik wpływa tylko na to, którego napastnika wybiera dołączający pomocnik (§4.5) | U:1444-1446; W:490-494, 1110; AW:1213-1218 |
| Skrypt | Rozkaz woła `OrderWalk`, więc wyzwala też zdarzenie skryptu `ProcGroupOrderMove`, potem `ProcGroupOrderAttackUnit` - **Internal**, widoczne tylko dla skryptów | U:1938, 1454 |
| Stan po wydaniu | `fOrder = goAttackUnit`, `fOrderLoc = (kafel celu z chwili wydania, dirNA)`, `fOrderTargetUnit = cel`, `fOrderTargetGroup =` grupa celu (jeśli cel jest wojownikiem w grupie; wojownik wychodzący z koszar nie ma grupy → brak) | U:1447-1450, 2154-2171 |
| Licznik cofnięć | `SetGroupOrder` zerowany (dwa razy: w `OrderWalk` i przy przywróceniu `goAttackUnit`) | U:631, 1927, 1448 |
| Kierunek po zakończeniu | `fOrderLoc.Dir = dirNA` → po zakończeniu rozkazu członkowie **nie są obracani** (zostają w kierunku, w którym skończyli) | U:1449, 1122 |

#### Śledzenie celu (`CheckOrderDone`, `goAttackUnit` melee, U:1076-1114)

Wykonywane co 7 ticków i **tylko gdy żaden członek nie jest w walce** z wojownikiem (U:2273-2285, §4.6).

| Co | Reguła | Źródło |
|---|---|---|
| Cel ucieka | Gdy `cel.PositionNext <> fOrderLoc.Loc`: `fTargetFollowTicker++`; ponowny `OrderAttackUnit(cel, False)` (cała grupa przelicza szyk wokół nowej pozycji celu) tylko gdy `fTargetFollowTicker mod Max(Round(GetLengthDiag(pozycja dowódcy, pozycja celu)) div 4, 1) = 0` | U:1086-1093 |
| Częstość | Przy odległości (po przekątnej `max+0.41*min`, `Round`) 0-7 kafli: co kontrolę (co 7 ticków); 8-11: co 2. kontrolę (14 ticków); 12-15: co 3. (21); 16-19: co 4. (28) itd. (nominalnie; licznik nie jest zerowany, liczy tylko kontrole z ruchem celu) | U:1091 |
| Przestawianie | Dla każdego **bezczynnego** członka: `OrderWalk(miejsce_i)` (bez limitu cofnięć; tylko do kafla, jeśli już stoi - nic) | U:1095-1100 |
| Cel zginął, grupa celu żyje | `OrderTargetUnit = nil` (martwy, umierający lub niewidoczny - np. wszedł do budynku: czyszczone co tick w `UpdateOrderTargets`), `OrderTargetGroup` żyje i nie jest sojusznikiem → nowy cel = **członek grupy celu najbliższy dowódcy** (kwadrat odległości, bez umierających), `OrderAttackUnit(U, False)`; **Observable**: oddział dobija całą grupę wroga, jednego po drugim | U:1103-1110; 2184-2199 |
| Koniec rozkazu | Cel `nil`/sojusznik **i** grupa celu `nil` (martwa = 0 członków) /sojusznik → `OrderNone` (`fOrder = goNone`, cele wyczyszczone, `fOrderLoc` zostaje). Gdy grupa celu żyje, ale `GetNearestMember` zwróci `nil` → też koniec | U:1078-1081, 1112, 1119-1125 |
| Cel bez grupy | Cel niebędący wojownikiem (cywil) albo wojownik bez grupy → `OrderTargetGroup = nil` → po śmierci/zniknięciu celu rozkaz kończy się od razu | U:2163-2169 |
| Cel zniknął w budynku | Jak śmierć (`not Visible` → wskaźnik czyszczony, U:2191); grupa nie krąży wokół budynku, szuka kolejnego członka grupy celu albo kończy | U:2186-2192 |
| Cel zmienił właściciela na sojusznika (skrypt) | `IsAllyTo` → traktowany jak brak celu | U:1080-1081 |
| Cel osiągnięty, walka trwa | Przy `InFight` kontrola jest pomijana; rozkaz trwa do końca walki. Po walce bezczynni członkowie wracają na miejsca szyku wokół ostatniej pozycji celu (U:1095-1100) | U:2281 |

- **Observable**: oddział nie „namierza” konkretnego żołnierza; idzie na punkt, gdzie stał wróg, i podąża za nim z opóźnieniem (do 7-28+ ticków), po jego zniknięciu atakuje najbliższego z jego oddziału. Gdy do wroga nie ma trasy, decyduje akcja chodu członka (poza zakresem, `unit-walk.md`); rozkaz grupy trwa, aż cel zginie/zniknie lub gracz wyda nowy.
- `Halt` w trakcie ataku: `OrderWalk` na następny kafel dowódcy (U:1508), opis w unit-group-orders.md Q2.

### 1.3 Grupa ranged (**Observable**, U:1361-1436)

| Aspekt | Zachowanie | Źródło |
|---|---|---|
| Cel stanowiska | Jeśli odległość dowódca-cel `KMLength(Position, cel.Position) > GetFightMaxRange` (`RangeMax`): trasa `Route_Make(dowódca, cel.PositionNext, [tpWalk], dystans = RangeMax)`; **ostatni węzeł trasy** = `fOrderLoc.Loc` (stanowisko dowódcy), `Dir` = w stronę celu. Inaczej stanowisko = obecny kafel dowódcy | U:1368-1393 |
| Brak trasy | Cel nieosiągalny → `OrderTargetUnit := nil`, `SetGroupOrder(goNone)`, wyjście **bez żadnego sygnału** (rozkaz cicho porzucony; ale `ClearOffenders` już się wykonało) | U:1380-1383 |
| Szyk | `HungarianReorderMembers`, potem dla każdego członka `GetMemberLocExact` wokół stanowiska | U:1376, 1395-1402 |
| Członek poza miejscem i poza zasięgiem (`> RangeMax` lub `< RangeMin` od celu, liczone od `PositionNext`) | `OrderWalk(miejsce_i)`, `FaceDir := fOrderLoc.Dir` | U:1403-1410 |
| Członek w zasięgu, nie bezczynny | stub `OrderWalk(PositionNext, exact)` żeby porzucić bieżącą czynność - **tylko** gdy `FaceDir <> fOrderLoc.Dir` albo nie walczy (żeby nie restartować animacji łuku przy ponownym kliknięciu) | U:1412-1423 |
| Członek w zasięgu, bezczynny | obraca się ku celowi (`Direction = FaceDir = kierunek do celu.PositionNext`) i woła `CheckForEnemy`; gdy nic nie znajdzie (np. za blisko do strzału) `SetActionStay(10, uaWalk)` | U:1425-1434 |
| Wybór celu strzału | Komentarz: „giving archers exact targets is too abusable in MP. Choose random target in that direction.” Łucznik **nie jest zmuszany** do strzału w kliknięty cel, tylko do obrotu ku niemu; cel wybiera `FindEnemy` (losowy wróg w kierunku, `FEAT_ARCHER_RANDOM_TARGETS = True`, D:88). **Observable** | U:1428; W:705-713 |
| Stan po wydaniu | `goAttackUnit`, `OrderTargetUnit = cel`, **bez** `OrderTargetGroup` (`not IsRanged` w settera) | U:1364-1365, 2163 |

`CheckOrderDone`, `goAttackUnit` ranged (U:1041-1074; co 7 ticków, **pomijane tylko gdy WSZYSCY członkowie walczą**, U:2276-2279):

| Co | Reguła | Źródło |
|---|---|---|
| Koniec | Cel `nil` (martwy/niewidoczny) lub sojusznik → `OrderNone`. Łucznicy zabijają tylko ten cel; potem strzelają do czego chcą sami | U:1043-1045 |
| Cel odszedł | `KMLength(fOrderLoc.Loc, cel.Position) > RangeMax dowódcy` → ponowny `OrderAttackUnit(cel, False)` (cała procedura §1.3 od nowa, nowe stanowisko) co kontrolę | U:1047-1050 |
| Cel w zasięgu stanowiska | Każdy **bezczynny** członek: jest na miejscu lub w zasięgu od celu → obrót ku celowi + `CheckForEnemy` / `Stay(10)`; inaczej `OrderWalk(miejsce_i)` + `FaceDir` | U:1053-1073 |

## 2. Atak na dom (`OrderAttackHouse`, U:1320-1341; zadanie `T`)

### 2.1 Rozkaz grupy

| Aspekt | Zachowanie | Źródło |
|---|---|---|
| Wywołanie | PPM na wrogi dom (gdy nie ma wrogiej jednostki pod kursorem) → `gicArmyAttackHouse` → `OrderAttackHouse(dom, True)` | GIP:1009; gui-selection-orders.md |
| Bramki | Tylko `Alliances[właściciel domu] = atEnemy`; inaczej ignorowany bez śladu. Brak sprawdzenia `IsDestroyed` w tej procedurze | U:1327 |
| Stan | `goAttackHouse`, `fOrderLoc = (0, 0, dirNA)`, `fOrderTargetHouse = dom`; **brak Hungarian i brak szyku** - wszyscy dostają od razu `OrderAttackHouse` | U:1332-1337 |
| Skrypt | `ProcGroupOrderAttackHouse` | U:1340 |
| Przejęcie przez członka | `TakeNextOrder` `woAttackHouse`: jeśli już wykonuje to samo zadanie na tym samym domu - nic; inaczej porzuca marsz (`AbandonWalk`, chyba że wymiana miejsc lub wypchnięcie) i gdy `CanInterruptAction` tworzy `TKMTaskAttackHouse`; `fOrderLoc := Position` | W:940-962 |

### 2.2 Zadanie atakującego (per członek; **Observable**, T:81-204)

| Rola | Zachowanie | Źródło |
|---|---|---|
| Melee: podejście | Idzie do domu na odległość 1 (`SetActionWalkToHouse(dom, 1)`) - **każdy sam, na najbliższą komórkę domu, bez rezerwacji miejsc i bez udziału grupy** | T:107-108 |
| Melee: cios | Co cykl: faza 1 (stój 0) → faza 2 (stój 6 ticków, „zamach”) → faza 4: `AddDamage(2, jednostka)` i pauza 6 ticków → powrót do fazy 1. **Każdy żołnierz melee zadaje 2 obrażenia na cios**, cykl ≈ 12 ticków (+ faza 1 o czasie 0-1 ticku: `unverified`, zależy od `SetActionLockedStay(0)`). Wszyscy typy melee jednakowo | T:150-199 |
| Melee: dźwięk | Losowy z 13 dźwięków `sfxMelee37..57` (`Random`, nie `KaMRandom` - niedeterministyczny z założenia), grany tylko gdy kafel żołnierza w pełni odkryty (`CheckTileRevelation >= 255`) dla gracza lokalnego | T:36-41, 194-196 |
| Ranged | Staje w przedziale `[RangeMin, RangeMax]` od domu (krok wstecz gdy za blisko, krok naprzód gdy za daleko), celuje (`AimingDelay`), strzela pociskiem `gProjectiles.AimTargetHouse` i przeładowuje; cykl `phase := 0` po strzale. Jeśli po marszu wciąż poza zakresem → zadanie kończy się (`trTaskDone`), członek stoi bezczynnie | T:98-106, 110-119, 174-185 |
| Koniec zadania | `fHouse.IsDestroyed` → `trTaskDone` | T:75-93 |
| Wróg wojownik w trakcie | `FindEnemy`: dla członka w `Stay` z zadaniem ataku domu wynik inny niż wojownik jest odrzucany → **żołnierze bijący dom reagują tylko na wojowników**, nie na cywilów. `FightEnemy`: wojownik → zadanie **zniszczone** (wznowi je dopiero ponowne `OrderAttackHouse`, §2.3); cywil → `Phase := 0` (wznowi samo) | W:716-717, 744-750 |

### 2.3 Przebieg i zakończenie na poziomie grupy

| Co | Reguła | Źródło |
|---|---|---|
| `CheckOrderDone` | `orderExecuted := (dom = nil) or IsAllyTo(dom)`. **Brak** ponawiania rozkazów członkom: „It is TaskAttackHouse responsibility”. Dom `IsDestroyed` → wskaźnik czyszczony co tick (`UpdateOrderTargets`) → najbliższa kontrola (≤ 7 ticków) → `OrderNone` | U:1036-1039, 2194-2195 |
| Po zniszczeniu | Członkowie kończą zadanie; grupa `goNone`, `fOrderLoc` zostaje `(0,0,dirNA)`; kolejny `OrderRepeat`/Halt w `goNone` przy zerowym `fOrderLoc.Loc` → `OrderWalk(PositionNext dowódcy)` (nie wraca w poprzednie miejsce). Rozkaz skończony **nie formuje szyku** - żołnierze stoją tam, gdzie bili dom | U:1502-1505, 1119-1125 |
| Walka w trakcie | Gdy któryś członek zostanie wciągnięty w walkę i tam padnie napastnik → `OffendersPrune` usuwa ostatniego napastnika → `OrderRepeat` → `OrderAttackHouse(dom, False)` = **automatyczne wznowienie ataku domu** po walce (nowe zadania dla wszystkich) | U:913-915, 1611-1612 |
| Pomoc w walce | Wszyscy nie-walczący melee (w tym uderzający dom) są co 5 ticków odsyłani na napastnika (`CanInterruptAction` w `Stay` z zadaniem ataku domu zwraca `True`), potem wznawiani jak wyżej | U:963-985; W:763-768 |
| Dom zmienił właściciela na sojusznika (skrypt) | koniec rozkazu | U:1038 |
| `Halt` | `OrderWalk(PositionNext dowódcy)` - grupa przerywa atak i formuje się wokół dowódcy | U:1507 |

- **Observable**: atak domu nie ma fazy „podejście w szyku”; żołnierze rozpraszają się wokół domu wg najkrótszych tras. Liczba jednocześnie bijących zależy od wolnych komórek przy domu (nie ustalono: `SetActionWalkToHouse`, poza zakresem).
- Obrażenia domu (`AddDamage`, wytrzymałość, komunikaty „dom atakowany”, zdarzenie skryptu): `KM_Houses` - poza zakresem tego raportu (w kodzie grupy i zadania brak komunikatu dla gracza).

## 3. Szturm (`OrderStorm`, U:1880-1896; akcja `S`)

### 3.1 Warunki wydania

| Warunek | Reguła | Źródło |
|---|---|---|
| Typ grupy | UI: przycisk `Button_Army_Storm.Enabled = acceptOrders and (GroupType = gtMelee)`. `gtMelee` to: Militia, AxeFighter, SwordFighter, Barbarian, utWarrior (TPR). **Piki/lance (`gtAntiHorse`), rebelianci, konni (`gtMounted`) i łucznicy (`gtRanged`) nie mają szturmu.** Skrypt `GroupOrderStorm` też wymaga `gtMelee` i `CanTakeOrdersByScript`. **Observable** | GU:532; D:685-696; ScriptingActions.pas:5358 |
| Walka | `OrderStorm` wychodzi, gdy `not CanTakePlayerOrders` = melee z choć jednym członkiem w walce z wojownikiem (lub blokada skryptu). Komentarz: nie pozwala wydać drugiego szturmu w czasie trwającego (lag sieciowy) | U:1884-1885 |
| Skąd | Przycisk panelu (LPM, gracz też skrót klawiszowy), `gicArmyStorm` w kolejce komend, skrypt | GU:476-480, 591-593; GIP:1006 |
| Cel | **Brak celu**: szturm to bieg do przodu w bieżącym kierunku twarzy każdego członka; nie wymaga wroga ani klikania | S:7, 171 |

### 3.2 Przebieg (**Observable**)

| Aspekt | Zachowanie | Źródło |
|---|---|---|
| Stan grupy | `goStorm`, `fOrderLoc = (0,0,dirNA)`, cele wyczyszczone, `ClearOffenders` (gdy bramka otwarta) | U:1885-1891 |
| Opóźnienie rzędów | Członek `I` startuje z opóźnieniem `(I div fUnitsPerRow) * 5` ticków (pierwszy rząd 0). Przy 10 w rzędzie: rząd 2 rusza po 5 ticków, rząd 3 po 10 itd. W czasie opóźnienia stoi w pozie spoczynkowej | U:1895; S:48, 127-132 |
| Wytrzymałość | Każdy członek **osobno** losuje `fStamina = 12 + KaMRandom(2)` = **12 lub 13 kafli** (w oryginalnym KaM TPR 8-13; Remake zawęził) | S:41-49 |
| Prędkość | `STORM_SPEEDUP = 1.5`: `StepsPerTileStorm = Round(1/(v*1.5))`, po przekątnej `Round(1.41/(v*1.5))`, gdzie `v` = prędkość chodu jednostki z `unit.dat` (`Speed/240`). Biegnie się po kaflach `0..stamina-2` z prędkością szturmu, **ostatni kafel chodem** (jednostka „się męczy”). Pierwszy krok jest już biegiem (w oryginale chodem) | RU:212, 600-606; S:134-147, 190-193 |
| Przykład `v = 0,1` kafla/tick | chód 10 ticków/kafel (po ukosie 14), bieg 7 (po ukosie 9); szturm 12 kafli = 11·7 + 10 = **87 ticków** (≈ 8,7 s), 13 kafli = **94 ticki**; wartości przybliżone (tolerancja dojścia `speed/2` na kafel), `v` konkretnych jednostek `unverified` (dane binarne) | wyliczenie z RU:600-606, S |
| Kierunek | Bieg po linii prostej w kierunku `fUnit.Direction` z chwili startu; nie skręca | S:171 |
| Reakcja na wroga | Na każdym kaflu (po wejściu na niego): `CheckForEnemy` z zasięgiem melee **1,42** zamiast 1 (żeby nie mijać wroga po ukosie). Znaleziony → akcja zamieniana na `Fight`; reszta biegu przepada. Szturm **nie reaguje na wroga między kaflami** | S:159-168; W:413-426 |
| Koniec biegu | (a) wytrzymałość wyczerpana (`fTileSteps >= fStamina`), (b) następny kafel zajęty: **jakakolwiek** jednostka, nieprzechodni teren, zajęty wierzchołek po ukosie, brak `CanWalkDiagonally` (`CanStepTo`), (c) wejście w walkę. Po (a)/(b) akcja `arActDone` → członek bezczynny | S:173-175; UN:2144-2151 |
| Nieprzerywalność | `CanBeInterrupted = not Locked`; `Locked` jest `True` przez cały bieg poza chwilą `CheckForEnemy`. **Rozkaz ruchu/Halt/atak nie przerywa biegu** - członek zapisuje je w `fNextOrder` i wykona po zakończeniu akcji (wniosek z kodu: `TakeNextOrder` woła `CanInterruptAction`, `unverified` w praktyce) | S:168, 219; W:914, 971 |
| Podział grupy | `OrderSplit`/`OrderSplitSingle` odrzucane, gdy akcja dowódcy to szturm („makes it too easy to withdraw”) | U:1636-1637, 1737 |
| Drugi szturm | Członek w trakcie szturmu ignoruje nowe `OrderStorm` (grupa ustawia jednak `goStorm` i czyści napastników) | W:312 |

### 3.3 Zakończenie na poziomie grupy

| Co | Reguła | Źródło |
|---|---|---|
| `CheckOrderDone` | `goStorm: orderExecuted := False` - **grupa nigdy sama nie kończy rozkazu szturmu**: zostaje w `goStorm` do następnego rozkazu. Skutek: po biegu żołnierze stoją tam, gdzie skończyli, bez szyku i bez wznawiania poprzedniego rozkazu; `OrderRepeat` w `goStorm` nic nie robi | U:1116, 1615 |
| Walka po szturmie | Wejście w walkę → napastnicy → pomoc pozostałych (§4.5); po walce `OffendersPrune` → `OrderRepeat` w `goStorm` - **bez efektu** (żołnierze nie wracają) | U:913-915, 1615 |
| `OrderDone` członka | `woStorm: Result := IsIdle` (używane tylko do pojedynczych odczytów, grupa go dla szturmu nie sprawdza) | W:620 |
| Dźwięk | `spStormAttack` (okrzyk typu wojownika `group.UnitType`) odtwarzany **lokalnie przy kliknięciu przycisku**, nie z kodu grupy ani symulacji; skrypt nie gra | GU:478-479 |

## 4. Stan „grupa w walce”

### 4.1 Definicje i bramki (**Internal** poza skutkami)

| Predykat | Definicja | Źródło |
|---|---|---|
| `Member.InFight` | akcja = `Fight`, przeciwnik jest wojownikiem (cywile nie liczą się) i nie umiera | W:472-477 |
| `Group.InFight` | **którykolwiek** członek `InFight` | U:1131-1142 |
| `InFightAllMembers` | wszyscy członkowie | U:1145-1154 |
| `CanTakePlayerOrders` | `(IsRanged or not InFight) and not fBlockPlayerOrders` | U:715-718 |
| `IsIdleToAI` | m.in. `not InFight(True)` (liczy też bitwy z cywilami) i `fOffenders.Count = 0` | U:1218-1230 |

### 4.2 Wejście w walkę (**Observable**; szczegóły wyzwalaczy w unit-group-orders.md Q4)

| Skąd | Zachowanie | Źródło |
|---|---|---|
| Własny wykrywacz członka | co 6 ticków (tylko `not InFight`) oraz **przy wejściu na każdy kafel** (marsz, szturm): `CheckForEnemy` → wróg w zasięgu → `OnPickedFight` (dopisanie napastnika do grupy) → `FightEnemy` | W:1110; AW:1213-1218; S:162 |
| Poinformowanie ofiary | `FightEnemy` agresora woła `CheckForEnemy` ofiary natychmiast | W:755-756 |
| Zmiana przeciwnika w walce | `ExecuteValidateOpponent` szuka nowego wroga (`FindEnemy`) i wywołuje `OnPickedFight` | AF:190-229 |
| Napastnik nie-wojownik | `Member_PickedFight` dopisuje do listy **tylko wojowników** (cywil → walka bez wpisu do napastników) | U:846-848 |
| Duplikaty | brak dubletów (`Contains`) | U:846-848 |

### 4.3 Wyjście z walki

| Co | Reguła | Źródło |
|---|---|---|
| Członek | Walka kończy się, gdy nie ma przeciwnika w zasięgu (`ExecuteValidateOpponent` → `arActDone`) | AF:224-228 |
| Grupa: czyszczenie napastników | `OffendersPrune` (co 5 ticków, §4.4) usuwa z listy martwych, sojuszników i (melee) tych, z którymi nikt nie walczy | U:852-921 |
| Grupa: powrót do rozkazu | Gdy usunięto ostatniego napastnika → `OrderRepeat` (domyślnie `aForced = True`; wyjątek: po śmierci członka i po `OrderLinkTo` wołane z `False`) - ponawia **bieżący rozkaz grupy** (`goWalkTo` → ponowny marsz na `fOrderLoc` z Hungarian; `goAttackUnit/House` → ponowny atak, jeśli cel żyje; `goNone` → `OrderHalt` na `fOrderLoc`; `goStorm` nic) | U:913-915, 1606-1617 |
| Rozkaz `fOrder` | Nigdy nie zmieniany przez samo wejście w walkę | unit-group-orders.md Q4 |
| Wznowienie kontroli | `CheckOrderDone` wraca, gdy melee: brak członka `InFight`; ranged: nie wszyscy w walce | U:2276-2285 |
| Wypadnięcie z listy łuczników | Brak walczących i napastnicy poza zasięgiem → `ClearOffenders` + `OrderRepeat` (łucznicy zapominają o tych, do których nie dojdą) | U:954-958 |

### 4.4 `OffendersPrune` (co 5 ticków, U:852-921)

| Reguła | Szczegół | Źródło |
|---|---|---|
| Zawsze zapominani | napastnik umiera (`IsDeadOrDying`) albo stał się sojusznikiem (skrypt) | U:879-882 |
| Tryb „zapomnij drobnych” | tylko grupa **melee**, gdy **choć jeden napastnik jest melee** | U:891-899 |
| W tym trybie | ranged napastnicy zapomniani, chyba że któryś członek **teraz** z nim walczy; melee napastnicy zapomniani, chyba że członek **teraz** walczy z kimś z jego grupy | U:874-889, 853-872 |
| Skutek (wniosek z kodu) | Gdy w chwili kontroli **żaden** członek nie jest w walce (np. właśnie zabito ostatniego przeciwnika), a któryś napastnik jest melee, **wszyscy** napastnicy są zapomniani (zbiory ochronne puste) → `OrderRepeat`. **Observable**: pomocnicy idący do drugiego wroga zawracają na miejsca, jeśli nikt jeszcze z nim nie walczy | U:901-916 |
| Łucznicy | tylko pierwsze dwie reguły | U:879-882, 885 |

### 4.5 Jak członkowie pomagają sobie (`CheckForFight`, co 5 ticków, U:925-987)

| Typ | Zachowanie | Źródło |
|---|---|---|
| Wspólne | najpierw `OffendersPrune`; pusta lista napastników → wyjście | U:932-935 |
| Melee | Każdy **nie-walczący** członek (także idący na miejsce, także bijący dom): wybiera napastnika, któremu już „przypisany” (`IsAttackingUnit`: ma rozkaz walki z nim albo `fAttackingUnit` = on); inaczej **losowego** (`KaMRandom(liczba napastników)`, zużywa RNG per członek per kontrolę); `OrderWalk(napastnik.PositionNext, nieexact)` i `SetAttackingUnit`. „Fight will ensue” - walka zaczyna się sama, gdy dojdzie na 1 kafel. Chodzenie na kafel (nie pościg) obsługuje też drzewa między nimi | U:962-985 |
| Ranged | Każdy nie-walczący członek, któremu napastnik jest w zasięgu `WithinFightRange` → `OrderFight(napastnik)`; **łucznicy nie idą do wroga** | U:937-950 |
| Kolejność | Ponawiane co 5 ticków dla tych samych członków (stabilność celu zapewnia `IsAttackingUnit`) | U:969-974 |

### 4.6 Częstotliwości (ticki symulacji, 10 Hz)

| Mechanizm | Okres | Warunek | Źródło |
|---|---|---|---|
| `UpdateOrderTargets` (czyszczenie martwego/niewidocznego celu/domu/grupy) | 1 | zawsze | U:2265 |
| `CheckForFight` (+ `OffendersPrune`) | 5 | `fTicker mod 5 = 0`, grupa żywa | U:2270-2271 |
| `CheckOrderDone` | 7 | `fTicker mod 7 = 0` i melee: `not InFight`; ranged: `not InFightAllMembers` | U:2273-2285 |
| `CheckForEnemy` członka | 6 | `fTicker mod 6 = 0` i `not InFight`; dodatkowo na każdym kaflu marszu/szturmu | W:1110 |
| Kolejność w ticku | `fUnitGroups.UpdateState` **przed** aktualizacją jednostek ręki | H:2107-2110 |
| Nowa grupa | `fTicker` nie jest nigdzie jawnie ustawiany (pola obiektu Delphi startują od 0) i rośnie przed użyciem → pierwszy `CheckForFight` w 5. ticku życia grupy, pierwszy `CheckOrderDone` w 7. (faza zależy od momentu utworzenia, nie od globalnego ticku) | U:2262 |

## 5. Reakcja grupy na atak

Zachowanie, gdy grupę zaatakowano w czasie bezczynności lub marszu (bez rozkazu ataku):

| Etap | Zachowanie | Źródło |
|---|---|---|
| 1. Pierwszy kontakt | Wróg wchodzi w zasięg 1 kafla członka (melee) lub `RangeMax` (łucznik) → `CheckForEnemy` członka (co 6 ticków lub gdy wróg sam wywoła `FightEnemy` na ofierze). Członek idący zaczyna walkę tylko między krokami (`WalkTo.CanBeInterrupted`, bez wymiany miejsc) | W:755-756, 1110; AW:342-346, 1377-1379 |
| 2. Kontratak ofiary | Natychmiast: `OnPickedFight` (napastnik trafia na listę grupy) + `FightEnemy` (gdy w zasięgu bicia) | W:672-676 |
| 3. Pomoc grupy | W ciągu ≤ 5 ticków kolejny `CheckForFight`: wszyscy pozostali melee (nie-walczący) idą na kafel napastnika i walczą (§4.5) | U:925-985 |
| 4. Rozkaz grupy | `fOrder` bez zmian (np. `goWalkTo` → marsz **wstrzymany**: `CheckOrderDone` pomijane, ale członkowie nie wiodący walki dalej idą na swoje miejsca, dopóki `CheckForFight` ich nie przekieruje) | U:2281 |
| 5. Koniec | §4.3: po usunięciu ostatniego napastnika `OrderRepeat` → marsz wznowiony na `fOrderLoc` (Hungarian od bieżących pozycji) | U:913-915 |
| Gracz w trakcie | Melee w walce nie przyjmuje rozkazów gracza i skryptu (UI szare przyciski; PPM po puszczeniu cicho nic); łucznicy przyjmują i mogą się wycofać | unit-group-orders.md Q4 |
| Łucznicy | Reagują `OrderFight` na napastników w zasięgu; reszta stoi; po walce `OrderRepeat` | U:937-958 |
| Brak komunikatu | Kod grupy i członka nie wyświetla żadnego komunikatu „jednostki atakowane” ani nie gra dźwięku alarmu (Grep po `src\units`: jedyny `ShowMessage` w `KM_UnitGroup.pas`, `KM_UnitWarrior.pas` i `KM_UnitActionFight.pas` to głód grupy, §7) | U:2000 |

## 6. Śmierć członka (`Member_Died`, U:792-834; wołane z `TKMUnitWarrior.Kill`, W:270-286)

| Krok | Zachowanie | Źródło |
|---|---|---|
| Moment | W chwili `Kill` (początek umierania, nie koniec animacji): członek natychmiast znika z grupy (liczba członków maleje od razu) | W:278-285; U:809 |
| Wyjątek | `HitPointsInvulnerable` → nic (np. tryb testowy) | U:800-801 |
| Zaznaczony | Jeśli był zaznaczony w UI → zaznaczenie przechodzi na **najbliższego** żywego członka | U:806-807, 779-788 |
| Zmiana dowódcy | Gdy umarł indeks 0 (chorąży): po usunięciu **najbliższy żywy członek** (kwadrat odległości od miejsca śmierci, bez umierających) jest wymieniany (`Exchange`) z indeksem 0 → zostaje nowym chorążym (flaga). Pozostałe miejsca nie są przesuwane | U:811-817, 552-569 |
| Szyk | `SetUnitsPerRow(fUnitsPerRow)` (przycięcie do `1..Count`) i **Hungarian dla ocalałych** (chorąży stały) | U:821-825 |
| Ostatni członek | `Count = 0` → `IsDead`, zdarzenie `OnGroupDied` → ręka usuwa grupę z encji (`EntityDestroyed`); brak komunikatu | U:827-829; H:2093-2096 |
| Powrót do formacji | `OrderRepeat(False)` (niewymuszony) **tylko jeśli** `CanTakePlayerOrders and not InFight`. Zginął członek w trakcie walki melee → szyk „zasklepi się” dopiero po walce (przez `OrderRepeat` z §4.3) | U:831-833 |
| Cel ataku | Jeśli zginął cel (§1.2) - patrz śledzenie. Zginięcie członka z ataku domu nie zmienia reszty; `OrderRepeat` w `goAttackHouse` ponawia atak dla wszystkich | U:1611-1612 |
| Ręka | `Stats.UnitLost`, `Stats.UnitKilled(zabójca)`, `AI.General.WarriorDied`, zdarzenie skryptu `ProcUnitDied` | H:2074-2090 |
| Dźwięk | `spDeath` głos wojownika z zadania śmierci (`TaskDie`), nie z grupy | tasks\KM_UnitTaskDie.pas:92 |

## 7. Zdarzenia widoczne dla gracza z kodu grupy

| Zdarzenie | Komunikat/dźwięk | Źródło |
|---|---|---|
| Głód członka | Komunikat `TX_MSG_TROOP_HUNGRY` (typ `mkGroup`, pozycja grupy), sprawdzany co `HUNGER_CHECK_FREQ = 10` ticków; kolejny nie wcześniej niż `TIME_BETWEEN_MESSAGES = 4*600` = 2400 ticków (4 min); wyłączalny `fDisableHungerMessage` (skrypt) | U:1975-2006; D:390 |
| Wydanie ataku / szturmu przez gracza | Głos typu wojownika: `spAttack` (klik PPM na wroga/dom), `spStormAttack` (przycisk szturmu), **lokalnie**, bez rozgłaszania do sieci | gui-selection-orders.md; GU:478-479 |
| Walka | Okrzyk `spBattleCry` odtwarza akcja `Fight` (`AF:175`), nie grupa - poza zakresem | AF:175 |
| Atak domu | Dźwięki ciosów i strzałów w zadaniu `T`; komunikat o atakowanym domu - nie ma w kodzie grupy/zadania | T:171, 194-196 |
| Utrata grupy / porażka rozkazu | Brak komunikatu (ostrzeżenie nie jest wysyłane); nieosiągalny cel łuczników - cicho | U:1380-1383 |

## 8. Tabela liczb do testów

| Liczba | Wartość | Opis | Źródło |
|---|---|---|---|
| Okres `CheckForFight` | 5 ticków | pomoc członków, `OffendersPrune` | U:2270 |
| Okres `CheckOrderDone` | 7 ticków | śledzenie celu, koniec rozkazu | U:2273 |
| Okres `CheckForEnemy` członka | 6 ticków | tylko `not InFight` | W:1110 |
| Dzielnik śledzenia celu | `Max(Round(GetLengthDiag) div 4, 1)` | kontroli na przestawienie; odległość 0-7 → 1, 8-11 → 2, 12-15 → 3 | U:1091 |
| Kolejność w ticku | grupy, potem jednostki | `fUnitGroups.UpdateState` przed jednostkami | H:2107-2110 |
| Wytrzymałość szturmu | 12 lub 13 kafli, `KaMRandom(2)` per członek przy tworzeniu akcji | MIN 12, MAX 13 | S:43-49 |
| Opóźnienie rzędu szturmu | 5 ticków × (`indeks div UnitsPerRow`) | pierwszy rząd 0 | S:48; U:1895 |
| Mnożnik prędkości szturmu | 1,5 | `StepsPerTileStorm = Round(1/(v*1.5))` | RU:212, 604 |
| Kroki/kafel storm `v=0,1` | 7 prosto, 9 po ukosie (chód 10 / 14) | przykład | RU:602-605 |
| Czas szturmu `v=0,1` | ≈ 87 (12 kafli) / ≈ 94 (13 kafli) ticków | 11-12 kafli biegiem + ostatni chodem | wyliczenie |
| Zasięg wykrycia melee | 1 kafel (1,42 w szturmie), min 0,5 | `GetFightMaxRange(True)`; walka trwająca 1,42 | W:413-439 |
| Pauza łucznika za blisko | `SetActionStay(10, uaWalk)` | po obrocie ku celowi | U:1065, 1433 |
| Obrażenia melee w dom | 2 na cios | wszystkie typy melee | T:191-192 |
| Cykl ciosu w dom | faza 2: 6 ticków; faza 4: 6 ticków pauzy; faza 1: 0 | ≈ 12 ticków/cios (unverified ±1) | T:150, 167, 189 |
| Maks. liczba dźwięków ciosu domu | 13 | `sfxMelee37..57` | T:37-41 |
| Limit cofnięć | `Round(Count^1.07 * 2.5)` | zerowany przy każdym rozkazie grupy (też ataku) | U:679, 631 |
| Stay po obrocie | 50 | `SetActionStay(50, uaWalk)` | U:1021 |
| Komunikat głodu | co ≥ 2400 ticków (4 min); sprawdzanie co 10 | `TIME_BETWEEN_MESSAGES` | D:390; U:253, 2267 |
| Szturm tylko | `gtMelee`: Militia, AxeFighter, SwordFighter, Barbarian, utWarrior | UI + skrypt | GU:532; D:687-695 |
| Cel ataku: grupa celu | ustawiana tylko dla grup melee i celu będącego wojownikiem w grupie | pościg całej grupy | U:2163-2169 |

## Wnioski dla projektu (z oznaczeniem, nie specyfikacja)

- **Observable do przypięcia testem**: okresy 5/7/6; śledzenie celu co 7·k ticków; łańcuch „cel zginął → najbliższy z grupy celu → koniec, gdy grupa martwa”; szturm tylko `gtMelee`, 12-13 kafli, opóźnienie rzędu 5 ticków, nieprzerywalny; atak domu 2 obrażenia na cios co ≈ 12 ticków; ranged: porzucenie rozkazu bez trasy; grupa w `goStorm` nigdy sama nie kończy rozkazu.
- **Ukryte sprzężenia (Internal przeciekające do Observable)**: (1) `OrderRepeat` po walce przywraca rozkaz tylko gdy lista napastników się opróżni - powrót do marszu zależy od `OffendersPrune`, nie od „końca walki”; (2) `CanTakePlayerOrders` jako bramka UI, AI i `OrderStorm`; (3) wybór pomocnika wymaga RNG (`KaMRandom`) per członek per kontrolę - ważne dla zgodności replayów; (4) kolejność członków na liście = numer miejsca (stan symulacji).
- **Do rozstrzygnięcia przez architekta**: czy odtwarzamy „porzucony po cichu” rozkaz ataku łuczników bez trasy (U:1380) i brak ponawiania rozkazu atakującym dom (u członka zostaje bezczynny, gdy zadanie ranged się skończy).

## Otwarte pytania (nie ustalono)

| # | Pytanie | Dlaczego |
|---|---|---|
| 1 | Czy faza 1 zadania ataku domu (`SetActionLockedStay(0)`) zajmuje 0 czy 1 tick (dokładny okres ciosu) | `SetActionLockedStay`/Stay poza zakresem |
| 2 | Prędkości chodu konkretnych typów wojowników (`unit.dat`) → ticki szturmu | dane binarne, brak odczytu |
| 3 | Czy rozkaz zapisany w `fNextOrder` w trakcie szturmu faktycznie wykonuje się po jego końcu | wniosek z kodu (`CanInterruptAction`), nie testowany |
| 4 | Ile osób bije dom jednocześnie / rozkład wokół domu | `SetActionWalkToHouse`, `GetClosestCell` poza zakresem |
| 5 | Czy cywil (robotnik) jako cel `OrderAttackUnit` walczy się tak samo jak wojownik (obrażenia, ucieczka) | akcja `Fight`, inny wycinek |
| 6 | Obrażenia i wytrzymałość domu (`AddDamage`), komunikat „dom atakowany” | `KM_Houses`, inny wycinek |
| 7 | Dokładne ścieżki sygnałów sieciowych (kolejka komend) przy ataku wydanym w trakcie walki | `GameInputProcess`, poza zakresem |
