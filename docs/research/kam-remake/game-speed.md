# Prędkość gry (F5-F8)

Zakres: klawisze i mnożniki, jak mnożnik przekłada się na tiki, nadrabianie opóźnienia, wskaźnik w UI, pauza, zapis,
tryby specjalne. Źródło: `D:\Projekty\kam_remake_ref` (c24539f). Wpisy `KaM Remake Beta r_____`
(`Changelog.txt:17-21`) nie dotyczą prędkości gry, więc ustalenia opisują też r16397. Znaczniki: **Obs** = Observable,
**Int** = Internal (kontekst, nie specyfikacja). Ścieżki względem `src/`.

## 1. Klawisze, wartości, pętla tików

| Ustalenie | Wartość | Źródło | Typ |
|---|---|---|---|
| Domyślne klawisze | F5, F6, F7, F8 (kody 116-119) = x1, x3, x6, x10 | `res/KM_ResKeys.pas:65` | Obs |
| Zmiana klawiszy | tak: strona klawiszy w Opcjach; zapis w węźle `Hotkeys` XML, atrybut `Key` | `settings/KM_KeysSettings.pas:41-49,59`; `res/KM_ResKeyFuncs.pas:125` | Obs |
| Mnożniki F6/F7/F8 | domyślnie 3 / 6 / 10; konfigurowalne atrybutami `Medium`/`Fast`/`VeryFast` w węźle `Speed` ustawień gry (float, bez widocznego ograniczenia zakresu); etykiety w opcjach klawiszy: `Format(tekst, [FormatFloat('##0.##', v)])` | `settings/KM_GameSettings.pas:435-437,641-643`; `gui/pages_common/KM_GUICommonKeys.pas:174-176` | Obs |
| F5 | stałe x1 (`GAME_SPEED_NORMAL = 1`), niekonfigurowalne | `common/KM_Defaults.pas:315`; `gui/KM_InterfaceGamePlay.pas:3452-3453` | Obs |
| Zachowanie przełącznikowe | ponowne wciśnięcie klawisza aktualnej prędkości wraca do prędkości normalnej (SP: x1; powtórka: prędkość nagrana). Porównanie `SameValue(.., 0.001)` | `game/KM_Game.pas:1951-1966,1827-1838` | Obs |
| Skrypt `Actions.GameSpeed` | SP clamp 1..10 (`GAME_SP_SPEED_MAX = 10`), MP 1..2.5 (`GAME_MP_SPEED_MAX = 2.5`) | `scripting/KM_ScriptingActions.pas:5019-5024`; `common/KM_Defaults.pas:316-317` | Obs |
| Debug (F11) | pole "Speed x300" (`DEBUG_SPEEDUP_SPEED = 300`) | `common/KM_Defaults.pas:122`; `forms/KM_FormMain.pas:482,1112` | Obs (debug) |
| Podstawowy tik x1 | 100 ms (`SPEED_PACE_DEFAULT`, atrybut `Pace`); setter ignoruje inną wartość poza buildem DEBUG, bo prędkość nagrywa się w GIP, a pace nie | `common/KM_Defaults.pas:319`; `settings/KM_GameSettings.pas:782-792` | Obs |

### Jak mnożnik trafia do symulacji (Int)

- **Interwał timera** (`SetSpeedActualValue`, `game/KM_Game.pas:1898-1916`): `v <= 5`: `interwał = Round(Pace / v)`;
  `v > 5`: `mnożnik = Round(v / 4)`, `interwał = Round(Pace / v * mnożnik)`. Wartości (Pace 100):

| v | mnożnik | interwał | uwagi |
|---|---|---|---|
| 1 | 1 | 100 ms | |
| 3 | 1 | 33 ms | |
| 6 | 2 | 33 ms | `Round(1.5)` |
| 10 | 2 | 20 ms | `Round(2.5)`: przy zaokrągleniu połówek do parzystej wynik 2, przy zaokrągleniu w górę 3 i 30 ms (niezweryfikowane) |
| 300 | 75 | 25 ms | |

- **Liczba tików na wywołanie `UpdateGame`** wynika z czasu, nie z mnożnika: `fSpeedMultiplier` jest używany tylko przy
  `DBG_SIMPLE_TICK_RATE` (= `DEBUG_CFG`, w release `False`; `common/KM_Defaults.pas:259`, `game/KM_Game.pas:2913-2918`).
  Release liczy tik oczekiwany: `calculated = ms_od_zmiany_prędkości * v / Pace - tiki_pauzy`;
  `behind = calculated + tik_przy_zmianie - tik_bieżący` (`game/KM_Game.pas:2863-2875`).
- Algorytm `UpdateGame` (`game/KM_Game.pas:2896-2931`): zawsze 1 tik, potem jeśli `behind > 0.5` kolejne
  `Trunc(behind - 0.5) + 1` tików (1.4 zaległości -> +1, 1.6 -> +2).
- **Limit**: pętla `0..Min(Trunc(behind - 0.5), MAX_TICKS_PER_GAME_UPDATE - 1)`, `MAX_TICKS_PER_GAME_UPDATE = 100`
  (`common/KM_Defaults.pas:36`), czyli najwyżej 100 dodatkowych, razem do 101 tików na wywołanie. Powód w komentarzu:
  szybkie wyjście z pętli po wyłączeniu ultraszybkiego trybu.
- **Gdy CPU nie nadąża**: tiki nie są pomijane ani gubione; symulacja gra wszystkie tiki, tylko wolniej niż nominalnie, a
  zaległość nadrabia się w kolejnych wywołaniach (limit 101/wywołanie). Dług zeruje się przy zmianie prędkości i pauzie
  (`UpdateTickCounters`, `game/KM_Game.pas:2878-2893`); w MP z wieloma graczami dług jest przenoszony (`:2886-2889`).
- **Pętla główna** (`KM_Main.pas:561-623`): priorytet 1 = tik, gdy `TimeSince(fTickSchedule) >= interwał` (harmonogram
  przesuwany o wielokrotność interwału, `:563-569`); inaczej UI co 100 ms (`UI_UPDATE_INTERVAL`) i render. Render
  jest ograniczony do `FPSCap` (domyślnie 60, zakres 10-1000; `common/KM_Defaults.pas:21-23`). Wymuszony render, gdy
  od ostatniego minęło więcej niż `NoRenderMaxTime` (domyślnie 1000 ms, `settings/KM_MainSettings.pas:55,123`,
  `KM_Main.pas:553-558,593`). Komentarz w kodzie: powyżej x5 "pomijamy klatki renderu".
- Render z interpolacją: `tickLag = 1 - TimeSince(ostatni tik) / interwał`, ograniczony do 0..1
  (`game/KM_Game.pas:1540-1549`). Interwał >= czas klatki, więc przy wysokiej prędkości wiele tików przypada na klatkę.

## 2. UI i reguły (Obs)

| Element | Zachowanie | Źródło |
|---|---|---|
| Wskaźnik | grupa w panelu głównym: obraz zegara (232,8, 67x65, sprite `GUI.rxx` 556), napis prędkości aktualnej `x` + `FormatFloat('##0.##', v)` (265,48, czcionka `fntMetal`, wyśrodkowany), napis czasu `HH:mm:ss` (265,80, `fntOutline`); w powtórce dodatkowo napis prędkości nagranej (265,65, `fntGrey`) | `gui/KM_InterfaceGamePlay.pas:855-870,2547-2552` |
| Widoczność | zegar + napis: ustawienie `ShowGameSpeed` (domyślnie `False`) LUB powtórka LUB prędkość aktualna różna od normalnej (SP: x1) LUB w powtórce nagrana różna od normalnej. Gdy zegara brak, a czas widoczny, napis czasu przesuwa się na `Top = 8` | `gui/KM_InterfaceGamePlay.pas:2538-2560`; `settings/KM_GameSettings.pas:482` |
| Animacja zegara | 16 klatek (tekstury 556-571), przesunięcie co wywołanie `UpdateState` (co 100 ms czasu rzeczywistego, niezależnie od prędkości gry) | `gui/KM_InterfaceGamePlay.pas:4279-4281`; `KM_Main.pas:573,601-605` |
| Podpowiedzi | teksty 1513 "Current game speed" / 1514 "Current replay speed" / 1515 "Recorded game speed" | `KM_TextIDs.inc` (1639-1641); `gui/KM_InterfaceGamePlay.pas:864-869` |
| Komunikat/dźwięk przy zmianie | SP: brak. MP bez uprawnień: lokalny komunikat tekst 1437 + dźwięk `sfxCantPlace`. Changelog (wpis starszy niż r16397): "remove annoying message about game speed in the MP game" | `gui/KM_InterfaceGamePlay.pas:3461-3467`; `Changelog.txt:991` |
| Pauza | klawisz `P` (`kfPause`); w SP zawsze dozwolona. Pauza wywołuje `UpdateTickCounters` i podczas niej `UpdateGame` zwiększa licznik `fPausedTicksCnt`, więc po wznowieniu nie ma serii nadrabiających tików | `res/KM_ResKeys.pas:66`; `gui/KM_InterfaceGamePlay.pas:3294-3323`; `game/KM_Game.pas:2012-2016,2899-2900` |
| Prędkość a pauza | polecenie prędkości w SP wykonuje się natychmiast (`GIP_Single.DoTakeCommand`: zapis + `ExecCommand`), pauza zostaje; czy `IsKeyBlockedOnPause` blokuje klawisze F5-F8 w pauzie: niezweryfikowane | `game/gip/KM_GameInputProcess_Single.pas:28-33`; `gui/KM_InterfaceGamePlay.pas:3227` |
| Tylko SP? | nie. SP/kampania/powtórka: zawsze. MP: tylko host i tylko gdy nie ma aktywnego gracza (wszyscy ludzie pokonani/rozłączeni, albo jedyny połączony człowiek); komenda `gicGameSpeed` idzie przez GIP do wszystkich. Lobby: prędkość pokoju 1..2.5 krok 0.1 (przed i po czasie pokoju - `SpeedPT`/`SpeedAfterPT`) | `game/KM_Game.pas:1643-1685`; `gui/pages_menu/KM_GUIMenuLobby.pas:235,641` |
| Powtórka | polecenia `gicGameSpeed` są nagrane i odtwarzane (`SetSpeedGIP` -> prędkość aktualna zmienia się tylko przy nagrywaniu: `fReplayState = gipRecording`); użytkownik zmienia prędkość odtwarzania F5-F8 bez zmiany nagranej; `SetSpeed` w powtórce -> `SetSpeedActual` bez GIP | `game/gip/KM_GameInputProcess.pas:1076`; `game/KM_Game.pas:1930-1931` |
| Zapis/odczyt | prędkość zapisu (`fSpeedGIP`) i flaga `fSpeedChangeAllowed` są w zapisie; po wczytaniu gry (nie powtórki) prędkość aktualna = zapisana. Nowa gra zawsze startuje x1. Ustawienia (plik) trzymają tylko mnożniki F6-F8 i `ShowGameSpeed`, nie bieżącą prędkość | `game/KM_Game.pas:2151-2152,2558-2566,429` |
| Edytor map | zawsze x1 | `game/KM_Game.pas:1874-1879` |
| Skutki uboczne | jednak: (a) przewijanie kamerą i zoom klawiaturą liczone z czasu klatki, niezależnie od prędkości gry; (b) płynne przejazdy kamery skryptu (`PanTo`) mają czas w ms = tiki * `TickDuration` i przy zmianie prędkości są przeskalowane `aFrom/aTo`; (c) zdarzenie skryptu `OnGameSpeedChanged` na prędkości nagranej (GIP), nie aktualnej | `gui/KM_Viewport.pas:315-327,342-343,446-448`; `game/KM_Game.pas:1865-1866` |
| Nieweryfikowane | animacje, timery komunikatów i dźwięki: z architektury (logika w tikach, `Inc(fGlobalTickCount)` co 100 ms czasu rzeczywistego w `TKMGameApp.UpdateState`) animacje jednostek/terenu skalują się z prędkością, UI i muzyka nie; nie sprawdzono jednak każdego timera | `KM_GameApp.pas:1412` |

## 3. Tryby "jak najszybciej" (Obs/Int)

- Brak osobnego trybu headless w grze. Najbliższe: debug x300 (checkbox w F11, `forms/KM_FormMain.pas:1112`), dowolny
  mnożnik z XML (np. `VeryFast`), skrypt (SP do x10). Zachowują się jak zwykła prędkość: ten sam algorytm czasu
  (interwał + nadrabianie), limit 101 tików na wywołanie, więc realny sufit to około 101 / interwał tików/s plus
  koszt tika; renderuje się nadal co najwyżej co 1000 ms (`NoRenderMaxTime`).
- Powtórka nie ma osobnego "przewiń do końca": używa tej samej prędkości oraz zapisanych savepointów
  (`fSavePoints`, `game/KM_Game.pas:3044-3049`); przy końcu powtórki `RequestHold(grReplayEnd)`
  (`game/KM_Game.pas:3209-3210`).
- Komentarz `KM_Main.pas:916` ("Could be nil in Runner") wskazuje na osobne narzędzie testowe (Runner) liczące tiki bez
  `gMain`; nie badano.

## 4. Widoczność wskaźnika

Wszystko w `TKMGamePlayInterface.UpdateClock` (`gui/KM_InterfaceGamePlay.pas:2532-2566`). Wpisy `Beta r_____` nie
dotyczą tych ustawień; `ShowGameSpeed` dodano w wydaniu starszym niż r16397 (`Changelog.txt:771`), `ShowGameTime` też
(`Changelog.txt:1694`). Zmienne: `clock` = `ShowGameSpeed` LUB powtórka LUB `aktualna <> normalna` LUB (powtórka I
`nagrana <> normalna`); normalna = `GetNormalSpeed` (SP/kampania: x1; MP/obserwator: prędkość z lobby, przed/po czasie
pokoju; `game/KM_Game.pas:1812-1823`).

| Element | Widoczny, gdy | Typ | Źródło |
|---|---|---|---|
| Obraz zegara (GUI.rxx 556-571) | `clock` | Obs | `:2539-2544` |
| Etykieta prędkości aktualnej `x<v>` | `clock`; format `'x' + FormatFloat('##0.##', v)` (x1, x3, x6, x10, x2.5) | Obs | `:2546-2547` |
| Etykieta prędkości nagranej (szara) | tylko powtórka (i `clock`, a w powtórce `clock` jest zawsze) | Obs | `:2549-2555` |
| Etykieta czasu gry | `clock` LUB `ShowGameTime` (domyślnie `False`) LUB `SHOW_GAME_TICK` (debug, w release `False`; `common/KM_Defaults.pas:164`) | Obs | `:2545` |
| Pozycja etykiety czasu | pod zegarem (`Top = 80`), a gdy zegara brak, a czas widoczny (tylko `ShowGameTime`): `Top = 8`, czyli na miejscu zegara | Obs | `:2557-2560` |
| Tryb gry | brak innego warunku poza powtórką (`IsReplay` = `gmReplaySingle`/`gmReplayMulti`; `game/KM_GameParams.pas:339-342`); misja SP, kampania, MP, obserwator: te same reguły. Edytor map: x1 zawsze (`game/KM_Game.pas:1874-1879`) | Obs | `:2538-2542` |

Wnioski:

- **Czas przy x1**: widoczny tylko gdy `ShowGameTime = True` albo `ShowGameSpeed = True` (wtedy z zegarem i `x1`), albo w
  powtórce (zawsze, razem z zegarem). W zwykłej misji SP z ustawieniami domyślnymi przy x1 nie ma ani zegara, ani
  czasu; pojawiają się przy pierwszej prędkości różnej od normalnej i znikają po powrocie do x1 (F5).
- **Nie ma opcji w UI gry** dla `ShowGameSpeed`/`ShowGameTime`: występują tylko w `settings.xml` (atrybuty węzła
  `GameMisc`, `settings/KM_GameSettings.pas:481-482,675-676`) i w opisie `KaM_Remake_Settings_ini_readme.txt:30`
  (zaznaczono tylko `ShowGameTime`); żadna strona Opcji ich nie używa (grep po `src/`). Obs.
- **Kiedy przeliczana jest widoczność**: nie co klatkę, tylko przy wywołaniu `UpdateClockUI`: zmiana prędkości
  (`SetSpeedActualValue`, `SetSpeedGIP`; `game/KM_Game.pas:1863,1915`), wczytanie powtórki (`:2564`), zmiana ustawienia
  graczy MP (`KM_InterfaceGamePlay.pas:3071`) i ręczne "Reload settings" w debugowym oknie (`forms/KM_FormMain.pas:663`).
  Zmiana `ShowGameSpeed` w pliku w trakcie gry nie działa bez jednego z tych zdarzeń. Czy start nowej gry SP wywołuje
  `UpdateClockUI` (a więc czy `ShowGameSpeed`/`ShowGameTime` działają od pierwszej klatki): niezweryfikowane, ale
  `SetSpeedActualValue` jest wywoływane przy tworzeniu gry (Int).
- **Wpływ na układ**: nakładka skryptowa przesuwa się poniżej zegara/czasu (`:2771`). Int.

### Czas pokazywany w etykiecie

| Aspekt | Ustalenie | Typ | Źródło |
|---|---|---|---|
| Źródło | `gGame.MissionTime` = `gGameParams.Tick / 24 / 60 / 60 / 10`, czyli tiki od startu misji; 10 tików = 1 s niezależnie od `Pace` | Obs | `game/KM_Game.pas:1612-1618` |
| Format | `HH:mm:ss`, godziny co najmniej 2 cyfry, bez górnego limitu: `00:05:03`, `01:00:00`, `72:12:34`. **Nie `mm:ss`** (napis `'mm:ss'` w `:858` to tylko tekst zastępczy przed pierwszą aktualizacją) | Obs | `utils/KM_CommonUtils.pas:1211-1219`; `gui/KM_InterfaceGamePlay.pas:858` |
| Zaokrąglanie | liczone przez `HoursBetween` + `FormatDateTime(':nn:ss')`, a nie przez `Trunc(t*86400)`, bo ten dawał błędy zaokrągleń (komentarz w kodzie: 3599 = "59:58"); dokładny tryb (obcięcie vs zaokrąglenie sekundy) niezweryfikowany; sekunda zmienia się co 10 tików | Int | `utils/KM_CommonUtils.pas:1215-1218` |
| Start | tik 0 = `00:00:00`; czas obejmuje czas pokoju (peacetime), nie jest od niego odejmowany | Obs | `game/KM_Game.pas:1617` |
| Odświeżanie | `UpdateState` interfejsu: co 100 ms czasu rzeczywistego (`UI_UPDATE_INTERVAL`), a więc nie zależy od prędkości; przy x10 sekunda gry zmienia się ok. 10 razy na sekundę rzeczywistą, a odczyt nie jest "poklatkowy" względem tików. Przy pauzie `UpdateState` wychodzi przed aktualizacją (`if gGame.IsPaused then Exit`), więc czas stoi. Dodatkowo natychmiastowe odświeżenie w `UpdateClock` (tylko gdy `clock`) | Obs | `gui/KM_InterfaceGamePlay.pas:4267,4283-4284,2562-2565`; `KM_Main.pas:573,601-605` |
| Inne miejsca z tym czasem | menu gry (`Label_GameTime`, odświeżane przy otwarciu menu), pasek powtórki (`mm:ss / łączny czas`), ekran wyników, pasek stanu | Obs | `:2228,4259-4263`; `gui/pages_game/KM_GUIGameResultsSP.pas:238` |

### Domyślna wartość `ShowGameSpeed`

`False` w r16397: `Attributes['ShowGameSpeed'].AsBoolean(False)` (`settings/KM_GameSettings.pas:482`), zapisywane przy
każdym zapisie ustawień (`:676`); analogicznie `ShowGameTime = False` (`:481`). Brak wpisu w pliku (świeża instalacja)
daje `False`. Wpis `Changelog.txt:771` ("add ShowGameSpeed into the settings.xml to always show game speed") jest
starszy niż sekcja `Beta r_____`, więc dotyczy też r16397.


## Niepewne / do sprawdzenia

1. `Round(2.5)` dla x10 (mnożnik 2 czy 3, interwał 20 czy 30 ms): zależy od trybu zaokrąglania; obserwowalnie bez
   znaczenia, bo liczba tików wynika z czasu.
2. `IsKeyBlockedOnPause` (`gui/KM_InterfaceGamePlay.pas`) i zachowanie F5-F8 w pauzie SP.
3. Nazwa pliku XML ustawień gry i klawiszy (nie ustalono; ścieżki zapisu w `settings/`).
4. Czy dźwięki i timery komunikatów (poza zegarem UI) są w tikach czy w czasie rzeczywistym; Runner.
