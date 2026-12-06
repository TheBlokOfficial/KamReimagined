# Zaznaczanie i rozkazy myszą w grze (KaM Remake)

Źródło: `D:\Projekty\kam_remake_ref\src` (tylko do odczytu, r16397 jako wzorzec). Status: kompletne (luki w „Otwarte pytania”). **Observable** = widoczne dla gracza, **Internal** = implementacja Remake'a. Rozkazy grupy (semantyka, szyk, walka): `unit-group-orders.md`.

Ścieżki: `IGP` = `gui\KM_InterfaceGamePlay.pas`, `IG` = `gui\KM_InterfaceGame.pas`, `SP` = `hands\KM_HandSpectator.pas`, `RP` = `render\KM_RenderPool.pas`, `SND` = `media\KM_Sound.pas`, `VP` = `gui\KM_Viewport.pas`, `PT` = `common\KM_Points.pas`, `DEF` = `common\KM_Defaults.pas`, `GIP` = `game\gip\KM_GameInputProcess*.pas`.

Zmiany po r16397 (`Changelog.txt:17-21`, sekcja `r_____`): trzy wpisy (teren po skrypcie, replay bez AI, zwierzęta blokujące jednostki) - **żadna nie dotyczy zaznaczania ani rozkazów myszą**.

## Q1 Zaznaczanie

### Co można zaznaczyć

| Obiekt | Zaznaczalny? | Źródło |
|---|---|---|
| Własna jednostka cywilna (nie wojownik) | tak, jako pojedyncza jednostka (panel jednostki, głos `spSelect`) **Observable** | `SP:277`, `IGP:3977-3984` |
| Własny wojownik | zaznaczana jest **cała grupa** (nie pojedynczy żołnierz); w grupie zapamiętany jest klikany członek (`SelectedUnit`) i to jego pokazuje panel **Observable** | `SP:288-296`; `IGP:3986-3994` |
| Wojownik jeszcze bez grupy (wychodzi z koszar) | nie da się zaznaczyć; kliknięcie spada do testu domu pod kaflem (np. koszar) **Observable** | `SP:290`, `SP:228-232` (wariant `WGroup`), `SP:299-301` |
| Własny dom | tak (panel domu) **Observable** | `SP:301-310`; `IGP:3971-3975` |
| Jednostka/dom sojusznika | tylko gdy obiekt ma `AllowAllyToSelect` (domyślnie `False`; dom: `True` dla rąk ludzkich/„CanBeHuman”; wojownik: z flagi grupy; reszta ustawiana skryptem) **Observable**; zaznaczony cudzy obiekt ma `IsSelectedMyObj = False` → brak głosów i brak rozkazów | `HandEntity.pas:95`; `Houses.pas:560`; `UnitWarrior.pas:819-822`; `SP:254-260` |
| Jednostka/dom wroga | nie (`UpdateNewSelected` zeruje wynik); stare zaznaczenie zostaje **Observable** | `SP:252-261`, `SP:312-314` |
| Zwierzęta | nie (`GetIsSelectable = False`; `UpdateSelect` bez `aAllowAnimals` zeruje) **Observable** | `Units.pas:1076-1079`; `SP:283-285` |
| Martwa/umierająca jednostka, zburzony dom, martwa grupa | nie **Observable** | `Units.pas:2434-2437`; `Houses.pas:973-976`; `UnitGroup.pas:747-750`; `SP:283,308` |
| Replay/obserwator (`umReplay`, `umSpectate`) | wszystko, także wrogowie **Observable** (poza zakresem budowy własnej gry) | `IGP:3846` |

Szczegół alianta: dla wojownika `AllowAllyToSelect` jest sprawdzane na **grupie** po przemapowaniu jednostka→grupa (`SP:288-292`).

### Test trafienia (hit-test) - **Internal**, skutek **Observable**

| Krok | Zachowanie | Źródło |
|---|---|---|
| 1 | Przy każdym ruchu myszy (`UpdateGameCursor`) liczone: pozycja zmiennoprzecinkowa na mapie, kafel `Cell = Round(Float+0.5)` przycięty do `1..MapX-1`, `1..MapY-1`, oraz `ObjectUID` | `IG:671-695` |
| 2 | `ObjectUID = GetSelectionUID(Float)`: `-1` gdy kursor nad mgłą wojny (`CheckRevelation <= FOG_OF_WAR_MIN`); inaczej pierwsza pozycja z listy renderu od **najwyższego Z** (najbliżej widza), której `SelectionRect` zawiera punkt i `UID > 0`. Sprite'y „dzieci” (np. długa pika niesiona przez chłopa) nie liczą się. Test jest więc **po prostokątach sprite'ów, nie po kaflu** **Observable** | `RP:1956-1971` |
| 3 | `HitTestCursor` (do kursora i rozkazów): jednostka o tym UID (martwa → `nil`, zwierzę → `nil`); jeśli brak, **dom na kaflu pod kursorem** (`HousesHitTest(Cell)`, zburzony → `nil`). **Jednostka ma pierwszeństwo przed domem** **Observable** | `SP:196-210` |
| 4 | `UpdateSelect` (klik): jednostka z `ObjectUID`; wojownik → jego grupa; jeśli nic → dom pod kaflem | `SP:268-310` |

- **Observable**: dom jest trafiany po **kaflu** (zajętym obszarem domu wg `HousesHitTest`), nie po sprite'cie; jednostka po sprite'cie. Mgła blokuje trafienie jednostki (ale nie sprawdzano, czy `HousesHitTest` zna mgłę - patrz Otwarte pytania).
- **Observable**: klik na kafel bez obiektu → nic się nie dzieje (zaznaczenie **zostaje**: „Don't clear the old selection unless we found something new”, `SP:312-314`).
- **Observable**: klik wroga/zwierzęcia/niezaznaczalnego obiektu → też brak zmiany zaznaczenia (wynik `nil`, ale może spaść do domu pod kaflem, `SP:299-310`).

### Moment i warunki kliku (LPM)

| Reguła | Zachowanie | Źródło |
|---|---|---|
| Przycisk | **lewy**, wykonywany przy **puszczeniu** (`MouseUp`), nie przy wciśnięciu; brak progu przeciągnięcia - zaznaczany jest obiekt pod punktem puszczenia **Observable** | `IGP:3908-3955` |
| Tryb kursora | tylko gdy `gCursor.Mode = cmNone` (nie w trakcie stawiania drogi/pola/domu/kasowania) **Observable** | `IGP:3954-3955` |
| Kafel w pełni nieodkryty (`CheckTileRevelation = 0`) | klik nic nie robi **Observable** | `IGP:3947-3953` |
| Pauza (SP/MP) | `MouseUp` kończy się przed obsługą (`IsPaused` bez `DBG_LIVE_GAME_ON_PAUSE`) - nie da się zaznaczać ani wydawać rozkazów **Observable** | `IGP:3904` |
| Nad kontrolką panelu | mysz obsługuje kontrolka, klik w świat nie zachodzi **Observable** | `IGP:3894-3902` |
| Cinematic (skrypt) | brak zaznaczania; wejście w cinematic zeruje zaznaczenie **Observable** | `IGP:3965-3966`, `1504-1507` |
| Dźwięk zaznaczenia | `spSelect` gdy zmienił się obiekt (jednostka) albo grupa **lub** klikany członek grupy (`SelectedUnit`) - kliknięcie innego żołnierza tej samej grupy znów gra głos; tylko tryb SP/MP i nie po przegranej MP; nie dla cudzych (sojuszniczych) obiektów **Observable** | `IGP:3977-3994`; `SND:742`, `701` |
| Panel | po kliku: `SwitchPage(nil)` (ukrywa przycisk Wstecz), pokazuje panel domu / jednostki / grupy | `IGP:3971-3994` |

### Odznaczanie

| Zdarzenie | Efekt | Źródło |
|---|---|---|
| Klik w puste miejsce, wroga, zwierzę | zaznaczenie zostaje | `SP:312-314` |
| Klik jednego z 4 głównych przycisków paska (Budowa, Rozdział, Statystyki, Menu) lub „Ustawienia”/„Wyjdź” w menu | `Selected := nil` | `IGP:601-604` |
| Cinematic | `Selected := nil` | `IGP:1504-1507` |
| Śmierć/zniszczenie zaznaczonego, rozwiązanie grupy | zaznaczenie zerowane (obiekt zgłasza usunięcie) lub podmieniane na grupę docelową przy łączeniu | `Hand.pas:1544-1545`; `UnitGroup.pas:1540-1542` |
| Esc (`kfCloseMenu`) | zamyka kolejno: tryb łączenia grup → komunikat → opcje → czat → sojusze → log komunikatów → `Button_Back`; **w kodzie nie ma gałęzi czyszczącej zaznaczenie** (wpis changelogu „cancel unit / house selection on Esc”, `Changelog.txt:1115`, dotyczy starszego wydania; skutek w r16397 nie ustalony, patrz Otwarte pytania) | `IGP:3338-3360` |
| Zmiana oglądanej ręki w replayu | `Selected := nil` | `IGP:1931` |

### Zaznaczanie ramką / dwuklik

- **Brak zaznaczania ramką (box/drag select)**: `MouseDown`/`MouseMove`/`MouseUp` w `IGP:3602-4130` nie mają żadnej logiki prostokąta; lewy przycisk służy tylko do kliku (i rysowania dróg/pól). **Observable**. Brak także zaznaczania wielu grup naraz - jednocześnie zaznaczony jest jeden obiekt (`gMySpectator.Selected`). Shift przy kliku w świat nie dodaje do zaznaczenia (Shift ma znaczenie tylko przy łączeniu grup i stawianiu domów, `IGP:3929`, `4008`).
- **Brak obsługi dwukliku w świecie**: w `IGP` jedyne `OnDoubleClick` to listy replay/wczytywania (`IGP:1201`, `1454`). **Observable**. „Dwuklik na centrum” istnieje tylko dla klawiszy grup (niżej).

### Klawisze zaznaczania

| Klawisz (przypisywalne, `kfSelect1..20`) | Efekt | Źródło |
|---|---|---|
| `kfSelect1..kfSelect20` → miejsca 0..19 | przypisanie / przywołanie / łączenie wg modyfikatora (niżej) | `IGP:3365-3402` |
| Ctrl + klawisz | `Selection_Assign`: zapisuje UID zaznaczonego (jednostka, dom lub grupa; inaczej `-1`) pod numerem; komenda sieciowa `gicGameHotkeySet` (zapisuje się w replayu/MP) | `IGP:2859-2875` |
| Shift + klawisz (tylko SP/MP) | `Selection_Link`: jeśli zapamiętana grupa istnieje, jest innym obiektem niż zaznaczona **i tego samego typu** (`GroupType`) → głos `spJoin` + komenda `gicArmyLink(zaznaczona → zapamiętana)` | `IGP:2878-2889` |
| sam klawisz | `Selection_Select`: przywołuje jednostkę → dom → grupę o tym UID (w tej kolejności prób); martwe/zniszczone → zaznaczenie `nil` i wyjście; ustawia chorążego grupy jako wybranego (`SelectFlagBearer`); głos `spSelect` gdy obiekt się zmienił (tylko SP/MP); zerowany stan menu (`SwitchPage(Button_Back)`) | `IGP:2892-2979` |
| ten sam klawisz **drugi raz w ≤ 700 ms** (`SELECT_TWICE_MAX_DELAY`) na tym samym obiekcie | centruje widok na obiekcie (jednostka: `PositionF`, dom: wejście, grupa: pozycja wybranego członka) - w pierwszym wciśnięciu widok się **nie** przesuwa | `IGP:2894-2905,2927,2941,2955` |
| `kfNextEntitySameType` (gdy coś zaznaczone) | `SelectNextGameObjWSameType`: następna jednostka/dom/grupa **tego samego typu i właściciela** (`GetNext*WSameType`), zaznaczenie + **centrowanie widoku**; głos `spSelect` dla jednostki/grupy (nie dla domu); kolejność „następnego” zależy od funkcji `gHands.GetNext*` (nie czytane) | `IGP:3424-3431`, `2999-3039` |
| Pozostałe pasy | w cinematic wyłączone (`InCinematic` → `Exit`) | `IGP:2908`, `3006` |

- **Observable**: 20 miejsc skrótów; zapis jest częścią stanu gry (komenda), więc skróty działają w replayu zgodnie z przebiegiem.
- **Internal**: UID-y w tablicy `fSelection` zamiast wskaźników („to avoid use of pointer counter”, `IGP:2857-2858`).

## Q2 Rozkazy myszą

### Przycisk i bramki

| Reguła | Zachowanie | Źródło |
|---|---|---|
| Przycisk rozkazu | **prawy** (PPM); LPM nigdy nie wydaje rozkazów ruchu/ataku **Observable** | `IGP:4050-4126` |
| Warunek podstawowy rozkazu grupy | zaznaczona jest **grupa** (`Selected is TKMUnitGroup`), tryb SP/MP, `not HasLostMPGame`, nie trwa łączenie grup, nie trwa stawianie sygnału (beacon) **Observable** | `IGP:4090-4094` (bramka PPM), `3659-3665` (start wyboru kierunku, dodatkowo `IsSelectedMyObj`) |
| `ArmyCanTakeOrder` | `fUIMode in [umSP, umMP] and not HasLostMPGame`; **nie sprawdza obiektu** (parametr ignorowany); używana przez kontrolki panelu grupy (przyciski), nie przez logikę kliku w świat **Internal** | `IGP:1583-1586` |
| Własność | `group.Owner = HandID` | `IGP:4099` |
| Stan grupy | `group.CanTakePlayerOrders` = `(IsRanged or not InFight) and not fBlockPlayerOrders`; melee z walczącym członkiem **nie przyjmuje** rozkazów (cicho: brak rozkazu, brak dźwięku, brak komunikatu) **Observable** | `IGP:4099`; `unit-group-orders.md` Q4 |
| Pauza | `MouseUp` zwraca przed rozkazem | `IGP:3904` |
| Zbędny PPM | PPM podczas łączenia grup anuluje tryb łączenia i **nie** wydaje rozkazu; PPM gdy stawiany beacon → `Beacon_Cancel` (rozkazu nie ma, o ile kursor nie był nad kontrolką) | `IGP:4056-4061`, `3888-3892` |
| PPM przy aktywnym oknie budowy | wraca do menu głównego (`SwitchPage(Button_Back)`) **i** dalej wykonuje rozkaz (jeśli grupa zaznaczona) | `IGP:4053-4054` |

### Rozkaz ruchu z wyborem kierunku (przytrzymanie PPM i przeciągnięcie)

Sekwencja **Observable**:

1. **PPM wciśnięty** (`MouseDown`): jeśli grupa (własna) zaznaczona i spełnione bramki z góry, sprawdzany jest obiekt pod kursorem (`HitTestCursor`): jednostka → ruch dozwolony tylko gdy właściciel jednostki jest `atAlly` względem gracza (wróg → nie zaczyna wyboru kierunku, bo zadziała atak; czy własna ręka liczy się jako `atAlly` - nie sprawdzono, Otwarte pytania 9); **dom → ruch niedozwolony** (nigdy nie zaczyna wyboru kierunku). Pusty kafel: dozwolone. | `IGP:3670-3678`
2. Jeśli dozwolone: test `group.CanWalkTo(Cell, 0)` (dowódca musi mieć trasę, `unit-group-orders.md` Q3). Przechodzi → **start wyboru kierunku**; nie przechodzi → dźwięk `sfxCantPlace` (głośność parametr 4, lokalizowany na kaflu), bez wyboru kierunku, więc i bez rozkazu przy puszczeniu. | `IGP:3680-3699`
3. Start wyboru kierunku: zapisuje pozycję kliknięcia (`fSelectingDirPosition`), `fSelectedDirection := dirNA`, zamyka kursor w oknie gry (`ClipCursor` do prostokąta klienta, tylko Windows), pokazuje **obrazek kursora kierunkowego** (kontrolka `Image_DirectionCursor`) w punkcie kliknięcia, a prawdziwy kursor systemowy robi **niewidocznym** (`kmcInvisible`). | `IGP:3684-3696`, `2822-2828`
4. **Ruch myszą z wciśniętym PPM** (`MouseMove`): `delta = pozycja − punkt kliknięcia` (piksele ekranu). Jeśli `|delta|² > (32+2)²` (`DIR_CURSOR_CIRCLE_RAD = 32`, `+2` na zaokrąglenia) → kursor systemowy jest **wymuszony z powrotem na okrąg o promieniu 32 px** (`SetCursorPos`; delta przeskalowana do 32 px). Kierunek `= KMGetDirection(deltaX, deltaY, 20)`: gdy `|delta| ≤ 20 px` (`DIR_CURSOR_NA_RAD`, ścisłe `>` dla zmiany) → `dirNA` (strefa martwa, kierunek niewskazany); inaczej **jeden z 8 sektorów po 45°** wyśrodkowanych na kierunkach kompasu, **N = w górę ekranu, zgodnie z ruchem wskazówek zegara** (wzór: kąt + 22,5°, `div 45`; E = w prawo, S = w dół, W = w lewo itd.). Obrazek kursora jest odświeżany do sprite'a danego kierunku (`kmcDir0..7`, `kmcDirNA` dla strefy martwej), z przesunięciem pivotu sprite'a. **Podczas wyboru kierunku `UpdateGameCursor` nie jest wołane** → kafel docelowy i trafiony obiekt zostają z chwili wciśnięcia PPM. | `IGP:3764-3786`; `DEF:509-510`; `PT:826-849`; `ResCursors.pas:26-48`
5. **PPM puszczony** (`MouseUp`, sekcja „Process warrior commands”, kolejność prób): (a) wróg pod kursorem → atak jednostki; (b) inaczej wrogi dom → atak domu; (c) inaczej, jeśli `fSelectingTroopDirection` i `group.CanWalkTo(P, 0)` → **ruch** `CmdArmy(gicArmyWalk, group, P, fSelectedDirection)`. `P` = kafel z chwili wciśnięcia. Na końcu zawsze `ReleaseDirectionSelector`. | `IGP:4098-4125`
6. `ReleaseDirectionSelector`: ustawia kursor systemowy z powrotem na punkt wciśnięcia (`SetCursorPos`), zwalnia `ClipCursor`, `Cursor := kmcDefault`, ukrywa obrazek kierunkowy. | `IGP:2837-2848`

- **Observable**: krótki PPM bez ruchu → `dirNA`: grupa zachowuje swój dotychczasowy kierunek (`OrderWalk`: `aDir = dirNA` → poprzedni `fOrderLoc.Dir` albo kierunek dowódcy, `unit-group-orders.md` Q1 krok 4).
- **Observable**: ruch grupy = jeden kafel docelowy dla chorążego + kierunek; miejsca pozostałych członków wylicza `OrderWalk` (`unit-group-orders.md`, `unit-placement.md`).
- **Observable**: rozkaz ruchu jest wydawany **przy puszczeniu PPM**, nie przy wciśnięciu; rozkaz ataku także przy puszczeniu, bez wyboru kierunku.
- **Observable**: ruch na kafel zajęty przez **sojuszniczą** jednostkę jest dozwolony (komentarz: „Group can walk to allies units place”); kafel zajęty przez swój dom/obcy dom – nie.
- **Internal**: przy `MouseDown` na wrogu wyboru kierunku nie ma, więc `fSelectingTroopDirection = False` i zadziała tylko atak z kroku (a)/(b) - przy braku trafienia przy puszczeniu rozkaz nie zostanie wydany (bez dźwięku).
- Reset gdy `MouseDown` zastanie niedomkniętą sesję wyboru kierunku (np. drugi przycisk): wyłącza wybór (`IGP:3639-3644`).

### Atak

| Rozkaz | Warunek | Efekt | Źródło |
|---|---|---|---|
| Atak jednostki | PPM puszczony; `HitTestCursor` = jednostka (nie zwierzę, nie martwa) i `Alliances[owner] = atEnemy` | `CmdArmy(gicArmyAttackUnit, grupa, jednostka)` + głos `spAttack` wojownika (`group.UnitType`) | `IGP:4101-4107` |
| Atak domu | brak jednostki-wroga pod kursorem; `HitTestCursor` = dom wroga | `CmdArmy(gicArmyAttackHouse, grupa, dom)` + `spAttack` | `IGP:4109-4114` |

- **Observable**: **jednostka wroga ma pierwszeństwo przed domem** (jednostka stojąca przed domem → atak jednostki). Bez wyboru kierunku, bez pętli „czy dosięgnie”: kliknięcie dowolnego wroga w polu widzenia wydaje rozkaz (semantyka dalej: `unit-group-orders.md`).
- **Internal**: sprawdzenie mgły w ścieżce rozkazu nie jest wykonywane przy `MouseUp` (tylko test trafienia: jednostka we mgle nie ma `ObjectUID`; dom ma test po kaflu - nie ustalono, czy mgła blokuje; patrz Otwarte pytania).
- **Observable**: jednostki neutralne nie istnieją - `Alliances` to `atEnemy`/`atAlly`; zwierzęta nie są celem (`HitTestCursor` je pomija).

### Rozkazy PPM z zaznaczonym domem (poza oddziałami)

| Zaznaczony dom | Efekt PPM na mapie | Źródło |
|---|---|---|
| Koszary, Ratusz (Town Hall), Drwal (Woodcutters); tryb SP/MP, nie po przegranej | jeśli `RouteCanBeMade` z punktu pod wejściem (lub kafla po lewej/prawej) do kafla kliknięcia → `gicHouseBarracksRally` / `gicHouseTownHallRally` / `gicHouseWoodcuttersCutting` z punktem; inaczej dźwięk `sfxCantPlace`. Zawsze `Exit` (żaden rozkaz oddziałowi) | `IGP:4063-4087` |

- **Internal**: gałąź nie sprawdza `IsSelectedMyObj` ani właściciela; ewentualne odrzucenie cudzego domu odbywa się w wykonawcy komend (nie czytane).

### Odmowy i brak informacji zwrotnej

| Sytuacja | Co widzi/słyszy gracz | Źródło |
|---|---|---|
| Cel PPM nieprzechodni/bez trasy (`CanWalkTo` fałsz) przy wciśnięciu PPM | dźwięk `sfxCantPlace`; kursor zostaje domyślny; bez rozkazu | `IGP:3699` |
| Grupa melee w walce | wciśnięcie PPM **nadal** zaczyna wybór kierunku (bramka `CanTakePlayerOrders` jest dopiero w `MouseUp`); po puszczeniu **cicho nic** (brak dźwięku/komunikatu); kursor przy najechaniu na wroga nadal `kmcAttack` (hover nie sprawdza `CanTakePlayerOrders`) **Observable** | `IGP:3659-3665` vs `4099`; `3853-3865` |
| Wróg/obcy dom przy wciśnięciu | brak wyboru kierunku; atak przy puszczeniu | `IGP:3673-3678` |
| Kafel w nieodkrytej mgle (`CheckTileRevelation = 0`) | kursor domyślny (nie atak); wciśnięcie PPM nie sprawdza mgły (tylko `CanWalkTo`) | `IGP:3857-3864`, `3682` |
| Cudza (sojusznicza) zaznaczona grupa | `IsSelectedMyObj = False` → wybór kierunku się nie zaczyna, rozkazu nie ma | `IGP:3665` |

## Q3 Kursory

Wybór w `MouseMove` (`IGP:3708-3869`), kolejność reguł (pierwsza pasująca wygrywa). Nazwy typu `TKMCursorImageType` (`res\KM_ResTypes.pas:230-236`): `kmcDefault, kmcInfo, kmcAttack, kmcJoinYes, kmcJoinNo, kmcEdit, kmcDragUp, kmcDir0..kmcDir7, kmcDirNA, kmcScroll0..kmcScroll7, kmcBeacon, kmcDrag, kmcInvisible, kmcPaintBucket, kmcAnimatedDirSelector`.

| # | Kontekst | Kursor | Źródło |
|---|---|---|---|
| 1 | Stawianie sygnału (beacon), także nad minimapą | `kmcBeacon` | `IGP:3739-3746` |
| 2 | Nad kontrolką panelu (nie w trakcie wyboru kierunku) | `kmcDefault` (jeśli nie scrolluje i nie `kmcEdit`/`kmcDragUp`) | `IGP:3750-3758` |
| 3 | Pauza (SP/MP) | bez zmiany (wyjście) | `IGP:3762` |
| 4 | Trwa wybór kierunku | `kmcInvisible` (system) + obrazek `kmcDir0..7` / `kmcDirNA` w punkcie wciśnięcia; zwalniane: `kmcDefault` | `IGP:3764-3786`, `2845` |
| 5 | Tryb stawiania drogi/pola/domu/kasowania (`gCursor.Mode <> cmNone`) | `kmcDefault` (kursor budowy rysowany osobno) | `IGP:3815-3821` |
| 6 | Tryb łączenia grup: najechanie na własnego wojownika tego samego typu grupy, który nie należy do zaznaczonej grupy → `kmcJoinYes`; każda inna rzecz → `kmcJoinNo` | `kmcJoinYes` / `kmcJoinNo` | `IGP:3825-3837` |
| 7 | Najechanie (poza cinematic) na obiekt własny, albo sojusznika z `AllowAllyToSelect`, albo (replay) dowolny; obiekt = `HitTestCursor` (jednostka, potem dom; niewojownik i wojownik jednakowo) | `kmcInfo` („zaznaczalne”) | `IGP:3839-3851` |
| 8 | Zaznaczona **własna grupa**, SP/MP, nie po przegranej, nie cinematic, kafel kursora odkryty (`CheckTileRevelation > 0`): wróg (jednostka lub dom) pod kursorem | `kmcAttack`; w innym przypadku `kmcDefault` | `IGP:3853-3865` |
| 9 | Wszystko inne | `kmcDefault` (o ile nie trwa przewijanie widoku) | `IGP:3867-3868` |
| 10 | Przewijanie widoku przy krawędzi ekranu (strefa `SCROLL_FLEX = 4` px od krawędzi) | `kmcScroll0..7` (8 kierunków; tabela bitowa kierunków w `VP:363-367`) | `VP:359-367` |
| 11 | Edycja pola / uchwyt suwaka | `kmcEdit`, `kmcDragUp` (ustawia kontrolka) | `IGP:3754-3755` |

- **Observable**: **nie ma osobnego kursora „idź tu” ani „odmowa/zabronione”** dla kafla ruchu: nad pustym ziemią z zaznaczoną grupą kursor to zwykły `kmcDefault`. Informacja o niedozwolonym celu to wyłącznie dźwięk `sfxCantPlace` przy wciśnięciu PPM (Q2).
- **Observable**: kursor `kmcInfo` nad własnymi jednostkami pokazuje się także gdy zaznaczona grupa (reguła 7 ma pierwszeństwo przed 8, ale nie koliduje: wróg nie spełnia 7). Najechanie na sojusznika bez `AllowAllyToSelect` → reguła 8 daje `kmcDefault`.
- **Observable**: reguła 7 używa trafienia w jednostkę/dom, więc wojownik bez grupy (wychodzący z koszar) pokazuje `kmcInfo`, mimo że kliknięcie nic nie zaznaczy (patrz Q1).
- **Internal**: `kmcAnimatedDirSelector` to animowany kursor menu (`KM_GameApp.pas:705`, menu), nie gra; `kmcPaintBucket`/`kmcDrag` poza zakresem (edytor/UI).

## Q4 Informacja zwrotna po rozkazie

| Zdarzenie | Dźwięk (nazwa) | Znacznik w świecie | Odświeżenie panelu | Źródło |
|---|---|---|---|---|
| Zaznaczenie jednostki | `spSelect` (głos typu jednostki, `PlayCitizen`) | brak znacznika na jednostce | `ShowUnitInfo` | `IGP:3977-3984` |
| Zaznaczenie grupy | `spSelect` (głos wojownika `SelectedUnit.UnitType`, `PlayWarrior`) | brak (patrz niżej) | `ShowGroupInfo` | `IGP:3986-3994` |
| Zaznaczenie domu | brak | brak | `fGuiGameHouse.Show` | `IGP:3971-3975` |
| Rozkaz ruchu | `spMove` (głos wojownika `group.UnitType`) | **brak znacznika celu w świecie**; jedyny „znacznik” to chwilowy obrazek kierunku podczas przytrzymania PPM | grupa zmienia akcje; panel bez zmiany z kliku | `IGP:4119-4120` |
| Atak jednostki/domu | `spAttack` | brak znacznika | j.w. | `IGP:4105-4113` |
| Odmowa ruchu (`CanWalkTo` fałsz) | `sfxCantPlace` w punkcie kafla (parametr 4) | brak | brak | `IGP:3699` |
| Odmowa rozkazu domu (rally/drwal bez trasy) | `sfxCantPlace` | brak | brak | `IGP:4085` |
| Łączenie grup (UI lub Shift+klawisz) | `spJoin` | brak | `Army_HideJoinMenu` jeśli bez Shift | `IGP:3927-3931`, `2886` |
| Kasowanie domu | `sfxClick` (okno potwierdzenia) lub `sfxCantPlace` (nie ma czego) | brak | `fGuiGameHouse.Show(H, True)` | `IGP:4033`, `4045` |

- **Internal**: `PlayWarrior`/`PlayCitizen` nie grają, gdy zaznaczony jest obiekt cudzy (`IsSelectedMyObj = False`, `SND:742`, `701`); wybór próbki: `FileOfWarrior(typ, dźwięk, Random(count))` - losowa wersja z kilku (`SND:758-761`; `Random`, nie `KaMRandom`, więc bez wpływu na symulację).
- **Internal**: wartość `TKMWarriorSpeech`: `spSelect, spEat, spRotLeft, spRotRight, spSplit, spJoin, spHalt, spMove, spAttack, spFormation, spDeath, spBattleCry, spStormAttack` (`res\KM_ResSound.pas:86-89`); w kliknięciach myszą użyte: `spSelect`, `spMove`, `spAttack`, `spJoin`.
- **Observable**: zaznaczona grupa ma flagę chorążego w innym kolorze: biały `$FFFFFFFF`, a gdy suma składowych RGB koloru gracza przekracza `$240`, ciemnoszary `$FF404040` (`units\KM_UnitGroup.pas:2058-2067`, użyte w `Paint` `:2289-2292`). Poza tym w renderze (`render\*`) nie ma znacznika zaznaczenia w świecie (obwódki, kółka); `gMySpectator.Selected` czytają jeszcze punkt zbiórki domów z `FlagPoint` (`RP:555-558`, `1508`) i warstwy debugowe (`RenderDebug.pas:499`, `Houses.pas:2538`). Podświetlenie `Highlight` (3 s, `SP:365`) ustawiają tylko panele statystyk/obserwatora. Pojedyncza jednostka i dom nie mają znacznika w świecie (nie przeszukano `Paint` domów).
- **Observable**: po rozkazie ruchu sam panel nie przeładowuje się z kliku; odświeżanie stanu (ikony szyku, wyszarzanie przycisków wg `CanTakePlayerOrders`, `ArmyCanTakeOrder`) robi `UpdateState` panelu (poza zakresem).

## Q5 Czas

| Co | Zachowanie | Źródło |
|---|---|---|
| Rozkazy z UI | wysyłane **od razu** w `MouseUp` jako komendy `GameInputProcess.CmdArmy(...)`; brak kolejkowania, opóźnienia ani buforowania po stronie UI | `IGP:4105`, `4112`, `4119` |
| SP | `DoTakeCommand` wykonuje komendę **natychmiast** (`ExecCommand`) i zapisuje do kolejki replaya | `GIP_Single.pas:28-33` |
| MP | komendy planowane z wyprzedzeniem `fDelay` ticków (adaptacyjne, maks. `MAX_DELAY = 32` ticków = 3,2 s) | `GIP_Multi.pas:13,42,236,272` |
| Dźwięk | graany od razu przy kliku (niezależnie od planowania w MP) | `IGP:4106` |
| Wybór kierunku | czysto UI (stan `fSelectingTroopDirection`, `fSelectedDirection`); komenda dopiero po puszczeniu PPM; brak progu czasowego | `IGP:3684-3695`, `4117-4120` |
| Dwuklik klawisza grupy | okno 700 ms | `IGP:2894` |

- **Uwaga do `unit-group-orders.md` Q3** (tabela „Różnica wobec rozkazu gracza”, wiersz „Droga”): tam „kolejka komend → wykonanie w ticku komendy” jest prawdziwe dla MP i replaya; **w SP komenda wykonuje się natychmiast przy kliku** (`GIP_Single.pas:33`), a członkowie przejmują rozkaz we własnym `UpdateState` (`unit-group-orders.md` Q1). Różnica obserwowalna dla gracza: zaniedbywalna w SP; w MP opóźnienie do 3,2 s.
- **Internal**: pozycja docelowa to kafel z `gCursor.Cell`, aktualizowany z `MouseMove`, nie z pozycji w chwili puszczenia; w czasie wyboru kierunku kafel jest „zamrożony” (bez `UpdateGameCursor`).

## Otwarte pytania

1. Czy `HousesHitTest` (kafel domu) uwzględnia mgłę? Jednostka we mgle nie ma `ObjectUID` (`RP:1962`), ale test domu idzie po kaflu (`SP:204-206`); wejście `MouseUp` odrzuca tylko kafel o `CheckTileRevelation = 0` (`IGP:3947`) przy zaznaczaniu, a przy rozkazie ataku domu nie sprawdza mgły. Nieczytane: `gHands.HousesHitTest`, `TKMHouse.HitTest`.
2. Esc (`kfCloseMenu`) a odznaczanie: kod `IGP:3338-3360` nie czyści `Selected`; `Changelog.txt:1115` twierdzi inaczej dla starszego wydania. Czy `SwitchPage(Button_Back)` pośrednio czyści zaznaczenie (np. przez `HidePages`/ukrycie paneli)? `HidePages` nie czytane.
3. Kolejność „następnego” obiektu w `SelectNextGameObjWSameType` (`gHands.GetNextUnitWSameType/HouseWSameType/GroupWSameType`) - nie czytane.
4. ~~Dokładne rozmiary i położenie `SelectionRect` sprite'ów~~ **Odpowiedziano** w sekcji „Uzupełnienie: komórka kursora i prostokąt trafienia” (B). Pozostaje do zmierzenia w grze tylko odczucie na wzgórzach (rect liczony w przestrzeni płaskiej).
5. Czy `Image_DirectionCursor` (kontrolka) ma własne rozmiary/pivot per kierunek identyczne z `CURSOR_SPRITE_INDEX`; offsety pochodzą z `Pivot` w RX (`ResCursors.pas:37-41`) - plik danych, nie czytany.
6. Dźwięki: która próbka dla jakiego `TKMWarriorSpeech` i jednostki (`FileOfWarrior`, `res\KM_ResSound.pas`) - nie czytane; potrzebne przy imporcie dźwięków.
7. Znacznik zaznaczenia domu w świecie - nie przeszukano `Paint` domów (grupa: kolor flagi, Q4).
8. Wartość `DBG_ALLOW_SELECT_ALL` i `DBG_LIVE_GAME_ON_PAUSE` w wydaniu r16397 - ustalono tylko użycie, nie wartość domyślną (zakładam `False`: flagi debugowe).
9. Zachowanie w grze (nie kod): czy wciśnięcie PPM na własnej jednostce (ally-as-own) z zaznaczoną grupą rzeczywiście zaczyna wybór kierunku - z kodu tak (`IGP:3673-3674`: `Alliances[Owner] = atAlly`; dla własnej ręki `Alliances[sam]` - nie sprawdzono, czy zwraca `atAlly`).
10. ~~Który kafel/wierzchołek mapy wskazuje punkt ekranu przy rozkazie PPM (P3 z przeglądu ui (w historii gita))~~ **Odpowiedziano** w sekcji „Uzupełnienie: komórka kursora i prostokąt trafienia” (A).

## Uzupełnienie: komórka kursora i prostokąt trafienia

Odpowiada na P3 i P6 z przeglądu ui (w historii gita). Skróty ścieżek Remake'a (`src\`): `IG` = `gui\KM_InterfaceGame.pas`, `TR` = `terrain\KM_Terrain.pas`, `RP` = `render\KM_RenderPool.pas`, `RT` = `render\KM_RenderTerrain.pas`, `UN` = `units\KM_Units.pas`, `DF` = `common\KM_Defaults.pas`. Stałe: `CELL_SIZE_PX = 40` (`DF:13`), `CELL_HEIGHT_DIV = 33.333` (`DF:14`), `FOG_OF_WAR_MIN = 80` (`DF:531`), `UNIT_OFF_X/Y = -0.5 / -0.4` (`res\KM_ResUnits.pas:188-189`).

### A. Komórka kursora (`gCursor.Cell`)

| # | Ustalenie | Znacznik | Źródło |
|---|---|---|---|
| A1 | Mapa jest rysowana w „przestrzeni płaskiej” 1 kafel = 1.0: kafel `(tX,tY)` (1-based) to czworokąt o rogach `(tX-1,tY-1)..(tX,tY)`, wierzchołek `(tX,tY)` jest przesunięty w górę o `RenderHeight / 33.333` kafla. **Kafle to czworokąty (rzut z góry), nie romby.** | Observable | `RT:527-530` |
| A2 | Punkt kursora → przestrzeń płaska: `X = Pos.X + (mx - ViewRect.Right/2 - Toolbar/2) / 40 / Zoom`, `Y` analogicznie bez paska; potem `Y` jest korygowany o wysokość terenu | Internal | `IG:671-676` |
| A3 | Korekta wysokości (`ConvertCursorToMapCoord`): `Xc,Yc = Round(in+0.5)` zaciśnięte do `1..Map-1`; dla wierszy `Yc-2..Yc+4` (długość `2*Ceil(HEIGHT_MAX/DIV)+1`, 1/3 ujemnej części) liczy ekranową współrzędną Y górnej krawędzi wiersza z wysokości wierzchołków **interpolowanych liniowo po `frac(X)`** w kolumnie kursora; pierwszy przedział `[Ycoef[i], Ycoef[i+1]]` zawierający `Y` daje `Y_płaskie = (wiersz-1) + ułamek w przedziale`. Brak trafienia: `Y` bez zmian. Efekt: wynik to punkt płaski kafla **faktycznie narysowanego** pod kursorem (pierwszy, tj. najwyżej leżący, przedział, gdy stok jest tak stromy, że przedziały nie są monotoniczne) | Observable (efekt), Internal (algorytm) | `TR:5061-5096` |
| A4 | `Cell = EnsureRange(Round(Float + 0.5), 1, Map-1)` osobno dla X i Y; `Round` Delphi to zaokrąglanie do parzystej, więc tylko dla `Float` dokładnie na krawędzi kafla (miara zero) wynik zależy od parzystości. Dla `Float.X ∈ [T-1, T)` wynik to `T`. **Reguła: Cell = kafel, w którego narysowanym czworokącie leży kursor, w całym jego obszarze; nie ma przesunięcia o sąsiada w żadnym ćwiartce.** | Observable | `IG:691-692` |
| A5 | Obcięcie: kursor poza mapą (lewo/góra `Float < 0`, prawo/dół `Float > Map-1`) daje najbliższy kafel brzegowy; `Cell` nigdy nie jest ostatnią kolumną/wierszem `MapX/MapY` (to tylko wierzchołki wysokości). `Cell` jest więc zawsze zdefiniowane (brak „pustego ekranu”). `ObjectUID` używa nieobciętego `Float` | Observable | `IG:690-694` |
| A6 | Pozycja jednostki stojącej na kaflu `(X,Y)`: `PositionF = (X,Y)` (całkowite), rysowana w `(X-0.5, Y-0.4)`: środek kolumny kafla, 0.6 wysokości kafla od jego górnej krawędzi (czyli lekko poniżej środka). Sprite: lewa krawędź `pX + Pivot.X/40`, dolna `pY_wys + (Pivot.Y+Size.Y)/40`, `Pivot` to przesunięcie lewego górnego piksela od punktu kotwiczenia | Observable | `UN:1247`, `UN:1031-1032`, `RP:1052-1053`, `RP:1219-1222` |

**Mapowanie na nasze współrzędne.** `TerrainPick.tileX/tileY` = „kafel, którego narysowany czworokąt pokrywa punkt” (0-based, `terrain_picking.hpp:27-28`, `pickTile` zwraca `tileX,tileY` z pętli po kafelkach, `terrain_picking.cpp:69,100-106`); `vertexX/vertexY` = „róg kafla najbliższy punktowi na ekranie” (`:29-30`, `.cpp:63-70`). `World::orderGroupWalk` bierze `TilePos` będący **wierzchołkiem** `0..width` (`containsVertex`, `group_order.cpp:113-118`, `world.hpp:155-157`); Remake `(X,Y)` 1-based ↔ `TilePos (X-1,Y-1)`, a `MapX = width+1`.

- **Reguła: `Cell.X - 1 == TerrainPick.tileX`, `Cell.Y - 1 == TerrainPick.tileY`.** `vertexX/Y` **nie** równa się `Cell` (różni się w 3 z 4 ćwiartek). Zakres `Cell` `1..MapX-1` ↔ `tileX ∈ 0..width-1`; wierzchołek `width` jest poprawnym celem `orderGroupWalk`, ale kliknięciem nieosiągalnym.
- **Obcięcie krawędzi**: `pickTerrain` zwraca `nullopt` poza narysowanym terenem (`terrain_picking.hpp:46`, `.cpp:87-111`), Remake nigdy. Potrzebny zapas: `clamp(floorDiv(point.x, kPickUnitsPerTile), 0, width-1)` i analogicznie Y (bez wysokości) - **wnioskowanie**, nie testowane.

Przykład: kafel Remake `T = (5,3)` = nasz `tile (4,2)`; punkty w czterech ćwiartkach jego czworokąta (przestrzeń płaska, rogi `(4,2)..(5,3)`):

| Ćwiartka | Float (płaski) | `Round(F+0.5)` → `Cell` | nasz `tileX,tileY` | `vertexX,vertexY` (najbliższy róg) | `Cell-1` = tile? |
|---|---|---|---|---|---|
| NW (lewo-góra) | (4.2, 2.2) | (5, 3) | (4, 2) | (4, 2) | tak |
| NE (prawo-góra) | (4.8, 2.2) | (5, 3) | (4, 2) | (5, 2) | tak |
| SW (lewo-dół) | (4.2, 2.8) | (5, 3) | (4, 2) | (4, 3) | tak |
| SE (prawo-dół) | (4.8, 2.8) | (5, 3) | (4, 2) | (5, 3) | tak |
| poza mapą (prawo), `MapX=10` | (11.3, 2.8) | (9, 3) po obcięciu | brak (`nullopt`) → zapas `clamp` = 8 | - | - |

**Różnica wewnętrzna z widocznym skutkiem tylko na stromiznach** (**wnioskowanie**, nie mierzone): Remake wybiera wiersz z odwrócenia po-kolumnowego (pierwszy pasujący przedział = wiersz bardziej na północ), nasz `pickTerrain` bierze kafel rysowany później (`.cpp:95-100`), czyli wiersz bardziej na południe. Na płaskim i łagodnym terenie wyniki są identyczne.

### B. Prostokąt trafienia jednostki (`SelectionRect`)

| # | Ustalenie | Znacznik | Źródło |
|---|---|---|---|
| B1 | `SelectionRect` (`TKMRectF`) ma **tylko** element listy renderu z `UID > 0`; wypełnia go `AddSpriteG`. Trafia `KMInRect(Float, rect)` (przedziały domknięte) dla kursora w przestrzeni płaskiej z A3 | Internal | `RP:24`, `RP:2109-2125`, `RP:1968`, `common\KM_Points.pas:773-776` |
| B2 | Poziomo: **dokładnie 1 kafel**: `Left = pX_sprite - 0.5 - Pivot.X/40` gdzie `pX_sprite = pX + Pivot.X/40`, więc `Left = pX_rysowania - 0.5 = PositionF.X - 1`, `Right = PositionF.X`. Szerokość sprite'a i `Pivot.X` się skracają: **kolumna kafla jednostki**, niezależnie od sprite'a (z poślizgiem `SlideX` w ruchu) | Observable | `RP:2121-2122`, `RP:1052` |
| B3 | Pionowo (N = 40 px): `imH = SizeNoShadow.Bottom - Top + 1` (dół włącznie); `hAdd = max(0, 40 - imH)`; `hTop = clamp(imH, 40, 60)`; `Bottom = ground + (hAdd/2 - (Size.Y - SizeNoShadow.Bottom - 1)) / 40`; `Top = Bottom - hTop/40`. `ground = pY_rys + (Pivot.Y + Size.Y)/40` klatki **tej samej akcji w kroku `UNIT_STILL_FRAMES[dir]`**; stały w czasie animacji jest tylko `ground`, a `imH`, `Size.Y` i odstęp cienia pochodzą z bieżącej klatki (`RP:2112-2123`), więc dół prostokąta przesuwa się o kilka pikseli w marszu. Wniosek: wysokość rect = **1.0 do 1.5 kafla**, dół = dół ciała bez cienia (cień poniżej `Bottom` ucięty), niskie sprite'y dopełnione o `hAdd` (połowa w dół, połowa w górę), sprite'y wyższe niż 60 px - tylko dolne 60 px | Observable | `RP:2092,2112-2124`, `RP:1054` |
| B4 | Używana jest **`SizeNoShadow`** (prostokąt ciała bez cienia, tylko w archiwach Units) wraz z `Size` i `Pivot` sprite'a; pełny prostokąt sprite'a służy tylko do dolnej korekty o cień (`Size.Y - SizeNoShadow.Bottom - 1`). `AddSpriteG` zawsze czyta `fUnitsRXData` (nawet dla innych RX, ale UID>0 dostają tylko jednostki) | Internal | `RP:1944`, `RP:2112-2123`, `res\KM_ResSprites.pas:583,821-823` |
| B5 | Nasze `bodyBounds` (`rxx_file.hpp:35-44,55`): 4×`int16` `left,top,right,bottom` czytane po rekordzie rozmiaru tylko dla `WithBodyBounds` (`rxx_file.cpp:160-171`); Remake czyta ten sam 8-bajtowy rekord w tej samej kolejności (`KM_ResSprites.pas:823`, eksport `KM_ResExporter.pas:737-742`, tylko Units). **Wniosek: `bodyBounds == SizeNoShadow`** (zgodność układu i roli; bajty nie porównywane z plikiem). `bottom` włącznie, współrzędne w pikselach sprite'a od lewego górnego rogu; `pivotX/Y` = przesunięcie lewego górnego piksela od kotwicy (`rxx_file.hpp:52-54`) | Internal | jw. |
| B6 | **Domy nie biorą udziału**: wszystkie `AddSpriteG` dla domów, drzew i GUI mają `UID = 0` (`RP:625,652,693,711,804-820`), sprite'y dziecka `AddSprite` mają `UID := 0` (`RP:2141`). Dom przed jednostką **nie zasłania** jej w teście trafienia; dom jest trafiany po kaflu (`HousesHitTest`, patrz Q1) | Observable | jw. |
| B7 | `UID = 0` mają też: jednostka w akcji `uaDie` lub `uaEat` (`UID * Byte(not (act in [uaDie, uaEat]))`), zwierzęta poza edytorem map (`UID * Byte(IsMapEditor)`), chorągiew w podglądzie rozkazu. Wojownik zawsze ma UID. Niewybieralne: umierające, jedzące w karczmie, zwierzęta | Observable | `UN:506,882,1034`, `UN:1159`, `UN:1145`, `units\KM_UnitGroup.pas:2332` |
| B8 | Mgła: gdy `FogOfWar.CheckRevelation(Float) <= 80` trafienie jest wyłączone w całości (jednostka we mgle lub w niezbadanym terenie nie jest wybierana) | Observable | `RP:1962`, `DF:531` |
| B9 | Kolejność: lista jest sortowana **rosnąco po `Feet.Y`** (stabilny merge sort; remisy w kolejności dodania); `Feet.Y = ground` z B3, `Feet.X` pomijane; do porządku trafiają tylko elementy `NewInst`. Trafienie iteruje od końca (**najwyższe `Feet.Y` pierwsze = jednostka najniżej na ekranie, „najbliższa”**) i zwraca pierwszy `UID>0` z rect zawierającym kursor; przy remisie `Feet.Y` wygrywa element dodany później | Observable | `RP:1997-2086,1964-1970,1980-1993,2101` |
| B10 | Lista pochodzi z ostatnio narysowanej klatki (trafienie w `UpdateGameCursor` używa jej bez własnego przeliczenia) | Internal | `IG:694`, `RP:1956-1971` |

**Wnioski dla ADR**: (a) rozkaz PPM celuje w kafel `TerrainPick.tileX/tileY` (= `Cell - 1`), bez przesunięcia i bez użycia wierzchołka; poza terenem obcięcie do `0..width-1`/`0..height-1`; (b) jednostkę trafia się prostokątem: kolumna kafla jednostki × pas `1.0-1.5` kafla ponad dołem ciała (`bodyBounds`), kolejność po najwyższym `Feet.Y`, domy nie zasłaniają, mgła i `die`/`eat` wyłączają trafienie.

**Uwagi (Attention)**: Remake używa 40 px na kafel dla sprite'ów (`DF:13`), a nasz teren ma `kTileTexels = 32` (`terrain_renderer.hpp:18`); przeliczenie `bodyBounds` na kafle musi dzielić przez 40 (jednostka przestrzeni sprite'ów), nie przez skalę terenu. Odwzorowanie `Remake (X,Y) ↔ TilePos (X-1,Y-1)` wzięto z briefu i `world.hpp:155-157`; położenia rysowania jednostki w naszym rendererze nie sprawdzano. Kod renderowania sprite'ów jednostek w naszym repo nie był czytany.
