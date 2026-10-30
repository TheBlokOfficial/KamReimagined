# Drzewa w gospodarce (wycinka, sadzenie) i ryby w KaM Remake

Wycinek E17 fazy 3 (podstawa notatki o pierwszej pętli: drwal → tartak → magazyn). Wzrost drzew (`TreeAge`, progi 12/25/40 obsług, faza kafla) jest w [terrain-pace.md](terrain-pace.md) §5; padające drzewo jako sprite w [map-objects-render.md](map-objects-render.md) §2.1. Tu nie powtarzam.
Skróty ścieżek: `T` = `src\terrain\KM_Terrain.pas`, `WP` = `src\units\KM_UnitWorkPlan.pas`, `TM` = `src\units\tasks\KM_UnitTaskMining.pas`, `RME` = `src\res\KM_ResMapElements.pas`. Znaczniki: **[Obs]** widoczne dla gracza, **[Int]** wnętrze Remake'a.
Zmiany po r16397: nie sprawdzano wpisów changelogu dla tych funkcji (do sprawdzenia przy design review).

## 1. Wybór drzewa i miejsca sadzenia

### 1.1 Zasięg i środek

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Zasięg drwala | 10, farmera 10, rybaka 14 ("measured from KaM") | Obs | `src\res\KM_ResUnits.pas:423-431` |
| Metryka odległości | `max + 0,41 × min` z |dx|, |dy|; kafel liczy się, gdy wynik ≤ promień (okrąg ścięty do ośmiokąta) | Obs | `src\common\KM_Points.pas:273-284`, `T:2843` |
| Środek zasięgu | punkt flagi domu (punkt ścinki ustawiany przez gracza, najwyżej 5 kafli od domu), a gdy nieustawiony - lokalizacja przekazana z zadania (nie odczytana, prawdopodobnie wejście domu) | Obs | `WP:259-260`, `src\common\KM_Defaults.pas:306` |
| Kandydaci | kafle z `GetTilesWithinDistance(…, tpWalk)`; implementacja skanera poza zakresem, nie odczytana | Int | `T:2837` |
| Wykluczony | kafle równe `aAvoidLoc` (drzewo, przy którym właśnie się nie udało; zerowy punkt = brak) | Obs | `T:2844`, `WP:170` |

### 1.2 Drzewo do ścięcia (`FindTree`, tryb cięcia)

Drzewo jest kandydatem, gdy **wszystkie**:

| Warunek | Szczegół | Źródło |
|---|---|---|
| Dojrzałość | obiekt jest drzewem w stadium `caAgeFull` **i** `TreeAge ≥ 40` (drzewo w trakcie padania ma już pień, więc odpada) | `T:2849-2850` |
| Dojście | trasa `tpWalk` do któregoś z 4 wierzchołkowych kafli drzewa istnieje | `T:1753`, `T:2765` |
| Czystość wokół | każdy z kafli: sam T, lewy, górny, lewo-górny (poza mapą pomijane) jest nieosiągalny dla drwala **albo** nie stoi na nim jednostka w akcji blokującej (zwierzę, brak akcji, akcja niezablokowana lub wejście/wyjście z domu są OK) | `T:1744-1772` |
| Punkt cięcia | `ChooseCuttingDirection` znajduje kafel, z którego można ściąć (niżej) | `T:2853` |

Młodsze stadia (Age1-3) nie są ścinane. [Obs]. Wyjątek: `CanFindTree` używane do komunikatu "brak drzew" liczy też Age1-3, chyba że `aOnlyAgeFull` (AI) (`T:2799-2805`, `WP:278`). Skutek [Obs]: dom może nie zgłosić wyczerpania, gdy są tylko młode drzewa.

### 1.3 Kierunek podejścia (`ChooseCuttingDirection`) [Obs]

Drwal stoi na jednym z 4 kafli wokół wierzchołka drzewa T (T, lewy, górny, lewo-górny) i patrzy na drzewo:

| Kafel drwala względem T | Kierunek patrzenia | Kolejność sprawdzania (remis wygrywa pierwszy) |
|---|---|---|
| lewo-górny | SE | 1 |
| górny | SW | 2 |
| lewy | NE | 3 |
| sam T | NW | 4 |

Kryterium: najmniejszy `|nachylenie|`, gdzie nachylenie = wysokość środka kafla drwala minus wysokość wierzchołka drzewa. Kara: dla kafli w tym samym wierszu co T (lewy, T) przy nachyleniu < 0 (drzewo wyżej) wartość jest gorsza o `HEIGHT_MAX`, "bo cięcie od frontu drzewa wyżej wygląda źle, siekiera uderza w ziemię". Kafel brany pod uwagę tylko, gdy `RouteCanBeMade(dom, kafel)`. Źródło: `T:2756-2778`, mapowanie kierunku `src\common\KM_Points.pas:883-897`.

### 1.4 Cięcie czy sadzenie (`ChooseTree` + tryb domu)

| Reguła | Wartość | Źródło |
|---|---|---|
| Tryb domu | `wmChop` → tylko cięcie; `wmPlant` → tylko sadzenie; `wmChopAndPlant` (domyślny) → sadzenie wymuszone, gdy zapas pni w domu ≥ `MAX_WARES_IN_HOUSE` (wartość nie sprawdzana), inaczej "dowolne" | `TM:90-109`, `src\houses\KM_HouseWoodcutters.pas:11,43` |
| Dowolne → cięcie, gdy | drzew do ścięcia > 8, **lub** brak miejsc do sadzenia, **lub** `rand < n / (n + p/15)`, gdzie n = liczba drzew, p = liczba miejsc (stare + drugie wybory) | `WP:200-205` |
| Dowolne → sadzenie | w przeciwnym razie (np. 3 drzewa i 30 miejsc: cięcie z prawdopodobieństwem 3/5) | `WP:210-231` |
| Wybór z listy | losowanie ważone: waga = 100 / odległość (euklidesowa) punktu od środka; w środku 200. Dla drzew liczy się kafel stania drwala (punkt cięcia), nie drzewo | `src\common\KM_CommonClasses.pas:1292-1309`, `T:2854` |
| Brak pracy | cięcie bez żadnego drzewa (`CanFindTree` fałsz) → dom oznaczony "wyczerpany" (komunikat "brak drzew"); sadzenie w `wmPlant` bez miejsca → komunikat wyczerpania sadzenia; w trybie mieszanym brak miejsc do sadzenia nie jest wyczerpaniem | `WP:277-282`, `src\houses\KM_Houses.pas:986-989` |

### 1.5 Miejsce do sadzenia (`TileGoodToPlantTree` + `FindTree`)

Lista dwuwarstwowa: **najpierw pnie** (`bestToPlant`), puste miejsca (`secondBestToPlant`) tylko gdy po filtrze brak pni "żeby nie zaśmiecać okolicy" (`T:2861-2864`, `WP:213-231`). Kafel musi spełnić **wszystko**:

| Warunek | Źródło |
|---|---|
| Gleba (`TileIsSoil`), blokada kafla `tlNone`, nie na pasie `X>1`, `Y>1` (dolna/prawa krawędź OK) | `T:1344,1346-1347` |
| Brak drogi/nakładki drogopodobnej na kaflu | `T:1348` |
| Żaden z 8 sąsiadów nie ma obiektu z flagą `DontPlantNear` (komentarz: drzewa i pnie); sąsiedzi górny, lewy i lewo-górny (pętla `I<=0, K<=0`) nie mogą mieć blokady, drogi, pola zboża ani winnicy | `T:1288-1314` |
| Brak budowy/fosy/domu (`tlFenced/tlDigged/tlHouse`) na kaflach górnym, lewym, lewo-górnym i samym | `T:1316-1329` |
| Nie wierzchołek, gdzie tylko przekątna NW-SE jest przejezdna (drzewo mogłoby uwięzić drwala lub zamknąć wąskie przejście) | `T:1331-1339` |
| Obiekt na kaflu: brak albo `CanBeRemoved` (drwal wykopie np. grzyb; pień też) | `T:1351-1352` |
| Przejezdność wysokościowa `hpWalking` | `T:1353` |
| Znaleziony typ drzewa dla wierzchołka (`FindBestTreeType` ≠ brak): co najmniej 2 z 4 narożnych terenów dają ten sam typ drzewa (trawa / żółta trawa / ziemia); teren piasku, wody, śniegu, skały, bagna, lodu, lawy, kamienia itd. = brak | `T:1354`, `T:2963-3015` |
| Dojście `tpWalk` do kafla i brak jednostki w akcji blokującej na kaflu (`TileIsLocked`; inny drwal) | `T:2858-2859` |

Sadzący drwal wchodzi na sam kafel i patrzy na północ (animacja pracy kierunek N) (`WP:219-220,270-271`).

## 2. Wycinka i sadzenie: przejścia obiektu

### 2.1 Cykl ścinania (kolejność zdarzeń) [Obs]

| Faza zadania | Zdarzenie | Ticki (1 tick = 100 ms) | Źródło |
|---|---|---|---|
| 0-1 | wyjście z domu (bez chorągiewki), marsz do punktu cięcia z siekierą | – | `TM:247-266` |
| 2 | sprawdzenie na miejscu: pozycja, zasób wciąż istnieje, `CanWorkAt`; inaczej nowy plan | 0 | `TM:268-273` |
| 4 | praca (animacja cięcia): `WorkCyc × liczba klatek animacji` w danym kierunku | 15 × klatki (liczba z danych animacji, nie odczytana) | `WP:268`, `TM:296-297` |
| 5 | postój przed upadkiem, klatka 5 | 10 | `TM:301` |
| 6 | **`FallTree`** w momencie rozpoczęcia fazy; potem postój po pracy, klatka 5 | 20 | `TM:324-329`, `WP:268` |
| 7-8 | marsz do domu z kłodą, wejście; drzewo pada w tym czasie | – | `TM:331-336` |
| 9 | pień trafia do domu (`ResourcePlan … wtTrunk`) | – | `WP:267` |

Odpoczynek między cyklami: `WorkerWork`/`WorkerRest` domu (poza zakresem, E1/E4).

### 2.2 Przejścia obiektu na kaflu

| Moment | Obiekt na kaflu | `TreeAge` | Efekt na mapie | Źródło |
|---|---|---|---|---|
| Sadzenie (`SetObject`) | sadzonka Age1 | 1 | przejezdność odświeżona na kaflu +1, łączność (przekątne) przeliczona | `T:3163-3170` |
| Wzrost | Age1 → Age2 → Age3 → Full | 1..40 | patrz terrain-pace.md | `T:5475-5489` |
| `FallTree` | **pień od razu** (`CHOPABLE_TREES[…, caAgeStump]`) + animacja upadku "Fall" jako osobna lista | bez zmiany (≥ 40, więc nie rośnie) | przejezdność odświeżona od razu; dźwięk `sfxTreeDown` jeśli kafel w pełni odkryty | `T:3233-3250` |
| Koniec animacji (`ChopTree`), tick `start + Count - 1` | pień zostaje; **znika tylko**, gdy kafel leży bezpośrednio pod wejściem domu lub w jego skosie SE (nie blokować wejścia) | 0 | animacja usunięta z listy, przejezdność i łączność przeliczone | `T:3255-3291`, `T:5434-5436` |

Wnioski [Obs]: drzewo ma obiekty Age1 → … → Full → (pień z animacją upadku nad nim) → pień. Pień **nie znika sam**: zostaje do posadzenia drzewa (drwal preferuje pnie, §1.5) (innych reguł usuwania w tym zakresie nie sprawdzano). Czas upadku = (`Count`-1) ticków, gdzie `Count` = liczba klatek obiektu "Fall" w `mapelem.dat` (map-objects-render.md §2.1). Ostatni krok "nic" po pniu istnieje tylko dla wejścia domu.

### 2.3 Gatunki (`CHOPABLE_TREES`, `RME:61-78`)

13 gatunków, każdy ma 4 stadia wzrostu, obiekt upadku i pień (id pni: 25, 29, 33, 37, 41, 45, 49, 64). Age3 i Full bywają tym samym obiektem (wiersze 1, 5, 9, 10). Id sadzonek Age1: 88, 97, 102, 107, 112, 116, 92, 121, 149, 153, 157, 162, 167 (wiersze 1-13).

### 2.4 Obiekt startowy przy sadzeniu [Obs]

`ChooseTreeToPlace(kafel, caAge1, zawsze)`; losowanie przez `KaMRandom` (RNG symulacji):

| Teren podstawowy kafla (id kafla) | Typ | Losowanie |
|---|---|---|
| 0..3, 5, 6, 8, 9, 11, 13, 14, 18, 19, 56, 57, 66..69, 72..74, 84..86, 93..98, 180, 188 | trawa | wiersz 1 + rand(7) = 1..7 |
| 26..28, 75..80, 182, 190 | żółta trawa | 7 + rand(2) = 7..8 |
| 16, 17, 20, 21, 34..39, 47, 49, 58, 64, 65, 87..89, 183, 191, 220, 247 | ziemia | 9 + rand(5) = 9..13 |
| inny | z `FindBestTreeType` (2 z 4 narożników); brak → losowy z 13 wierszy (`aAlwaysPlace`) | jw. |

Źródło: `T:3018-3045`. Sadzenie anulowane bez skutku (zadanie nadal się liczy), gdy gracz w czasie kopania postawił plan domu: `CanWorkAt` fałsz (`TM:317-323`). Czasy sadzenia: praca `WorkCyc 12 × klatki`, po pracy 0 (`WP:271`).

## 3. Ryby

| Ustalenie | Wartość | Znacznik | Źródło |
|---|---|---|---|
| Model | ryby to **jednostki-grupy** (`utFish`), każda z licznikiem 1..255; domyślnie **10** (misja i edytor mogą ustawić 1..255) | Obs | `src\units\KM_Units.pas:1164-1170`, `src\res\KM_ResUnits.pas:197-198` |
| Wyczerpywanie | każdy połów: licznik -1; przy 0 grupa ginie. Brak kodu zwiększającego licznik poza misją i edytorem, czyli ryby **nie odnawiają się** | Obs | `src\units\KM_Units.pas:1204-1219`, `T:3138` |
| Wygląd grupy | liczba > 8 → pełny stan; 7-8, 5-6, 3-4, 1-2 → kolejne rzadsze animacje | Obs | `KM_Units.pas:1182-1195` |
| Którą grupę łowi | grupa o **największym** liczniku w **całym zbiorniku wodnym** (identyfikator `wcFish` kafla), niezależnie od jej położenia; test samego istnienia bierze dowolną | Obs/Int | `T:3123-3139`, `src\hands\KM_Hand.pas:2280-2305` |
| Wybór łowiska | kafle lądowe w promieniu 14 (metryka §1.1), nie zajęte przez innego rybaka, z trasą `tpWalk`, mające wśród 8 sąsiadów wodę z rybą; para (kafel, kierunek do wody) losowana z listy (wagi równe, `GetRandom` nie odczytany) | Obs | `T:2900-2948` |
| Cykl | rzut żyłki 13 ticków (praca1) → praca `10 × klatki` (praca2) → wciąganie 15 ticków → **połów w fazie 6** (-1 ryba) → 0 ticków po pracy; marsz z rybą tylko, gdy złowiono | Obs | `TM:276-279,302,312-316`, `WP:495` |
| Pre-check | przed połowem `CatchFish(…, testOnly)`; brak ryby → nowy plan | Obs | `TM:201` |
| Brak pracy | brak łowiska → ponowny test z ignorowaniem zajętych kafli; dalej brak → dom "wyczerpany". Komunikat: brak wody w promieniu 14 od kafla pod wejściem → "rybak za daleko", inaczej "nie może łowić" | Obs | `WP:491-498`, `T:2951-2960`, `src\houses\KM_Houses.pas:990-993` |

## Luki i uwagi dla notatki projektowej

- Nie odczytano: `GetTilesWithinDistance` (czy wynik zależy od łączności), `MAX_WARES_IN_HOUSE`, liczby klatek animacji pracy/upadku (dane `.dat`), tabeli wag `TKMPointCenteredList` (przyjęto jak dla `TKMPointDirCenteredList`), flagi `DontPlantNear` dla pni (z komentarza kodu), `TileIsSoil`/`TileIsWater` (definicje kafli).
- [Int] Wybór drzewa i miejsca zależy od `KaMRandom` i kolejności skanu kafli; do gry wystarczy zgodność rozkładu.
- Czas cięcia zależy od liczby klatek animacji w danych jednostki (nie stałej): do ustalenia z `units.dat` przy implementacji.
