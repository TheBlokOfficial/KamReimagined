# Jednostki i grupy z komend misji (`SET_UNIT`, `SET_GROUP`, ...): parametry, rozstawienie, stan początkowy

Repo: `D:\Projekty\kam_remake_ref`, ścieżki `src/...`. Znaczniki: **[O]** Observable, **[I]** Internal, **unverified** = nie potwierdzone w kodzie.
Enumy i sloty sprite'ów jednostek: [sprites-units.md](sprites-units.md) §3 (nie powtarzam). Domy z misji: [house-placement.md](house-placement.md). Teren i passability: [terrain.md](terrain.md).

## 1. Komendy misji dotyczące jednostek

Parser: parametry to liczby całkowite rozdzielone spacją, **maks. 6** na komendę; brakujący parametr ma wartość **-1** (MissionScript.pas:283-310, wywołanie `TokenizeScript(fileText, 6, [])` Standard.pas:140). Współrzędne w skrypcie są 0-based, gra dodaje +1 (X,Y). Komendy są wykonywane **w kolejności pliku**, w jednym przebiegu.

| Komenda | Parametry (P0..) | Efekt | Źródło |
|---|---|---|---|
| `SET_CURR_PLAYER` | `hand` | ustawia bieżącego gracza; gracz wyłączony → `fLastHand = NONE` (kolejne komendy ignorowane); zeruje „ostatni dom/oddział/jednostkę" | Standard.pas:236-245 |
| `SET_UNIT` | `typ x y [ryby]` | jedna jednostka; typ wg `UNIT_OLD_ID_TO_TYPE` (tabela niżej) | Standard.pas:408-421 |
| `SET_UNIT_BY_STOCK` | `typ` | jednostka człowiek (typ ∈ 0..23) na kaflu (Entrance.X, Entrance.Y+1) **pierwszego** Magazynu bieżącego gracza (`FindHouse(htStore,1)`); brak magazynu → nic | Standard.pas:423-429 |
| `SET_UNIT_FOOD` | `kondycja` | ustawia kondycję **ostatnio dodanej** jednostki (`fLastUnit`); `-1` → zostaje losowa; bez poprzedniej jednostki → `AddError` | Standard.pas:445-454 |
| `SET_GROUP` | `typ x y kierunek naRząd liczba` | oddział; typ wg `UNIT_ID_TO_TYPE` (inna tabela niż `SET_UNIT`) | Standard.pas:597-612 |
| `SET_GROUP_FOOD` | `[kondycja]` | kondycja całego **ostatniego** oddziału; `-1`/brak → `UNIT_MAX_CONDITION` (2700) | Standard.pas:634-645 |
| `SEND_GROUP` | `x y kierunek` | rozkaz marszu ostatniego oddziału, wykonywany **po** wczytaniu całej misji (`PostLoadMission`) | Standard.pas:614-632, 153-166; Game.pas:754 |
| `UNIT_ADD_TO_LAST` | `typ` | tylko rekrut do ostatniego baraku (poza zakresem) | Standard.pas:431-443 |
| `ATTACK_POSITION` | – | rozkaz ataku (poza zakresem) | Standard.pas:706 |
| `AI_*` (`SET_AI_PLAYER`, `SET_AI_CHARACTER`, `SET_AI_NO_BUILD`, `SET_AI_AUTO_REPAIR`, `SET_AI_AUTO_ATTACK`, `SET_AI_AUTO_DEFEND`, `SET_AI_DEFEND_ALLIES`, `SET_AI_UNLIMITED_EQUIP`, `SET_AI_ARMY_TYPE`, `SET_AI_START_POSITION`, `SET_AI_DEFENSE`, `SET_AI_ATTACK`) | – | tylko wymienione, poza zakresem | MissionScript.pas:92,134-144 |

- **[O]** Bez komendy dla zwierząt: zwierzęta to **`SET_UNIT` z typem 24..31** (wilk, ryba, wąż wodny, rozgwiazda, krab, wodny kwiat, wodny liść, kaczka). Dodawane **niezależnie od bieżącego gracza** (nawet bez `SET_CURR_PLAYER`) do pseudo-gracza zwierząt `HAND_ANIMAL = -2` (Standard.pas:411-417; HandTypes.pas:30). Zwierzęta zawsze sojusznicze wobec wszystkich (HandsCollection.pas:869-870).
- **[O]** Parametr P3 `SET_UNIT` działa tylko dla **ryby** (`TKMUnitFish`): jeśli `1..255` → liczba ryb w ławicy, inaczej domyślnie **10** (Standard.pas:415-416; ResUnits.pas:197-198; Units.pas:1164-1169).
- **[O]** Ludzie (`SET_UNIT`): wymagają `fLastHand ≠ NONE` i typu w `HUMANS_MIN..HUMANS_MAX` = utSerf..utVagabond (Standard.pas:419; Defaults.pas:645-646). Typ spoza 0..31 → **unverified** (indeks tablicy poza zakresem; w Delphi bez range-check cicho śmieci).
- **[O]** `SET_UNIT` przyjmuje też typy wojskowe 14..23, ale tworzy **pojedynczego wojownika bez oddziału** (`fGroup = nil`, Warrior.pas:160). Nie jest to normalna ścieżka wojska (oddziały = `SET_GROUP`). Zachowanie takiego wojownika dalej: **unverified**.
- **[O]** `PointInMap` dla jednostek: `1 ≤ X ≤ MapX` i `1 ≤ Y ≤ MapY` (Standard.pas:187-191), czyli wierzchołki; kafle prawidłowe to `1..MapX-1` (Terrain.pas:1137-1141). Komenda poza `PointInMap` jest po cichu pomijana.
- **[O]** Kolejność względem `SET_HOUSE`: brak narzuconej, liczy się kolejność w pliku. Jednostka dodana **przed** domem blokuje jego położenie (`IsUnit ≠ nil` → odrzucenie, house-placement §1); dodana **po** domu jest odsunięta (kafle domu nie są `tpWalk`, patrz §2).

### Tabele id → typ

`UNIT_OLD_ID_TO_TYPE` dla `SET_UNIT` (ResUnits.pas:128-135), `UNIT_ID_TO_TYPE` dla `SET_GROUP` (146-157):

| id | `SET_UNIT` | `SET_GROUP` |
|---|---|---|
| 0..13 | Serf, Woodcutter, Miner, AnimalBreeder, Farmer, Carpenter, Baker, Butcher, Fisher, Builder, Stonemason, Smith, Metallurgist, Recruit | te same |
| 14..23 | Militia, AxeFighter, SwordFighter, Bowman, Crossbowman, LanceCarrier, Pikeman, Scout, Knight, Barbarian | te same |
| 24..27 | **Wolf, Fish, Watersnake, Seastar** (zwierzęta 24..31) | **Rebel, Rogue, Warrior, Vagabond** (wojsko TPR) |
| 28, 29 | Crab, Waterflower | brak (`utNone`, odrzucane) |
| 30, 31 | Waterleaf, Duck | Wolf, Fish |
| 32..37 | – | Watersnake, Seastar, Crab, Waterflower, Waterleaf, Duck |
| 38..40 | – | brak |

Uwaga **[O]**: w `SET_GROUP` zwierzęta (id 30..37) przechodzą walidację typu, ale `AddUnitGroup` obsługuje tylko `CITIZEN_MIN..MAX` i `WARRIOR_MIN..MAX` (Hand.pas:615-620), więc **nic nie tworzy**. Wojsko TPR (Rebel..Vagabond) da się postawić **tylko** przez `SET_GROUP`. `SET_GROUP` z typem cywilnym (0..13) stawia `liczba` pojedynczych cywilów, patrz §4.

## 2. Walidacja miejsca

Ścieżka skryptowa używa **autoplace = True** (domyślny argument `TKMHand.AddUnit`, Hand.pas:480-484; zwierzęta `TKMHandCommon.AddUnit` Hand.pas:304-308, komentarz „Animals are autoplaced by default"). Algorytm `FindPlaceForUnit` (HandsCollection.pas:831-862):

1. Wymagany „walk connect" = `WalkConnect[wcWalk]` kafla żądanego, jeśli wywołujący nie podał (UnitsCollection.pas:101-102; Terrain.pas:3931-3943; kafel poza mapą/niechodzalny → 0 = „obojętne").
2. Dla indeksów `I = 0..50` (`MAX_UNITS_AROUND_HOUSE`, Defaults.pas:303) kandydat `P = GetPositionFromIndex(żądany, I)`; bierze **pierwszy** spełniający wszystkie:
   - `TileInMapCoords(P)` (kafel `1..MapX-1`, `1..MapY-1`),
   - `CheckPassability(P, AllowedPassability typu)`,
   - `Land[P].IsUnit = nil`,
   - `wymagany walk connect = 0` lub `WalkConnect[wcWalk](P) = wymagany`.
3. Brak kandydata → jednostka **nie powstaje**, wpis tylko do logu (UnitsCollection.pas:105-109), `AddUnit` zwraca `nil`. Brak komunikatu dla gracza, brak błędu skryptu **[O]**.

`AllowedPassability` (ResUnits.pas:322-333): cywile i wojsko = `tpWalk`; wilk `tpWolf`; ryba, wąż wodny, rozgwiazda, wodny kwiat, wodny liść, **kaczka** = `tpFish`; krab `tpCrab`. Definicja `tpWalk` (teren chodzalny + obiekt nie `AllBlocked` + wysokość + `TileLock` ∈ {none, fenced, fieldwork, roadwork}) w [terrain.md](terrain.md) §passability (linie 19-29), czyli **kafel domu/placu domu, drzewo-blokada, woda, góra odpadają**. Przy ostatniej linii: ryba postawiona na kaflu **lądowym** (ma wtedy niezerowe ID wcWalk) wymaga wody o tym samym ID → nigdzie nie pasuje → ryba nie powstaje **[O, wnioskowane z kodu, unverified w grze]**.

### Spirala `GetPositionFromIndex(origin, i)` (KM_CommonUtils.pas:650-689)

**[O]** Kolejność szukania wolnego kafla (dokładna, przydatna do powtórzenia pozycji):

- Pierścień k (k = 1,2,...) ma promień `r = k-1` i zaczyna się od indeksu `Rings[k]` = 0, 1, 9, 25, 49 (dla k=1..5). Pierścień 1 = sam kafel (i=0), pierścień 2 = 8 sąsiadów (1..8), pierścień 3 = 16 (9..24), pierścień 4 = 24 (25..48), pierścień 5 daje tylko i=49, i=50 (promień 4: kafle (0,-4), (+1,-4)). Zakres 0..50 daje 51 kandydatów.
- W pierścieniu o promieniu r kafle (offset dx,dy; Y rośnie na południe) idą **zgodnie z ruchem wskazówek zegara, od górnego środka**: `(0,-r)` → prawo wzdłuż górnej krawędzi do `(r,-r)` → w dół prawą krawędzią do `(r,r)` → w lewo dolną do `(-r,r)` → w górę lewą do `(-r,-r)` → w prawo górną do `(-1,-r)` (koniec pierścienia). Pierścień 2: `(0,-1),(1,-1),(1,0),(1,1),(0,1),(-1,1),(-1,0),(-1,-1)` (zweryfikowane ręcznie ze wzorów 673-687).
- Kandydat spoza mapy jest pomijany (`continue`), indeks się nie cofa.

## 3. Zajętość kafli

- **[I]** Pole `Land[y,x].IsUnit` (wskaźnik, `nil` = wolny): jedna jednostka na kafel, **także zwierzęta i ryby** (ten sam konstruktor `TKMUnit.Create` → `gTerrain.UnitAdd(PositionNext, Self)`, Units.pas:1282-1283; Terrain.pas:4244-4250 z asercją „Tile already occupied"; `HasUnit` 3909-3913).
- **[O]** Zajmuje kafel `PositionNext` (przy tworzeniu = kafel startowy). Jednostki wewnątrz domu (`aInHouse ≠ nil`) kafla nie zajmują (Units.pas:1281-1283), ale ścieżka skryptowa nigdy nie tworzy jednostek w domu.
- **[O]** Co blokuje stawianie: inna jednostka (dowolna, w tym zwierzę), brak `tpWalk` (§2). Pole zboża/winnicy, droga, drzewo bez `AllBlocked` nie blokują, jeśli `tpWalk` jest ustawione (patrz terrain.md).
- **[I]** Wersja bez autoplace (`aAutoPlace = False`, np. MapEd) przy zajętym kaflu rzuca `ELocError` (UnitsCollection.pas:121-127). Ścieżka misji tego nie używa, ale `SET_GROUP` ma `try/except ELocError` → `AddError` (Standard.pas:607-612), więc i tak nie wywołuje się.
- **[I]** Kafel jest zwalniany/zajmowany przy ruchu (`UnitWalk`, `UnitRem`, `UnitSwap`, Terrain.pas:4256-4287). Poza zakresem pierwszego kroku.

## 4. Oddział z `SET_GROUP`

Wywołanie: `AddUnitGroup(typ, (x+1,y+1), TKMDirection(P3+1), P4, P5)` (Standard.pas:600-606). Wymaga `PointInMap(x+1,y+1)` i `typ ≠ utNone`.

**[O]** Kierunek: `P3` 0..7 → `dirN, NE, E, SE, S, SW, W, NW` (enum `dirNA, dirN, dirNE, dirE, dirSE, dirS, dirSW, dirW, dirNW`, Points.pas:8). `P3` brak (-1) → `dirNA` → `Assert(aDir <> dirNA)` (Hand.pas:612): crash/błąd, **unverified** jak obsługuje release.

**[O]** Typy cywilne (0..13): `liczba` razy `AddUnit(typ, pozycja)` w tym samym miejscu, z autoplace (czyli kolejne pierścienie spirali z §2), kierunek zawsze `dirS` (Hand.pas:615-617). `naRząd` i `kierunek` ignorowane. Zwracany oddział `nil`.

**[O]** Typy wojskowe (`WARRIOR_MIN..MAX` = Militia..Vagabond, Defaults.pas:639-640): `TKMUnitGroup.Create` (UnitGroup.pas:279-337):

1. `fOrderLoc = (x, y, kierunek)` („gdzie stoi" po Halt).
2. **Jeden** wspólny losowy `newCondition` dla całego oddziału (patrz §5, wywołanie RNG nr 1) (302).
3. `desiredArea = WalkConnect[wcWalk]` kafla `(x,y)` (319).
4. Dla `I = 0 .. liczba-1`: `unitLoc = GetPositionInGroup2(x, y, kierunek, I, naRząd, MapX, MapY, doesFit)` (322). `doesFit = False` (pozycja poza `1..MapX-1`, `1..MapY-1`) → członek **pomijany** (323). Inaczej `AddUnit(typ, (unitLoc, kierunek), autoplace=True, wymagany connect = desiredArea)`; `nil` → pomijany (325-326). Udany członek: `AnimStep = UNIT_STILL_FRAMES[kierunek]`, dodany do listy, `Condition = newCondition` (328-330).
5. `UnitsPerRow = naRząd` przycięte do `1..Count` (Count = faktycznie postawieni) (335, 661-667).
6. Oddział z 0 członków (`IsDead`) jest usuwany (UnitGroups.pas wersja `AddGroup`, UnitGroup.pas:2403-2408) i `AddUnitGroup` zwraca `nil`; wtedy `fLastTroop := nil` (nadpisuje poprzedni), a kolejne `SET_GROUP_FOOD`/`SEND_GROUP` dostają `AddError`/są ignorowane.

**[O]** Dowódca / chorąży: **nie ma flagi**; `FlagBearer = fMembers[0]` (UnitGroup.pas:513-518), czyli pierwszy **faktycznie postawiony** członek (zwykle indeks 0 = kafel dowódcy, ale gdy ten się nie udał, chorążym zostaje następny).

**[O]** Maksymalny rozmiar: skrypt nie ma limitu poza typem `Word` (`liczba`, `naRząd`); `P5 = -1` (brak) to prawdopodobnie 65535 po rzutowaniu na Word, **unverified**. W praktyce ogranicza go wolne miejsce (autoplace sięga 51 kafli od każdej pozycji). Limit edytora `MAPED_GROUP_MAX_CNT = 200` (MapEdTypes.pas:86).

### Funkcja pozycji `GetPositionInGroup2` (KM_CommonUtils.pas:618-646)

**[O]** Wejście: origin (OX,OY), kierunek `d`, indeks `i`, `naRząd = n` (>0).

```
if i == 0: (rx, ry) = (OX, OY)                       // dowódca = origin
else:
    if i <= n div 2: i = i - 1
    px = (i mod n) - (n div 2)
    py =  i div n
    k  = DirRatio[d]          // 1, 1.41, 1, 1.41, 1, 1.41, 1, 1.41 dla N,NE,E,SE,S,SW,W,NW
    a  = DirAngle[d] stopni   // 0, 45, 90, 135, 180, 225, 270, 315
    rx = OX + Round(px*k*cos(a) - py*k*sin(a))
    ry = OY + Round(px*k*sin(a) + py*k*cos(a))
doesFit = 1 <= rx <= MapX-1 and 1 <= ry <= MapY-1
wynik = rx, ry przycięte do 1..MapX-1, 1..MapY-1
```

- **[O]** Układ dla `d = N`, `n = 5`: rząd 0 (przód) ma 5 miejsc `x = -2..2`, dowódca (`i=0`) w środku `x=0`; indeksy 1,2 → `x=-2,-1`; 3,4 → `x=1,2`. Kolejne rzędy `y = 1,2,...` (na południe, za frontem) wypełniane od `x=-2` do `x=2` (indeksy 5..9, 10..14, ...). Inne kierunki = obrót tego układu o kąt `a` wokół origin (dla N=0°, E=90°, S=180°, W=270°), przy ukośnych (NE, SE, SW, NW) dodatkowo rozciągnięcie ×1.41 (stąd rzeczywiste odstępy są ~1 kafel po zaokrągleniu, nie 1.41).
- **[I]** `Round` w Delphi = zaokrąglenie do parzystej przy .5 (banker's). `sin/cos` obliczane w zmiennoprzecinkowym; dla kątów prostych wynik jest dokładnie całkowity. Dla przekątnych wartości `k*cos(45°)` ≈ 0.99703 mnożone przez małe całkowite, nie trafiają w .5 dla `|px|,|py|` < ~168. Można zastąpić tablicą całkowitą (8 kierunków × (px,py)); weryfikować testem na wszystkich kombinacjach (unverified).
- **[O]** Kierunek członków: wszyscy dostają `kierunek` oddziału (`KMPointDir(unitLoc, aDir)` 325) i `FaceDir = fOrderLoc.Dir` (AddMember, UnitGroup.pas:696). Ten sam kierunek dla dowódcy.
- **[O]** Błędna pozycja członka: poza mapą → pominięty (bez szukania); zajęta/niechodzalna → autoplace w spirali §2 (z ograniczeniem do tej samej „wyspy" `desiredArea`); nic w 51 kafli → pominięty. Członkowie nie są sprawdzani względem siebie poza `IsUnit`, więc kolejność ma znaczenie: indeks mniejszy ma pierwszeństwo do swojego kafla.

## 5. Stan początkowy jednostki

Źródło: `TKMUnit.Create` (Units.pas:1238-1291), `TKMUnitFish.Create` (1164-1170), `TKMUnitWarrior.Create` (Warrior.pas:156-167).

| Aspekt | Wartość | Źródło |
|---|---|---|
| Pozycja | kafel startowy: `fPositionF` = `KMPointF(kafel)` (środek-wierzchołek kafla; ułamkowa dopiero w ruchu), `PositionRound = Prev = Next = kafel` | Units.pas:1247-1250 |
| Kierunek | `SET_UNIT`, zwierzęta: **zawsze `dirS`**; `SET_GROUP`: kierunek z komendy | Hand.pas:483,307; UnitGroup.pas:325 |
| Klatka animacji | `AnimStep = UNIT_STILL_FRAMES[kierunek]`, tablica `(0,3,2,2,1,6,7,6,6)` dla `NA,N,NE,E,SE,S,SW,W,NW` (czyli `dirS` → 6, N → 3, E → 2, W → 6) | Units.pas:1255; ResUnits.pas:181 |
| Akcja początkowa | stoi: `SetActionStay(10, uaWalk)` (cywile, wojsko), zwierzęta `SetActionLockedStay(10, uaWalk)` (nie można ich odepchnąć); 10 = czas w tickach | Units.pas:1274-1277 |
| Zadanie (task) | brak; cywil nie idzie do domu na starcie, nie ma przypisanego domu (`fHome = nil`); `House.PostLoadMission` jest pusty | Units.pas:1245; Houses.pas:2173-2176 |
| Myśl / widoczność | `thNone`, `Visible = True` | Units.pas:1244,1253 |
| HP | `HitPointsMax` = `unit.dat.HitPoints` (pełne) | Units.pas:1269, 1657-1660 |
| Kondycja (głód) | **losowa**, patrz niżej | Units.pas:1262-1267 |
| Odkrycie mapy | gracze (0..26): promień `Sight` z unit.dat wokół kafla, `FOG_OF_WAR_MAX`; zwierzęta nie | Units.pas:1288-1290 |
| Statystyki gracza | `fStats.UnitCreated(typ, False)` dla ludzi (nie dla zwierząt) | Hand.pas:513-514 |
| Ticker | `fTicker = ID jednostki` (rozkłada aktualizacje); ID z `gUIDTracker` rosnące w kolejności tworzenia | Units.pas:1241; UnitsCollection.pas:130 |

**Kondycja [O/determinizm]:**

- Wzór: `Condition = Round(2700 * (0.6 + KaMRandomS2(0.1)))`; `UNIT_MAX_CONDITION = 45*60 = 2700`, `BASE = 0.6`, `RANDOM = 0.1` (Defaults.pas:371,374-375). Zakres 1350..1890 (50%..70% pełnej), czyli odpowiada „45 minut życia, głód zaczyna się poniżej 6*60 = 360".
- `KaMRandomS2(0.1) = KaMRandom(Round(0.1*20000)+1 = 2001) / 10000 - 0.1`, czyli całkowite `n ∈ 0..2000`, `/10000 - 0.1` (CommonUtils.pas:1540-1542). `KaMRandom(aMax) = Trunc(KaMRandom() * aMax)` (1486-1491).
- Generator: Park–Miller minimal standard, `A=16807, M=2^31-1, Q=127773, R=2836`; `seed' = A*(seed mod Q) - R*(seed div Q)`, jeśli ≤ 0 to `+M`; wynik `seed'/M` (CommonUtils.pas:1425-1451). Seed dopuszczalny `1..2^31-2` (1365-1367).
- **Dokładnie jedno wywołanie `KaMRandom()` na jednostkę** w `TKMUnit.Create` (włącznie ze **zwierzętami**, które też wołają ten konstruktor; wartość zwierzęcia jest nieużywana, ale zużywa RNG). Brak wywołania w MapEd (tam `GetDefaultCondition` = Round(2700*0.6) = 1620, Units.pas:2706-2709).
- Oddział: **1** wywołanie dla `newCondition` oddziału (UnitGroup.pas:302), **plus** po 1 wywołaniu na każdego faktycznie utworzonego członka (konstruktor `TKMUnit.Create`; wartość członka jest potem nadpisana `newCondition`). Czyli oddział z M postawionymi członkami zużywa `1 + M` wywołań, w kolejności: najpierw oddział, potem członkowie w kolejności indeksu. Pominięci członkowie (`doesFit=False` lub `nil`) nie zużywają RNG. Cywile z `SET_GROUP`: po 1 wywołaniu na cywila, bez wywołania „grupowego".
- Seed podczas wczytywania misji: `SetKaMSeed(4)` w konstruktorze gry przed utworzeniem terenu/hands (Game.pas:434); dopiero `AfterStart` ustawia losowy seed (jedno-gracz: `RandomRange(1, 2147483646)`, wieloosobowy: seed z lobby) (Game.pas:770-776). **Wniosek:** kondycje jednostek ze skryptu są w Remake deterministyczne (seed 4 + liczba i kolejność wcześniejszych wywołań RNG w trakcie wczytywania, które nie zostały zbadane — unverified, w tym czy domy/teren wołają RNG przed jednostkami). Pozostaje obserwowalne tylko jako „kiedy głodne".
- `SET_UNIT_FOOD`/`SET_GROUP_FOOD` nadpisują (Units.pas:1936 przycina do `0..2700`). RNG i tak już zużyty.
- Zaokrąglenie `Round` (banker's) na `Single`: remisy występują (np. `n=50` → 0.27*n = 13.5); wynik ±1 zależy od szumu zmiennoprzecinkowego, **unverified**.

## 6. Pola stanu jednostki Remake (Internal, kontekst)

Z `TKMUnit` (Units.pas:84-111): `fType` (typ), `fTask`, `fAction`, `fThought`, `fHitPoints: Byte`, `fHitPointCounter: Cardinal` (regeneracja HP), `fCondition: Integer`, `fStartWDefaultCondition: Boolean` (tylko MapEd), `fTicker: Cardinal`, `fHome: TKMHouse`, `fInHouse: TKMHouse`, `fPositionF: TKMPointF`, `fPositionRound/Prev/Next: TKMPoint`, `fDirection: TKMDirection`, `fVisible`, `fIsDead`, `fKillASAP`, `fDismissASAP`, `fKillASAPShowAnimation`, `fKilledBy: HandID`, `fLastTimeTrySetActionWalk`, `AnimStep: Integer`, `IsExchanging`, `HitPointsInvulnerable`, `Dismissable`, `fVisual`; z bazy encji: UID, właściciel. Warrior dodatkowo: `fGroup`, kolejne rozkazy (`fOrder`, `fNextOrder`, `fOrderLoc`, cele), `fRequestedFood`, `FaceDir` (Warrior.pas:156-185). Ryba: `fFishCount`. Dla pierwszego kroku potrzebne: typ, właściciel, kafel, kierunek, kondycja, (HP).

## 7. Statystyki: unit.dat czy kod

- **[O]** HP, Attack, AttackHorse, Defence, Speed, Sight pochodzą z `unit.dat` (`TKMUnitSpecLegacy`, ResUnits.pas:20-29, własności 74-79; ładowane `LoadUnitsDat` 702-703). Prędkość: `Speed / 240` kafla na tick (ResUnits.pas:436-440). HP w jednostce jako `Byte`.
- **[O]** Nadpisania w kodzie `PatchUnitSpec` (ResUnits.pas:566-606), stosowane **tylko gdy wartość z pliku równa się domyślnej oryginału**:

| Jednostka | Pole | Wartość z .dat | Po nadpisaniu |
|---|---|---|---|
| Scout | Sight | 9 | **13** |
| Vagabond | Attack | 40 | **35** |
| Rebel | AttackHorse | 60 | **50** |
| LanceCarrier | AttackHorse | 55 | **60** |
| Scout, Knight, Vagabond | Speed | 39 | **40** (kroki na kafel po zaokrągleniu) |

- **[I]** Dalej wyliczane: `StepsPerTile = Round(1/Speed)`, `...Diag = Round(1.41/Speed)`, `...Storm...` (ResUnits.pas:600-606). Nie dotyczy jednostek stojących.
- Poza `unit.dat` Remake dodaje: `AllowedPassability` (§2), `ArmyPower`, `MiningRange` itd. (ResUnits.pas:80-92).

## 8. Minimalny zakres pierwszego kroku

Cel: jednostki z misji stoją tam, gdzie w Remake, z tym samym kierunkiem; bez AI i ruchu.

**Musi być w imporcie (parser `.dat`, komendy już generyczne):**
- Obsługa kolejności i „bieżącego gracza": `SET_CURR_PLAYER` (wyłączony gracz → pomijaj), `SET_UNIT`, `SET_GROUP`; opcjonalnie `SET_UNIT_BY_STOCK` (wymaga pozycji Magazynu: Entrance.X, Entrance.Y+1 pierwszego Magazynu gracza).
- Dwie tabele id → typ (§1), w tym zwierzęta z `SET_UNIT` 24..31 jako „gracz zwierząt" (-2). Brak kodu typów/enumów w parserze, tylko w warstwie symulacji/danych.
- Indeks 0-based → 1-based (+1), `PointInMap` (wierzchołki) kontra `TileInMapCoords` (kafle `1..MapX-1`).
- `SET_GROUP`: cywile (`liczba` pojedynczych, `dirS`) oraz wojsko wg §4.

**Musi być w stanie symulacji:**
- Encja: typ, właściciel (w tym „zwierzęta"), kafel (liczby całkowite), kierunek (9 wartości lub 8 + brak), kondycja (int 0..2700).
- Mapa zajętości `IsUnit` (jedna jednostka na kafel, zwierzęta też).
- Passability per typ: `tpWalk`, `tpWolf`, `tpFish`, `tpCrab` (z terrain.md; niezbędne do odrzucania kafli) oraz „walk connect" (ID wyspy) kafli, jeśli chcemy wierność autoplace dla oddziałów (można zacząć bez, ryzykując różnice w rzadkich przypadkach, **unverified** jak często maski się różnią).
- Spirala `GetPositionFromIndex` (0..50), funkcja `GetPositionInGroup2`, kolejność tworzenia jednostek = kolejność pliku (wpływa na wynik autoplace i na RNG).
- Chorąży = pierwszy postawiony członek; `UnitsPerRow` i `fOrderLoc` (do przyszłych rozkazów) opcjonalnie.
- Kondycja: jeśli chcemy wierności „kiedy zgłodnieje", to 1 wywołanie RNG na jednostkę (zwierzęta też) + 1 na oddział; wartość w zakresie 1350..1890. Dla prostego startu wystarczy kondycja stała 1620 (wartość MapEd) lub własny RNG; konsekwencja widoczna dopiero przy głodzie. Dokładna zgodność z sekwencją seed=4 wymaga znajomości wcześniejszych wywołań RNG (unverified), więc **nie obiecywać**.
- Pole `HP` = `HitPoints` z unit.dat (nadpisania §7 dla Scout/Knight/Vagabond dotyczą prędkości, nie HP).

**Wizualnie (render robi inny agent):** klatka spoczynkowa `UNIT_STILL_FRAMES[kierunek]` (§5), flaga przy chorążym. Odkrycie mapy z `Sight` (promień z unit.dat, Scout 13) jest widoczne w grze, ale należy do osobnej decyzji o mgle.

**Nie trzeba w pierwszym kroku:**
- `SEND_GROUP` (w Remake grupa rusza po wczytaniu; bez niej stoją w punkcie `SET_GROUP`, **odstępstwo widoczne**, wymaga D3 w deviations.md, jeśli się je zostawi), `SET_GROUP_FOOD`/`SET_UNIT_FOOD` (proste: nadpisanie kondycji), `UNIT_ADD_TO_LAST`, `ATTACK_POSITION`, wszystkie `AI_*`.
- Zadania, akcje, ruch, głód/jedzenie, przypisanie do domu (`fHome`), rejestry budowy/dostaw, statystyki, regeneracja HP, myśli, śmierć.
- Zachowanie zwierząt (wędrowanie, ławice ryb) oprócz startu.
- `SET_UNIT` z typami wojskowymi 14..23 (pojedyncze wojsko bez oddziału): rzadkie; zdecydować, czy odrzucać, czy tworzyć jako jednostkę bez oddziału.

## Otwarte pytania

1. Czy wcześniejsze wywołania RNG w trakcie wczytywania misji (domy, teren, drogi) przesuwają sekwencję seed=4 przed jednostkami? (nie sprawdzono; potrzebne tylko dla zgodności „bit w bit" kondycji.)
2. Jak wygląda przypisywanie cywili ze skryptu do domów po starcie (`fHome=nil`; kod `TKMUnitCitizen.UpdateState`/`House` nie czytany): rozwiązuje to dopiero symulacja pracy, nie pierwszy krok.
3. Zachowanie `SET_UNIT` z id spoza 0..31 oraz `SET_GROUP` z brakującym kierunkiem/licznikiem (asercja/range-check w release): unverified.
4. Dokładna zgodność `Round` na `Single` dla kondycji (remisy .5) i `Round` pozycji członków na przekątnych: wymaga testów C++ vs ręcznie policzone tabele.
5. Wartości HP/Speed/Sight dla poszczególnych typów to dane z `unit.dat` (nieczytane tu; layout rekordu `TKMUnitSpecLegacy` w ResUnits.pas:~10-29, pełny layout pliku do potwierdzenia przez loader).

## Uzupełnienia (O1–O6)

Skróty ścieżek: `T` = `Ref\terrain\KM_Terrain.pas`, `WC` = `Ref\terrain\KM_TerrainWalkConnect.pas`, `UG` = `Ref\units\KM_UnitGroup.pas`, `MS` = `Ref\mission\KM_MissionScript_Standard.pas`, `H` = `Ref\hands\KM_Hand.pas`, `TS` = `Ref\res\KM_ResTileset.pas`. Uzupełnia pytania O1, O2, O5, O6 z `units.md` (przegląd, w historii git) §12. O3 jest w `unit-render.md` (Uzupełnienia).

### O1. Warunki flag przechodniości `tpWalk/tpWolf/tpFish/tpCrab` (`T:3752-3863`)

**Wspólna bramka [O]:** wszystkie cztery flagi wchodzą do bloku `if TileLock in [tlNone, tlFenced, tlFieldWork, tlRoadWork]` (`T:3773-3838`); kafel z `tlDigged` lub `tlHouse` nie dostaje żadnej z nich. (Poza blokiem są tylko `tpOwn`, `tpWorker`, `tpFactor`, `tpElevate`.) Reguła rogów, flagi kafla i wysokość działają jak niżej.

| Flaga | Warunki (wszystkie muszą zachodzić), poza bramką `TileLock` | Plik:linia |
|---|---|---|
| `tpWalk` | `TileIsWalkable` (flaga `Walkable`, reguła rogów z `aAllow2CornerTiles=True`) **i** obiekt kafla nie ma `AllBlocked` **i** `CheckHeightPass(hpWalking)` | `T:3775-3778` |
| `tpFish` | **tylko** `TileIsWater` (flaga `Water`, reguła rogów 3 z 4). Brak sprawdzenia obiektu, wysokości, nakładki, pól | `T:3818-3819` |
| `tpCrab` | `TileIsSand` (flaga `Sand`, rogi 3 z 4) **i** brak `AllBlocked` **i** nakładka nie jest `toDig4`/`toRoad` (`ROAD_LIKE_OVERLAYS`, `KM_TerrainTypes.pas:175`) **i** nie pole zboża **i** nie pole winorośli **i** `CheckHeightPass(hpWalking)` | `T:3821-3828` |
| `tpWolf` | `TileIsSoil` (flaga `Soil`, rogi 3 z 4) **i** brak `AllBlocked` **i** nie pole zboża **i** nie pole winorośli **i** `CheckHeightPass(hpWalking)`. Drogi NIE blokują wilka (komentarz „Wolf are big enough to run over roads”). Nie wymaga flagi `Walkable` | `T:3830-3837` |

**Reguła rogów kafla [O]** (`TileHasParameter`, `T:1547-1585`): kafel bez warstw przejść (`HasNoLayers`) sprawdza flagę tylko na terenie bazowym. Kafel z warstwami (przejścia terenu): liczone są 4 rogi (`GetTileCornersTerKinds`); jeśli którykolwiek róg to `tkLava` lub `tkAbyss`, wynik = Fałsz (dla każdej flagi); flaga ma być prawdziwa dla `BASE_TERRAIN[róg]` na co najmniej 3 rogach. Wyjątek: `Walkable` wywołuje się z `aAllow2CornerTiles=True` (`T:1595`), co przyjmuje też 2 rogi, jeśli teren bazowy kafla ma flagę. `Water/Sand/Soil` używają 3 z 4 (brak wyjątku: `T:1365-1375, 1523-1526`). `aStrictCheck` (odrzuca `tkGrassyWater/Swamp/Ice/Water/FastWater`) jest dla „roadable”, nie dla tych czterech.

**`AllBlocked` [O]:** flaga obiektu z `gMapElements[Obj]` (dane map-elements, nie tilesetu); sprawdzana dla `tpWalk/tpCrab/tpWolf`, nie dla `tpFish`. Obiekt „blokujący” (np. drzewo, kamień) zeruje więc te flagi na kaflu; ryba pływa pod obiektem.

**`CheckHeightPass(hpWalking)` [O]** (`T:4866-4919`): `TestHeight(25)` na 4 wierzchołkach kafla `[1 2 / 3 4]`: `|h1-h2|<25`, `|h3-h4|<25`, `|h3-h1|<25`, `|h4-h2|<50`, `|h1-h4|<25`, `|h3-h2|<50` (dwie przekątne/krawędzie mają podwójną tolerancję). Poza mapą = Prawda. `hpBuilding` używa 18.

**Skąd flagi kafla [O/Internal]:** `Water/Sand/Soil/Walkable/HasWater` to pola `TKMTileParams`, wczytywane z `data\defines\tiles.json` (`TS:113`, `LoadFromJson` `TS:756-796`, odczyt `TS:459-541`); stary kod, który wyliczał je z list ID, jest w komentarzach (`TS:152-163`). Indeks to numer kafla terenu (`Land.BaseLayer.Terrain`, a dla rogów `BASE_TERRAIN[tkKind]`). Plik `tiles.json` w repo Remake'a jest tekstowy (468 trafień flag `true` dla `Water/Sand/Soil/Walkable`); dokładne zbiory ID wyciąga reader z niego, nie z kodu (unverified: nie czytano listy).

**Wniosek dla rekonstrukcji [O]:** poprawne umieszczenie zwierząt z `SET_UNIT` wymaga w danych terenu flag `Water/Sand/Soil/Walkable` per kafel terenu, `AllBlocked` per obiekt, wysokości i `TileLock`. Ryba: tylko woda. Krab: piasek, bez dróg. Wilk: ziemia, drogi OK.

### O2. `UpdateWalkConnect` / `KM_TerrainWalkConnect.pas`

| Aspekt | Fakt [O] | Plik:linia |
|---|---|---|
| Typy | `wcWalk`->`tpWalk`, `wcRoad`->`tpWalkRoad`, `wcFish`->`tpFish`, `wcWork`->`tpWorker` (`wcWork` = „CanWorker”) | `WC:42-43`, `Ref\common\KM_Defaults.pas:598-603` |
| Id | `Byte` na kafel i typ (`Land.WalkConnect[wc]`); 0 = kafel nieprzechodni (brak flagi) albo (FloodFill) kafel w 1-kaflowej wyspie | `KM_TerrainTypes.pas:121`, `WC:298, 309-314` |
| Sąsiedztwo | 8-sąsiedztwo dla `wcWalk/wcFish/wcWork`; 4-sąsiedztwo dla `wcRoad` (`AllowDiag := aWC <> wcRoad`) | `WC:54, 268-287` |
| Przekątna | Krok po przekątnej jest dozwolony tylko, gdy odpowiedni obiekt NIE ma `DiagonalBlocked`: do (X-1,Y-1) obiekt na (X,Y); do (X-1,Y+1) obiekt na (X,Y+1); do (X+1,Y-1) obiekt na (X+1,Y); do (X+1,Y+1) obiekt na (X+1,Y+1) (obiekt „na rogu” wspólnym obu kafli, czyli `CanWalkDiagonally`) | `WC:270-286`; definicja `T:2150-2169` |
| `CanWalkDiagonally` | Zwraca Prawda, jeśli kafle nie są przekątnymi sąsiadami; inaczej `not DiagonalBlocked` obiektu z tablicy `gMapElements` na kaflu zależnym od kierunku (4 przypadki jak wyżej, `Land[aY,aX]` / `Land[aY+1,aX]` / `Land[from]` / `Land[from.Y+1,from.X]`). Nie sprawdza przechodniości kafli bocznych, tylko ten jeden obiekt | `T:2150-2169` |
| Algorytm | Domyślnie flood fill (rekurencyjny): `FEAT_CCL_WALKCONNECT=False`; CCL jest alternatywą, która numeruje też wyspy 1-kaflowe. Id rosną od 1 po skanie wierszami (Y, potem X); `Assert(areaId<255)` | `Ref\common\KM_Defaults.pas:100`, `WC:412-418, 291-319` |
| Wyspa 1-kaflowa | Flood fill odrzuca ją: `Count<=1` -> id cofnięte, kafel = 0 (więc „nieprzechodni” dla porównań id). CCL tego nie robi | `WC:309-314` |
| Granice | Kafle 1..MapX-1 / 1..MapY-1 (`KMClipRect`); w wypełnianiu `X-1>=1`, `Y+1<=MapY` | `T:4602`, `WC:268-287` |
| Wyliczanie przyrostowe | `DoUpdate`: pomija, jeśli przechodniość się nie zmieniła; lokalnie, gdy rect+1 (pole <64) zawiera dokładnie 1 id przed i po; inaczej globalny przelicz całej mapy | `WC:57-117, 126-162` |

**Czy wczytywanie misji przelicza WalkConnect na bieżąco [O]:** tak, dla domów i pól; dla dróg dopiero na końcu.
- Wczytanie mapy (teren) liczy `UpdateWalkConnect([wcWalk, wcFish, wcWork], MapRect, True)` raz (`T:473, 550`). `wcRoad` nie jest tu liczony.
- `SET_HOUSE`: `CanPlaceHouseFromScript` -> `AddHouse` (`MS:360-366`, `H:1286-1290`) -> `gTerrain.SetHouse`, które zawsze, bez flagi trybu, wywołuje `UpdatePassability` i `UpdateWalkConnect([wcWalk,wcRoad,wcWork], rect(X-3..X+2, Y-4..Y+1), objectsEffected)` (`T:4674-4675`). Obiekty w obrysie domu są zerowane (`T:4656`). Wniosek: `SET_UNIT`/`SET_GROUP` występujące w skrypcie PO `SET_HOUSE` widzą już nowy układ wysp i nieprzechodni kafel domu. (Wysokości domu są spłaszczane `FlattenTerrain`, `T:4667-4670`.)
- `SET_FIELD`/`SET_WINEFIELD`: od razu `AddField` -> `SetField` -> `UpdateWalkConnect` (`MS:459-460`; `T:2406`).
- `SET_STREET`/`SET_ROAD`: tylko dopisanie do listy `fRoadsList` (`MS:456-457`, `H:632-640`); układanie dróg, `UpdateWalkConnect` i ewentualne spłaszczenie dopiero w `AfterMissionInit` po wczytaniu całego skryptu (`H:679-688`). `SET_UNIT` więc NIE widzi dróg ani ich spłaszczenia (drogi nie zmieniają `tpWalk`; zmieniają tylko `tpWalkRoad`, ale spłaszczenie zmienia wysokości i przez to `CheckHeightPass`: unverified, czy `aFlattenRoads` jest włączone dla map ze skryptu).
- `wcFish` jest przeliczany tylko przy wczytaniu terenu i edycji terenu („water doesn't change”; komentarz `Ref\common\KM_Defaults.pas:601`), nie przy `SET_HOUSE`.
- Konsekwencja dla `SET_GROUP` [O]: `desiredArea := GetWalkConnectID(punkt)` jest brany w chwili wykonania komendy (`UG:319`), więc zależy od kolejności komend w skrypcie.

### O5. `SET_GROUP` z „jednostek w rzędzie” = 0 lub liczebnością ≤ 0

Łańcuch: `MS:597-612` przekazuje `P[4]`, `P[5]` (liczby całkowite ze skryptu) jako `aUnitPerRow, aCount: Word` (`H:608`, `UG:2395-2396`, `UG:279-280`). Brak walidacji tych dwóch parametrów w parserze (sprawdzane są tylko pozycja, typ jednostki, `fLastHand`) (`MS:597-598`).

| Przypadek | Zachowanie w kodzie | Plik:linia |
|---|---|---|
| `aCount = 0` (Word) | pętla `for I := 0 to aCount-1` nie wykonuje się (Delphi liczy `aCount-1` jako Integer = -1: unverified, zależy od kompilatora). Grupa ma 0 członków -> `IsDead` (`Count=0`) -> `AddGroup` zwalnia ją i zwraca `nil`; **brak błędu**, brak grupy i brak jednostek | `UG:320`, `UG:735-738`, `UG:2405-2408`, `H:622-624` |
| `aCount < 0` w skrypcie | `Integer -> Word` (obcięcie do 16 bitów, np. -1 -> 65535) albo błąd zakresu, jeśli projekt kompilowany z range-check (nie znaleziono dyrektyw `$R/$C` w `KaM_Remake.inc`: unverified). Przy 65535 pętla robiłaby tysiące prób; `doesFit` odcina te poza mapą, reszta ląduje obok (autoplace) | `H:608`, `UG:322-325` |
| `aUnitPerRow = 0` | `GetPositionInGroup2` ma `Assert(aUnitPerRow > 0)`. Przy włączonych asercjach wyjątek `EAssertionFailed` na PIERWSZYM członku (nawet indeks 0 wywołuje Assert przed rozgałęzieniem); `MS` łapie tylko `ELocError`, więc wyjątek ucieka z parsera. Przy wyłączonych asercjach indeks 0 działa (pozycja = punkt), a indeks ≥1 daje `mod 0`/`div 0` = `EDivByZero`. Czyli 0 jest błędem krytycznym, nie przycięciem (status asercji w buildzie: unverified) | `Ref\utils\KM_CommonUtils.pas:618-640`, `MS:607-612` |
| `aUnitPerRow > aCount` | bezpieczne: po utworzeniu `UnitsPerRow := EnsureRange(aUnitPerRow, 1, Count)` przycina do 1..liczba członków. Ale POZYCJE członków liczone są w konstruktorze z surowego `aUnitPerRow`, a przycięcie dotyczy dopiero późniejszego rozstawu | `UG:335`, `UG:661-667` |
| Typ cywilny w `SET_GROUP` | zamiast grupy tworzy `aCount` pojedynczych jednostek na tej samej pozycji (autoplace), zwraca `nil` (`UnitsPerRow` nieużywane) | `H:615-617` |

**Wniosek [O]:** dla rekonstrukcji bezpiecznie: `count <= 0` -> brak grupy bez błędu; `perRow <= 0` w Remake jest awarią (nie zachowanie do kopiowania), więc wystarczy walidacja z komunikatem w logu (odstępstwo nieobserwowalne w poprawnych misjach, unverified: do sprawdzenia, czy któraś oryginalna misja ma 0).

### O6. Początkowa wartość `fTicker` grupy i faza flagi

- Pole `fTicker: Cardinal` (`UG:19`) nie jest przypisywane w żadnym konstruktorze; modyfikują je tylko `Inc` w `UpdateState` (`UG:2262`) i wczytanie z save (`UG:375`, zapis `UG:459`). Pola klas Delphi są zerowane przy tworzeniu obiektu, więc start = 0 [Internal; rozstrzyga unverified z `unit-render.md` §5].
- `UpdateState` wykonuje `Inc(fTicker)` jako PIERWSZĄ instrukcję, jeszcze przed sprawdzeniem `IsDead` (`UG:2262-2263`), wołane raz na tick z `TKMHand.UpdateState` przed jednostkami (`H:2107-2108`; ręka musi być `Enabled`, `H:2101`).
- Flaga: `flagStep := fTicker` (gra) lub `gTerrain.AnimStep` (edytor) (`UG:2322-2323`), idzie jako `FlagAnim` do `UnitAction(..., uaWalkArm, dir, FlagAnim, ...)` -> `step = FlagAnim mod Count + 1` (`Ref\res\KM_ResInterpolation.pas:88`).
- **Wynik [O]:** w pierwszej wyrenderowanej klatce przed pierwszym tickiem `FlagAnim=0` -> klatka 1 pętli `uaWalkArm`; po pierwszym ticku `FlagAnim=1` -> klatka 2 itd. (cykl co `Count`). Wszystkie grupy z misji startują w tej samej fazie (wszystkie utworzone przy `fTicker=0`); różnice faz pojawiają się dopiero dla grup tworzonych w trakcie gry (np. z koszar) i po wczytaniu save. Dla wiernego startu wystarczy `flagTicker=0` przy tworzeniu i `+1` na tick.
