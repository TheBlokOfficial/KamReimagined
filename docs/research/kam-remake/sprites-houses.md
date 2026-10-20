# Sprite'y domów (`Houses.rxx`): jak importer wyprowadza nazwy semantyczne

Cel: mapa „numer sprite'a w `Houses.rxx` -> nazwa semantyczna" dla `tools/asset_import` (ADR-0003). Ścieżki `src/...` wskazują repo `D:\Projekty\kam_remake_ref`. Formaty RXX/RX opisuje [data-formats.md](data-formats.md) §2 i §6, tu ich nie powtarzam. Skróty: **E** = `D:\Gry\KaM Remake Beta r16397\Export\`.

**Ograniczenia tego researchu (ważne):** nie mogłem odczytać binarnych `houses.dat` ani `Houses.rxx` (brak narzędzia uruchamiającego, `Read` odrzuca pliki binarne). Układ binarny, enumy i tabele zahardkodowane pochodzą z kodu i są pewne. **Konkretnych wartości `Step[]` z `houses.dat` nie wypisuję**, bo importer ma je wczytać sam. Obecność/brak sprite'ów sprawdzałem przez glob po `E\Houses.rxx\2_NNNN.png` (to RXX po obróbce packera, więc jest dobrym oracle'm). Co niezweryfikowane, oznaczam „unverified".

## 0. Najważniejsze (skrót)

1. `houses.dat` = `2100 B` (zwierzęta) + `29 x 1688 B` (rekordy). Indeksy sprite'ów w `.dat` są **0-based**; id w RXX = wartość + 1; `-1` (czyli id 0) = brak sprite'a. [Observable/format]
2. Dla każdego domu dat podaje: **2 sprite'y korpusu** (kamień, drewno) + **2 sprite'y „Pal"** (kolejność wznoszenia), **do 4x5 sprite'ów towarów wejściowych i 4x5 wyjściowych**, **19 pętli animacji** (Work1-5, Smoke, Flagpole, Idle, Flag1-3, Fire1-8), **6+6 offsetów stosów materiałów budowy**. Dodatkowo na początku pliku 30 pętli zwierząt (świnie i konie).
3. **Sprite'y Pal NIE istnieją w `Houses.rxx`** (packer wchłania je do maski korpusu i zeruje ich flagę). Maska na korpusie to **maska postępu budowy**, nie maska koloru drużyny. Oracle: id 3,4,25,43,44,... są puste w E.
4. **Marketplace nie ma rekordu w dat** (slot 26 niewykorzystany, `htNone`); Remake wpisuje go na sztywno (ids, animacje, 323 sprite'y towarów, konie, 2 flagi/ognie).
5. **Zahardkodowane poza dat:** stosy materiałów budowy (id 260-265, 267-272), śnieg (id 2051-2079), dym (889-892), ogień (1615-1638), ikona flagi GUI (1159-1163), towary/konie rynku (1725-2047).
6. Algorytm: **claimy w stałej kolejności** (pierwszy właściciel nazywa sprite, kolejni tylko się odwołują), na końcu `_unassigned`. Szczegóły §6.

## 1. Układ binarny `houses.dat`

Źródło: `src/res/KM_ResHouses.pas:23-44` (rekord), `:902-926` (ładowanie), `src/common/KM_CommonTypes.pas:71-75` (AnimLoop), `src/common/KM_Defaults.pas:764-768` (akcje). Little-endian, rekordy `packed` (bez wyrównania). Rozmiary policzyłem ręcznie; suma rekordu = 1688 B zgadza się z `data-formats.md` §6. [Internal/format, pewne]

### 1.1 Plik

| Offset | Rozmiar | Zawartość |
|---|---|---|
| 0 | 2100 | `AnimLoop beast[2][5][3]` (`:125`, czytane `:913`). Indeks: `((h*5 + b)*3 + a) * 70`, h: 0=świnie (Swine farm), 1=konie (Stables); b: 0..4 zwierzę; a: 0..2 wiek |
| 2100 | 29 x 1688 | rekordy w kolejności `HOUSE_ID_TO_TYPE[0..28]` (§2), pętla `for i := 0 to 28` (`:916`). Rekord nr 26 jest pomijany (`:920`) |
| razem | 51052 | (2100 + 48952; unverified, nie mierzyłem pliku) |

Pętla zatrzymuje się na i=28; wpis 29 (`htMarket`) leży poza plikiem.

### 1.2 `AnimLoop` (70 B)

| Offset | Typ | Pole |
|---|---|---|
| 0 | `i16[30]` | `Step[1..30]`, 0-based id sprite'a w RXX, `-1` = pusty |
| 60 | `i16` | `Count` (liczba użytych kroków 0..30; 0 = animacja nie istnieje) |
| 62 | `i32` | `MoveX` (px, względem kotwicy domu) |
| 66 | `i32` | `MoveY` |

Użycie: klatka = `Step[(animStep mod Count) + 1] + 1`; pozycja = `loc + (pivot + Move)/40` (`src/render/KM_RenderPool.pas:862-867`). Sprite'y w pętli mogą się powtarzać (Bakery Work2 ma Count 24, a w E tylko 5 różnych plików 694-698: E `HouseAnim\Bakery\ha_Work2`; `E\houses.dat.csv:52`).

### 1.3 Rekord domu (1688 B)

| Offset | Typ | Pole | Uwagi |
|---|---|---|---|
| 0 | i16 | StonePic | id = +1; sprite 100% ukończonego domu |
| 2 | i16 | WoodPic | warstwa „drewniana" budowy |
| 4 | i16 | WoodPal | sprite kroków (pliku RXX **brak**) dla WoodPic. Sawmill: `WoodPal` = 3 (zweryfikowane czytnikiem; para Pal ma odwrotną kolejność niż wzorzec „4 kolejnych id” z §1.3 niżej) |
| 6 | i16 | StonePal | j.w. dla StonePic. Sawmill: `StonePal` = 2 (j.w.) |
| 8 | i16[4][5] | SupplyIn | `[slot][ilość]` row-major, offset `8 + (slot*5 + ilość-1)*2`, slot 0..3, ilość 1..5 |
| 48 | i16[4][5] | SupplyOut | j.w. |
| 88 | AnimLoop[19] | Anim | kolejność enuma §3, 1330 B (do 1417) |
| 1418 | u16 | WoodPicSteps | liczba kroków wznoszenia drewna |
| 1420 | u16 | StonePicSteps | j.w. kamień |
| 1422 | i16 | a1 | nieużywane przez Remake |
| 1424 | i8 x4 | EntranceOffsetX, Y, Xpx, Ypx | tylko X, Xpx, Ypx używane (`:83-85,753-761`); to nie sprite'y |
| 1428 | i8[10][10] | BuildArea | Remake ignoruje, używa własnego `PlanYX` 4x4 (`:236+`) |
| 1528 | u8, u8 | WoodCost, StoneCost | |
| 1530 | {i32 MoveX, i32 MoveY}[2][6] | BuildSupply | `[0]`=drewno, `[1]`=kamień, 6 poziomów; offset `1530 + (rząd*6 + poziom-1)*8` |
| 1626 | i16, i16 | a5, SizeArea | nieużywane |
| 1630 | i8 x4 | SizeX, SizeY, sx2, sy2 | nieużywane |
| 1634 | i16, i16 | WorkerWork, WorkerRest | |
| 1638 | i8[4] | WareInput | ID towaru KaM (oracle slotów, §5.2; interpretacja unverified) |
| 1642 | i8[4] | WareOutput | j.w. |
| 1646 | i8 | ResProductionX | |
| 1647 | i16, i16 | MaxHealth, Sight | `MaxHealth` Remake liczy sam: `(Wood+Stone)*50` (`:630-633`) |
| 1651 | i8 | WorkerType | indeks `UNIT_ID_TO_TYPE` |
| 1652 | i8[12] | Foot1 | indeksy dźwięków, nieużywane |
| 1664 | i16[12] | Foot2 | „sprite ID" wg komentarza, nieużywane (`:43`); **możliwe źródło sprite'ów nieobjętych tabelą (unverified)** |
| 1688 | | koniec |

Pola nieużywane przez Remake (`a1, a5, SizeArea, sx2, sy2, WorkerWork, Foot1, Foot2`): grep w `src` nie znalazł odwołań poza `KM_ResHouses`.

Kolejność pierwszych czterech pól to `StonePic, WoodPic, WoodPal, StonePal`; wzorzec 4 kolejnych id (np. Market 150,151,152,153 = id 151..154, `:808-811`) jest regułą dla większości domów (E: Sawmill korpus id 1,2, Pal 3,4 — id 3,4 puste w `E\Houses.rxx`).

## 2. Typy domów: kolejność w dat, enum Remake, nazwy

`HOUSE_ID_TO_TYPE` (`KM_ResHouses.pas:193-199`): indeks w dat = ID skryptów KaM − 1. `HOUSE_TYPE_TO_ID` (`:203-209`) to odwrotność (ID 1-based). Enum Remake `TKMHouseType` (`src/res/KM_ResTypes.pas:49-57`) jest alfabetyczny i od niego zależy kolejność w eksporcie. Zakres `HOUSE_MIN..HOUSE_MAX` = ArmorSmithy..Woodcutters (`KM_ResHouses.pas:10-14`).

Proponowana nazwa katalogu `<house>` = snake_case od angielskiej nazwy (nazwy z komentarzy `HOUSE_DAT_X`, `:235-543`, i z folderów E, np. „Swine farm"; polskie nazwy z `houses.dat.csv` są lokalne i **nie** nadają się na klucz).

| Indeks dat | ID KaM | Enum Remake | `<house>` | Rekord w pliku | Tablet GUI (rxGui) | Ikona budowy GUI (rxGui) | Śnieg (id RXX) |
|---|---|---|---|---|---|---|---|
| 0 | 1 | htSawmill | `sawmill` | tak | 251 | 301 | 2051 |
| 1 | 2 | htIronSmithy | `iron_smithy` | tak | 252 | 302 | 2052 |
| 2 | 3 | htWeaponSmithy | `weapon_smithy` | tak | 253 | 303 | 2070 |
| 3 | 4 | htCoalMine | `coal_mine` | tak | 254 | 304 | 2071 |
| 4 | 5 | htIronMine | `iron_mine` | tak | 255 | 305 | 2053 |
| 5 | 6 | htGoldMine | `gold_mine` | tak | 256 | 306 | 2074 |
| 6 | 7 | htFishermans | `fisherman` | tak | 257 | 307 | 2054 |
| 7 | 8 | htBakery | `bakery` | tak | 258 | 308 | 2055 |
| 8 | 9 | htFarm | `farm` | tak | 259 | 309 | 2056 |
| 9 | 10 | htWoodcutters | `woodcutter` | tak | 260 | 310 | 2058 |
| 10 | 11 | htArmorSmithy | `armor_smithy` | tak | 261 | 311 | 2075 |
| 11 | 12 | htStore | `store` | tak | 262 | 312 | 2057 |
| 12 | 13 | htStables | `stables` | tak | 263 | 313 | 2072 |
| 13 | 14 | htSchool | `school` | tak | 264 | 314 | 2060 |
| 14 | 15 | htQuarry | `quarry` | tak | 265 | 315 | 2059 |
| 15 | 16 | htMetallurgists | `metallurgist` | tak | 266 | 316 | 2069 |
| 16 | 17 | htSwine | `swine_farm` | tak | 267 | 317 | 2065 |
| 17 | 18 | htWatchTower | `watch_tower` | tak | 268 | 318 | 2061 |
| 18 | 19 | htTownHall | `town_hall` | tak | 269 | 319 | 2078 |
| 19 | 20 | htWeaponWorkshop | `weapon_workshop` | tak | 270 | 320 | 2062 |
| 20 | 21 | htArmorWorkshop | `armor_workshop` | tak | 271 | 321 | 2068 |
| 21 | 22 | htBarracks | `barracks` | tak | 272 | 322 | 2076 |
| 22 | 23 | htMill | `mill` | tak | 273 | 323 | 2063 |
| 23 | 24 | htSiegeWorkshop | `siege_workshop` | tak | 274 | 324 | 2079 |
| 24 | 25 | htButchers | `butchers` | tak | 275 | 325 | 2067 |
| 25 | 26 | htTannery | `tannery` | tak | 276 | 326 | 2077 |
| 26 | 27 | htNone | (brak) | **slot pomijany** | | | |
| 27 | 28 | htInn | `inn` | tak | 278 | 328 | 2064 |
| 28 | 29 | htVineyard | `vineyard` | tak | 279 | 329 | 2066 |
| (29) | 30 | htMarket | `marketplace` | **poza plikiem**, hardkod `:806-858` | 277 | 327 | 2073 |

Źródło kolumn tablet/ikona/śnieg: `HOUSE_DAT_X` (`KM_ResHouses.pas:234-554`: `TabletSpriteId`, `BuildIcon`, `SnowSpriteId`). **Uwaga:** `SnowSpriteId` w tabeli to wartość 0-based (2050..2078, wszystkie 29 różne); id w RXX = wartość + 1 (`KM_RenderPool.pas:786`), stąd kolumna „id RXX" 2051..2079. Tablet = ikona budowy − 50 dla każdego domu (sprawdzone na wszystkich 29 wierszach). Tablet i ikona leżą w **rxGui**, nie w Houses (`KM_RenderPool.pas:704-711`, `KM_ResHouses.pas:617-620`); mapowanie podaję, bo to nazwy „per dom" dla `gui/`. Mapowanie ID-> dom w kolumnie „Śnieg" przepisałem z poszczególnych wpisów `HOUSE_DAT_X` (nie z jednej tabeli), błąd przy przepisywaniu jest możliwy; importer powinien czytać to z własnej kopii tabeli i testem sprawdzić, że 29 wartości jest różnych i w 2051..2079.

Nazwy w ADR-ze (`houses/<house>/...`) pozostają, tylko klucze są jak wyżej.

## 3. Enum akcji domu i nazwy

`TKMHouseActionType` (`KM_Defaults.pas:764-768`), kolejność = kolejność w rekordzie:

| # | Enum | Nazwa w eksporcie Remake | Nazwa katalogu `anim/<akcja>` | Znaczenie / kiedy rysowane |
|---|---|---|---|---|
| 0-4 | haWork1..haWork5 | `ha_Work1..5` | `work1..work5` | etapy pracy (Start, w toku, .., Koniec). Rysowane wg `SubAction`; tempo = `WorkAnimStep` (`KM_RenderPool.pas:858-862`) |
| 5 | haSmoke | `ha_Smoke` | `smoke` | dym; ciągła animacja, niezależna od kroku pracy (`:836-841`) |
| 6 | haFlagpole | `ha_FlagShtok` | `flagpole` | maszt flagi; dodawany po ukończeniu (`KM_Houses.pas:698`) |
| 7 | haIdle | `ha_Idle` | `idle` | stan bezczynny (dom z mieszkańcem) (`KM_Houses.pas:2451-2454`) |
| 8-10 | haFlag1..3 | `ha_Flag1..3` | `flag1..flag3` | flagi (kolor drużyny na maskach), ciągłe |
| 11-18 | haFire1..8 | (nie eksportowane) | `fire1..fire8` | 8 ognisk pożaru; i-te pojawia się, gdy `damage > (i-1)*MaxHealth/8` (`KM_Houses.pas:1352-1361`) |

Nazwy eksportu: `src/common/KM_Defaults.pas:772-777`. Eksport pomija ogień i etapy budowy (`KM_ResExporter.pas:620`: `haWork1 to haFlag3`), więc **ogień trzeba brać z dat**. Rysunek: ogień i dym są ciągłe (`CONTINUOUS_ANIMS`).

Kolejność rysowania w klatce domu (Observable, `KM_Houses.pas:2413-2424`): korpus (z opcjonalnym śniegiem), potem stosy towarów (`AddHouseSupply`), potem animacje (`AddHouseWork`). Swine farm i Stables: zwierzęta rysowane **przed** pracą hodowcy (Work1-5), a pozostałe sub-akcje (ogień, flagi) przed zwierzętami (`KM_HouseSwineStable.pas:95-113`).

## 4. Klasy sprite'ów domów: co jest skąd

### 4.1 Korpus i etapy budowy [Observable]

Kod: `KM_RenderPool.pas:760-824`.
- Dom w budowie: `hbsNoGlyph` nic (tablet GUI), `hbsWood`: warstwa WoodPic z postępem `BuildingProgress/50/WoodCost`, `hbsStone`: WoodPic w 100% + StonePic z postępem `(BuildingProgress/50 - WoodCost)/StoneCost` (`KM_Houses.pas:2401-2412`).
- Odkrywanie pikseli: test alfa, piksel widoczny gdy `mask/255 > 1 - postęp` (`KM_RenderPool.pas:1281`, `glAlphaFunc(GL_GREATER, 1 - progress)`).
- Maska korpusu: `mask = 255 - Round(v / Steps * 255)`, gdzie `v` = wartość szarości piksela sprite'a Pal (indeks palety `pallin`, więc kolejność wznoszenia), `Steps` = `WoodPicSteps`/`StonePicSteps` (`KM_ResSpritesEdit.pas:403-443`). Wynik: piksel o kroku `v` pojawia się, gdy `postęp > v/Steps`. Z maski da się odzyskać `v = (255-mask)*Steps/255` (Steps < 255).
- Maska jest potem „rozrastana" o 1 px (`GrowHouseMasks`, `:447+`) i to jest stan zapisany w RXX (packer: `Utils/RXXPacker/KM_RXXPacker.pas:118-127`).
- Sprite Pal po scaleniu dostaje `Flag := 0` (`:441`), więc w RXX jest pusty. Zbiór pustych id to `{WoodPal+1, StonePal+1}` dla 29 domów (58 id: 56 z dat + 2 rynku 153, 154). Lista 56 id z oryginalnych `.rx` (paleta `pallin`): `KM_ResSpritesEdit.pas:105-107`; użyta do walidacji, a nie do nazywania.
- Dom ukończony: tylko StonePic (z opcjonalnym śniegiem). WoodPic widoczny tylko w trakcie budowy (np. Sawmill: drewno wystaje spod kamienia).
- Maska korpusu to **nie** maska drużyny. Drużynowa maska w RXX dla Houses powstaje tylko dla id > 400 (`KM_ResSpritesEdit.pas:151`); dla korpusów o id < 400 `Mask` = postęp budowy. **Ryzyko (unverified):** korpusy z id > 400 (Pal w 665-671, 1658-1684 sugerują takie domy) mogą mieć w jednym buforze maskę drużyny nadpisaną maską budowy tylko na pokryciu Pal. Importer nie rozdziela tych dwóch znaczeń po samym RXX; powinien zapisywać maskę korpusu jako `*.build_mask.png` bez interpretacji.

### 4.2 Towary w domu [Observable]

`AddHouseSupply` (`KM_RenderPool.pas:878-949`), `MAX_WARES_IN_HOUSE = 5` (`KM_Defaults.pas:299`).
- **Wejście:** dla slotu `s` (kolejność wejść domu) ilość `n = min(ile, 5)`, sprite = `SupplyIn[s][n] + 1`. To **stos skumulowany**: osobny sprite na każdą ilość 1..5. `0` = nic.
- **Wyjście (zwykły dom):** `SupplyOut[s][min(ile,5)] + 1`, skumulowane j.w.
- **Wyjście (warsztat: WeaponSmithy, ArmorSmithy, WeaponWorkshop, ArmorWorkshop, `IsWorkshop` `:668-671`):** pula 20 pozycji; pozycja `K` zawiera numer wyjścia `I` (1..4), sprite = `SupplyOut[I][K mod 5 + 1] + 1`. Czyli to **5 miejsc na półce** dla każdego wyjścia (każdy sprite osobny, rysowane wszystkie zajęte), nie stos skumulowany (`KM_Houses.pas:1760-1762,1998-2000`).
- **Zamiana slotów wejściowych (obserwowalny wyjątek):** w `ArmorSmithy` i `ArmorWorkshop` sloty wejścia 1 i 2 w dat są zamienione względem tabeli Remake (`I2 := 3 - I`, `:911-917`). Zatem dat-slot 1 = (iron | timber), dat-slot 2 = (coal | leather) dla armor_smithy | armor_workshop. W komentarzu workshop-wyjścia zamiana jest wyłączona (`:930-933`).
- Market: `SupplyIn` ustawione na sztywno (id 155-159, `:812-816`), ale rynek nie ma wejść w tabeli, więc `AddHouseSupply` ich nie rysuje; w E sprite'y 155-159 **nie istnieją** (glob `2_01[4-6]x`: są 142,143,146,147,151,152). Traktuj jako martwe.

### 4.3 Stosy materiałów budowy (zahardkodowane) [Observable]

`AddHouseBuildSupply` (`KM_RenderPool.pas:716-743`): drewno poziom `n` = sprite **`260 + n - 1`** (260..265), kamień `n` = **`267 + n - 1`** (267..272), `n` 1..6. Pozycja = `loc.X + MoveX/40 - 1` (uwaga: **bez pivotu X**), z `BuildSupply[rząd][n]` z dat. Oracle: E ma 260-265 i 267-272; 266 puste. Dla rynku offsety = `{-55,15}` / `{28,20}` + `BUILD_SUPPLY_OFFSETS` (`:557-562`, `:824-829`). Sprite'y 273, 274 istnieją w E i nikt ich nie wskazuje (kandydaci: stos kamienia 7/8 lub resztki; unverified).

### 4.4 Śnieg [Observable]

Id = `SnowSpriteId + 1` (§2), rysowany **zamiast** StonePic przy 100% śniegu, lub StonePic + śnieg z alfa `snowStep` (`KM_RenderPool.pas:798-811`). Dotyczy tylko ukończonych domów; opcja `AllowSnowHouses`. To sprite'y dodane przez Remake (29 szt., 2051-2079, w E wszystkie są). Id 2048-2050 w E puste (luka).

### 4.5 Dym, ogień, flagi

- Dym: `SoftenShadowsRange(889, 892)` (`KM_RXXPacker.pas:154`, `KM_ResSprites.pas:318-323`). Bakery Smoke = 889..892 (E `HouseAnim\Bakery\ha_Smoke`). Wszystkie domy z dymem prawdopodobnie współdzielą te 4 klatki (unverified; importer to policzy).
- Ogień: id **1615..1638** (24 klatki = 4 warianty x 6 klatek, `KM_RXXPacker.pas:155`). Pętle ognia domu to 6-klatkowe obroty tych wariantów: rynek `Fire1 = [1623,1624,1625,1620,1621,1622]` (0-based) = wariant 1 z obrotem o 3 (`KM_ResHouses.pas:838-845`). Offsety ognisk są **per dom** (`MoveX/MoveY` w dat).
- Flagi: Bakery Flag1 ma 10 klatek (id 1179..1183 i 1204..1208) a Flagpole to jedna klatka 1200 (E `HouseAnim\Bakery`). Flagi w GUI: `HOUSE_FLAG_TEX_ID = 1159`, 5 klatek (`KM_GUIGameHouse.pas:165-166,576`; to samo dla jednostek `KM_GUIGameUnit.pas:90-91`; zakładka kolorów edytora `KM_GUIMapEdPlayer.pas:60`). Flagi rynku (0-based) używają klatek 1158..1167 → id 1159..1168 (`KM_ResHouses.pas:835-837`): 2 komplety po 5 klatek (typ A: 1159-1163, typ B: 1164-1168; wniosek z rynku, unverified dla reszty).
- Tannery: `Flag3.Count := 0` (poprawka Remake'a, dwie flagi w jednym miejscu; `:804`). Importer ma pominąć Flag3 tego domu.

### 4.6 Zwierzęta (Swine farm, Stables, Marketplace)

- 2x5x3 pętli na początku dat (§1.1). Rysunek: zwierzę `I` (1..5), wiek `min(age,3)` (`KM_HouseSwineStable.pas:104-106`; `age=0` = brak).
- E: `HouseAnim\Swine farm\Beast\01\` zawiera m.in. id 401-415, 476-501, 562-570; `\02\` m.in. 416-423, 502-517, 571-596 (jeden folder miesza wszystkie 3 wieki; eksport nie zna wieku).
- Rynek: dwa konie z `fMarketBeastAnim[1..2]`, 30 klatek, offset `(-93,-88)`, id klatki = `krok + 1724` (kroki w kodzie to wartość tabeli + `1723`, po `+1` daje `+1724`; `KM_ResHouses.pas:781-788,847-858`; id 1981..2006). Rysowane tyle koni, ile jest sztuk (do 2), `beastId` = numer konia, wiek 1 (`KM_RenderPool.pas:958-960`).

### 4.7 Rynek: towary (zahardkodowane)

`MARKET_WARES` (`KM_ResHouses.pas:150-188`), `MARKET_WARES_TEX_START = 1724`, `MARKET_WARES_TEX_CNT = 323`. Rynek pokazuje **jeden** towar, ten o największej liczbie (`KM_HouseMarket.pas:592-603`). Sprite = `1724 + Off + n - 1`, `n = min(ilość, Count)` (`KM_RenderPool.pas:963-964`: `TexStart-1+n`, `TexStart = 1724 + Off`), offset `(-93,-88)`.

| Ware | Off | Count | Id RXX od..do | | Ware | Off | Count | Id RXX od..do |
|---|---|---|---|---|---|---|---|---|
| wine | 1 | 23 | 1725..1747 | | leather armor | 165 | 6 | 1889..1894 |
| corn | 24 | 23 | 1748..1770 | | lance | 171 | 6 | 1895..1900 |
| stone | 47 | 36 | 1771..1806 | | bow | 177 | 6 | 1901..1906 |
| crossbow | 83 | 2 | 1807..1808 | | sword | 183 | 3 | 1907..1909 |
| wooden shield | 85 | 9 | 1809..1817 | | flour | 186 | 12 | 1910..1921 |
| timber | 94 | 19 | 1818..1836 | | pike | 198 | 3 | 1922..1924 |
| iron ore | 113 | 11 | 1837..1847 | | axe | 201 | 6 | 1925..1930 |
| iron armor | 124 | 3 | 1848..1850 | | coal | 207 | 11 | 1931..1941 |
| iron shield | 127 | 3 | 1851..1853 | | bread | 218 | 12 | 1942..1953 |
| iron | 130 | 5 | 1854..1858 | | skin | 230 | 7 | 1954..1960 |
| gold ore | 135 | 12 | 1859..1870 | | trunk | 237 | 20 | 1961..1980 |
| gold | 147 | 9 | 1871..1879 | | horse (konie, §4.6) | 257 | 26 kl. | 1981..2006 |
| leather | 156 | 9 | 1880..1888 | | sausage | 283 | 16 | 2007..2022 |
| | | | | | pig | 299 | 6 | 2023..2028 |
| | | | | | fish | 305 | 19 | 2029..2047 |

Bloki są ciągłe (sprawdzone sumowaniem), kończą na 2047; w E id 2000-2047 istnieją, 2048-2050 nie. Uwaga na błąd Remake'a: `RemoveMarketWaresShadows` iteruje do `START+CNT-1` = 2046 i pomija 2047 (`KM_ResSprites.pas:564`), bez wpływu na nazwy.

Animacje rynku (Flag1-3, Fire1-8) są wpisane w kodzie (`KM_ResHouses.pas:835-845`): Flag1 `(-80,-33) [1165,1166,1167,1163,1164]`, Flag2 `(-73,-7) [1163..1167]`, Flag3 `(73,-80) [1161,1162,1158,1159,1160]` (wartości 0-based). Ognie: Fire1 `(18,-83)`, Fire2 `(78,-67)`, Fire3 `(-30,-103)`, Fire4 `(-3,-54)`, Fire5 `(-12,-38)`, Fire6 `(39,-47)`, Fire7 `(25,13)`, Fire8 `(-82,-40)` (kroki w `:838-845`). Rynek: Pic 150/151, Pal 152/153 (0-based), `WoodPicSteps=23`, `StonePicSteps=140` (`:817-818`), `WoodCost=5`, `StoneCost=6`.

### 4.8 Pozostałe użycia Houses RX poza grą domów

- Ikona flagi gracza w panelu domu/jednostki/zakładce edytora/nagłówku spectatora: id 1159.. (patrz §4.5). Nie ma innych odwołań do `rxHouses` w `src/gui` (grep).
- `Foot2`, `a1`, `a5`... : zob. §1.3.
- Funkcje `RemoveHouseWorkBackgrounds` (usuwanie tła z klatek pracy) są **martwym kodem**: nie są nigdzie wywoływane (grep). Nie ma wpływu na wygląd.

## 5. Tabele pomocnicze dla importera

### 5.1 Kolejność priorytetów dla nazw `<ware>` (slot -> towar)

Nazwy towarów z `TKMWareType` (`KM_ResWares.pas:60-66`; kolejność KaM: trunk, stone, timber, iron_ore, gold_ore, coal, iron, gold, wine, corn, bread, flour, leather, sausage, pig, skin, wooden_shield, iron_shield, leather_armor, iron_armor, axe, sword, lance, pike, bow, crossbow, horse, fish). Sloty z `HOUSE_DAT_X.Input/Output` (`KM_ResHouses.pas:240-541`), z zamianą dla ArmorSmithy/Workshop (§4.2). **Kolejność w dat (SupplyIn/SupplyOut)**:

| `<house>` | SupplyIn sloty 1..4 | SupplyOut sloty 1..4 |
|---|---|---|
| sawmill | trunk | timber |
| iron_smithy | iron_ore, coal | iron |
| weapon_smithy | coal, iron | sword, pike, crossbow |
| coal_mine | - | coal |
| iron_mine | - | iron_ore |
| gold_mine | - | gold_ore |
| fisherman | - | fish |
| bakery | flour | bread |
| farm | - | corn |
| woodcutter | - | trunk |
| armor_smithy | **iron, coal** (zamiana) | iron_armor, iron_shield |
| store | all (brak sprite'ów, unverified) | all |
| stables | corn | horse |
| school | gold | - |
| quarry | - | stone |
| metallurgist | gold_ore, coal | gold |
| swine_farm | corn | pig, skin |
| watch_tower | stone | - |
| town_hall | gold | - |
| weapon_workshop | timber | axe, lance, bow |
| armor_workshop | **timber, leather** (zamiana) | wooden_shield, leather_armor |
| barracks | warfare (zbiorczo; unverified) | - |
| mill | corn | flour |
| siege_workshop | timber, iron | - (zamawiane, brak wyjścia w tabeli) |
| butchers | pig | sausage |
| tannery | skin | leather |
| inn | bread, sausage, wine, fish | - |
| vineyard | - | wine |
| marketplace | - | - |

Wyjście warsztatów (4 domy `IsWorkshop`) to sloty półki (n = 1..5), reszta to ilość skumulowana. Nazwa pliku: `supply_in/<ware>/<n>`; `supply_out/<ware>/<n>` oraz dla warsztatów `supply_out/<ware>/shelf<n>`.

Weryfikacja: dat `WareInput/WareOutput` (offset 1638/1642) powinny zgadzać się z tabelą po zmapowaniu `WARE_ID_TO_TYPE` (`KM_ResWares.pas:60-66`); czy wartości są 0- czy 1-based oraz jaki jest marker „brak" — unverified. Test importera: rozbieżność tylko loguje, nie przerywa.

### 5.2 Poprawki Remake'a nakładane na dat

Po wczytaniu pliku (`KM_ResHouses.pas:801-858`):
1. `htFishermans`: `ResProductionX := 1`, `WorkerRest := 5` (nie sprite'y).
2. `htTannery`: `Anim[haFlag3].Count := 0`.
3. `htMarket`: syntetyczny rekord (§4.7); `WorkerType := -1`, Sight 10, SizeX/Y 4/3, `MaxHealth := 550` (nieistotne dla sprite'ów).
4. Konie rynku: `fMarketBeastAnim` ręcznie.

## 6. Algorytm mapowania sprite'ów (krok po kroku)

Wejście: `Houses.rxx` (+ `Houses_a.rxx` do cieni), `houses.dat`. Wyjście: PNG + `houses/<house>/house.json` + `houses/_shared/*` + `houses/_unassigned/*` + `houses/mapping.csv` (id, nazwa, klasa).

Konwencje: `id` = numer 1-based z RXX; `ref(x) = x + 1` dla wartości z dat; `x < 0` albo `ref(x)` poza `1..Count` albo `Flag[ref(x)] = 0` -> **pusta klatka** (zachowaj w pętli jako `null`, nie nazywaj).

Kolejność domów (do rozstrzygania „pierwszego właściciela"): indeks dat 0..28 z pominięciem 26, na końcu `marketplace` (§2). Kolejność akcji: enum §3.

**Krok 0: walidacja wejścia.** Plik dat ma rozmiar `2100 + 29*1688 = 51052`, inaczej błąd. RXX: wczytaj `Count` i tablicę `Flag`.

**Krok 1: parsowanie.** `beast[2][5][3]` z offsetu 0; rekordy 0..28 po `1688 B` z pominięciem indeksu 26; zbuduj 29 rekordów (28 z dat + syntetyczny rynek §4.7). Zastosuj poprawki §5.2.

**Krok 2: zbiór wykluczeń Pal.** `P = { ref(WoodPal), ref(StonePal) }` dla 29 domów. Asercja: `Flag[p] = 0` dla `p ∈ P`, inaczej ostrzeżenie (RXX bez obróbki packera -> wtedy trzeba samemu zbudować maskę wzorem §4.1). Zapisz `wood_steps`, `stone_steps` w JSON.

**Krok 3: claimy zahardkodowane (najwyższy priorytet, nazwy w `_shared` lub w `marketplace`).** Dla każdego id ustaw `owner` (jedyny nazywający), kolejne claimy tylko dodają odwołania:
1. korpusy: `ref(StonePic)` -> `<house>/body/stone`, `ref(WoodPic)` -> `<house>/body/wood` (z `*.build_mask`, kroki z kroku 2). Jeśli dwa domy wskazują ten sam id, zachowaj pierwszego i zaloguj.
2. śnieg: `ref(SnowSpriteId)` -> `<house>/body/snow`.
3. stosy budowy: 260..265 -> `_shared/build_supply/wood/1..6`, 267..272 -> `_shared/build_supply/stone/1..6`.
4. dym 889..892 -> `_shared/smoke/0..3`.
5. ogień 1615..1638 -> `_shared/fire/v<(id-1615)/6>/f<(id-1615)%6>`.
6. flagi GUI 1159..1163 -> `_shared/flag_gui/0..4`; (1164..1168 -> `_shared/flag_alt/0..4`, tylko jeśli claimuje je rynek).
7. rynek towary: tabela §4.7 -> `marketplace/wares/<ware>/<n>` (n od 1); konie 1981..2006 -> `marketplace/beast/<k>/<nn>` wg kolejności kroków `fMarketBeastAnim[k]` (pierwsze wystąpienie).

**Krok 4: claimy z dat (priorytet niższy, nazywa pierwszy w kolejności domów/akcji/kroków).**
1. `SupplyIn[s][n]` (`s` 0..3, `n` 1..5): nazwa `<house>/supply_in/<ware(s)>/<n>`; towar z tabeli §5.1 (dat-order). Pomiń wartości `-1`. Brak towaru dla slotu -> `slot<s>` i ostrzeżenie.
2. `SupplyOut[s][n]`: `<house>/supply_out/<ware(s)>/<n>`; dla warsztatów `shelf<n>`.
3. `Anim[a]` dla `a` = enum 0..18 z `Count > 0`: dla kroków `k = 0..Count-1`, sprite `ref(Step[k])`: jeśli nieposiadany -> `<house>/anim/<akcja>/<kk>` (kk = k dwucyfrowo, **numer pierwszego kroku, w którym sprite wystąpił**, nie numer unikalny). Zapisz w `house.json`: `anim.<akcja> = { offset: [MoveX, MoveY], frames: [klucze lub null] }`, długość = `Count`. Dla `Flag1..3` w tannery: pomiń Flag3.
4. `beast[h][b][a]` (`h` 0 = swine_farm, 1 = stables) z `Count > 0`: `<house>/beast/<b+1>/<a+1>/<kk>`, `offset = (MoveX, MoveY)`.
5. `BuildSupply[2][6]`: tylko offsety do `house.json` (`build_supply.wood[n]`, `.stone[n]`), nie sprite'y.

Reguła współdzielenia: sprite z claimu hardkodowanego (krok 3) zachowuje nazwę z kroku 3, wszystkie pętle odwołują się do niej. Sprite współdzielony między **domami** bez claimu hardkodowanego zachowuje nazwę pierwszego właściciela, a każde dalsze użycie jest odwołaniem; wypisz w `sharing.csv` (id, właściciel, użytkownicy), żeby człowiek zdecydował o ewentualnym przeniesieniu do `_shared`. Nie duplikuj PNG.

**Krok 5: pominięcia.** Id z `P` (puste). Dalej: id nieoznaczone, ale z `Flag = 0` -> do `empty.txt`.

**Krok 6: reszta.** Każdy id `1..Count` z `Flag = 1` bez właściciela -> `houses/_unassigned/<id4>`. Raportuj liczbę i zakresy (zwarte przedziały).

**Krok 7: pivot i maski.** Dla każdego eksportowanego sprite'a zapisz pivot (`i16 x, y`) i, jeśli `HasMask`, maskę: dla korpusów jako `build_mask`, dla pozostałych jako `team_mask` (maska koloru drużyny). Rozstrzygnięcie dla korpusów z id > 400: §4.1 (ryzyko). Cień alfa z `Houses_a.rxx` jako osobna warstwa (ADR-0003 pkt 1).

**Krok 8: asercje pokrycia (wypisz, nie przerywaj):** (a) każdy `P` pusty; (b) wszystkie id 1725..2047 mają właściciela; (c) 29 unikalnych id śniegu w 2051..2079 i niepuste; (d) 260-265, 267-272 niepuste; (e) każdy `ref(Step)` niepusty, o ile `Count > 0` (puste = zgłoś); (f) wszystkie klatki ognia mieszczą się w 1615..1638 (jeśli nie, użyj nazwy pierwszego właściciela); (g) porównaj z oracle: dla każdego `(house, akcja)` zbiór id z E `HouseAnim\<EnglishName>\ha_<Akcja>\` (akcje Work1..Flag3) musi równać się zbiorowi unikalnych id pętli z dat (nazwa folderu = angielski tekst GUI domu, więc mapowanie po `HouseNameTextID`, `KM_ResHouses.pas:588`, a nie po polskim CSV).

## 7. Lista wyjątków (podsumowanie)

| # | Wyjątek | Źródło |
|---|---|---|
| 1 | Slot 26 dat pusty; rynek poza plikiem, cały zahardkodowany | `KM_ResHouses.pas:916-920, 806-858` |
| 2 | Sprite'y Pal zerowane w RXX (58 id), maska korpusu = postęp budowy | `KM_ResSpritesEdit.pas:403-443`, `KM_RXXPacker.pas:122` |
| 3 | Zamiana slotów wejścia 1<->2 w armor_smithy i armor_workshop | `KM_RenderPool.pas:909-917` |
| 4 | Warsztaty: wyjście = 5 miejsc półki, nie stos skumulowany | `KM_RenderPool.pas:923-937` |
| 5 | Tannery: Flag3 wyłączona | `KM_ResHouses.pas:804` |
| 6 | Stos materiałów budowy: id wprost 260/267 + offsety z dat bez pivotu X | `KM_RenderPool.pas:728-741` |
| 7 | Śnieg: tabela Remake, 29 sprite'ów 2051-2079 | `KM_ResHouses.pas:243...551` |
| 8 | Rynek: towary 1725-2047, 2 konie, offset (-93,-88) | `KM_ResHouses.pas:144-188, 847-858` |
| 9 | Ikona flagi GUI: Houses id 1159..1163 | `KM_GUIGameHouse.pas:165-166` |
| 10 | Ogień nie jest w eksporcie; id 1615-1638 współdzielone przez wszystkie domy | `KM_ResExporter.pas:620`, `KM_ResSprites.pas:318-323` |
| 11 | Zwierzęta: tablica na początku dat, nie w rekordach | `KM_ResHouses.pas:913` |
| 12 | Tablet i ikona budowy domu to sprite'y **rxGui** (251-279, 301-329), flagpoint GUI 249/660 | `KM_ResHouses.pas:617-620` (ikona), `:729-732` (tablet), `:674-683` (flagpoint) |
| 13 | Wiek zwierzęcia ograniczony do 3, 0 = brak | `KM_HouseSwineStable.pas:105-106` |

## 8. Pokrycie (szacunek arytmetyczny)

Znane klasy (liczba id): korpusy 58, Pal (puste) 58, stosy budowy 12, śnieg 29, towary i konie rynku 323, dym 4, ogień 24, flagi GUI 5 = **513 id**, z czego niepustych **455**. Houses.rxx ma 1862 niepuste sprite'y (`asset-inventory.md` §1; E: 1862 plików) -> do wyjaśnienia przez pętle z dat (Anim, Supply, Beast) i `_unassigned`: **do 1407** (górna granica; część klatek dymu/ognia/flag jest już policzona wyżej). Nie umiem podać dokładnej liczby `_unassigned` bez odczytu dat (unverified). Znani kandydaci: 273, 274 (E: istnieją, nikt ich nie wskazuje w kodzie), ewentualne klatki wskazywane tylko przez `Foot2` lub poza pętlami.

Co zostanie nieobjęte tabelą (do sprawdzenia przez człowieka po pierwszym uruchomieniu): wyniki kroku 6, `sharing.csv`, oraz ostrzeżenia z kroku 8.

## 9. Pytania otwarte

1. Dokładne wartości `Step[]`, `Count`, offsetów i `SupplyIn/Out` (do wyciągnięcia importerem; nie odczytałem pliku binarnego).
2. Czy `WareInput/WareOutput` w dat są 0- czy 1-based i jaki marker „brak" (do porównania z tabelą §5.1).
3. Korpusy z id > 400 (Pal 665-671, 1658-1684): czy w RXX ich maska to wyłącznie postęp budowy (czy maska drużyny została nadpisana)? Do obejrzenia po eksporcie.
4. Czy `Foot2` zawiera ID sprite'ów (stopy/ślady?) i czy są one w RXX.
5. Co to sprite'y 273 i 274 (i inne luki) w Houses.rxx.
6. Czy dym (889-892) i ogień (1615-1638) są faktycznie współdzielone przez wszystkie domy (liczy importer).
7. Rynek w oryginalnym `.rx`: czy sprite'y 151-159 pochodzą z oryginału czy z Remake'a (nie rozstrzygnięte; w repo brak źródeł PNG).
8. Zestaw HD z instalacji Steam: czy `hd\data\defines\houses.dat` ma ten sam układ (poza zakresem; `asset-inventory.md` §5).
