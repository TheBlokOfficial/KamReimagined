# Rysowanie widgetów UI i kursorów (KaM Remake r16397)

Referencja: `D:\Projekty\kam_remake_ref` (checkout `c24539f`). Ścieżki `path:line` dotyczą tego repo. Znaczniki: **Observable**
(widoczne dla gracza) / **Internal** (jak to robi Remake; kontekst, nie specyfikacja).

Changelog po r16397 (`Changelog.txt:17-21`, sekcja `KaM Remake Beta r_____`): trzy wpisy (łączność terenu po pędzlu ze
skryptu, błąd w powtórkach bez AI, zwierzęta blokujące jednostki). Żaden nie dotyczy renderu UI ani kursorów, więc
wszystkie ustalenia poniżej opisują zachowanie r16397 bez zastrzeżeń.

Konwencje liczb: współrzędne w pikselach ekranu, oś Y w dół. `TColor4` to `$AABBGGRR` (bajt `$FF` w pozycji R to
czerwony), np. `$FFFF00FF` = magenta (R=255, G=0, B=255) (`KM_RenderUI.pas:553`). Alfa 0..1 = bajt/255.

## 1. Przyciski, bevel, panele

### 1.1 Przycisk "3D" (`TKMButton` -> `Write3DButton`)

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Styl `bsGame` (kamień) | tło = sprite **GUI.rxx #402** | Observable | `KM_RenderUI.pas:221-223` |
| Styl `bsMenu` (metal) | tło = sprite **GUIMain.rxx #9** (komentarz w kodzie mówi "GuiMain-3", kod ma 9) | Observable | `KM_RenderUI.pas:215-219` |
| Tło | sprite próbkowany z powiększeniem 2x (1 texel = 2 px), pozycja zależna od położenia przycisku na ekranie (tekstura "ciągła" pod sąsiednimi przyciskami), współrzędne UV przycinane do prostokąta sprite'a (clamp, bez zawijania) | Observable (wniosek z UV, bez wglądu w obraz) | `KM_RenderUI.pas:231-242` |
| Fazowanie tła przy wciśnięciu | UV przesunięte o `down` (0/1) -> tło "jedzie" o pół texela | Internal (subtelne) | `KM_RenderUI.pas:231-234` |
| Fazowanie ramki 3D | 4 trapezy, fazowanie `chamfer` = **2 px**, **3 px** gdy `min(w,h) > 25` | Observable | `KM_RenderUI.pas:264` |
| Stan normalny | góra: biały alfa **0.70**; lewo: biały alfa **0.60**; prawo: czarny alfa **0.50**; dół: czarny alfa **0.40** | Observable | `KM_RenderUI.pas:262-276` |
| Stan wciśnięty (`down`=1) | kolory odwrócone: góra/lewo czarne (0.70/0.60), prawo/dół białe (0.50/0.40) | Observable | `KM_RenderUI.pas:262-263,273-276` |
| Obrazek na przycisku | `WritePicture` w (down, down), rozmiar przycisku, kotwice `[]` = wyśrodkowany; `aID=0` -> brak | Observable | `KM_RenderUI.pas:283-287` |
| Hover | biała nakładka alfa **0.15** na całym przycisku; tylko gdy `Enabled` | Observable | `KM_RenderUI.pas:292-298`, `KM_ControlsBase.pas:728-729` |
| Disabled | czarna nakładka alfa **0.50** + obrazek w pełnej jasności (domyślne `ShowImageEnabled := True`, `KM_ControlsBase.pas:656, 735`; 0.33 tylko przy `ShowImageEnabled = False`) + tekst `icGray` `$FF808080` | Observable | `KM_RenderUI.pas:301-307`, `KM_ControlsBase.pas:739-740` |
| Warunek "down" | `csOver` **i** `csDown` (zjechanie myszą poza przycisk w trakcie trzymania gasi wciśnięcie) | Observable | `KM_ControlsBase.pas:730-731` |
| Podpis (gdy `TexID=0`) | przesunięty o +1,+1 gdy wciśnięty + `CapOffset`; domyślnie wyśrodkowany w poziomie, w pionie `Height/2 - textH/2 + 2`; czcionka domyślnie `fntMetal`, kolor `icWhite` | Observable | `KM_ControlsBase.pas:652-659,742-752` |
| Dźwięk | `sfxnButtonClick` na `MouseUp`, gdy `Enabled`, `MakesSound` i `csDown` | Observable | `KM_ControlsBase.pas:711-717` |

### 1.2 Przycisk płaski (`TKMButtonFlat`, baza `TKMButtonFlatCommon`)

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Tło | `WriteBevel` (patrz 1.3) z `EdgeAlpha=1`, `BackAlpha=0.5` (można nadpisać per przycisk) | Observable | `KM_ControlsBase.pas:765-767,785`, `KM_RenderTypes.pas:22-23` |
| Hover | prostokąt wpisany 1 px od krawędzi, biały `$40FFFFFF` (alfa 0.25), gdy `Enabled` i nie `HideHighlight` | Observable | `KM_ControlsBase.pas:787-788` |
| Wciśnięcie (`csDown`) | **brak** osobnego wyglądu (żadnego przesunięcia ani odwrócenia) | Observable | `KM_ControlsBase.pas:781-812` |
| Stan zaznaczony `Down` (przełącznik) | biały obrys **1 px** na całej krawędzi (`$FFFFFFFF`) | Observable | `KM_ControlsBase.pas:808-809` |
| Obrazek | `WritePicture` wyśrodkowany w kontrolce, przesunięcie `TexOffsetX/Y`, dodatkowo **-6 px** w pionie, gdy jest podpis; kolor flagi `FlagColor` | Observable | `KM_ControlsBase.pas:800-803` |
| Disabled | obrazek 0.33 jasności; tekst `icGray`; **bez** czarnej nakładki; `fEnabledVisually` wymusza wygląd aktywny | Observable | `KM_ControlsBase.pas:803-805`, `KM_RenderUI.pas:540` |
| Podpis | wyśrodkowany, `AbsTop + Height/2 + 4 + CapOffsetY`, czcionka `fntGame` | Observable | `KM_ControlsBase.pas:764,806` |
| Dźwięk | `sfxClick` na `MouseUp` z `csDown`; `Clickable=False` blokuje klik bez przyciemnienia | Observable | `KM_ControlsBase.pas:771-778` |
| `TKMFlatButtonShape` | bevel + kolorowy prostokąt 1 px od krawędzi, hover `$40FFFFFF`, obrys 1 px biały przy `csDown` lub `Down` (uwaga: wysokość kształtu liczona z `Width - 2`, więc ma sens tylko dla kwadratów) | Observable | `KM_ControlsBase.pas:827-844` |

### 1.3 Bevel (`WriteBevel`, `TKMBevel`)

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Wypełnienie | prostokąt od (1,1) do (w-1,h-1), kolor `aColor` (domyślnie **czarny**), alfa tła | Observable | `KM_RenderUI.pas:333-337` |
| Domyślne alfy `WriteBevel` | krawędź 1.0, tło 0.5 | Observable | `KM_RenderTypes.pas:22-23` |
| Domyślne alfy kontrolki `TKMBevel` | tło **0.4**, krawędź **0.75** | Observable | `KM_ControlsBase.pas:17-18` |
| Krawędź prawa i dolna ("jasna") | linia 1 px w trybie blend `(DST_COLOR, ONE)` o kolorze `0.75*edgeAlpha`: nowy piksel = stary * (1 + 0.75*edgeAlpha) (mnożące rozjaśnienie tła, nie biała linia) | Observable | `KM_RenderUI.pas:340-349` |
| Krawędź lewa i górna ("ciemna") | linia 1 px czarna, alfa `edgeAlpha`, blend standardowy | Observable | `KM_RenderUI.pas:351-358` |
| `aEdgeAlpha = 0` | krawędzie pomijane | Observable | `KM_RenderUI.pas:340` |
| Rozmiar ujemny | nic nie rysuje | Internal | `KM_RenderUI.pas:324` |
| Tło podpowiedzi (hint) | ten sam bevel, czarny, patrz 1.7 | Observable | `KM_InterfaceDefaults.pas:377-381` |

Bevel nie używa sprite'ów ani kafelkowania; jest rysowany z prymitywów (kolor + alfa).

### 1.4 Panel i tła paneli

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| `TKMPanel.Paint` | sam nic nie rysuje; maluje potomków w kolejności dodania (późniejsze na wierzchu) i tylko widocznych | Observable | `KM_Controls.pas:1652-1663` |
| Tło paska bocznego w grze | złożone z obrazków (`TKMImage`, natywny rozmiar, kotwice domyślne `[Left, Top]`): GUI **#407** (0,0, 224x200), GUI **#554** (0,200, 224x168, tylko gdy widoczne "miecze"), potem GUI **#404** powtórzony pionowo co 400 px (6 sztuk, 224x400) w panelu kontrolek | Observable | `KM_InterfaceGamePlay.pas:847-848,1340-1342`, `KM_Defaults.pas:15` |
| Pasek boczny edytora map | #404 szerokości 284 co 200..400 px, kotwice `[Left,Top,Right]` (rozciągnięty w poziomie) | Observable (dla Map Editor, poza zakresem gry) | `KM_InterfaceMapEditor.pas:220-225` |
| Przyciemnienie pauzy / okien | `TKMBevel` na cały ekran (-1,-1,W+2,H+2) z domyślnymi alfami | Observable | `KM_InterfaceGamePlay.pas:1017,1050,1094` |
| Zegar przyspieszenia | `TKMImage` GUI #556 w (232,8), 67x65; ten sam #556 jako ikona pauzy / oczekiwania sieciowego | Observable | `KM_InterfaceGamePlay.pas:855,1018,1099` |
| Ikony wiadomości / czat / sojusznicy | GUI #495 (log wiadomości, wiadomość), #494 (czat), #496 (sojusznicy); 30x48 przy `x = 224` | Observable | `KM_InterfaceGamePlay.pas:1125,1136,1142,1151` |

### 1.5 Pasek procentowy (`WritePercentBar`) i pasek powtórki

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Rama | `WriteBevel` z domyślnymi alfami (1.0 / 0.5) | Observable | `KM_RenderUI.pas:377` |
| Wypełnienie główne | prostokąt (1,1)-(barW-1,h-1), `barW = round((w-2)*pos)+2` (min. 2 px, by wystawało spod cienia); kolor `$FF00AA26` = RGB(38,170,0) zielony | Observable | `KM_RenderUI.pas:380-384`, `KM_Defaults.pas:1019` |
| Wypełnienie dodatkowe ("seam") | do `min(pos, seam)`, kolor `$FFBBAA00` = RGB(0,170,187); pionowa biała kreska 1 px w `round(seam*(w-2))+1`, pominięta gdy `seam >= 1` | Observable | `KM_RenderUI.pas:386-398`, `KM_Defaults.pas:1020` |
| Cień | czarna alfa 0.5, 2 px na górze i lewej wewnątrz ramki | Observable | `KM_RenderUI.pas:400-409` |
| Pasek powtórki | ta sama konstrukcja; zielony `$FF00AA26` przed końcem pokoju, potem niebieski `$FFBBAA00`; znaczniki żółte, wyróżniony pomarańczowy, koniec pokoju cyjan; kreski 2 px | Observable (tylko powtórki) | `KM_RenderUI.pas:416-491` |

### 1.6 Prostokąty i obrysy (`WriteShape`, `WriteOutline`)

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| `WriteShape` | wypełnienie kolorem RGBA + obrys 1 px (domyślnie przezroczysty), linia przesunięta o 0.5 px | Internal | `KM_RenderUI.pas:637-656` |
| `WriteOutline` | `LINE_LOOP` o grubości `w`, linia wycentrowana na krawędzi (`+w/2`), czyli mieści się w obrębie kontrolki | Observable | `KM_RenderUI.pas:616-633` |
| `TKMShape` | wypełnienie, potem obrys domyślnie 2 px | Internal | `KM_ControlsBase.pas:284,288-293` |

### 1.7 Podpowiedzi (hint)

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Rodzaj w grze | `hkStatic`: stały pasek przy dolnej krawędzi okna, nie przy kursorze | Observable | `KM_InterfaceGame.pas:272-275` |
| Pozycja | `Left = 224 + 35 = 259`; `Top = H - boxH - 2`; szerokość = tekst + 10; wysokość = tekst + 2; tekst przesunięty o (+5, +2) względem ramki | Observable | `KM_InterfaceGame.pas:260-263`, `KM_InterfaceDefaults.pas:611-621` |
| Tło | `TKMBevel` czarny, tło alfa **0.5**, krawędź alfa **0.5** | Observable | `KM_InterfaceDefaults.pas:377-381` |
| Czcionka | `fntOutline`, biały `icWhite` | Observable | `KM_InterfaceGame.pas:266-269`, `KM_InterfaceDefaults.pas:589` |
| Opóźnienie | brak: dla `hkStatic` podpowiedź pojawia się od razu po najechaniu na kontrolkę z niepustym `Hint`; znika natychmiast po zjechaniu | Observable | `KM_InterfaceDefaults.pas:428-431,443-454` |
| Kolejność rysowania | po całym drzewie kontrolek (na wierzchu) | Observable | `KM_InterfaceDefaults.pas:663-666` |
| Rodzaje `hkControl` (nad kontrolką, tło czarne alfa 0.7, padding 8) i `hkTextNotFit` (listy) | tylko menu i listy; w grze nieużywane | Internal (poza zakresem HUD gry) | `KM_Controls.pas:454`, `KM_InterfaceDefaults.pas:594-644` |
| Podpowiedź ukryta przy najechaniu na obiekt świata | `ResetHint` w `MouseMove`, gdy kursor nie jest nad kontrolką | Observable | `KM_InterfaceGamePlay.pas:3750-3760` |

## 2. Rysowanie obrazków (`WritePicture`, `TKMImage`)

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Id 0 lub poza zakresem | nie rysuje | Observable | `KM_RenderUI.pas:500-501` |
| Rozmiar | natywny rozmiar sprite'a (`PxWidth` x `PxHeight`), chyba że kotwice rozciągają | Observable | `KM_RenderUI.pas:505-506` |
| Kotwice poziome | `Left+Right`: rozciągnięcie na szerokość; `Left`: przy lewej; `Right`: przy prawej (`offX = W - w`); brak: wyśrodkowanie `(W - w) div 2` | Observable | `KM_RenderUI.pas:509-519` |
| Kotwice pionowe | analogicznie z `Top`/`Bottom` | Observable | `KM_RenderUI.pas:521-530` |
| Domyślne kotwice `TKMImage` | `[Left, Top]` (natywny rozmiar od lewego górnego rogu, bez przycinania do kontrolki) | Observable | `KM_ControlsBase.pas:117,478` |
| `ImageStretch` / `ImageCenter` | wszystkie cztery kotwice / pusty zbiór | Internal | `KM_ControlsBase.pas:510-519` |
| Kafelkowanie (`Tiled`) | sprite w natywnym rozmiarze, siatka wyśrodkowana w kontrolce, `cols = W div w + 1`, `rows = H div h + 1`, kafle od `-n div 2` do `n div 2`; bez `ClipToBounds` kafle wychodzą poza kontrolkę | Observable | `KM_ControlsBase.pas:542-554` |
| `ClipToBounds` | płaszczyzny odcinające GL (X: plany 0-1, Y: 2-3), stos z przecięciem obszarów | Internal | `KM_RenderUI.pas:83-202`, `KM_ControlsBase.pas:534-538` |
| Warstwa bazowa | tekstura sprite'a, kolor (1,1,1); wyłączony (`Enabled=False`) -> (0.33,0.33,0.33) | Observable | `KM_RenderUI.pas:538-546` |
| Kolor gracza (flaga) | druga warstwa (atlas maski `Alt`) rysowana na wierzchu kolorem `aColor`; wyłączona -> kolor / 768 na kanał (czyli 1/3 jasności); domyślnie magenta `$FFFF00FF`. Tylko sprite'y z maską (GUI.rxx ma `TeamColors: True`, GUIMain nie) | Observable | `KM_RenderUI.pas:548-562`, `KM_ResTypes.pas:325-326` |
| Podświetlenie `aLightness` (jasność > 0) | druga warstwa tej samej tekstury w blendzie addytywnym `(SRC_ALPHA, ONE)`, kolor (L,L,L): dodaje L*kolor sprite'a | Observable | `KM_RenderUI.pas:564-575` |
| Przyciemnienie (`aLightness` < 0) | blend `(SRC_ALPHA, ZERO)`, kolor `1-|L|`: sprite przemnożony przez `1-|L|`, zastępuje piksel (przezroczyste texele stają się czarne, wniosek z blendu) | Observable (wniosek z blendu) | `KM_RenderUI.pas:568-575` |
| Podświetlenie obrazka | `L = Lightness + HighlightCoef * ((HighlightOnMouseOver i kursor nad) + Highlight)`, **`HighlightCoef` domyślnie 0.4** | Observable | `KM_ControlsBase.pas:540,481`, `KM_ControlsTypes.pas:17` |
| `Highlight` + hover | sumują się (do 0.8) | Observable | `KM_ControlsBase.pas:540` |
| `TKMImageStack` (formacja) | siatka N sprite'ów (#`TexID1`, wyróżniony #`TexID2`) w `columns` kolumnach, skala z zachowaniem proporcji, min 8x6 px, wyśrodkowana | Observable | `KM_ControlsBase.pas:577-619` |

## 3. Kursory

### 3.1 Mechanizm

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Kursor jest kursorem **systemowym (OS)**, nie rysowanym przez grę | z RGBA sprite'a w GUI.rxx budowany jest `HICON` (`CreateIconIndirect`) i wpisywany do `Screen.Cursors`; wybór przez `Screen.Cursor := id` | Internal | `KM_System.pas:84-171`, `KM_System.pas:77-81` |
| Przezroczystość | binarna: alfa piksela = 0 -> przezroczysty, inaczej w pełni kryjący (brak półprzezroczystych brzegów) | Observable | `KM_System.pas:137-140` |
| Hotspot | `max(-pivot + offset_ręczny, 0)` osobno X i Y; `pivot` pochodzi z RXX (znaczenie znaku: wniosek ze wzoru, niezweryfikowane na danych), `offset_ręczny` ze stałych poniżej ("measured manually") | Observable | `KM_System.pas:148-150` |
| Brakujący sprite | kursor pominięty, bez wyjątku (`CURSOR_SPRITE_INDEX >= Length(Size)`) | Internal | `KM_System.pas:123-125` |
| Kursor niewidoczny (`kmcInvisible`) | bitmapa 1x1, maska "pełna", hotspot (0,0); komentarz: musi stać na obecnej pozycji w enumie, inaczej pojawia się kropka 1 px podczas wyboru kierunku | Internal | `KM_ResTypes.pas:226-235`, `KM_System.pas:113-120` |
| Animowany kursor `kmcAnimatedDirSelector` | **spoza RXX**: plik `data/cursors/cur1.ani`, 35x36, ładowany `LoadImage`; dodatek Remake'a (kręcące się kółko "oczekiwania"), brak w oryginale | Observable (nie z oryginalnych zasobów, patrz Open questions) | `KM_System.pas:92,177-193`, `KM_GameApp.pas:705`, `Changelog.txt:913` |

### 3.2 Lista kursorów, sprite'y GUI.rxx i hotspoty

Kolumny "ręczny offset" to stałe `CURSOR_OFFSET_X/Y` (`KM_System.pas:89-90`), sprite to `CURSOR_SPRITE_INDEX`
(`KM_ResTypes.pas:241-245`). Efektywny hotspot = `max(-pivot + offset, 0)`; wartości `pivot` leżą w GUI.rxx (nie
odczytane, Open questions).

| Kursor (enum) | Sprite GUI.rxx | Offset ręczny X,Y | Kiedy używany (r16397) | Źródło użycia |
|---|---|---|---|---|
| `kmcDefault` | **1** | 0,0 | domyślny; nad kontrolkami, w trybie stawiania dróg, bez zaznaczenia | `KM_InterfaceGamePlay.pas:3755-3756,3815-3819,3867-3868` |
| `kmcInfo` | **452** | 0,9 | nad własną (lub sojuszniczą dozwoloną) jednostką/budynkiem; w powtórce i trybie obserwatora nad dowolną | `KM_InterfaceGamePlay.pas:3839-3850` |
| `kmcAttack` | **457** | 20,10 | zaznaczona własna grupa (SP/MP), wróg pod kursorem na odkrytym polu | `KM_InterfaceGamePlay.pas:3853-3860` |
| `kmcJoinYes` | **460** | 0,18 | tryb łączenia grup: ta sama własna grupa typu, jednostka nie w grupie | `KM_InterfaceGamePlay.pas:3825-3833` |
| `kmcJoinNo` | **450** | 0,20 | tryb łączenia grup: pozostałe przypadki | `KM_InterfaceGamePlay.pas:3834-3835` |
| `kmcEdit` | **453** | -8,44 | nad polem tekstowym (`TKMEdit`) | `KM_Controls.pas:2025-2026` |
| `kmcDragUp` | **449** | 9,13 | nad `TKMDragger` (uchwyt przeciągania, np. rozmiar panelu) | `KM_Controls.pas:2028-2029` |
| `kmcBeacon` | **456** | 0,28 | tryb stawiania sygnału (beacon), również nad minimapą | `KM_InterfaceGamePlay.pas:3335,3744` |
| `kmcDrag` | **451** | 0,0 | przeciąganie mapy (drag-scroll; mysz ograniczona do okna), także Map Editor | `KM_InterfaceGame.pas:407` |
| `kmcInvisible` | brak (1x1 przezroczysty; stała 999 nieużywana) | 0,0 | wybór kierunku grupy | `KM_InterfaceGamePlay.pas:3696,3784` |
| `kmcPaintBucket` | **661** | 27,28 | tylko Map Editor | `KM_InterfaceMapEditor.pas:1291` |
| `kmcScroll0` (góra) | **4** | 8,0 | scroll krawędzią ekranu | `KM_Viewport.pas:363-367` |
| `kmcScroll1` (góra-prawo) | **7** | 17,0 | j.w. | j.w. |
| `kmcScroll2` (prawo) | **3** | 17,8 | j.w. | j.w. |
| `kmcScroll3` (dół-prawo) | **9** | 17,17 | j.w. | j.w. |
| `kmcScroll4` (dół) | **5** | 8,17 | j.w. | j.w. |
| `kmcScroll5` (dół-lewo) | **8** | 0,17 | j.w. | j.w. |
| `kmcScroll6` (lewo) | **2** | 0,8 | j.w. | j.w. |
| `kmcScroll7` (góra-lewo) | **6** | 0,0 | j.w. | j.w. |
| `kmcDir0`..`kmcDir7`, `kmcDirNA` | **511..518**, **519** | patrz 3.3 | wskaźnik kierunku grupy | `KM_ResTypes.pas:243` |

Wszystkie wpisy: **Observable** (wybór sprite'a i warunek użycia widoczne dla gracza); sam mechanizm w 3.1 jest Internal.
Nazwy kierunków scrolla (góra, lewo itd.) to wniosek z mapowania bitów w `KM_Viewport.pas:459-463` i z wartości hotspotu
(punkt zaczepienia na krawędzi, w którą wskazuje strzałka).

Scroll krawędzią (**Observable**): strefa **4 px** (`SCROLL_FLEX`) od krawędzi **ekranu monitora** (granice ekranu, nie
okna); bity: 1=lewo, 2=góra, 4=prawo, 8=dół; mapowanie na kursor: lewo(1)->`Scroll6`, góra(2)->`Scroll0`,
góra-lewo(3)->`Scroll7`, prawo(4)->`Scroll2`, góra-prawo(6)->`Scroll1`, dół(8)->`Scroll4`, dół-lewo(9)->`Scroll5`,
dół-prawo(12)->`Scroll3`; kombinacje sprzeczne (5,7,10,11,13-15) -> `Default`
(`KM_Viewport.pas:360-367,474-484`). Klawiszowy scroll bez kursora krawędziowego nie zmienia kursora (`I=0`).
Kursor scrolla jest zerowany do `Default`, gdy scroll ustanie (`KM_Viewport.pas:437-438,485-486`).

Priorytet w grze (**Observable**): nad kontrolką UI kursor = `Default` (poza `Edit`/`DragUp`); tryb beacon wymusza `Beacon`
nawet nad kontrolkami; wybór kierunku wymusza `Invisible`; tryb budowy (`gCursor.Mode <> cmNone`) wymusza `Default`; scroll
krawędzią nie jest nadpisywany przez `Default` (`KM_InterfaceGamePlay.pas:3739-3868`).

### 3.3 Selektor kierunku grupy (`kmcDir*`, obrazek zamiast kursora)

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Rysowanie | podczas wyboru kursor OS jest niewidoczny, a **grę rysuje `TKMImage` 35x36** w `Panel_Main` (rysowany na wierzchu), pozycja = punkt wciśnięcia + pivot sprite'a | Observable | `KM_InterfaceGamePlay.pas:874,2822-2828,3696` |
| Mapowanie kierunku -> sprite | `dirNA`->**519**, `dirN`->**511**, `dirNE`->512, `dirE`->513, `dirSE`->514, `dirS`->515, `dirSW`->516, `dirW`->517, `dirNW`->**518** | Observable | `KM_ResCursors.pas:26-27`, `KM_Points.pas:8`, `KM_ResTypes.pas:243` |
| Przesunięcie obrazka | surowy (ze znakiem!) `Pivot` sprite'a z RXX; **bez** `max(...,0)` i bez ręcznych offsetów z 3.2 | Observable | `KM_ResCursors.pas:37-41` |
| Ręczne offsety `Dir0..7, NA` (X,Y) | wpływają tylko na wersję OS-ową kursora, nieużywaną w grze: (0,0), (1,-1), (1,0), (1,1), (0,1), (-1,1), (-1,0), (-1,-1), (0,0) | Internal | `KM_System.pas:89-90` |
| Kierunek z ruchu myszy | `KMGetDirection(dx, dy, 20)`: środek o promieniu **20 px** = `dirNA` | Observable | `KM_Defaults.pas:510`, `KM_InterfaceGamePlay.pas:3781` |
| Ograniczenie ruchu | mysz trzymana w kole o promieniu **32 px** wokół punktu wciśnięcia (wymuszane `SetCursorPos`, +2 px tolerancji); kursor ograniczony do okna (`ClipCursor`) | Observable | `KM_Defaults.pas:509`, `KM_InterfaceGamePlay.pas:3685-3690,3770-3778` |
| Po zwolnieniu | mysz wraca na punkt wciśnięcia, kursor `Default`, obrazek ukryty | Observable | `KM_InterfaceGamePlay.pas:2837-2847` |
| Start wyboru | tylko gdy grupa może dojść do klikniętego pola; inaczej dźwięk `sfxCantPlace` | Observable | `KM_InterfaceGamePlay.pas:3680-3699` |

## 4. Skala UI i rozmiar piksela

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Rzutowanie 2D | `glOrtho(0, ScreenX, ScreenY, 0)`: 1 jednostka = 1 piksel okna, **brak skali UI** | Observable | `KM_Render.pas:209` |
| Wyszukiwanie ustawień skali | brak identyfikatorów `UIScale`/`GuiScale` w `src` | Internal (wynik grepa) | grep `src` |
| Układ gry | `Panel_Main` = rozmiar okna; pasek boczny zawsze **224 px** z lewej, przyklejony do lewej-góry; elementy dolne/prawe liczone od `Panel_Main.Height/Width` | Observable | `KM_InterfaceDefaults.pas:160,390-394`, `KM_Defaults.pas:15`, `KM_InterfaceGamePlay.pas:1125` |
| Układ menu | zaprojektowany na **1024x768**; `Panel_Menu` o tym rozmiarze wyśrodkowany w większym oknie (wysokość obcięta do `min(okno, 768)`) | Observable | `KM_Defaults.pas:25-26`, `KM_InterfaceMainMenu.pas:118,236` |
| Rozdzielczość domyślna | `max(1024, szerokość ekranu)` x `max(768, wysokość ekranu)` | Observable | `KM_MainSettings.pas:100-101` |
| Filtrowanie tekstur UI | `GL_NEAREST` dla GUI/GUIMain (liniowe tylko opcjonalnie dla Trees/Houses/Units i domyślnie wyłączone) | Observable | `KM_ResSprites.pas:1448-1450`, `KM_Defaults.pas:204` |
| Współrzędne | całkowite (`SmallInt`/`Integer`) w pikselach; połówki piksela (0.5) tylko dla linii obrysów | Internal | `KM_RenderUI.pas:44-60` |
| Wniosek dla wysokich DPI | Remake nie skaluje UI; przy 4K UI jest mały (changelog wspomina poprawki menu dla 4K, nie skalę) | Observable (wniosek) | `Changelog.txt:1167` |

## 5. Archiwa RXX i mapowanie id

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Enum | `TRXType = rxTrees, rxHouses, rxUnits, rxGui, rxGuiMain, rxCustom, rxTiles` | Internal | `KM_ResTypes.pas:266-274` |
| Pliki | `Trees`, `Houses`, `Units`, `GUI`, `GUIMain`, `Custom`, `Tileset` | Internal | `KM_ResTypes.pas:322-328` |
| UI potrzebuje | **GUI.rxx** (`rxGui`, `TeamColors: True`, ładowany z kanałem alfa) i **GUIMain.rxx** (`rxGuiMain`, bez masek, tylko menu); `rxCustom` tylko mapy kampanii; HUD gry używa wyłącznie `rxGui` (+ czcionki, poza zakresem) | Observable | `KM_ResTypes.pas:325-327`, `KM_ResSprites.pas:1927-1938` |
| Domyślny `RX` kontrolek | `rxGui` (`TKMImage`, `TKMButtonFlat`, `TKMImageStack`) | Internal | `KM_ControlsBase.pas:116,201,139` |
| Id sprite'a | numer 1-bazowy w archiwum; **0 = brak obrazka** (nie rysuje się) | Observable | `KM_RenderUI.pas:500`, `KM_ControlsBase.pas:487` |
| Tło przycisków | GUI #402 (gra), GUIMain #9 (menu) | Observable | `KM_RenderUI.pas:217-223` |
| Wszystkie kursory | GUI.rxx (ids z 3.2, max 661) | Observable | `KM_ResTypes.pas:239-245` |
| Atlas masek | sprite z maską ma drugą teksturę (`Alt`) z kanałem koloru gracza | Internal | `KM_RenderUI.pas:549-562` |
| Rozmiar i pivot | `PxWidth/PxHeight` z `gGFXData[rx, id]`, `Pivot` z RXX (używany tylko do kursorów) | Internal | `KM_RenderUI.pas:505-506`, `KM_System.pas:149-150` |

## Open questions

1. **Wartości `Pivot` kursorów** (GUI.rxx #1-9, 449-461, 511-519, 661): niezbędne do policzenia efektywnych hotspotów;
   do odczytu z naszego importera RXX (w kodzie Remake'a nie są zapisane).
2. **Rozmiar sprite'a GUI #402 i GUIMain #9** oraz sposób wypełnienia tła przycisku większego niż sprite (UV przycinane
   do prostokąta sprite'a: czy rozciąga się ostatni texel, czy tekstura kończy się brzegiem?). Wymaga porównania obrazów
   z Remake'a lub eksperymentu.
3. **Powiększenie 2x tła przycisku** (`/2` w UV): potwierdzić wizualnie na zrzucie z Remake'a, że tło jest istotnie
   powiększone, a nie tylko przesunięte.
4. **Kursor animowany `cur1.ani`** to dodatek Remake'a spoza oryginalnych zasobów (zasada "bez nowej grafiki"): wymaga
   decyzji, czy w ogóle go dublujemy (w stanie oczekiwania wystarczy `Default`). Nie ma go w GUI.rxx.
5. **Kursor w naszym silniku**: OS-owy (np. kursor z RGBA + hotspot na poziomie okna) czy rysowany sprite'em w
   pętli renderu; Remake używa OS, ale nie przekazuje przy tym półprzezroczystości. Do ADR-u (poza zakresem researchu).
6. **Podpowiedzi w menu** (`hkControl`, `hkTextNotFit`) pominięte jako nieużywane w HUD gry; do uzupełnienia, jeśli
   zakres UI obejmie menu.
7. **Czcionki** (`fntOutline`, `fntGame`, `fntMetal`, `fntGrey`) i `WriteText` zbadane osobno.
8. **Dźwięki UI** (`sfxClick`, `sfxnButtonClick`, `sfxCantPlace`): tylko nazwy, brak mapowania na pliki.
9. Czy `TKMDragger` jest używany w HUD gry (kursor `DragUp`); nie sprawdzano.
