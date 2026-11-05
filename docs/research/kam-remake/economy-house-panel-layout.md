# Remake: panel domu (G1-10a): wiersze towarów i panel magazynu

Źródło: r16397. Skróty: `GH` = `src/gui/pages_game/KM_GUIGameHouse.pas`, `WR` = `src/controls/KM_ControlsWaresRow.pas`,
`CB` = `src/controls/KM_ControlsBase.pas`. **O** = Observable, **I** = Internal. Współrzędne w `Panel_House`
(180x332 w (9,44), `GH:182`); `TB_WIDTH=180`, `TB_PAD=9` (`KM_InterfaceGame.pas:94-95`). Wpisy Changelog po r16397
(`Changelog.txt:17-22`: teren, powtórki, zwierzęta) nie dotyczą tematu. Zmiany "10k" i podpowiedzi magazynu
(`Changelog.txt:122,418`) są sprzed r16397, czyli obowiązują.

## 1. Zwykły dom produkcyjny (tartak, drwal)

Pasek nagłówka (poza zakresem pytania, ale w panelu minimalnym):

| Element | Pozycja, rozmiar | Sprite / tekst | Tag | Źródło |
|---|---|---|---|---|
| flaga gracza | (0,17) 20x13 | rxHouses 1159 + animacja `fAnimStep mod HOUSE_FLAG_TEX_ID_FRAME`, kolor ręki | O | `GH:185,575-576` |
| nazwa domu | (0,14) szer. 180, `fntOutline`, środek | nazwa domu; przesunięcie w prawo o 20 (szer. flagi), gdy tekst > 140 px, o max(180-szer.,0) gdy > 160 | O | `GH:186,594-602` |
| tryb dostawy | (0,42) 30x30 przycisk | rxGui 37 (`DELIVERY_MODE_SPRITE[NewDeliveryMode]`) | O | `GH:187,668-676` |
| naprawa | (30,42) 30x30 | rxGui 40 (wył.) / 39 (wł.) | O | `GH:190,672` |
| pracownik | (60,42) 30x30 przycisk | rxGui = `GUIIcon` jednostki pracownika, kolor ręki | O | `GH:197,665` |
| czerwony trójkąt "zamknięty" | (78,42) 12x12 | rxGui 49, tylko gdy `IsClosedForWorker` | O | `GH:199,1054-1057` |
| logo domu | (90,41) 32x32, wyśrodkowane | `GUIIcon` domu (domyślnie 338) | O | `GH:203,606` |
| pasek zdrowia | (120,50) 55x15 | podpis `round(HP)/MaxHealth`, pozycja HP/Max | O | `GH:209,615-616` |

Strona `Panel_House_Common` (0,76), czyli współrzędne Y panelu = 76 + podane (`GH:228`). Układ liczy `Show` w pętli
(`GH:739-757`), `base=2`, `LINE_HEIGHT=25` (`GH:163`), `line` rośnie o 1 na etykietę i na wiersz:

| Element | Y względem Common | Y w Panel_House | Sterowanie | Tag | Źródło |
|---|---|---|---|---|---|
| etykieta "Needs:" | `base+line*25+6` (line 0: 8) | 84 | `TKMLabel` (0,y) szer. 180, `fntGrey`, środek; tekst 137 | O | `GH:229,770-774`; `KM_TextIDs.inc:152` |
| wiersz wejścia k (k=1..) | `2+line*25` (pierwszy: 27) | 103 | `TKMWaresRow` 180x21 | O | `GH:779-787`; `WR:78` |
| etykieta "Delivers(xN):" | `2+line*25+6` | po 1 wejściu: 134 | `fntGrey`, środek; tekst 140 + `(x` + `ResProductionX` + `):` | O | `GH:803-806`; `KM_TextIDs.inc:153` |
| wiersz wyjścia | `2+line*25` | po 1 wejściu: 153 | `TKMWaresRow` | O | `GH:808-817` |
| komunikat wyczerpania | `2+line*25+5`, `fntGrey`, do lewej, zawijany | pod ostatnim wyjściem | tekst z `GetResourceDepletedMessageId`, tylko `ResourceDepleted` | O | `GH:821-824,249-250` |

Reguły układu: sekcja wejść tylko gdy `AcceptsWares` (`GH:770`), wiersz tylko dla towarów `IsValid`, do 4 slotów
(`GH:776-777`). Sekcja wyjść tylko gdy `ProducesWares` i nie `DoesOrders` (`GH:800-801`). Tartak: 1 wejście (pień),
1 wyjście (deska), więc Needs 84, wiersz 103, Delivers 134, wiersz 153 (obliczone z formuł, **I** wyprowadzone).

Drwal (`htWoodcutters`) ma własny układ (`GH:712-735`): tylko "Delivers(xN):" na Y=8 (Common) = 84, jedyny wiersz wyjścia
na Y=2+25=27 (103), brak sekcji wejść; ponadto `Panel_HouseWoodcutter` (przycisk 32x32 w (0,64), sprite 51, plus radio
w (38,64) 142x48 `fntGrey`; `GH:525-531`) i komunikat wyczerpania na `Radio.Bottom+5`. **O**

Wiersz towaru `TKMWaresRow` (180x21, bevel jak `TKMButtonFlatCommon`; `WR:90`, `CB:781-789`):

| Element | Zasada | Tag | Źródło |
|---|---|---|---|
| tło | `WriteBevel` (alfa krawędzi i tła domyślne) na całej szerokości, bez podświetlenia (nie klikalny) | O | `CB:785`; `WR:91-92` |
| nazwa towaru | (x+4, y+3), szer. 172, `fntGame`, lewo, kolor `$FFE0E0E0`; tekst = `Title` towaru | O | `WR:101`; `GH:780` |
| liczba jako powtórzone ikony | ikona 14x14 (rxGui, `GUIIcon` towaru = 351+id, patrz economy-wares.md:124) w x = `Width-18 - I*14` dla I = Count-1..0, y+3; najdalsza na prawo = pierwsza, czyli stos rośnie w lewo, krok 14 px (ikony stykają się) | O | `WR:107-109` |
| maks. liczba | `MAX_WARES_IN_HOUSE = 5` (zapas domu), 5 ikon zajmuje x=106..176 | O | `KM_Defaults.pas:299` |
| tryb "liczba cyfrą" | tylko Ratusz (`WareCntAsNumber`): cyfra `fntGame` prawo do x+Width-64 szer. 40 plus jedna ikona 14x14 w x+Width-18; zwykłe domy go nie używają | O | `WR:103-106`; `GH:421` |
| liczba 0 | nie rysuje się żadna ikona (pętla pusta), wiersz z samą nazwą | O | `WR:108` |
| podpowiedź | `Title` towaru | O | `GH:781` |

Tekst "dom nieobsadzony": **w panelu go nie ma** (grep `GH` bez takiego id). Brak pracownika widać tylko po przycisku
pracownika: ikona szara (`ShowImageEnabled := HasWorker`), a gdy dom zamknięty dla pracownika dodatkowo czerwony
trójkąt 49 w (78,42). Komunikat "nieobsadzony" to osobne powiadomienie (economy-citizen-home.md). **O** (`GH:1052-1061`)
Przycisk pracownika znika, gdy `CanHasWorker` fałsz (`GH:657`). Głodny pracownik (`HasWorker and IsWorkerHungry`):
przycisk wyłączony i ikona domu Karczma (`GUIIcon` htInn) zamiast jednostki (`GH:658-662`). **O**

## 2. Panel magazynu (`Panel_HouseStore`)

Panel w (0,76) 180x266 (`GH:341`); wiersze Y panelu = 76 + `dY`. Brak etykiety nagłówka i brak stałych podpisów. **O**

| Element | Wartość | Tag | Źródło |
|---|---|---|---|
| liczba pól | 28 (`STORE_RES_COUNT`) | O | `KM_InterfaceGame.pas:123` |
| siatka | 5 w wierszu potwierdzone: `dX = 2 + ((i-1) mod 5)*36`, `dY = 19 + ((i-1) div 5)*42`, i=1..28; 6 wierszy (5x5 + 3) | O | `GH:344-345` |
| komórka | `TKMButtonFlat` 32x36, krok 36 px poziomo (odstęp 4), 42 pionowo (odstęp 6) | O | `GH:346` |
| ostatni wiersz | dY=229, dolna krawędź 76+229+36=341, o 9 px poniżej 332 panelu (panel nie przycina) | I (wyliczone) | `GH:182,345` |
| ikona | `GUIIcon` towaru (rxGui 351+id), rysowana na całą komórkę 32x36, przesunięta o 6 px w górę gdy jest podpis | O | `GH:347`; `CB:800-803` |
| licznik | podpis przycisku: x środek komórki, y = `AbsTop + Height/2 + 4` = +22, `fntGame`, środek, biały (`$FFFFFFFF`) | O | `CB:805-806`; `CB:763-764` |
| formatowanie | `tmp=0` -> `-`; inaczej `IntToKStr(tmp)`: `< 10000` -> pełna liczba, `>= 10000` -> `(n div 1000)` + `k` (10123 -> `10k`, 65000 -> `65k`, obcięcie bez zaokrąglenia) | O | `GH:1680`; `KM_UtilsExt.pas:16,88-94` |
| wyjątek debug | `DBG_SHOW_EXACT_WARE_COUNT` wyłącza `k` (nie w wydaniu) | I | `KM_UtilsExt.pas:90` |
| podpowiedź | `0`: pusta; inaczej `"<n> <Title>"` (pełna liczba); statyczna podpowiedź przycisku "%s | use LMB..." (tekst 1602) jest nadpisywana | O | `GH:349,1681` |

Kolejność towarów w siatce (`KM_InterfaceGame.pas:124-130`), wiersz po wierszu: pień, kamień, deska, ruda żelaza, ruda
złota | węgiel, żelazo, złoto, wino, zboże | chleb, mąka, skóra, kiełbasa, świnia | skóra surowa (wtSkin), drewn. tarcza,
żel. tarcza, skórz. zbroja, żel. zbroja | topór, miecz, lanca, pika, łuk | kusza, koń, ryba. To NIE jest kolejność
id towaru; (wtLeather = skóra wyprawiona, wtSkin = skóra zwierzęca; nazwy po `wt*` z kodu). **O**

Pozostałe elementy strony (poza G1, tylko lista): `Image_Store_NotAccept` 12x12 rxGui 49 w (dX+20,dY), widoczny gdy
`NotAcceptFlag[ware]`; `Image_Store_NotAllowTakeOut` 12x12 rxGui 676 w (dX,dY), gdy `NotAllowTakeOutFlag[ware]`;
oba nie reagują na mysz; klik/Shift w `House_StoreItemClickShift` (`GH:352-358,1682-1683,1543`). Podpowiedzi flag:
`TX_HOUSE_DELIVERY_PROHIBITED_HINT`, `TX_HOUSE_TAKEOUT_PROHIBITED_HINT`. **O**

## 3. Odświeżanie i stany domu

| Fakt | Wartość | Tag | Źródło |
|---|---|---|---|
| częstotliwość | `Show` jest wołane przy każdym `UpdateState` UI, gdy zaznaczony jest dom: `UpdateSelectedObject` -> `fGuiGameHouse.Show` | I | `KM_InterfaceGamePlay.pas:4273,4223-4227` |
| zegar | `UI_UPDATE_INTERVAL = 100` ms czasu rzeczywistego, niezależnie od prędkości gry (priorytet 2, po tikach) | I | `KM_Main.pas:573,601-605` |
| pauza | przy `gGame.IsPaused` brak odświeżenia (wyjście przed `UpdateSelectedObject`) | O | `KM_InterfaceGamePlay.pas:4267` |
| animacja flagi | `fAnimStep` rośnie przy każdym `Show`, więc flaga animuje się co 100 ms | O | `GH:575-576` |
| towary | `CheckWareIn/Out` czytane za każdym razem (bez cache), czyli zmiana widoczna w najbliższym odświeżeniu | I | `GH:782,812`; `GH:1679` |

Stany (kolejność sprawdzeń w `Show`, `GH:618-686`):

| Stan | Co widać | Tag | Źródło |
|---|---|---|---|
| pytanie o rozbiórkę (`AskDemolish`) | tylko nagłówek (nazwa, flaga, logo, ikona pracownika bez przycisku, pasek HP) + tekst, Tak (0,185) 180x30, Nie (0,220) | O | `GH:618-633,219-222` |
| w budowie (`not IsComplete`) | nagłówek bez przycisków dostawy/naprawy/pracownika; "House under construction" (tekst 141) w (0,110) `fntGrey` środek; ikony 655 (deska) w (40,170) 40x40 i 654 (kamień) w (100,170); podpisy w (60,210) i (120,210) `fntGrey` środek: `dostarczone / koszt` (drewno `GetBuildWoodDelivered / WoodCost`, kamień analogicznie); ikona pracownika (60,41, nieklikalna) widoczna, gdy `CanHasWorker`; pasek HP | O | `GH:635-654,210-217` |
| ukończony, bez pracownika | pełny panel; przycisk pracownika z szarą ikoną; towary jak zwykle | O | `GH:657,1059` |
| ukończony, pracownik jest (wewnątrz lub poza domem) | ikona pracownika w kolorze; panel NIE rozróżnia "w środku" i "poza domem", sprawdza tylko `HasWorker` | O | `GH:1059` |
| pracownik głodny | ikona Karczmy, przycisk wyłączony | O | `GH:658-662` |
| zamknięty dla pracownika | trójkąt 49 w (78,42), ikona szara | O | `GH:1054-1057` |
| wyłączone sterowanie | `SetCanChangeEnable(IsSelectedMyObj)`: obcy dom (spektator/wróg) ma wyłączone kontrolki oprócz `TKMLabel` i `TKMImage` | I | `GH:569,583` |

Nie zweryfikowano: definicji `HasWorker` i `GetBuildWoodDelivered` w `KM_Houses.pas` (użyte jako czarne skrzynki),
oraz rysowania `TKMRenderUI.WritePicture` (skalowanie ikon 14x14 z atlasu, patrz gui-widgets.md).

## 4. `GUIIcon` domów (logo w panelu)

`GUIIcon` domu to pole `BuildIcon` z tablicy `HOUSE_DAT_X` (`KM_ResHouses.pas:617-620`, `223`, `234`), indeks sprite'a
w rxGui. Tag **O**; wszystkie wartości z `KM_ResHouses.pas`, wiersz = linia pola `BuildIcon`. Domyślne 338 w `GH:203`
dotyczy tylko stanu przed pierwszym `Show`; `Show` zawsze ustawia ikonę domu (`GH:606`). Karczma (`htInn`) jest też
ikoną głodnego pracownika (`GH:661`).

| Dom | rxGui | Linia | Dom | rxGui | Linia |
|---|---|---|---|---|---|
| htSawmill | 301 | 414 | htStore | 312 | 458 |
| htIronSmithy | 302 | 359 | htSwine | 317 | 469 |
| htWeaponSmithy | 303 | 513 | htTannery | 326 | 480 |
| htCoalMine | 304 | 293 | htTownHall | 319 | 491 |
| htIronMine | 305 | 348 | htWatchTower | 318 | 502 |
| htGoldMine | 306 | 326 | htArmorSmithy | 311 | 238 |
| htFishermans | 307 | 315 | htWeaponWorkshop | 320 | 524 |
| htBakery | 308 | 260 | htArmorWorkshop | 321 | 249 |
| htFarm | 309 | 304 | htBarracks | 322 | 271 |
| htWoodcutters | 310 | 546 | htMill | 323 | 392 |
| htSchool | 314 | 425 | htSiegeWorkshop | 324 | 436 |
| htQuarry | 315 | 403 | htButchers | 325 | 282 |
| htStables | 313 | 447 | htMetallurgists | 316 | 381 |
| htMarket | 327 | 370 | htInn | 328 | 337 |
| htVineyard | 329 | 535 | | | |

Dane w repozytorium: `houses.json` nie ma tego pola (brak trafień "icon" w plikach `houses*.json`).
