# KaM Remake: układ panelu bocznego w grze i skalowanie UI do rozdzielczości

Ścieżki `src/...` dotyczą repo referencyjnego (r16397, checkout `c24539f`). Wzorzec: wydanie r16397. Wpisy `Changelog.txt` po r16397 (sekcja `KaM Remake Beta r_____`, l. 17-21): terrain connectivity po pędzlach ze skryptu, replay bez AI, zwierzęta blokujące jednostki. **Żaden nie dotyczy układu UI** (zweryfikowane czytając wpisy).

Oznaczenia: **Obs** = obserwowalne, **Int** = wnętrze Remake'a. Współrzędne w pikselach ekranu, układ (0,0) = lewy górny róg okna (obszar kliencki). Kamera, TopPad i szerokość 224: [camera.md](camera.md), nie powtarzam.

Konwencja `GUI.rxx`: wszystkie id poniżej to `rxGui` (domyślny rx konstruktora `TKMImage`/`TKMButton` z ID, `KM_InterfaceGamePlay.pas:847`, `:1346`). Rozmiary sprite'ów w paczce nie są czytelne z kodu (binarny `GUI.rxx`); podane rozmiary to rozmiary kontrolek z kodu. Obraz jest rysowany w **natywnym rozmiarze sprite'a** (domyślne kotwice lewo+góra, bez rozciągania: `render/KM_RenderUI.pas:508-530`, `controls/KM_ControlsBase.pas:556`), więc rozmiar kontrolki = rozmiar sprite'a tylko jeśli autorzy je zgrali (unverified).

## 1. Skład panelu bocznego od góry do dołu

### 1.1 Warstwy tła (Obs układ; Int konstrukcja)

Wszystkie dzieci `Panel_Main` (pełne okno, `KM_InterfaceDefaults.pas:160`, `Resize` ustawia `Panel_Main.Width/Height := okno`, `:390-394`). Kolejność tworzenia = kolejność rysowania (późniejsze na wierzchu).

| Warstwa | Sprite (GUI.rxx) | x, y | Rozmiar kontrolki | Źródło |
|---|---|---|---|---|
| `Sidebar_Top` | **407** | 0, 0 | 224 × 200 | `KM_InterfaceGamePlay.pas:847` |
| `Sidebar_Middle` ("miecze") | **554** | 0, 200 | 224 × 168 | `:848` |
| `MinimapView` | (rysowana z mapy, nie sprite) | **10, 10** | **176 × 176** | `:850` |
| `Panel_Controls` (kontener stron i dolnego tła) | - | 0, **368** (domyślnie) | 224 × (okno.H − Top) | `:1336`, ustawiany w `Resize` `:995-996` |
| `Sidebar_Bottom[0..5]` (dzieci `Panel_Controls`) | **404** | 0, 400·I (względem `Panel_Controls`) | 224 × 400 każdy | `:1340-1342` |

**Obs, rozciągnięcie na wyższe okna:** nic nie jest rozciągane. Górne 368 px (top 200 + miecze 168) ma stały rozmiar; reszta wysokości jest **wypełniona kafelkowaniem sprite'a 404 pionowo**: 6 kopii co 400 px, "żeby pokryć maks. 1534x2560 (pionowo)" (komentarz `:1339`). Pokrycie: 6·400 = 2400 px poniżej `Panel_Controls.Top`. Tło szerokości jest stałe 224 px; panel jest przyklejony do lewej krawędzi i do góry, a na każdej wysokości zajmuje całą wysokość okna. (Czy `Panel_Controls` przycina dzieci wystające poza dół okna: unverified, nie ma to znaczenia dla widoku, bo wystaje poza ekran.)

**Obs, "miecze" (Sidebar_Middle) znikają na niskich oknach:** `Resize` pokazuje je tylko gdy `Panel_Main.Height >= 750` (`PANEL_MIN_HEIGHT = 750`, `:976,983-984`). Pozycja `Panel_Controls.Top` (`:995`):

| Wysokość okna (klient) | Miecze | `Panel_Controls.Top` | Wyprowadzenie |
|---|---|---|---|
| ≥ 750 | widoczne | **368** | `200 − 10 + (10 + 168)` |
| < 750 (min. 720) | ukryte | **190** | `200 − 10` |

Komentarz w kodzie: "Needs to be -10 when the swords are hidden so it fits 1024x576" (`:994`). Przy < 750 kafel 404 zaczyna się 10 px nad dolną krawędzią `Sidebar_Top` (y = 190 < 200) i, jako późniejszy w kolejności, zasłania tamte 10 px (Int, wynika z kolejności tworzenia; czy sprite 407 ma tam przezroczystość lub spasowany brzeg: unverified).

### 1.2 Minimapa (Obs)

- Prostokąt **x 10..186, y 10..186** (176 × 176), `TKMMinimapView.Create(fMinimap, Panel_Main, 10, 10, 176, 176)` (`:850`). Tło 407 sięga do y=200, szerokość 224, więc po prawej zostaje 38 px, po dole 14 px ramki (rozmieszczenie ozdobnej ramki w sprite'ie: unverified).
- LPM przeciąga widok (`OnMinimapChange`), PPM `Minimap_RightClick`, `OnMinimapClick` stawia sygnał (beacon) (`:851-853`). Minimapa odświeżana co 10 ticków (`aGlobalTickCount mod 10 = 0`, `:4270-4271`).
- Wyłączana w kinematografii (`:1519`).

### 1.3 Zakładki i pasek tytułu (wewnątrz `Panel_Controls`, `:1345-1356`)

| Kontrolka | Sprite | x, y (względem `Panel_Controls`) | Rozmiar | Y bezwzględne (miecze / bez) |
|---|---|---|---|---|
| `Button_Main[tbBuild]` | **439** | `TB_PAD + 46·0` = **9**, 4 | 42 × 36 | 372 / 194 |
| `Button_Main[tbRatio]` (rozdział towarów) | **440** | **55**, 4 | 42 × 36 | j.w. |
| `Button_Main[tbStats]` | **441** | **101**, 4 | 42 × 36 | j.w. |
| `Button_Main[tbMenu]` | **442** | **147**, 4 | 42 × 36 | j.w. |
| `Button_Back` (zamiast 4 zakładek na podstronie) | **443** | 9, 4 | 42 × 36 | j.w. |
| `Label_MenuTitle` (tytuł podstrony) | - (`fntMetal`, wyrównanie w lewo, pion: środek, zawijanie) | 54, 4 | 138 × 36 | j.w. |

- Id przyciskiem: `439 + Byte(T)`, enum `TKMTabButtons = (tbBuild, tbRatio, tbStats, tbMenu, tbNone)` (`:32`), więc kolejność **Build, Ratios, Stats, Menu**. Styl przycisku `bsGame`. Zakładka x-krok 46 px (42 + 4 odstępu), `TB_PAD = 9` (`KM_InterfaceGame.pas:94`).
- Podpowiedzi (Obs): `TX_MENU_TAB_HINT_BUILD / _DISTRIBUTE / _STATISTICS / _OPTIONS`, dla Back `TX_MENU_TAB_HINT_GO_BACK` (`:1327-1352`). Tytuły stron: `TX_MENU_TAB_BUILD / _DISTRIBUTE / _STATISTICS / _OPTIONS` (`:627,634,641,652`).
- Widoczność: albo 4 zakładki, albo Back + tytuł (`Flip4MainButtons`, `:591-598`).

### 1.4 Obszar stron (Obs)

| Strona | Pozycja względem `Panel_Controls` | Rozmiar | Źródło |
|---|---|---|---|
| Menu (`Panel_Menu`) | (9, **44**) | 180 × 332 | `KM_InterfaceGamePlay.pas:1378` |
| Jednostka/oddział (`Panel_Unit`) | (9, 44) | 180 × 400 | `pages_game/KM_GUIGameUnit.pas:102` |
| Dom (`Panel_House`) | (9, 44) | 180 × 332 | `pages_game/KM_GUIGameHouse.pas:182` |
| Budowa, Rozdział, Statystyki, Zapis, Wczytywanie, Wyjście, Ustawienia | tworzone w `Panel_Controls` tą samą konwencją (nie czytałem rozmiarów każdej, unverified) | szerokość `TB_WIDTH = 180` | `KM_InterfaceGame.pas:95` |

Obszar stron zaczyna się **44 px pod górą `Panel_Controls`**, szerokość 180 px od x = 9 do 189 (po 35 px marginesu po prawej do 224). Bezwzględnie: y = **412** (okno ≥ 750) albo **234** (okno < 750). Dostępna wysokość strony to `okno.H − 412` (lub `− 234`); np. 768 → 356 px, 1080 → 668 px, 720 → 486 px. `Panel_Menu` (332) i `Panel_House` (332) mają stałą wysokość, więc na niskich oknach najwyższą stroną jest `Panel_Unit` (400 px, mieści się od H ≥ 812 z mieczami lub H ≥ 634 bez; w praktyce treść jednostki kończy się wcześniej, unverified).

Układ strony Menu (Obs, `:1378-1413`; współrzędne w `Panel_Menu`): Wczytaj (lub "powrót do lobby" w MP/spectate) 0,20 180×30; Zapisz 0,60; Ustawienia 0,100; Wyjdź z misji 0,160; etykieta czasu gry 0,198 + wartość 0,218; etykieta mapy 0,240 + nazwa -3,260; odtwarzacz muzyki `PANEL_TRACK_TOP` (wartość stałej nie sprawdzona) z przyciskami `<` (0,15 20×30) i `>` (160,15).

Układ panelu oddziału (`KM_GUIGameUnit.pas:135-149`, względem `Panel_Army` = (0,160) w `Panel_Unit`, siatka przycisków 56×40, krok x 62/y 46; tylko dla pełnego obrazu, nie ma być przepisywane): rząd 1 GoTo(sprite 27) / Stop(26) / Attack(25), rząd 2 RotCCW(23) / Storm(28) / RotCW(24), rząd 3 ForUp(33) / liczba (stos 43) / ForDown(32), rząd 4 (y=138, 56×34) Split(31) / Join(30) / Feed(29).

## 2. Która strona przy zaznaczeniu jednostki/oddziału i przełączanie

### 2.1 Zaznaczenie (Obs)

| Zdarzenie | Efekt | Źródło |
|---|---|---|
| LPM w trybie kursora `cmNone` na swoją/cudzą jednostkę, oddział, dom | `gMySpectator.UpdateSelect`, potem `SwitchPage(nil)` i pokazanie strony: dom `fGuiGameHouse.Show`, jednostka `ShowUnitInfo`, oddział `ShowGroupInfo` | `:3965-3994` |
| Po wywołaniu `SwitchPage(nil)` | 4 zakładki widoczne, Back/tytuł ukryte, **strona jednostki/domu pokazana pod zakładkami** (od y=44) | `:595-599,696-699` |
| Co tik (gra nie spauzowana) `UpdateSelectedObject` | wymusza stronę zgodną z `Selected` (oddział: `HidePages`+`SwitchPage(nil)`+`ShowGroupInfo`; jednostka: `HidePages`+`ShowUnitInfo`; dom: `HidePages`+`SwitchPage(nil)`+`Show`); gdy `Selected = nil` chowa stronę domu i jednostki | `:4186-4236,4273` |
| Skrót "zaznacz grupę 1-10" (hotkey) | po zaznaczeniu `SwitchPage(Button_Back)`, następnie `UpdateSelectedObject` | `:2959-2962,2978` |
| Dźwięk | przy zmianie zaznaczenia w SP/MP odgrywany głos jednostki lub oddziału | `:3981-3983,3991-3993` |

Panel oddziału zawiera `Panel_Army` (przyciski rozkazów), podmieniany na `Panel_Army_JoinGroups` w trybie łączenia i na potwierdzenie zwolnienia (`KM_GUIGameUnit.pas:313-315`).

### 2.2 Reguły `SwitchPage` (Obs)

`SwitchPage(Sender)` (`:587-701`):

1. Jeśli `Sender` to jedna z 4 zakładek, `Button_Menu_Settings` albo `Button_Menu_Quit`: **`gMySpectator.Selected := nil`** (`:601-604`). Czyli otwarcie Budowy/Rozdziału/Statystyk/Menu **odznacza** i zamyka stronę jednostki/domu.
2. Zapamiętuje, która z podstron Ustawienia/Zapis/Wczytaj była widoczna; zamykając Ustawienia zapisuje je (`SaveSettings`, `:613-614`), zamykając Zapis/Wczytaj kończy skanowanie zapisów (`:617-618`).
3. `HidePages`: chowa **wszystkie** dzieci `Panel_Controls` będące `TKMPanel` (to obejmuje Menu, Zapis, Wczytaj, Wyjście oraz panele Jednostki i Domu, bo są dziećmi `Panel_Controls`) oraz moduły Build/House/Ratios/Stats/Ustawienia (`:560-574`).
4. `Flip4MainButtons(False)` i `fOpenedMenu := tbNone`; potem wybór strony:

| Sender | Strona |
|---|---|
| `Button_Main[tbBuild]` | Budowa |
| `Button_Main[tbRatio]` | Rozdział towarów |
| `Button_Main[tbStats]` | Statystyki |
| `Button_Main[tbMenu]`, `Button_Quit_No`, albo `Button_Back` gdy poprzednia strona to Zapis/Wczytaj | Menu (po `Menu_Update`) |
| `Button_Menu_Save` / `Button_Menu_Load` | Zapis / Wczytaj (lista zapisów odświeżana) |
| `Button_Menu_Settings` | Menu + okno ustawień (`fGuiMenuOptions`) |
| `Button_Menu_Quit` | potwierdzenie wyjścia (`Panel_Quit`) |
| **cokolwiek innego** (np. `nil`, `Button_Back` z Budowy) | **`Flip4MainButtons(True)`, `fOpenedMenu := tbNone`**: wraca do widoku 4 zakładek, bez żadnej strony (`:695-699`) |

### 2.3 Co zamyka stronę jednostki (Obs)

| Co | Efekt | Źródło |
|---|---|---|
| Otwarcie zakładki Budowa/Rozdział/Statystyki/Menu, Ustawienia lub Wyjście | odznaczenie + ukrycie (p. 2.2 pkt 1, 3) | `:601-604` |
| `Selected = nil` (jednostka/oddział zginęły, dom zniszczony, zaznaczenie wyczyszczone) | strona znika na następnym `UpdateSelectedObject` (każdy niespauzowany tik) | `:4199-4203,4273` |
| Wybór innej jednostki/domu | strona podmieniona | `:3971-3994` |
| Esc (`kfCloseMenu`) | **nie** odznacza jednostki; "progresywnie" zamyka: łączenie grup, otwartą wiadomość, ustawienia, czat, sojuszników, log wiadomości, na końcu **Back** (tylko gdy widoczny, czyli na podstronie zakładki) | `:3338-3361` |
| Zwolnienie jednostki (`OnUnitDismiss`) | `Reset_Menu` = `SwitchPage(nil)` | `:1367,1577-1580` |
| Kinematografia (skrypt) | `Selected := nil`, `UpdateSelectedObject`, zamknięcie paneli poza dozwolonym menu | `:1504-1511` |
| Przegrana w MP | `SwitchPage(Button_Back)` (zamyka np. Budowę) | `:2623` |
| PPM podczas Budowy | `SwitchPage(Button_Back)` (anuluje budowę, wraca do 4 zakładek) | `:4053-4054` |

Wniosek (Obs): **brak** osobnego przycisku zamknięcia strony jednostki ani odznaczenia PPM; zaznaczenie kończy się otwarciem innej zakładki, kliknięciem w inny obiekt lub utratą obiektu. (Kliknięcie w pusty teren w trybie `cmNone`: `UpdateSelect` zajmuje się wynikiem; czy czyści zaznaczenie, nie sprawdzałem, unverified.)

## 3. Rozdzielczość i skalowanie

### 3.1 Minimum i zachowanie przy większych oknach

| Fakt | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Minimalna rozdzielczość | **1024 × 720** (klient) | Obs | `common/KM_Defaults.pas:27-28`; okno ma `Constraints.Min* = RESOLUTION_*_MIN + obramowanie` (`forms/KM_FormMain.pas:541-542`); parametry okna są przycinane do min. (`settings/KM_WindowParams.pas:135,141`) |
| "Projektowa" rozdzielczość menu | 1024 × 768 | Obs | `KM_Defaults.pas:25-26` (menu główne i strony na środku w tym rozmiarze) |
| Skalowanie UI | **brak.** Piksel UI = piksel ekranu; sprite'y w rozmiarze natywnym; pozycje stałe w px | Obs | `KM_RenderUI.pas:508-530`; brak mnożnika skali w `Resize` (`KM_InterfaceGamePlay.pas:974-1007`) |
| Szerokość panelu | zawsze 224 px | Obs | `KM_Defaults.pas:15`, `:847` |
| Co rośnie przy większym oknie | **widok mapy** (obszar x ≥ 224, cały reszta okna), wysokość kafelkowanego tła paska, położenie elementów zakotwiczonych do prawej/dołu/środka | Obs | `KM_Viewport.pas:156-166`, p. 3.2 |
| Co jest wyśrodkowane | okno statystyk końcowych (`Panel_Stats`, `MENU_DESIGN_X/Y` = 1024×768, `AnchorsCenter`, o wysokości ≤ okno), okna PlayMore (200×200 środek), MPPlayMore (400×200 środek), NetWait (cała szerokość, 400 wysokości) | Obs | `KM_InterfaceGamePlay.pas:914-915,987,1048-1053,1072-1073,1092-1097` |
| Debug: ramki projektowe | `OVERLAY_RESOLUTIONS` (domyślnie False) rysuje ramki 1024×768 i 1024×576 (od y=96) | Int | `:902-911`, `KM_Defaults.pas:151` |

### 3.2 Kamera/widok względem panelu (Obs/Int)

- Renderer używa `glViewport(0, 0, ScreenX, ScreenY)` (cały obszar okna, `render/KM_Render.pas:195`); **świat jest rysowany pod całym oknem, a panel jest rysowany na wierzchu**. Widok mapy to prostokąt `Left = ToolbarWidth(224), Top = 0, Right = szer. okna, Bottom = wys. okna` (`KM_Viewport.pas:158-164`); środek widoku na ekranie leży w `(szer/2 + 112, wys/2)` (`render/KM_RenderPool.pas:247-251`, [camera.md](camera.md) §4). Zatem prawa krawędź panelu (x=224) = lewa krawędź widocznej mapy.
- **Obs/Int, przyciąganie kamery do pikseli (zamyka otwarte pytanie z camera.md):** `ApplyTransform` zaokrągla pozycję kamery do **1/40 kafla** (`RoundToTilePixel(a) = Round(a·40)/40`, `utils/KM_Utils.pas:40-43`; użycie `render/KM_RenderPool.pas:242`), czyli do całego piksela tylko przy zoomie 1; przy zoomie z krokiem `z` px na ekranie.
- Zmiana rozmiaru okna: `TKMGamePlayInterface.Resize` (`:974-1007`) przestawia `Panel_Controls` (p. 1.1), przycina `Panel_Stats`, odświeża statystyki/spectator/pasek replay, wywołuje `fViewport.Resize` → przycięcie zoomu (camera.md §1.2). `Resize` jest też wywołane raz po utworzeniu (`:931`).

### 3.3 Co jest po prawej i u góry ekranu (lista; wszystko Obs, współrzędne względem `Panel_Main`)

| Element | Pozycja / rozmiar | Sprite / font | Kotwica | Źródło |
|---|---|---|---|---|
| Zegar prędkości (`Image_Clock`, obracany co tik: 556..571) | **232, 8**, 67 × 65 | 556 (+animacja `((id−556)+1) mod 16 + 556`) | lewo-góra | `:855,4280-4281` |
| Prędkość rzeczywista (`Label_ClockSpeedActual`) | 265, 48 (środek) | `fntMetal`, "x1" | lewo-góra | `:861` |
| Prędkość nagrana (`Label_ClockSpeedRecorded`, tylko replay) | 265, 65 | `fntGrey` | lewo-góra | `:868` |
| Czas gry (`Label_Time`) | 265, **80** gdy zegar widoczny; **8** gdy sam czas (np. opcja "pokaż czas") | `fntOutline`, `HH:mm:ss` | lewo-góra | `:858,2557-2560` |
| Widoczność zegara | gdy opcja `ShowGameSpeed`, albo replay, albo prędkość ≠ domyślnej; czas także gdy `ShowGameTime` | - | - | `:2538-2545` |
| Nakładka skryptowa (tekst) | etykieta `x=263`, `y = overlayTop + 19`, szerokość `okno − 260 − 5`; przycisk zwijania 15×15 przy (258, overlayTop+1); `overlayTop` = max(12, pod zegarem + 5, pod paskiem FOW replay) | `fntMetal` | góra + prawo (rozciąga się) | `:1238-1256,2761-2786` |
| Pasek replay (`Panel_ReplayBar`) | **320, 5**, szer. `REPLAYBAR_DEFAULT_WIDTH` (stała nie sprawdzona), 25 | - | lewo-góra | `:1165` |
| Sterowanie replay (6 przycisków 24×24 po 25 px: restart 582, pauza 583, krok 584, wznów 585, wyjdź 586, zapisz 592; + przycisk stat 669 przy x=161) | **320, 37** (8+29), 185 × 24 | - | lewo-góra | `:1205-1215` |
| Panel FOW replay / spectator | **320, 37** (replay) lub **320, 3** (spectate), 400 × 80 | - | lewo-góra | `:1175,2495` |
| Stos wiadomości (ikony 30 × 48, sprite 495, **w kolumnie przy lewej krawędzi mapy** x=**224**) | `y = okno.H − 48 − I·48` (I = 0..`MAX_VISIBLE_MSGS`) ; w MP/spectate dodatkowo −96 | 495 | lewo-dół | `:1149-1158,2419-2431` |
| Czat (30×48) | **224, okno.H − 48** | 494 | lewo-dół | `:1125` |
| Sojusznicy MP (30×48) | **224, okno.H − 96** | 496 | lewo-dół | `:1136` |
| Dziennik wiadomości (30×48) | 224, `H − 48` (− 48 gdy sojusznicy, − 48 gdy czat) | 495 | lewo-dół | `:1142,2423-2425` |
| Okno wiadomości | **224, H − 190**, 600 × 190 (tło 409, tekst 47,58 432×112; przyciski Idź/Usuń 100×24 przy 490,74 / 490,104; zamknij sprite 52 32×32 przy 524,24) | 409 | lewo-dół | `:1262-1282`, `KM_InterfaceGame.pas:199` |
| Dziennik wiadomości (panel) | **224, H − (20·`MAX_LOG_MSGS`+2 + 85)**, 600 szer. | 409 | lewo-dół | `:1296-1298` |
| Kursor kierunku rozkazu (przeciąganie PPM) | 35 × 36, sprite 519 (przy kursorze, wg kierunku) | 519 | - | `:874,2822-2827` |
| Podpowiedź (hint) | tło + tekst nad kontrolką, przycięte do okna z marginesem 2 px, odwraca się pod kontrolkę gdy brak miejsca u góry; malowana **na samym końcu** | `fntGrey`-family | - | `KM_InterfaceDefaults.pas:595-605,658-666` |
| Etykiety nad jednostkami (nazwy graczy; Alt) | w pozycji jednostki na ekranie − (0,5, 1) kafla | - | świat→ekran | `KM_InterfaceGamePlay.pas:4513-4546` |

Uwaga (Obs): prawa strona okna nie ma żadnego panelu; całe wolne miejsce zajmuje mapa, wiadomości są przy **lewej krawędzi widoku mapy** (x=224), nie przy prawej krawędzi okna. Zegar jest w **lewym górnym rogu widoku mapy** (x=232), a nie przy prawej krawędzi.

## 4. Kolejność rysowania i znaczniki w świecie

### 4.1 Kolejność klatki (Int; wynik Obs: UI zawsze na wierzchu świata)

`KM_GameApp.Render` → `gGame.Render` (`KM_GameApp.pas:1236-1258`):

| # | Krok | Źródło |
|---|---|---|
| 1 | `gRenderPool.Render`: teren (baza), plany/ogrodzenia graczy, "podświetlenie domu/debug" (`RenderBackgroundUI`), lista sprite'ów posortowana (obiekty terenu, jednostki, domy, pociski, alerty pass 0), FOW, flagi punktów zbiórki i alerty pass 1, na końcu kursor/plany ("ForegroundUI") | `render/KM_RenderPool.pas:285-365` |
| 2 | `SetRenderMode(rm2D)` | `game/KM_Game.pas:1554` |
| 3 | `fActiveInterface.Paint`: najpierw etykiety nazw w świecie (`TKMGamePlayInterface.Paint`), linie obrony (`TKMUserInterfaceGame.Paint`), potem **drzewo kontrolek `Panel_Main`** (panel boczny, minimapa, zegar, wiadomości, okna), na końcu hint | `KM_InterfaceGamePlay.pas:4503-4618`, `KM_InterfaceGame.pas:593-631`, `KM_InterfaceDefaults.pas:658-666` |
| 4 | `fGameInputProcess.Paint` | `KM_Game.pas:1560` |
| 5 | `gRender.RenderBrightness` | `KM_GameApp.pas:1260` |

Wszystko w trybie rm2D rysowane jest w pikselach ekranu, bez skalowania. Kolejność kontrolek w `Panel_Main` (Int, kolejność tworzenia): tło paska → minimapa → zegar → nakładka → kursor kierunku → panel kontrolek (z zakładkami i stronami) → NetWait → sojusznicy → czat → okno wiadomości → log → ikony wiadomości → pauza → replay → okno ustawień → PlayMore/MPPlayMore ("musi być ostatnie, żeby blokować wszystko pod spodem", `:899`) → ekran wyników → hint (`:881-936`, `KM_InterfaceDefaults.pas:176`).

### 4.2 `TKMGamePlayInterface.Paint` (to, o co pytał brief)

W r16397 `Paint` (`:4503-4619`) rysuje **tylko nazwy graczy nad jednostkami** (etykieta `Label_TeamName`, gdy `fShowTeamNames`; z `SHOW_UIDs` także UID oddziałów i domów, tryb debug); **nie rysuje żadnych znaczników zaznaczenia ani celów rozkazów.** Pozycja = `MapToScreen(FlatToHeight(pozycja jednostki − (0,5; 1)))`, rysowana tylko gdy w prostokącie okna (`:4534-4546`).

### 4.3 Znaczniki zaznaczenia i rozkazów w świecie (Obs)

| Co | Jak wygląda | Gdzie rysowane | Źródło |
|---|---|---|---|
| Zaznaczony oddział | **kolor flagi** oddziału zmienia się na **biały** (`$FFFFFFFF`), a gdy bazowy kolor gracza jest jasny (suma składowych RGB > `$240`) na **ciemnoszary** (`$FF404040`) | sprite flagi w liście sprite'ów (`AddUnitFlag`) | `units/KM_UnitGroup.pas:2058-2068,2338-2339` |
| Zaznaczona pojedyncza jednostka (obywatel) i zaznaczony dom | **nie znalazłem** w r16397 żadnego znacznika w świecie (grep `Selected` w `KM_RenderPool.pas` daje tylko punkt zbiórki; w `KM_Houses.pas` tylko promień wieży w trybie debug) | - | unverified (nie przeszukałem rendererów jednostek/domów) |
| Punkt zbiórki zaznaczonego domu (koszary, ratusz, drwale) | linia + sprite flagi od wejścia do punktu; dwa przebiegi (przed i po FOW) | świat | `render/KM_RenderPool.pas:550-561,357` |
| Podświetlenie encji (np. po kliknięciu w alert/ikonę): jednostka = okrąg 0,4 kafla w losowym kolorze z UID i cyjanowym obrysem; dom = obrys; oddział = okręgi wokół wszystkich członków; krótki czas życia | świat, na terenie | `render/KM_RenderPool.pas:370-406`; `hands/KM_HandSpectator.pas:16-17` |
| Sygnał (beacon) i alerty (atak) | sprite na terenie, tylko jeśli w prostokącie minimapy+4, pass 0 i 1 wokół FOW | świat | `game/notifications/KM_Alerts.pas:390-408` |
| Kursor budowy/drogi/pola: cyjanowy kontur kafla lub czerwony X; plan domu cyjan+czerwone X | świat, "na wierzchu wszystkiego" | `render/KM_RenderPool.pas:1649-1728` |
| Cel rozkazu oddziału (marsz/atak) | **nie ma** znacznika celu w świecie; rozkaz marszu wybiera kierunek ustawienia oddziału przeciągnięciem PPM z **kursorem kierunku** (sprite 519, 35×36, rysowany w UI przy pozycji kliknięcia, zależnie od kierunku), atak: PPM na wrogu | UI | `KM_InterfaceGamePlay.pas:2822-2834,4098-4125` |

Reguły rozkazów (Obs): PPM z zaznaczonym oddziałem własnego gracza, w trybie SP/MP, nie w trakcie łączenia grup i nie podczas stawiania sygnału: na wrogiej jednostce → atak jednostki, na wrogim domu → atak domu, w innym wypadku (jeśli wybrano kierunek) → marsz do punktu `P` w wybranym kierunku (tylko gdy `CanWalkTo`) (`:4090-4121`). Podczas Budowy PPM anuluje wybór budynku (`:4053`). PPM z koszarami/ratuszem/drwalami wyznacza punkt zbiórki/cięcia (`:4063-4086`).

## Otwarte pytania

1. **Rozmiary natywne sprite'ów** 407, 554, 404 (i ewentualne przezroczyste/ozdobne brzegi). Kod podaje rozmiary kontrolek (224×200, 224×168, 224×400); potwierdzić z `GUI.rxx` przy imporcie (nie czytam binariów).
2. Rzeczywisty układ wnętrza sprite'a 407 wokół minimapy 176×176 (prawy margines 38 px, dolny 14 px) i spasowanie 404 z dolną krawędzią 407 przy oknach < 750 px (nakładanie 10 px, p. 1.1).
3. Czy `Panel_Controls` przycina dzieci wystające poza dół okna (nie ma wpływu na widok).
4. Zaznaczenie pojedynczej jednostki i domu: brak znacznika w świecie w przeszukanym zakresie; sprawdzić renderery jednostek/domów (`AddUnit` z `aDoHighlight`, `KM_House*.Paint`) oraz czy kliknięcie w pusty teren czyści zaznaczenie (`TKMSpectator.UpdateSelect`, `hands/KM_HandSpectator.pas:~296-320`).
5. Rozmiary stron Budowa/Rozdział/Statystyki/Zapis/Wczytaj/Wyjście, wartości `PANEL_TRACK_TOP`, `REPLAYBAR_DEFAULT_WIDTH`, `MAX_VISIBLE_MSGS`, `MAX_LOG_MSGS` (stałe poza zakresem briefu).
6. Czy `Sidebar_Top`/`Sidebar_Bottom` mają przezroczystość (przeświecanie świata za panelem) - na dole panel jest kafelkowany; nie sprawdzano, czy świat pod nim jest widoczny.
7. Statystyki (`fGuiGameStats.Resize`) i spectator (`fGuiGameSpectator.Resize`) dostosowują się do wysokości; pełne reguły ("statystyki układają się w pary na wyższych ekranach", `KM_InterfaceGame.pas:149-151`, `StatPlan` 13 wierszy) poza zakresem tego raportu.
8. Edytor map ma szerszy panel (`MAPED_TOOLBAR_WIDTH = 284`, `TB_MAP_ED_WIDTH = 240`, `KM_Defaults.pas:16`, `KM_InterfaceGame.pas:96`); poza zakresem (gra, nie edytor).
