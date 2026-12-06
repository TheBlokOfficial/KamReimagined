# Panel jednostki i oddziału w grze (KaM Remake r16397)

Źródło główne: `src/gui/pages_game/KM_GUIGameUnit.pas` (skrót **G**). Inne skróty: **IGP** = `src/gui/KM_InterfaceGamePlay.pas`, **GIP** = `src/game/gip/KM_GameInputProcess.pas`, **UG** = `src/units/KM_UnitGroup.pas`, **UE** = `src/utils/KM_UtilsExt.pas`, **TID** = `KM_TextIDs.inc` (korzeń repo Remake'a). Kopia referencyjna `c24539f`, wzorzec zachowania r16397.

**Changelog po r16397** (`Changelog.txt:17-21`, sekcja `KaM Remake Beta r_____`): trzy wpisy (teren z dynamic script, replay bez AI, zwierzęta na przekątnych), żaden nie dotyczy panelu jednostki. Wszystkie ustalenia poniżej dotyczą r16397 bez zastrzeżeń.

Współrzędne: „rel” = względem rodzica z kodu, „sidebar” = względem panelu bocznego `Panel_Main` (224 px szerokości). `Panel_Controls` leży w sidebarze na (0, 368), 224×376 (IGP:1336); `Panel_Unit` w nim na (9, 44), 180×400 (G:102; `TB_PAD`=9 IGP:94, `TB_WIDTH`=180 IGP:95). Początek `Panel_Unit` w sidebarze = **(9, 412)**, początek `Panel_Army` = **(9, 572)**; dolna krawędź ostatniego rzędu przycisków (710+34) = 744 = dolna krawędź `Panel_Controls` (**Internal**, wyliczenie).

## Q1 Układ kontrolek

### Część wspólna (jednostka i oddział) — G:102-125, 203-227

| Kontrolka | Typ | rel (x,y) | rozmiar | sidebar (x,y) | Sprite / font | Treść | Warunek widoczności |
|---|---|---|---|---|---|---|---|
| `Image_PlayerFlag` | obraz | (0,19) | 20×13 | (9,431) | `rxHouses` 1159 + (`fAnimStep` mod 5), 5 klatek; kolor flagi gracza | — | zawsze, gdy panel widoczny |
| `Label_UnitName` | etykieta | (0,16) | 180×30 | (9,428) | `fntOutline`, wyśrodkowana | nazwa typu jednostki (`GUIName`) | zawsze |
| `Image_UnitPic` | obraz | (0,38) | 54×100 | (9,450) | `rxGui` 521 + `UNIT_TYPE_TO_ID[typ]` („zwój”), kolor flagi gracza | — | zawsze |
| `Label_UnitCondition` | etykieta | (65,40) | 116×30 | (74,452) | `fntGrey`, wyśrodkowana | `TX_UNIT_CONDITION` = „Condition” | zawsze |
| `ConditionBar_Unit` | pasek procentowy | (65,55) | 116×15 | (74,467) | pasek zielony (`icBarColorGreen`), `fntMini` | — | zawsze |
| `Label_UnitTask` | etykieta zawijana | (65,80) | 116×60 | (74,492) | `fntGrey`, do lewej | aktywność jednostki (Q3) | zawsze |

- **Observable**: pozycja nazwy: szerokość tekstu `w` w `fntOutline`: `w ≤ 140` → `Left=0`; `140 < w ≤ 160` → `Left=20` (przesunięcie o szerokość flagi); inaczej `Left = max(180−w, 0)` (G:220-226). Etykieta nadal ma 180 px szerokości i jest wyśrodkowana, więc przesuwa się tekst, by nie nachodził na flagę.
- **Observable**: flaga ma hint `TX_PLAYER_FLAG_HINT` = „Owner: %s” (nazwa właściciela, G:208). Obraz „zwoju” ma hint `TX_UNIT_SCROLL_HINT` = „Go to selected unit”, podświetla się o 0,1 po najechaniu (G:107-110); klik centruje widok na `PositionF` jednostki (G:366-388, **Observable**: kamera skacze do jednostki, w oddziale do zaznaczonego członka).
- **Observable**: dla oddziału pokazywany jest **jeden członek** (`Sender.SelectedUnit`, domyślnie chorąży `FlagBearer`, UG:618-625): jego nazwa typu, zwój, pasek kondycji i aktywność (G:297-304). Panel **nie pokazuje punktów życia** ani w trybie jednostki, ani oddziału; tylko kondycję (głód).
- **Observable**: pasek kondycji = `Condition / UNIT_MAX_CONDITION` (G:218), `UNIT_MAX_CONDITION = 45*60` (`KM_Defaults.pas:371`), przycięte do 0..1 (`KM_ControlsProgressBar.pas:177-180`). Kolor stały (zielony); progi koloru nie występują w tym pliku.

### Tylko jednostka cywilna — G:115-132, 230-286

| Kontrolka | Typ | rel | rozmiar | sidebar | Sprite / font | Treść | Widoczność / stan |
|---|---|---|---|---|---|---|---|
| `Button_Unit_Dismiss` | przycisk `bsGame` | (65,41) | 30×30 | (74,453) | `rxGui` 667 (zwolnij), 668 (anuluj zwalnianie) | — | `FEAT_ALLOW_TO_DISMISS_UNITS` (True, Defaults:82) **i** `Dismissable` **i** własna jednostka (`IsSelectedMyObj`) |
| `Label_UnitDescription` | etykieta zawijana | (0,152) | 180×200 | (9,564) | `fntGrey`, do lewej | opis typu jednostki z zasobów LIB | tylko tryb jednostki; ukryta w trybie oddziału |
| `Panel_Unit_Dismiss` | panel | (0,132) | 180×182 | (9,544) | — | — | **zawsze ukryty** dla jednostki (G:255, 275); patrz Q4 |
| ↳ `Label_Unit_Dismiss` | etykieta zawijana | (0,2) | 180×20 | | `fntGrey` | `TX_UNIT_TASK_DISMISS_CONFIRMATION` = „Do you really want to dismiss this unit?\|He will go to school and leave your town forever” | |
| ↳ `Button_Unit_DismissYes` | przycisk | (0,100) | 180×30 | | tekst `TX_UNIT_TASK_DISMISS_BTN` = „Dismiss” | | |
| ↳ `Button_Unit_DismissNo` | przycisk | (0,135) | 180×30 | | tekst `TX_WORD_CANCEL` = „Cancel” | | |
| `Button_Unit_Kill` | przycisk | (65,100) | 80×30 | | tekst „DbgKill” | tylko debug (`DBG_KILL_UNIT_BUTTON = DEBUG_CFG`, Release: False, Defaults:66-68, 138) | **pomijamy** |

- **Observable**: gdy przycisk zwolnienia jest widoczny, etykieta „Condition” i pasek przesuwają się: `Left = 97`, szerokość `84` (65+32, 116−32; G:183-200). Bez przycisku: `Left = 65`, szerokość 116.
- **Observable**: stan przycisku zwolnienia (G:249-276):
  - w trakcie zwalniania (`IsDismissing` lub `DismissInProgress`): sprite 668, hint `TX_UNIT_TASK_DISMISS_CANCEL_HINT` = „Cancel unit dismiss”, aktywny tylko gdy `IsDismissCancelAvailable`;
  - inaczej: sprite 667, aktywny gdy `hasSchools` (własna szkoła ≥1, `Stats.GetHouseQty(htSchool) > 0`) **i** nie `IsHungry` **i** `IsDismissAvailable` **i** nie trwa potwierdzenie;
  - hint (pierwszy pasujący): brak szkół → `TX_UNIT_TASK_DISMISS_NOSCHOOLS_HINT` („Dismiss is not available because of lack of schools in your town”); głodny → `TX_UNIT_TASK_DISMISS_HUNGRY_HINT` („Dismiss is not available for hungry units”); `!IsDismissAvailable` → `TX_UNIT_TASK_DISMISS_NOT_AVAIL_HINT` („Dismiss is not available during current unit action”); inaczej `TX_UNIT_TASK_DISMISS_HINT` („Dismiss unit”). TID:620-625, 1402, 1445.
- **Observable**: cywil sojusznika / wroga wybrany w trybie obserwatora widzi panel bez przycisku zwolnienia (warunek `IsSelectedMyObj`).

### Tylko oddział — `Panel_Army` (G:135-149, 289-326)

`Panel_Army` rel (0,160), 180×182, sidebar (9,572). Wszystkie przyciski `bsGame`, sprite z `rxGui`. Widoczny gdy `not fAskDismiss and not fJoiningGroups`.

| Kontrolka | rel (x,y) | rozmiar | sidebar (x,y) | `rxGui` | Widoczność |
|---|---|---|---|---|---|
| `Button_Army_GoTo` | (0,0) | 56×40 | (9,572) | 27 | **ukryty na stałe** (G:166) |
| `Button_Army_Stop` (halt) | (62,0) | 56×40 | (71,572) | 26 | tak |
| `Button_Army_Attack` | (124,0) | 56×40 | (133,572) | 25 | **ukryty na stałe** (G:167) |
| `Button_Army_RotCCW` | (0,46) | 56×40 | (9,618) | 23 | tak |
| `Button_Army_Storm` | (62,46) | 56×40 | (71,618) | 28 | tak |
| `Button_Army_RotCW` | (124,46) | 56×40 | (133,618) | 24 | tak |
| `Button_Army_ForUp` (mniej w rzędzie) | (0,92) | 56×40 | (9,664) | 33 | tak |
| `ImageStack_Army` (podgląd szyku) | (62,92) | 56×40 | (71,664) | 43 (członek), 50 (podświetlony) | tak |
| `Label_Army_MembersCount` | (62,106) | 56×20 | (71,678) | `fntOutline`, wyśrodkowana | liczba członków, nad stosem |
| `Button_Army_ForDown` (więcej w rzędzie) | (124,92) | 56×40 | (133,664) | 32 | tak |
| `Button_Army_Split` | (0,138) | 56×34 | (9,710) | 31 | tak |
| `Button_Army_Join` | (62,138) | 56×34 | (71,710) | 30 | tak |
| `Button_Army_Feed` | (124,138) | 56×34 | (133,710) | 29 | tak |

- **Observable**: ponieważ GoTo i Attack są ukryte, górny rząd ma **jeden przycisk (Stop) w środku**, lewy i prawy slot pozostają puste. Komentarz w kodzie (G:169-173) opisuje układ docelowy: `Go to / Stop / Attack`, `Rotate / Storm / Rotate`, `-Column / [Info] / +Column`, `Split / Join / Feed`.
- **Observable**: podgląd szyku (`ImageStack_Army`, G:322; `KM_ControlsBase.pas:577-620`): `Count` ikon w `UnitsPerRow` kolumnach, ikona o indeksie `UnitsPerRow div 2` w tekstury 50 (podświetlony = pozycja chorążego w pierwszym rzędzie), pozostałe 43. Rozmiar ikony: szerokość `clamp(56 div kolumny, 8, pxWidth)`, wysokość `clamp(40 div ceil(Count/kolumny), 6, pxHeight)`, z zachowaniem proporcji; odstęp = `56 div kolumny` i `40 div rzędy`; siatka wyśrodkowana. Ikony rysowane w stanie „wyłączone” gdy kontrolka nieaktywna.
- **Observable**: liczba członków = `Count` oddziału, jako tekst dziesiętny (G:324).
- Komentarz G:136 („start at 8.170, 52x38/30 (60x46)”) jest nieaktualny wobec kodu; obowiązuje 56×40/56×34 z rozstawem 62×46 (rząd 4: y=138).

### Panel wyboru celu łączenia — `Panel_Army_JoinGroups` (G:175-179)

| Kontrolka | rel | rozmiar | Font / treść |
|---|---|---|---|
| panel | (0,160) | 180×182 | widoczny gdy `not fAskDismiss and fJoiningGroups` (G:314) |
| `Label_Army_Join_Message` | (0,30) | 180×65 | `fntOutline`, środek; `TX_ARMY_JOIN_SELECT` = „Select\|group” (dwie linie) |
| `Button_Army_Join_Cancel` | (0,95) | 180×30 | `bsGame`, `TX_ARMY_JOIN_CANCEL` = „Cancel” |

### Tryb oddziału: co jest ukryte

`Label_UnitDescription` ukryta; `Button_Unit_Dismiss` widoczny tylko przy `DBG_KILL_GROUP_BUTTON` (Release: False), więc **w grze wydaniowej oddział nie ma przycisku zwolnienia ani potwierdzenia** (G:312-315, **Observable**). `Panel_Army` ukryty w trybie jednostki (G:280-281).

## Q2 Przyciski armii

Rozkaz idzie przez `Army_Issue_Order(Sender, Shift)` (G:433-516); każdy przycisk ma `OnClickShift`, więc dostaje stan modyfikatorów kliknięcia (`KM_Controls.pas:1097-1098`; PPM dociera do `DoClick` przez `MouseUp` dla dowolnego przycisku myszy, `KM_Controls.pas:612-626`). Komenda trafia do kolejki wejść (`CmdArmy`, GIP:1178-1208) i jest wykonywana w `ExecCommand` (GIP:1003-1012). Głos oddziału (`gSoundPlayer.PlayWarrior(typ, ...)`) odtwarzany jest przy kliknięciu (**Observable**).

| Przycisk | Komenda GIP → rozkaz grupy | Parametry | Dźwięk | Hint (znaczenie TX) | Domyślny klawisz |
|---|---|---|---|---|---|
| Stop | `gicArmyHalt` → `OrderHalt(True)` | grupa | `spHalt` | `TX_TROOP_HALT_HINT` „Halt troop” + klawisz | **H** (72) |
| Obrót CCW | `gicArmyFormation` → `OrderFormation(obrót, 0)` | obrót = −(1/2/4), kolumny 0 | `spRotLeft` | `TX_ARMY_ROTATE_CCW_HINT` „Turn troop left\|Click RMB or press Alt to turn 90 degrees, press Shift to turn 180 degrees” | **,** (188) |
| Obrót CW | j.w. | obrót = +(1/2/4) | `spRotRight` | `TX_ARMY_ROTATE_CW_HINT` (analogiczny, „right”) | **.** (190) |
| Szturm | `gicArmyStorm` → `OrderStorm(True)` | grupa | `spStormAttack` | `TX_ARMY_STORM_HINT` „Start storm attack” | **X** (88) |
| ForDown (więcej w rzędzie) | `gicArmyFormation` (0, +n) | n = `GetMultiplicator(Shift, 5)` | `spFormation` | `TX_ARMY_LINE_ADD_HINT` „Add line\|Click RMB or press Shift to add 5 lines” | **=** (187) |
| ForUp (mniej w rzędzie) | `gicArmyFormation` (0, −n) | n j.w. | `spFormation` | `TX_ARMY_LINE_REM_HINT` „Withdraw line\|Click RMB or press Shift to withdraw 5 lines” | **-** (189) |
| Split | `gicArmySplit` → `OrderSplit` lub z Ctrl `gicArmySplitSingle` → `OrderSplit(True)` | grupa | `spSplit` | `TX_TROOP_SPLIT_HINT` „Separate troop (%s). Separate one unit from troop (Ctrl + %s)” (%s = klawisz) | **S** (83) |
| Join | brak komendy; wejście w tryb łączenia (Q4); komenda `gicArmyLink` idzie dopiero po kliknięciu celu | — | `spJoin` przy kliknięciu celu (IGP:3927) | `TX_TROOP_LINK_HINT` „Link up troop\|Hold Shift to link several groups” | **L** (76) |
| Feed | `gicArmyFeed` → `OrderFood(True)` | grupa | `spEat` | `TX_ARMY_FEED_HINT` „Supply troop with food” | **F** (70) |
| GoTo / Attack | brak (ukryte; komentarze G:444, 452: „no sense unless player has no right-mouse-button”) | — | — | `TX_ARMY_GOTO_HINT` „Dispatch troop”, `TX_ARMY_ATTACK_HINT` „Attack” | — |

Kody klawiszy: `KM_ResKeys.pas:74-75` (kody VK; komentarz: `H/S/L/F/X`, `=/-/./,`). Kolejność wyliczenia `kfArmyHalt, Split, Link, Food, Storm, AddLine, DelLine, RotateCw, RotateCcw` (`KM_ResTypes.pas:150-158`). **Observable**, ale zależne od układu klawiatury: VK 187/189/190/188 to `=` `-` `.` `,` na układzie US. Hint dostaje do tekstu sufiks ` ('H')` (`KM_Utils.pas:255-280`). Wpis `Changelog.txt:2269` mówi, że skróty mogą różnić się per język (niem. „V” dla link); r16397 ma jedną tablicę domyślną (nie sprawdzano plików językowych).

### Modyfikatory (Shift / PPM / Alt / Ctrl)

| Przycisk | LPM | PPM lub Alt+LPM | Shift (+LPM) | Ctrl |
|---|---|---|---|---|
| Obrót | ±1 krok (45°) | ±2 kroki (90°) | ±4 kroki (180°) | ignorowany |
| Rząd +/− | 1 | 5 | **25** | ignorowany |
| Split | cały podział | = LPM | = LPM | **Ctrl = oddziel jednego** (`OrderSplit(True)`) |
| Join | tryb łączenia | = LPM | = LPM | = LPM |
| Stop, Szturm, Feed | bez wariantów | | | |

- Obrót (G:454-474): `Shift` sprawdzany **przed** PPM (`ssShift` → 4; `IsRMBInShiftState` → 2; inaczej 1); znak: CW +, CCW −. `IsRMBInShiftState = ssRight lub (Alt+Left)` (UE:61-64, `RMB_ALTERNATIVE_SHIFT_STATE = [ssAlt, ssLeft]` UE:39). Krok = 45° (8 kierunków, `KMAddDirection`; unit-group-orders.md Q2 „Obrót bez ruchu”), więc 1/2/4 kroki = 45/90/180°. **Observable**.
- Liczba w rzędzie (G:482-492; UE:73-84): `GetMultiplicator(Shift, 5)` zeruje Ctrl, zamienia Alt+LPM na PPM, potem: LPM=1, PPM=5, Shift+LPM=5·5=**25**, Shift+PPM=5·5·5=**125**; każda inna kombinacja = 0 (brak zmiany). `RMB_ADD_ROWS_CNT = 5` (`KM_InterfaceTypes.pas:49`). Efekt: `UnitsPerRow` ± n, przycięte do `1..Count` (UG:661-667, `Max(...,0)` UG:1485). **Rozbieżność w r16397**: hint mówi „press Shift to add 5 lines”, kod daje 25 dla Shift+LPM i 5 dla PPM. Do decyzji, którą wersję odtwarzamy (kod = zachowanie obserwowalne; hint = tekst z LIB).
- Hotkey = klik LPM: `KeyDown` dodaje `ssLeft` do stanu klawiszy (G:557-558), więc `Shift+klawisz` działa jak Shift+LPM, `Alt+klawisz` jak PPM, `Ctrl+S` jak Ctrl+LPM (split pojedynczy). Dopasowanie dotyczy samego kodu klawisza, bez wymagania modyfikatora (G:561-623).

### Co robi komenda po stronie symulacji (informacyjnie; pełne wyniki: unit-group-orders.md)

| Komenda | Zachowanie | Znacznik |
|---|---|---|
| `OrderHalt` | nie jest prawdziwym rozkazem: `OrderWalk` na kafel `PositionNext` chorążego (lub stary punkt rozkazu dla `goNone`), kierunek bez zmian; unit-group-orders.md:76 | **Observable** |
| `OrderFormation(obrót, Δkolumny)` | `fOrderLoc.Dir += obrót`; `UnitsPerRow += Δ` (1..Count); `ManualFormation = True`; `OrderRepeat` (przeliczenie miejsc wokół tego samego punktu); unit-group-orders.md:78-81; UG:1472-1490 | **Observable** |
| `OrderStorm` | ignorowany, jeśli `!CanTakePlayerOrders`; `goStorm`; członek z rzędu `I div UnitsPerRow` startuje z opóźnieniem rzędu (UG:1880-1896) | **Observable** |
| `OrderSplit` | przerwany przy `Count < 2` lub gdy chorąży wykonuje szturm (UG:1735-1737). Przy jednym typie jednostek nowy oddział = `floor(Count/2)` członków, nowy dowódca = `fMembers[Count div 2 + min(UnitsPerRow, Count div 2) div 2]`; przy mieszanych typach: nowy dowódca = pierwszy inny typ, a nowy oddział = wszyscy tego typu (UG:1745-1778). | **Observable** (wyliczone z kodu, nie przetestowane) |
| `OrderSplit(True)` (split single) | nowy oddział 1-osobowy z ostatniego członka (`fMembers[Count−1]`); zaznaczenie przechodzi na nowy oddział, jeśli gracz nadal ma zaznaczony stary (UG:1746-1792) | **Observable** |
| `OrderFood` | każdy członek wykonuje `OrderFood` (UG:1459-1469; logika jedzenia członka poza zakresem) | **Observable** |
| `OrderLinkTo(cel)` | tylko ten sam `GroupType`; nie do siebie; UG:1514-1528 | **Observable** |

### Warunki aktywności przycisków — `Army_ActivateControls` (G:519-539)

`acceptOrders = group.CanTakePlayerOrders and ArmyCanTakeOrder and Selected<>nil and IsSelectedMyObj`, gdzie:
- `CanTakePlayerOrders = (IsRanged or not InFight) and not fBlockPlayerOrders` (UG:715-718). **Observable**: oddział piechoty w walce nie przyjmuje rozkazów z panelu (przyciski wyszarzone), łucznicy tak; skrypt może zablokować rozkazy.
- `ArmyCanTakeOrder = (UIMode in [umSP, umMP]) and not HasLostMPGame` (IGP:1583-1586): w replayu, obserwacji i po przegranej przyciski wyłączone.
- `IsSelectedMyObj`: oddział sojusznika wyłączony.

| Przycisk | Aktywny gdy |
|---|---|
| Stop, RotCW, RotCCW, Join, Feed | `acceptOrders` |
| Storm | `acceptOrders` **i** `GroupType = gtMelee` |
| ForUp, ForDown, Split | `acceptOrders` **i** `Count > 1` |

- **Observable**: szturm tylko dla grup `gtMelee`: Milicja, Topornik, Szermierz, Barbarzyńca i TPR Warrior (`UNIT_TO_GROUP_TYPE`, `KM_Defaults.pas:685-696`; Pikinier/Lancer = `gtAntiHorse`, łucznicy = `gtRanged`, Scout/Knight/Vagabond = `gtMounted` nie mają szturmu).
- Ponieważ „wyłączone” = wyszarzony przycisk i brak reakcji, komendy z klawiatury też nie działają (`Button.Enabled` w `KeyDown`).
- **Internal**: dodatkowe odrzucenie w wykonaniu komendy (siatka bezpieczeństwa, nie UI): martwa grupa / obca grupa, pokój (`BLOCKED_BY_PEACETIME` = wszystkie komendy armii poza `gicArmyFeed`, GIP:153-155, 987), po przegranej, w kinematografii (GIP:942-996). Panel nie wyłącza przycisków w czasie pokoju (nie ma tego w G; ewentualne wyszarzenie gdzie indziej niezbadane).

### Warunki dla skrótów klawiszowych (G:553-624)

Skrót działa, gdy `Panel_Army.Visible` (czyli nie w trybie łączenia i nie w potwierdzeniu) **i** przycisk aktywny **i** `not IsSelectingTroopDirection` (nie trwa przeciąganie wskaźnika kierunku po PPM; IGP:1589-1592) **i** zdarzenie niewchłonięte wcześniej (`aHandled`). Skrót oznacza zdarzenie jako obsłużone tylko po wykonaniu. Podczas wyboru celu łączenia skróty armii (także Halt) nie działają.

## Q3 Informacje na żywo

| Element | Źródło wartości | Znacznik |
|---|---|---|
| Nazwa | `gRes.Units[typ].GUIName` (nazwa lokalizowana typu; w oddziale typ zaznaczonego członka) G:214 | **Observable** |
| Kolor flagi i zwoju | `gHands[owner].FlagColor` G:207, 216 | **Observable** |
| Animacja flagi | `fAnimStep` rośnie o 1 przy każdym wywołaniu `Show_Common`; tekstura = 1159 + (`fAnimStep` mod 5) G:210-211 | **Observable** (5 klatek, tempo = częstość odświeżenia, Q3 niżej) |
| Kondycja | `Condition / 2700` G:218 | **Observable** |
| Aktywność jednostki cywilnej | `TKMUnit.GetActivityText`: tekst z tabeli typu zadania (`Units.pas:2278-2303`), brak zadania → `TX_UNIT_TASK_IDLE` „Idle”; zadania „górnicze/rolne” nadpisywane w klasie robotnika (komentarz `Units.pas:2292`, nie śledzono) | **Observable** |
| Aktywność wojownika | `GetWarriorActivityText(oddział.IsAttackingUnit)`, kolejność sprawdzania (`UnitWarrior.pas:549-574`): akcja walki → „Firing” (dystansowy) / „Fighting”; akcja szturmu → „Storm attack”; zadanie ataku domu → „Attacking house”; wchodzenie/wychodzenie z budynku → „Moving”; marsz → „Attacking” gdy oddział atakuje jednostkę, inaczej „Moving”; w pozostałych przypadkach „Idle”. Pokazuje **jednego** członka, nie rozkaz grupy (G:302-304) | **Observable** |
| Opis | `gRes.Units[typ].Description` (LIB), tylko cywil G:285 | **Observable** |
| Liczba członków | `Count` G:324 | **Observable** |
| Kształt szyku | `Count`, `UnitsPerRow`, podświetlenie `UnitsPerRow div 2` G:322 | **Observable** |
| Teksty `TX_UNIT_TASK_*` | ids TID:198-220 (Delivering 182 … Idle 197 … Planting tree 204), dismiss 1139-1144 | — |

### Odświeżanie

| Co | Kiedy | Źródło | Znacznik |
|---|---|---|---|
| Pełne przerysowanie danych panelu (`ShowUnitInfo`/`ShowGroupInfo`) | `UpdateSelectedObject` z każdego `TKMGamePlayInterface.UpdateState` poza pauzą (IGP:4267, 4273, 4186-4236) | IGP | **Internal** |
| Częstość `UpdateState` | co **100 ms czasu rzeczywistego** (`UI_UPDATE_INTERVAL = 100`), niezależnie od prędkości gry; po ticku gry ma niższy priorytet niż tick (`KM_Main.pas:573, 591-606`) | Main | **Observable** (panel odświeża się ok. 10×/s, także przy przyspieszeniu gry) |
| Natychmiast | po kliknięciu zaznaczającym (IGP:3977-3994), po akcjach UI (kilka wywołań `UpdateSelectedObject`: IGP:1869, 1914, 1932, 2118, 2128, 2978, 3038) | IGP | **Internal** |
| Pauza gry | panel **nie** odświeża się (flaga stoi, liczby bez zmian) | IGP:4267 | **Observable** |
| Zaznaczenie puste / nie-jednostka | panel chowany (`HideUnitHousePage`), `JoiningGroups := False` przy zaznaczeniu domu | IGP:4186-4232 | **Observable** |
| Zaznaczenie podczas kinematografii | zaznaczenie zerowane, `JoiningGroups := False` | IGP:1504-1516 | **Observable** |
| Odświeżenie hintów | `UpdateHotkeys` przy budowie UI / zmianie skrótów (IGP:4499) | IGP | **Internal** |

Dźwięk zaznaczenia: przy kliknięciu zaznaczającym, tylko SP/MP i tylko gdy zmienił się zaznaczony obiekt (lub zaznaczony członek oddziału), `spSelect` głosem typu jednostki (IGP:3981-3993). **Observable**.

## Q4 Tryb łączenia i zwalnianie

### Łączenie oddziałów

| Aspekt | Zachowanie | Źródło | Znacznik |
|---|---|---|---|
| Wejście | klik/skrót Join, tylko dla własnego oddziału: `Panel_Army` znika, `Panel_Army_JoinGroups` („Select group”, „Cancel”) pojawia się, `fJoiningGroups = True` | G:503-509 | **Observable** |
| Kursor nad celem | `kmcJoinYes`, gdy pod kursorem jest własny wojownik, nie z zaznaczonego oddziału, o tym samym `GroupType` co oddział; w innym wypadku `kmcJoinNo`; kursor ustawiany przy każdym ruchu myszy (z priorytetem nad kursorami budowy, tylko gdy `gCursor.Mode = cmNone`) | IGP:3815-3837 | **Observable** |
| Potwierdzenie | LPM na prawidłowym celu: dźwięk `spJoin`, komenda `gicArmyLink(oddział, oddział celu)`; cel musi mieć już oddział (żołnierz wychodzący z koszar może go nie mieć → klik ignorowany, tryb trwa) | IGP:3912-3933 | **Observable** |
| Wyjście po udanym łączeniu | tryb kończy się, chyba że przy kliknięciu trzymany **Shift** (łączenie kilku oddziałów po kolei) | IGP:3929-3931 | **Observable** |
| Kliknięcie w nieprawidłowy cel | brak efektu, tryb trwa (kliknięcia nie zmieniają zaznaczenia w tym trybie) | IGP:3933 | **Observable** |
| Anulowanie | przycisk „Cancel”; klawisz **Esc** (pierwszy w kolejności zamykania, przed wiadomościami i menu); **PPM** (bez wydania rozkazu marszu); utrata możliwości przyjmowania rozkazów (oddział wchodzi w walkę, sprawdzane co odświeżenie panelu); kinematografia | G:179, 306-309; IGP:3341-3342, 4057-4061, 1514 | **Observable** |
| Skutek anulowania | `fJoiningGroups = False`; jeśli kursor to `kmcJoinYes/No` → `kmcDefault` (inne kursory nietknięte); panel łączenia znika; `Panel_Army` pokazany od razu tylko gdy zaznaczony obiekt to `TKMUnitWarrior` (oddział to `TKMUnitGroup`, więc w praktyce wraca przy najbliższym odświeżeniu ≤100 ms) | G:542-550 | **Observable** / **Internal** |
| Skróty armii w trybie łączenia | nieaktywne (`Panel_Army.Visible` fałsz) | G:562 | **Observable** |
| Rozkaz marszu / PPM w trybie łączenia | zablokowane (`not JoiningGroups` w warunkach wskaźnika kierunku i rozkazów) | IGP:3662, 4092 | **Observable** |
| Wynik | `OrderLinkTo`: członkowie celu dołączają do oddziału (szczegóły sim w UG:1514+; poza tym plikiem) | UG:1514-1560 | **Observable** |

### Zwalnianie (dismiss)

| Aspekt | Zachowanie | Źródło | Znacznik |
|---|---|---|---|
| Cywil | pojedynczy klik przycisku zwolnienia wysyła **od razu** `gicUnitDismiss` (lub `gicUnitDismissCancel`, gdy trwa zwalnianie i jest dostępne anulowanie), bez okna potwierdzenia: `DismissClick` wywołuje `ShowUnitInfo(..., not IsDismissing)`, a ta ustawia `Panel_Unit_Dismiss.Visible := False` i zaraz `UnitDismissClick(Yes)` | G:418-430, 255, 275 | **Observable** (panel potwierdzenia jest w praktyce martwym kodem dla jednostek) |
| Po wysłaniu | jednostka oznaczana `DismissStarted` (UI od razu pokazuje stan „zwalnianie”, zanim komenda wykona się w sieci) | G:329-333 | **Internal** |
| Przycisk w trakcie | sprite 668 (anuluj) i hint „Cancel unit dismiss” | G:252-254 | **Observable** |
| Tekst aktywności | „Retiring” (`TX_UNIT_TASK_DISMISS`) przy zadaniu `uttDismiss` | `Units.pas:2290` | **Observable** |
| Oddział | brak przycisku zwolnienia w Release; w debugu to zabicie wybranego członka (`Kill(HAND_NONE, True, False)`) | G:312-315, 346-352 | pomijamy |
| `fAskDismiss` | przy odświeżeniu zerowany, jeśli zwolnienie przestało być dostępne (G:260-261); `ShowUnitInfo/ShowGroupInfo` przekazują `AskDismiss` dalej przy cyklicznym odświeżeniu (IGP:4212, 4218) | | **Internal** |

## Pozostałe skróty z panelu

`UnitScrollClick` (kamera na jednostkę, Q1). Skróty `Tab` i grupy zaznaczeń są poza tym plikiem (IGP).

## Mapowanie na istniejące rozkazy grupowe naszego silnika

Zgodnie z briefem: bez powtarzania unit-group-orders.md. Zarys: Stop → `OrderHalt`; Obrót/rząd → `OrderFormation` (jeden rozkaz z parametrami `obrót ∈ ±{1,2,4}`, `Δkolumny ∈ ±{1,5,25,125}`); Split/SplitSingle/Link/Feed/Storm → odpowiednie `Order*`. Do sprawdzenia w naszym kodzie: czy komendy `Split/Link/Feed/Storm` już istnieją (tu nie badano, brief tego nie wymagał).

## Otwarte pytania

1. **Rozbieżność hintu rzędów**: hint (LIB) mówi „Shift = 5 linii”, kod daje Shift+LPM = 25, PPM = 5, Shift+PPM = 125. Które odtwarzamy? (zaproponować do `deviations.md` tylko jeśli zdecydujemy inaczej niż kod).
2. **Wybór „zaznaczonego członka”** oddziału (zmiana `SelectedUnit` klikiem w innego żołnierza z grupy): logika poza `G` (`UpdateSelect` / `SetSelectedInUI`, UG:611-614, 784-806, 1284); nie badano, więc nie wiadomo, jak gracz przełącza pokazywanego członka i co znaczy highlight w `ImageStack_Army` (tu tylko pozycja `UnitsPerRow div 2`).
3. **Wygląd stanów przycisków** (wyłączony/najechany/wciśnięty `bsGame`) oraz rzeczywista zawartość sprite'ów `rxGui` 23-33, 43, 50, 521+, 667, 668 i `rxHouses` 1159-1163: wyprowadzono z kolejności tworzenia, komentarza układu i hintów; obrazów nie można czytać z kodu. Do potwierdzenia na wyeksportowanych atlasach lub zrzucie ekranu.
4. **Tabela `UNIT_TYPE_TO_ID`** (indeks zwoju 521+ID) nie została odczytana.
5. **Peacetime**: komendy armii są odrzucane w wykonaniu (GIP:987), ale nie znaleziono wyszarzania przycisków w czasie pokoju w `G`; czy Remake gdzie indziej to robi, nie zbadano.
6. **Tryb łączenia a zmiana zaznaczenia klawiszami** (Tab, grupy zaznaczeń 1-0): czy `JoiningGroups` jest wtedy zerowane, nie sprawdzono. `UpdateSelectedObject` zeruje je tylko dla zaznaczenia domu (IGP:4222), więc wybór innego oddziału klawiszem mógłby zostawić tryb włączony. Niezweryfikowane.
7. **Tekst aktywności cywila** dla zadań górniczych i rolnych (nadpisanie w klasie robotnika, `Units.pas:2292`) nie został prześledzony; ids tekstów 198-204 (Mining stone, Sowing corn, Harvesting corn, Harvesting grapes, Fishing, Cutting tree, Planting tree) są znane, mapowanie na zadania nie.
8. **Hotkeys per język** (Changelog:2269): domyślne kody w r16397 to jedna tablica (`KM_ResKeys.pas:74-75`); czy pliki lokalizacji nadpisują je w instalacji r16397, nie sprawdzano.
9. **Podział `OrderSplit`** dla mieszanych typów i zachowanie `ProcGroupBeforeOrderSplit` (skrypt) nie testowane; wzór `floor(Count/2)` wyliczony z pętli UG:1766-1778, bez weryfikacji grą.
