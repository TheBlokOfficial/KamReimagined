# Scenariusze testowe

Jedyne miejsce specyfikacji formatu scenariusza (`format: 1`). Scenariusz to mały świat zapisany tekstem: teren,
domy, jednostki, oddziały i rozkazy w zadanych tickach. Ten sam plik służy testom (`ctest`) i grze
(`--scenario`).

## Pliki

| Plik | Rola |
|---|---|
| `tests/data/scenarios/<nazwa>.json` | scenariusz (ten katalog) |
| `assets_src/scenarios/palette.json` | nazwy kafli i obiektów, które scenariusz może użyć |
| `src/content/include/kr/content/scenario_file.hpp`, `src/content/src/scenario_file.cpp` | parser: kształt, typy, zakresy, odwołania między id |
| `src/content/include/kr/content/scenario.hpp`, `src/content/src/scenario.cpp` | przekład na świat i wykonawca rozkazów |
| `src/content/include/kr/content/scenario_expect.hpp`, `src/content/src/scenario_expect.cpp` | `ScenarioEvaluator`: ocena `expect` |
| `tests/content/scenario_files_test.cpp` | ogólny test: każdy plik z tego katalogu |
| `tests/content/scenario_checks.hpp` | wspólne kontrole terenu, postoju i zajętości, próg postoju |
| `tests/content/scenario_support.hpp` | pomocnicze funkcje testów scenariuszowych |
| `docs/design/scenario-tests.md` (E2–E8) | motywacja i decyzje; ten README jest specyfikacją |

Parser nie zna nazw z gry: sprawdza tylko kształt i odwołania w pliku. Nazwy typów, kafli i obiektów rozstrzyga
przekład, który zgłasza błąd przy pierwszej nieznanej nazwie.

## Kompletny przykład: `march_obstacle.json`

Działający plik, identyczny z `tests/data/scenarios/march_obstacle.json`; ogólny test
`tests/content/scenario_files_test.cpp` go uruchamia. Nowy scenariusz zacznij od kopii tego pliku.

```json
{
  "format": 1,
  "description": "Nine swordsmen march east through a one-tile mountain pass, then on to a second point.",
  "seed": 1,
  "localHand": 0,
  "terrain": {
    "legend": { ".": "grass", "M": "mountain" },
    "rows": [
      "............MMM...............",
      "............MMM...............",
      "............MMM...............",
      "............MMM...............",
      "............MMM...............",
      "............MMM...............",
      "............MMM...............",
      "............MMM...............",
      "..............................",
      "............MMM...............",
      "............MMM...............",
      "............MMM...............",
      "............MMM...............",
      "............MMM...............",
      "............MMM...............",
      "............MMM..............."
    ]
  },
  "players": [ { "hand": 0 }, { "hand": 1 } ],
  "groups": [ { "id": "west", "type": "sword_fighter", "owner": 0, "at": [4, 8], "count": 9, "columns": 3, "facing": "E" } ],
  "orders": [
    { "tick": 0, "group": "west", "walk": [20, 8], "facing": "E" },
    { "tick": 400, "group": "west", "walk": [25, 5], "facing": "E" }
  ],
  "expect": [
    { "at": 900, "group": "west", "alive": 9, "orderDone": true, "onSlots": true, "inside": [15, 0, 29, 15] }
  ]
}
```

## Pola

Wszystkie współrzędne są 0-based, w kaflach (nie w wierzchołkach). Parser nie sprawdza ich względem siatki; zrobi to
przekład.

| Pole | Typ | Wymagane / domyślne | Znaczenie | Odpowiednik w `.dat` |
|---|---|---|---|---|
| `format` | liczba | wymagane, musi być `1` | wersja formatu | — |
| `description` | tekst | opcjonalne, `""` | tytuł okna gry (po nazwie gry) | — |
| `seed` | liczba bez znaku, 64 bity | wymagane | seed świata | — |
| `localHand` | liczba 0–255 | opcjonalne, `0` | ręka sterowana w grze; `--hand` nadpisuje | — |
| `defaultGoals` | `"none"`, `"build"` albo `"fight"` | opcjonalne, `"none"` | domyślne cele misji z flag mapy (`OriginalMap::defaultGoals`): każda ręka z początkowym stanem dostaje cel przetrwania na sobie i cel zwycięstwa na każdej wrogiej ręce (warunek 3 dla `build`, 4 dla `fight`), obok `players[].goals` | `CanAddDefaultGoals`, `AddDefaultGoals` |
| `fog` | `"classic"` albo `"dynamic"` | opcjonalne, `"classic"` | tryb mgły wojny (ADR-0029, `FogMode`): `classic` pokazuje kafel po odkryciu, `dynamic` tylko to, co widzą źródła w tym ticku; każda ręka ma własną mgłę, a ręka Y dostaje odkrycia ręki X, gdy X widzi Y jako sojusznika (`allyOf`, jednostronnie, bez łańcuchów) | `World::startFog` |
| `explored` | `"all"` | opcjonalne, brak | każda ręka z `players` odkrywa całą mapę na starcie, jak `!CLEAR_UP 255`; rozkazy i plany sprawdzają odkrycie (ADR-0029 S7), więc scenariusz, który nie testuje mgły, a rozkazuje lub planuje poza zasięgiem wzroku, potrzebuje tego klucza | `!CLEAR_UP` |
| `terrain.legend` | obiekt: znak → wpis | wymagane | patrz „Teren” | `.map` (kafle, wysokości, obiekty) |
| `terrain.rows` | tablica tekstów | wymagane, niepusta | wiersze kafli, od góry | `.map` |
| `roads` | tablica `[x, y]` | opcjonalne, pusta | kafle z drogą, kładzione przed domami (wejścia domów też są drogą); kafel poza siatką jest błędem przekładu (`roads[i]`) | — |
| `fields` | tablica `{at, kind, age, stubble}` | opcjonalne, pusta | pola stawiane przy starcie, przed tikiem 1 i przed domami; wygląd wynika z wieku; kafel, który nie może mieć takiego pola, jest błędem przekładu (`fields[i]`) | `SET_FIELD_STAGED` |
| `fields[].at` | `[x, y]` | wymagane | kafel pola | — |
| `fields[].kind` | `corn`, `wine` | wymagane | rodzaj pola | — |
| `fields[].age` | liczba 0–255 | wymagane | wiek pola (255: dojrzałe) | — |
| `fields[].stubble` | `true`, `false` | opcjonalne, `false` | ścięte pole kukurydzy (z `age` 0) | — |
| `players[].hand` | liczba 0–255, musi być < 27 | wymagane | numer ręki; duplikat jest błędem | `SET_CURR_PLAYER` |
| `players[].allyOf` | tablica liczb 0–255 | opcjonalne, pusta | jednostronny sojusz: ta ręka widzi wymienione jako sojuszników | `SET_ALLIANCE p 1` (poprzedzone `SET_CURR_PLAYER`) |
| `players[].unitLock` | tablica kluczy jednostek (cywile i wojownicy) | opcjonalne | ręka nie szkoli ich w szkole ani nie zbroi w koszarach | `BLOCK_UNIT` |
| `players[].tradeLock` | tablica kluczy towarów | opcjonalne | ręka nie handluje nimi na targowisku | `BLOCK_TRADE` |
| `players[].houseLock` | obiekt typ domu → `"blocked"` albo `"granted"`; klucz `"all"` tylko z `"granted"` | opcjonalne | blokady startowe ręki | `BLOCK_HOUSE`, `RELEASE_HOUSE`, `RELEASE_ALL_HOUSES` |
| `players[].unlockRule` | tablica `{ "when", "type", "mode" }`: typy domów, `mode` to `"granted"` albo `"default"` | opcjonalne, pusta | ukończenie `when` daje `type` w trybie `mode` ([ADR-0026](../../../docs/decisions/0026-house-unlock.md)) | — |
| `players[].goals` | tablica `{ "kind": "victory" \| "survive", "condition", "target" }`; `condition` to numer warunku Remake'a ze zbioru w `goal_sets.json` (3, 4, 6, 7, 8; inny jest błędem przekładu), `target` to ręka (0–255) | opcjonalne, pusta | cel misji ręki ([ADR-0025](../../../docs/decisions/0025-mission-goals.md)): ręka bez domu, placu i jednostki na starcie nie liczy się, a cel jej lub o niej jest odrzucany | `ADD_GOAL` (`victory`), `ADD_LOST_GOAL` (`survive`), status i komunikat 0 |
| `players[].ai` | obiekt `{ "startPosition", "armyType", "noBuild", "character", "defence", "attacks" }` | opcjonalne, brak | ręka gra jako AI kampanii ([ADR-0030](../../../docs/decisions/0030-enemy-ai.md)): świat dostaje jej ustawienia, a przebiegi scenariusza jej kontroler | `SET_AI_PLAYER` |
| `players[].ai.startPosition` | `[x, y]` na mapie | opcjonalne, brak | punkt startowy AI | `SET_AI_START_POSITION` |
| `players[].ai.armyType` | `"ironThenLeather"`, `"leather"`, `"iron"`, `"ironAndLeather"` | opcjonalne, `"ironThenLeather"` | których wojowników AI wyposaża w koszarach | `SET_AI_ARMY_TYPE` 0–3 |
| `players[].ai.noBuild` | `true` / `false` | opcjonalne, `false` | AI nie planuje domów, przepływu towarów ani dróg | `SET_AI_NO_BUILD` |
| `players[].ai.character` | obiekt `{ "troups", "equipRateIron", "equipRateLeather", "maxSoldiers" }`, wszystko opcjonalne | opcjonalne, wartości domyślne `AiSetup` | charakter AI, poniżej | `SET_AI_CHARACTER` |
| `players[].ai.character.troups` | typ oddziału (`melee`, `antiHorse`, `ranged`, `mounted`) → `{ "groupSize", "unitsPerRow" }`, oba wymagane, liczby ≥ 1 (`unitsPerRow` ≤ 255) | opcjonalne, 9 i 3 | liczebność i szerokość szyku oddziałów AI tego typu | `SET_AI_CHARACTER TROUP_PARAM` |
| `players[].ai.character.equipRateIron`, `equipRateLeather` | liczba ticków 0–65535 | opcjonalne, 500 i 1000 | najmniej ticków między dwoma wyposażeniami wojownika żelaznego albo skórzanego | `SET_AI_CHARACTER EQUIP_RATE_IRON`, `EQUIP_RATE_LEATHER` |
| `players[].ai.character.maxSoldiers` | liczba od -1 | opcjonalne, -1 (bez limitu) | AI nie wyposaża, gdy jej armia ma tylu ludzi | `SET_AI_CHARACTER MAX_SOLDIER` |
| `players[].ai.defence` | tablica `{ "at": [x, y], "facing", "group", "radius", "line" }`; `group` jak w `troups`, `line` to `"front"` albo `"back"`; wszystko poza `line` wymagane | opcjonalne, pusta | pozycje obrony; bezczynny oddział AI idzie na pozycję swojego typu w ticku cyklu ręki | `SET_AI_DEFENSE` |
| `players[].ai.attacks` | tablica `{ "type", "target", "counter", "total", "troops", "takeAll", "position" }`; wymagane `type` i `target` | opcjonalne, pusta | ataki AI ([ADR-0030](../../../docs/decisions/0030-enemy-ai.md) S3b): w ticku cyklu ręki, po obsadzeniu obrony, pierwszy atak, który może wystąpić, wysyła całe oddziały z puli (bezczynne oddziały bez pozycji i oddziały tylnej linii, nigdy przedniej); atak wysłany bez celu też liczy się jako wykonany | `ADD_ATTACK` |
| `players[].ai.attacks[].type` | `"once"` albo `"repeat"` | wymagane | jednorazowy albo powtarzany, gdy oddziały wrócą do puli | `ADD_ATTACK` `TYPE` |
| `players[].ai.attacks[].target` | `"unit"`, `"houseFromGroup"`, `"houseFromStart"`, `"position"` | wymagane | cel każdego oddziału: najbliższa wroga jednostka od oddziału, najbliższy wrogi dom od oddziału, najbliższy wrogi dom od `startPosition`, albo dom lub jednostka na kaflu `position`, a bez nich marsz na ten kafel | `ADD_ATTACK` `TARGET` |
| `players[].ai.attacks[].counter` | liczba ticków 0–4294967295 | opcjonalne, 0 | atak może wystąpić od tego ticku | `ADD_ATTACK` `COUNTER` |
| `players[].ai.attacks[].total` | liczba 0–65535 | opcjonalne, 0 | co najmniej tylu ludzi w puli z typów ataku; oddziały idą całe, więc wysłanych może być więcej | `ADD_ATTACK` `TOTAL_AMOUNT` |
| `players[].ai.attacks[].troops` | obiekt typ oddziału (jak w `troups`) → liczba 0–65535 | opcjonalne, same 0 | ile oddziałów każdego typu musi być w puli i idzie pierwsze; bez `takeAll` liczą się tylko typy z liczbą > 0 | `ADD_ATTACK` `TROUP_AMOUNT` |
| `players[].ai.attacks[].takeAll` | `true` / `false` | opcjonalne, `false` | oddziały wszystkich typów, po jednym z każdego typu na rundę, aż do `total`; `troops` nie jest wtedy czytane | `ADD_ATTACK` `TAKEALL` |
| `players[].ai.attacks[].position` | `[x, y]` | wymagane dokładnie przy `target: "position"`, inaczej błąd | kafel celu | `ADD_ATTACK` `POSITION` |
| `houses[].id` | tekst | opcjonalne | nazwa w `ids`; wspólna przestrzeń z `units` i `groups` | — |
| `houses[].type` | klucz z `assets_src/houses/houses.json` (np. `sawmill`, `woodcutter`) | wymagane | typ domu | `SET_HOUSE` (`scriptId`) |
| `houses[].owner` | liczba, musi być `hand` gracza | wymagane | właściciel | `SET_CURR_PLAYER` |
| `houses[].at` | `[x, y]` | wymagane | pozycja domu; komórka wejścia to `x + entranceOffsetX`, `y` (−1 dla magazynu i tartaku), a kafel przed drzwiami, do którego prowadzi droga, leży pod nią (`y + 1`) | `SET_HOUSE x y` |
| `houses[].wares` | obiekt towar (klucz z `assets_src/wares/wares.json`) → liczba 1–65535, niepusty | opcjonalne | towary włożone do domu przy starcie: magazyn do zapasu, inny dom do slotu wejścia, a towar spoza wejść do slotu wyjścia (np. pełne wyjście farmy) | `ADD_WARE` (magazyn) |
| `houses[].beastAges` | tablica dokładnie 5 liczb 0–3 | opcjonalne, same 0 | początkowy wiek pięciu slotów zwierząt; tylko dla farmy świń i stajni (inny dom jest błędem przekładu) | — |
| `houses[].recruits` | liczba 1–255 | opcjonalne, 0 | rekruci w środku koszar (`World::placeRecruit`); tylko dla dokończonych koszar (inny dom jest błędem przekładu) | — |
| `houses[].market` | `{ "from": "<towar>", "to": "<towar>", "amount": 0–999 }`, każde pole opcjonalne | opcjonalne, brak handlu | handel targowiska (`World::setMarketTrade`): towar oddawany, kupowany i liczba pozostałych wymian; sam stan, bez wymiany, którą `SetMarketAmount` robi od razu; ten sam towar po obu stronach, amount > 0 bez obu towarów z kursem albo inny dom niż dokończone targowisko są błędem przekładu | — |
| `houses[].marketIn`, `houses[].marketOut` | obiekt towar → liczba ≥ 1, niepusty | opcjonalne, puste | zapas wejścia (`House::stock`) i wyjścia (`House::marketOut`) targowiska (`World::addMarketWares`), ustawiany po `market`; wejście przyjmuje tylko towar From trwającego handlu (amount > 0), jak w grze; żadna wymiana nie rusza; inny dom jest błędem przekładu | — |
| `houses[].deliveryMode` | `"delivery"`, `"closed"` lub `"takeOut"` | opcjonalne, `delivery` | tryb dostaw od początku, jako rzeczywisty i oczekujący, bez licznika przełączenia (`World::setHouseTerms`); rozkaz `setDeliveryMode` działa dopiero po 10 tickach, a rekrut wybiera koszary w ticku 1–2; dom bez przyjmowania towarów jest błędem przekładu | — |
| `houses[].refuse` | tablica kluczy towarów, niepusta | opcjonalne, pusta | towary odrzucane od początku (`House::notAccept`); tylko skład, koszary i warsztat zbroi (typ z `inputToggle`), w koszarach tylko towary z grupy `arms`, w warsztacie tylko jego wejścia; inny dom, nieznany lub niedozwolony towar jest błędem przekładu | — |
| `houses[].refuseRecruits` | `true` lub `false` | opcjonalne, `false` | koszary od początku nie wpuszczają rekrutów (`House::notAcceptRecruit`); inny dom niż koszary jest błędem przekładu | — |
| `houses[].construction` | — | błąd „unsupported” | stan budowy jeszcze nieobsługiwany | — |
| `units[].id`, `units[].owner`, `units[].at` | jak dla domu | `id` opcjonalne, reszta wymagana | pojedyncza jednostka | `SET_UNIT` |
| `units[].fishCount` | liczba 1–255 | opcjonalne, domyślna wartość typu (10) | wielkość ławicy; tylko dla `fish` (inny typ jest błędem przekładu) | `SET_UNIT` czwarty parametr |
| `units[].condition` | liczba ≥ 0, nie więcej niż `maxCondition` (przekład) | opcjonalne, losowana wartość startowa | kondycja startowa (ticki do głodu) | nadpisuje wynik importera |
| `units[].insideHouse` | `id` domu z `houses` | opcjonalne, brak (na mapie) | jednostka zaczyna w środku domu, jak po wejściu: kafel `at` zwolniony, odpoczynek (`World::placeInside`); tylko wolny tragarz (`serf`) w ukończonym domu swojego gracza, inaczej błąd przekładu; jak każda wolna jednostka w cudzym domu wychodzi w swojej aktualizacji, gdy kafel pod drzwiami lub obok jest wolny | po imporcie |
| `units[].type` | klucz z `assets_src/units/units.json`, rodzaj inny niż `warrior` (np. `serf`) | wymagane | pojedynczy żołnierz jest błędem | `SET_UNIT` (`scriptUnitId`) |
| `groups[].id`, `groups[].owner` | jak dla domu | `id` opcjonalne, reszta wymagana | oddział | `SET_CURR_PLAYER` |
| `groups[].type` | klucz z `units.json`, rodzaj `warrior` (np. `sword_fighter`, `militia`, `bowman`) | wymagane | tylko wojskowe | `SET_GROUP` (`scriptGroupId`) |
| `groups[].at` | `[x, y]` | wymagane | kafel flagi (lider oddziału) | `SET_GROUP x y` |
| `groups[].count` | liczba 1–65535 | wymagane | liczba członków | `SET_GROUP` …`count` |
| `groups[].columns` | liczba 1–65535 | wymagane | członków w rzędzie | `SET_GROUP` …`unitsPerRow` |
| `groups[].facing` | `N NE E SE S SW W NW` | wymagane | kierunek; indeks na liście (N = 0) jest wartością `direction` | `SET_GROUP` …`direction` |
| `groups[].condition` | jak `units[].condition` | opcjonalne, losowana wartość startowa | kondycja wszystkich członków; nie razem z `conditions` | nadpisuje wynik importera |
| `groups[].conditions` | tablica liczb jak wyżej, dokładnie `count` | opcjonalne | kondycja każdego członka w kolejności ustawienia (indeks = slot formacji); nie razem z `condition` | nadpisuje wynik importera |
| `orders[]` | tablica | opcjonalne | patrz „Rozkazy” | `SEND_GROUP` (tylko `walk`, inny czas) |
| `expect[]` | tablica | opcjonalne | warunki zaliczenia; patrz „Oczekiwania” | — |
| `checks` | obiekt | opcjonalne | nadpisania wspólnych kontroli; patrz „Wspólne kontrole” | — |
| `slow` | `true` / `false` | opcjonalne, `false` | scenariusz dłuższy niż ok. 1 s: biegnie w przypadku z tagiem `[slow]` | — |
| `knownBug` | tekst | opcjonalne, brak | scenariusz odtwarza otwarty błąd; patrz „`knownBug`” | — |
| `saveAt` | tablica liczb ≥ 1, ściśle rosnąca | opcjonalne, brak | ticki, w których test pliku zapisuje świat i wczytuje go; patrz „`saveAt`” | — |

Kolejność w przekładzie: sojusze, potem domy, jednostki i oddziały (domy przed jednostkami, jak w `.dat`). Przed każdym
wpisem idzie `SET_CURR_PLAYER` jego właściciela.

## Teren

**Legenda** (`terrain.legend`): znak → wpis.

| Forma wpisu | Znaczenie |
|---|---|
| `".": "grass"` | goła nazwa z palety: tylko kafel, wysokość 0, bez obiektu |
| `"7": 12` | goła liczba: oryginalny id kafla 0–255 |
| `"T": { "tile": "grass", "object": "tree" }` | kafel plus obiekt |
| `"1": { "tile": "grass", "height": 30 }` | kafel z wysokością |

| Element | Reguła |
|---|---|
| Znak | jeden widoczny znak ASCII (33–126), bez spacji, bez duplikatów |
| `tile` | nazwa z `palette.tiles` albo liczba 0–255 (id kafla); liczba musi istnieć w danych kafli |
| Rodzaj kafla | przy nazwie: z palety; przy liczbie: pierwszy rodzaj rogu oryginalnego kafla |
| `height` | liczba 0–255 w jednostkach wysokości Remake'a (jak w `.map`); domyślnie `0` (płasko) |
| `object` | nazwa z `palette.objects` albo liczba 0–255 (rekord `mapelem.dat`); domyślnie brak |

**Siatka.** Wiersze jednakowej długości, każdy znak w legendzie, najwyżej 65535 kafli na bok. Wymiar mapy to liczba
wierszy × długość wiersza. Wierzchołek (x, y) dostaje rodzaj kafla, którego jest lewym górnym rogiem. Ostatni wiersz
i kolumna kopiują sąsiedni kafel.

**Paleta** (`assets_src/scenarios/palette.json`, obie sekcje wymagane, nieznane i powtórzone klucze są błędem):

| Nazwa | Typ | Id | Rodzaj |
|---|---|---|---|
| `grass` | kafel | 0 | `tkGrass` |
| `sand` | kafel | 29 | `tkSand` |
| `mountain` | kafel | 132 | `tkStone` |
| `water` | kafel | 192 | `tkWater` |
| `tree` | obiekt | 88 (`mapelem.dat`) | — |
| `grown_tree` | obiekt | 90 (`mapelem.dat`) | — |

Nazwa spoza palety jest błędem (`unknown tile`, `unknown object`). Nową nazwę dopisz do `palette.json` z id i rodzajem
z `terrain_kinds.json`. Liczby działają bez palety.

## Rozkazy

Każdy rozkaz zawiera `tick` i dokładnie jeden rodzaj. Rozkazy oddziału podają `group`, a rozkazy ręki podają
`hand`. Akcje scenariusza pomijają oba pola.

| Rodzaj | Wartość | Dodatkowe pola | Uwagi | Odpowiednik w `.dat` |
|---|---|---|---|---|
| `walk` | `[x, y]` | `facing` (opcjonalne) | bez `facing` oddział zachowuje kierunek | `SEND_GROUP x y dir` (dir `-1` = bez zmiany) |
| `halt` | `true` | — | `false` jest błędem; brak rozkazu zamiast `false` | — |
| `formation` | `{ "turn": n, "rows": m }` | obie pola opcjonalne, domyślnie `0` | `turn` w krokach 45° zgodnie z ruchem wskazówek (−127…127), `rows` zmiana liczby w rzędzie (±32767) | — |
| `attackUnit` | id jednostki lub oddziału | — | oddział = jego lider w chwili kolejkowania | — |
| `attackHouse` | id domu | — | — | — |
| `storm` | `true` | — | jak `halt` | — |
| `feed` | `true` \| `"hungryOnly"` | — | `false` jest błędem; komenda `OrderGroupFeed`: każdy żywy członek prosi o jedzenie (`foodRequested`), gdy jego kondycja jest poniżej progu `feedBelow`; `"hungryOnly"` (karmienie AI w trakcie budowy) tylko członkowie z kondycją `<= hungryBelow` | — |
| `split` | `{ "single": true \| false }` | `single` opcjonalne, domyślnie `false` | komenda `OrderGroupSplit`: oddział jednego typu oddaje nowemu oddziałowi ostatnią połowę członków, oddział mieszany wszystkich pierwszego odmiennego typu, `single` tylko ostatniego członka; id rozkazu zostaje przy starym oddziale; świat pomija rozkaz dla oddziału poniżej 2 członków i szturmującego lidera | — |
| `link` | `{ "target": id oddziału }` | — | komenda `OrderGroupLink`: członkowie oddziału dochodzą na koniec oddziału `target`, który zachowuje lidera i liczbę w rzędzie i powtarza swój rozkaz; oddział rozkazu znika; świat pomija rozkaz dla tego samego oddziału, innego właściciela i innego typu oddziału (walczący wręcz, przeciw konnicy, strzelcy, konni) | — |

| `kill` | id jednostki | — | bez `group` i bez `hand` (oba są błędem); runner woła wprost `World::kill(jednostka, kNoHand)` na początku ticku, przed `World::tick()`; to nie jest `sim::Command`, więc gracz ani sieć nie mają do tego dostępu i rozkaz nie trafia do logu komend (`replayLog` w `scenario_support.hpp` stosuje go ponownie); martwa lub umierająca jednostka: nic; zdarzenie `UnitDied` czyści kolejny tick (brak dźwięku i komunikatu) | — |
| `handLeft` | numer ręki 0–255 | — | bez `group` i bez `hand` (oba są błędem); komenda `HandLeft` z `kNoHand`, jak od hosta meczu, gdy gracz ręki odpadł: tylko zdarzenie `HandDropped` w tym ticku; ręka zachowuje wynik (gra dalej bez rozkazów), domy i jednostki; ręka >= 27: świat pomija komendę; trafia do logu komend | — |
| `handAbsent` | numer ręki 0–255 | — | bez `group` i bez `hand` (oba są błędem); komenda `HandAbsent` z `kNoHand`, jak od hosta meczu, gdy zapisany mecz rusza bez gracza tej ręki: od tego ticku każdy cel innej ręki, którego warunek dotyczy tej ręki, jest spełniony (zwycięstwo i przetrwanie); cele samej ręki liczą się dalej, ręka nie przegrywa, domy i jednostki zostają; ręka AI lub >= 27: świat pomija komendę; trafia do logu komend | — |

**Edycje terenu w scenariuszu lokalnym.** Pliki z tymi rozkazami umieszczaj w `local/`. Ogólny test nie czyta
`local/`; plik musi załadować osobny przypadek testowy.
Rozkazy edycji trafiają do świata z `kNoHand`. Parser odrzuca `hand` i `group`.
`at` oznacza współrzędne wierzchołka od zera. Wierzchołek na krawędzi mapy jest dozwolony,
a poprawne współrzędne poza mapą nie wywołują zmiany.

| Rodzaj | Wartość | Uwagi |
|---|---|---|
| `setVertexHeight` | `{ "at": [x, y], "height": 30 }` | wysokość 0–255 |
| `adjustVertexHeight` | `{ "at": [x, y], "delta": -7 }` | 32-bitowa liczba całkowita ze znakiem, wynik ograniczony do 0–255 |
| `setVertexKind` | `{ "at": [x, y], "kind": "tkDirt" }` | nazwa rodzaju terenu z `terrain_kinds.json` |

`facing` jest dozwolone tylko przy `walk`. Ticki nie mogą maleć; równe są dozwolone i idą w kolejności pliku.

**Rozkazy ręki.** Rozkaz z `hand` (liczba 0–255, ręka musi być w `players`, < 27) zamiast `group`: dokładnie jedno z
nich. Rodzaj ręki z `group` i rodzaj oddziału z `hand` są błędem parsera. Idzie przez `World::enqueue(hand, …)`; ticki
liczą się do długości biegu i punktu zapisu jak inne rozkazy. Rozkaz ręki lub oddziału ręki przegranej (`lost`) świat
pomija od ticku po porażce, jak Remake (także w grze solo); rozkazy bez ręki (`handLeft`, `handAbsent`) działają dalej.

| Rodzaj | Wartość | Komenda `sim` | Uwagi |
|---|---|---|---|
| `housePlan` | `{ "type": "<klucz domu>", "at": [x, y] }` | `PlaceHousePlan` | `at` jak `houses[].at`; nieznany typ jest błędem przekładu |
| `fieldPlan` | `{ "kind": "road" \| "corn" \| "wine", "at": [x, y] }` | `AddFieldPlan` | |
| `removeHousePlan` | `{ "at": [x, y] }` | `RemoveHousePlan` | plan, którego ślad pokrywa kafel |
| `removeFieldPlan` | `{ "at": [x, y] }` | `RemoveFieldPlan` | |
| `repair` | `{ "house": "<id domu>", "on": true \| false }` | `SetRepair` | dom nie istnieje w czasie biegu: rozkaz pominięty |
| `demolish` | `{ "house": "<id domu>" }` albo `{ "at": [x, y] }` | `DemolishHouse` | jak `repair`; `at` wybiera dom lub plac, którego ślad pokrywa kafel (dom z planu nie ma `id`), a bez domu na kaflu rozkaz jest pomijany; dom innej ręki: świat odrzuca rozkaz |
| `schoolEnqueue` | `{ "house": "<id domu>", "type": "<klucz jednostki>", "count": 1-6, "moveTo": 0 \| 1 }` | `SchoolEnqueue` | `moveTo` (numer miejsca w kolejce, opcjonalne, tylko z `count` 1) idzie na drut jako 1 lub 2; dom nieistniejący: rozkaz pominięty, typ spoza `trains` szkoły: świat odrzuca rozkaz |
| `schoolRemove` | `{ "house": "<id domu>", "slot": 0-5, "following": true \| false }` | `SchoolRemove` | `following` (opcjonalne, domyślnie false): to miejsce i wszystkie następne |
| `schoolMove` | `{ "house": "<id domu>", "from": 1-5, "to": 0-4 }` | `SchoolMove` | `to` musi być mniejsze od `from` |
| `equip` | `{ "house": "<id domu>", "type": "<klucz jednostki>", "count": 1-100 }` | `EquipWarriors` | dom nieistniejący: rozkaz pominięty; typ spoza `equips` koszar albo brak rekrutów lub towarów: świat ogranicza lub odrzuca rozkaz |
| `rallyPoint` | `{ "house": "<id domu>", "at": [x, y] }` | `SetRallyPoint` | dom nieistniejący: rozkaz pominięty; bramka świata (koszary, własny, ukończony) może odrzucić rozkaz |
| `setMarketWares` | `{ "house": "<id domu>", "from": "<towar>", "to": "<towar>" }`, co najmniej jedno z `from`, `to`, różne | `SetMarketWares` na każdą podaną stronę, najpierw From | nieznany towar jest błędem przekładu; dom nieistniejący: rozkaz pominięty; świat odrzuca zmianę, póki zostały wymiany |
| `setMarketAmount` | `{ "house": "<id domu>", "delta": -999–999 }` | `SetMarketAmount` | zmiana liczby wymian, przycinana do 0–999, po niej od razu wymiana z zapasu; dom nieistniejący: rozkaz pominięty; świat odrzuca rozkaz bez obu towarów |
| `setDeliveryMode` | `{ "house": "<id domu>", "mode": "delivery" \| "closed" \| "takeOut" }` | `SetDeliveryMode` | tryb przełącza się po 10 tickach, drugi rozkaz restartuje czas; dom nieistniejący: rozkaz pominięty; w `takeOut` zwykły dom, rynek i szkoła oddają towary wejściowe, magazyn i koszary ewakuują zapas do magazynu lub koszar w trybie dostaw (koszary do rynku w każdym trybie) |
| `setHouseAccept` | `{ "house": "<id domu>", "ware": "<towar>", "accept": true \| false, "all": true \| false }`, `all` opcjonalne, `false` | `SetHouseAccept` | flaga działa od ticku rozkazu; `all` obejmuje każdy towar domu, ale `ware` jest zawsze wymagany (koszary tylko towar uzbrojenia); ukończony warsztat zbroi przyjmuje rozkaz tylko dla swojego wejścia i bez `all` (zablokowany towar zostaje w kolejce zapotrzebowania, ale nie dostaje nowej dostawy, a tragarz w drodze zawraca); nieznany towar jest błędem przekładu; dom nieistniejący: rozkaz pominięty; świat pomija rozkaz dla każdego innego domu |
| `setHouseTakeOut` | `{ "house": "<id domu>", "ware": "<towar>", "allow": true \| false, "all": true \| false }`, `all` opcjonalne, `false` | `SetHouseTakeOut` | flaga „bez wyniesienia” (`allow: false` zostawia towar w ewakuacji `takeOut`) działa od ticku rozkazu; `all` i `ware` jak w `setHouseAccept`; nieznany towar jest błędem przekładu; dom nieistniejący: rozkaz pominięty; świat pomija rozkaz dla domu innego niż skład lub koszary |
| `setRecruitAccept` | `{ "house": "<id domu>", "accept": true \| false }` | `SetBarracksRecruitAccept` | działa od ticku rozkazu, rekruci już w środku zostają; dom nieistniejący: rozkaz pominięty; świat pomija rozkaz dla domu innego niż koszary |
| `setClosedForWorker` | `{ "house": "<id domu>" }` | `SetClosedForWorker` | przełącza `closedForWorker` domu (bez wartości, jak przycisk panelu); dom nieistniejący: rozkaz pominięty; świat pomija rozkaz dla domu bez przycisku zamknięcia |
| `setWoodcutterMode` | `{ "house": "<id domu>", "mode": "plantAndFell" \| "fellOnly" \| "plantOnly" }` | `SetWoodcutterMode` | tryb działa od razu i czyta go następny plan pracownika (plan w drodze zachowuje swoją czynność); przełączenie na `fellOnly` lub `plantOnly` kasuje `exhausted`; dom nieistniejący: rozkaz pominięty; świat pomija rozkaz dla nieukończonego domu i domu, który nie ścina i nie sadzi |
| `setWareDistribution` | `{ "ware": "<towar>", "house": "<typ domu>", "value": 0–255 }` | `SetWareDistribution` | ustawia wartość tabeli rozdziału ręki rozkazu dla pary towar/typ domu (bez id domu: tabela jest na rękę i typ domu); para spoza `ware_distribution.json` jest błędem przekładu („no distribution for ...”); wartość powyżej 5 przechodzi do świata, który ją odrzuca |
| `surrender` | `true` | `Surrender` | `false` jest błędem; ręka rozkazu się poddaje: grająca przegrywa od tego ticku (zdarzenie `HandLost`), jej domy i jednostki zostają, jej późniejsze komendy tego samego ticku i następnych świat pomija; ręka już wygrana lub przegrana zostaje przy wyniku |

Bramka świata może odrzucić rozkaz planu bez śladu, jak klik gracza; `at` nie jest sprawdzane względem mapy.

**Kiedy rozkaz działa.** Rozkaz z `tick: t` jest kolejkowany, gdy `World::tickCount() == t`, tuż przed `World::tick()`.
Świat stosuje kolejkę na końcu następnego ticka, czyli rozkaz działa w ticku `t+1`. `tick: 0` daje marsz w ticku 2.
`SEND_GROUP` z `.dat` działa przed tickiem 1 (źródło `Mission`), więc tu są dwa różne czasy.
Kolejkę idzie przez `World::enqueue` z ręką właściciela oddziału, jak klik gracza. Bramka świata może odrzucić rozkaz
bez śladu.

**Pomijanie bez błędu** (w czasie działania, nie przy wczytaniu):

| Sytuacja | Skutek |
|---|---|
| oddział nie istnieje (wolny slot puli) | rozkaz pominięty |
| cel (`attackUnit`, `attackHouse`) nie istnieje lub nie jest jednostką / domem | rozkaz pominięty |
| oddział-cel bez członków | rozkaz pominięty |
| rozkaz z tickiem już minionym | pominięty; wznowienie po zapisie ustawia kursor przez `firstDueOrder` |

Przekład nie sprawdza celu `walk` względem mapy: rozkaz idzie do bramki świata jak klik gracza. Cel stawiaj w mapie.

## Oczekiwania (`expect`)

Scenariusz niesie własne warunki zaliczenia (ADR-0017). `expect` to lista wpisów; każdy ma dokładnie jeden **czas**,
dokładnie jeden **podmiot** i co najmniej jeden **warunek** tego podmiotu. Warunki jednego wpisu łączy „i”.

```json
{ "during": [100, 300], "group": "west", "aliveMin": 8 }
{ "by": 500, "unit": "scout", "inside": [20, 0, 29, 15] }
{ "at": 900, "house": "tower", "destroyed": true }
```

### Czas

| Forma | Znaczenie |
|---|---|
| `"at": t` | warunek ma być prawdziwy w ticku `t` |
| `"by": t` | warunek ma być prawdziwy w którymś ticku `0…t` (termin) |
| `"during": [t0, t1]` | warunek ma być prawdziwy w każdym ticku `t0…t1`; `t0 <= t1` |

**Kiedy świat jest oceniany.** Wpisy są oceniane w ticku 0 (przed pierwszym `World::tick()`) i po każdym
`World::tick()`; „tick `t`” to stan, w którym `World::tickCount() == t`. Rozkaz z `tick: t` jest kolejkowany właśnie
w tym stanie, a działa w ticku `t+1`, więc `at: t` widzi jeszcze świat sprzed jego skutku.

| Czas | Rozstrzygnięcie |
|---|---|
| `at` | oceniany tylko w ticku `t`; prawdziwy = zaliczony, inaczej błąd |
| `by` | oceniany od ticku 0; zaliczony w pierwszym ticku, w którym warunek zachodzi; błąd w ticku `t`, jeśli nie zaszedł |
| `during` | oceniany w `t0…t1`; błąd w pierwszym ticku, w którym warunek nie zachodzi; zaliczony po ocenie w `t1` |

Wpis, którego ticki minęły bez oceny, jest błędem („was not observed in its ticks”). Bieg trwa do ostatniego ticku, w
którym wpis może jeszcze zostać rozstrzygnięty.

### Podmioty i warunki

`id` w polu podmiotu musi nazywać element tego rodzaju (parser to sprawdza).

**`"group": "<id>"`.** Warunki dotyczą członków oddziału, którzy żyją (umierający i martwi nie liczą się).

| Warunek | Wartość | Znaczenie |
|---|---|---|
| `alive` | liczba 0–65535 | dokładna liczba żywych członków; nie łączy się z `aliveMin` / `aliveMax` |
| `aliveMin`, `aliveMax` | liczba 0–65535 | co najmniej / co najwyżej żywych; `aliveMin <= aliveMax` |
| `orderDone` | `true` / `false` | oddział nie ma rozkazu w toku (`true`) albo ma (`false`) |
| `onSlots` | `true` / `false` | każdy żywy członek stoi na swoim slocie szyku (kafel rozkazu oddziału + przesunięcie slotu), nie jest w kroku, nie ma zadania i patrzy w kierunku oddziału; `false`: żaden nie spełnia wszystkiego naraz |
| `inside` | `[x0, y0, x1, y1]` | kafel każdego żywego członka leży w prostokącie; brzegi włącznie, `x0 <= x1`, `y0 <= y1` |
| `distance` | obiekt, patrz niżej | odległość każdego żywego członka od celu leży w przedziale |
| `canOrderWalk` | `{ "tile": [x, y], "allowed": true/false }` | `World::canOrderWalk(oddział, kafel)` równa się `allowed`: test marszu w UI według tego, co wie właściciel (ADR-0029; kafel nieodkryty jest zabroniony, zapamiętany jako przejezdny dozwolony, zapamiętany jako zablokowany nie) |
| `movedSince` | liczba ticków `t` | każdy żywy członek zmienił kafel co najmniej raz po ticku `t`; ruch śledzony od ticku `t` (kafel z obserwacji w `t` jest punktem wyjścia, członek, który dołączył później, liczy się od pierwszej obserwacji); `t` nie później niż ostatni tick wpisu; przed tickiem `t` warunek nie zachodzi; oddział bez żywych członków spełnia go trywialnie. Użycie: „każdy żołnierz rusza w ciągu N ticków od rozkazu”, czyli `"by": t+N, "movedSince": t` dla rozkazu z `tick: t` |
| `pendingOrders` | liczba 0–65535 | dokładnie tylu żywych członków ma rozkaz, którego jeszcze nie zaczęło wykonywać (`MemberOrderTask::pending` różne od `None`); pozostali go zaczęli albo nie mają rozkazu. Rozróżnia „wszyscy już ruszyli” od „ruszył front, reszta czeka” w oknie tuż po rozkazie |
| `projectilesMin` | liczba 1–65535 | w locie jest co najmniej tyle pocisków wystrzelonych przez członków oddziału, także tych, którzy już nie żyją; członkowie są zapamiętywani od pierwszej obserwacji wpisu, więc pocisk strzelca martwego przed nią się nie liczy |
| `pushbacksMax` | liczba 0–65535 | licznik korekt szyku obecnego rozkazu (`Group::pushbackCount`) jest co najwyżej taki; licznik nasyca się i zeruje z każdym rozkazem, więc czytaj go w ustalonym ticku (`at`) |
| `unitsPerRow` | liczba 1–255 | szerokość szyku oddziału (liczba członków w rzędzie) równa się tej wartości |
| `attacking` | id jednostki, oddziału lub domu | oddział ma rozkaz ataku na jednostkę (`GroupOrder::AttackUnit`), którego celem jest ta jednostka (`targetUnit`) albo członek tego oddziału (`targetGroup`), albo rozkaz ataku na ten dom (`GroupOrder::AttackHouse`, `targetHouse`); sprawdza cel rozkazu, nie walkę, w którą członek wszedł sam |
| `foodRequested` | `true` / `false` | flaga `foodRequested` każdego żywego członka (rozkaz `feed` poprosił o jedzenie, jeszcze nic nie oddano) ma tę wartość |

`distance`: dokładnie jeden cel, `"house": "<id>"` albo `"tile": [x, y]`, oraz `min100`, `max100` albo oba.

| Pole | Jednostka | Znaczenie |
|---|---|---|
| `min100`, `max100` | setne części kafla (100 = 1 kafel), 0–1000000 | dolna i górna granica, włącznie; `min100 <= max100` |
| odległość | euklidesowa, mierzona od kafla członka | do kafla `tile`; do domu: do najbliższej komórki domu (nie wejścia) |

Porównanie jest dokładne, na kwadratach (jak `houseGoalReached` w `sim`): `10000 · d² ≥ min100²` oraz
`10000 · d² ≤ max100²`, gdzie `d²` to kwadrat odległości w kaflach. Zniszczony dom daje błąd („is gone”).

**`"unit": "<id>"`.** Pojedyncza jednostka.

| Warunek | Wartość | Znaczenie |
|---|---|---|
| `alive` | `true` / `false` | żyje (`false`: martwa, umierająca albo usunięta) |
| `onTile` | `[x, y]` | stoi na kaflu `tile` (ostatni przetworzony węzeł, nie kafel docelowy kroku) |
| `position` | `[x100, y100]`, 0–65535 | rysowana pozycja na kroku (`unitPositionX/Y`) w setnych częściach kafla, zaokrąglona do najbliższej, dokładnie; czytana także z ciała umierającej jednostki (zwłoki leżą tam, gdzie zastała je śmierć); usunięta jednostka jest błędem |
| `inside` | `[x0, y0, x1, y1]` | kafel w prostokącie, brzegi włącznie |
| `insideHouse` | `true` / `false` | jednostka jest w domu (weszła i nie wyszła) |
| `hasHome` | `true` / `false` | jednostka ma przypisany dom (`Unit::home`) |
| `fishCount` | liczba 1–255 | dokładna liczba ryb w ławicy (ławica z 0 rybami jest usuwana: to `alive: false`) |
| `condition` | liczba ≥ 0 | dokładna kondycja; nie razem z `conditionMin` / `conditionMax` |
| `conditionMin`, `conditionMax` | liczba ≥ 0 | kondycja `>=` / `<=` n; `conditionMin <= conditionMax` |
| `eatingIn` | id domu | jednostka zajmuje miejsce przy stole tego domu (karczmy); id innego rodzaju niż dom jest błędem; martwa jednostka jest błędem |
| `carrying` | klucz towaru z `wares.json` lub `"none"` | jednostka niesie ten towar (dostawa od odbioru w źródle do oddania w celu), `"none"`: nic; martwa jednostka jest błędem |

Jednostka niebędąca żywą nie jest na żadnym kaflu, w żadnym domu, nie ma ryb i kondycji, więc `onTile`, `inside`, `insideHouse`, `fishCount` i `condition*` dla niej są błędem.

**`"house": "<id>"`.**

| Warunek | Wartość | Znaczenie |
|---|---|---|
| `destroyed` | `true` / `false` | dom już nie istnieje (`true`) albo stoi (`false`) |
| `exhausted` | `none`, `noTrees`, `stone`, `coal`, `iron`, `gold`, `fishTooFar`, `cannotCatch` | powód wyczerpania domu z pracą w polu (drwal, kamieniołom, rybak, kopalnie); zniszczony dom jest błędem |
| `damageAtLeast` | liczba ≥ 0 | uszkodzenia domu `>= n`; zniszczony dom jest błędem |
| `damageAtMost` | liczba ≥ 0 | uszkodzenia domu `<= n`; zniszczony dom jest błędem; razem z `damageAtLeast` musi być `damageAtLeast <= damageAtMost` |
| `outputMin`, `outputMax` | obiekt towar → liczba 0–65535, niepusty | zapas w slocie wyjścia z tym towarem `>= n` / `<= n`; magazyn: stan magazynu; zniszczony dom jest błędem |
| `inputMin`, `inputMax` | jak wyżej | to samo dla slotu wejścia; towar musi być slotem wejścia / wyjścia typu domu |
| `beastAges` | tablica dokładnie 5 liczb 0–3 | dokładny wiek pięciu slotów zwierząt (kolejność slotów jak w `houses[].beastAges`); tylko farma świń i stajnie |
| `schoolQueue` | tablica 0-5 nazw jednostek | typy w miejscach oczekujących 1..5 po kolei (puste miejsca pominięte), dokładne dopasowanie; pusta tablica: nikt nie czeka |
| `training` | nazwa jednostki lub `"none"` | typ w miejscu 0 (w szkoleniu) albo `"none"`, gdy miejsce 0 jest puste |
| `recruits` | liczba | liczba rekrutów w środku koszar (`House::recruits`), dokładne dopasowanie |
| `rallyPoint` | `[x, y]` / `false` | punkt zbiórki koszar (`House::rallyPoint`), dokładne dopasowanie: kafel albo `false`, gdy punktu nie ma (rozkaz na drzwi go zdejmuje); tylko dla koszar |
| `eaters` | liczba 0–255 | liczba zajętych miejsc przy stole karczmy (`House::eaters`), dokładne dopasowanie; 0 dla domu bez stołu; zniszczony dom jest błędem |
| `marketIn`, `marketOut` | obiekt towar → liczba 0–65535, niepusty | zapas wejścia (`House::stock`) i wyjścia (`House::marketOut`) targowiska, dokładne dopasowanie; dom innego typu jest błędem przekładu, zniszczony błędem warunku |
| `deliveryMode`, `pendingMode` | `"delivery"`, `"closed"` lub `"takeOut"` | rzeczywisty tryb dostaw (`House::deliveryMode`) i oczekujący na przełączenie (`House::pendingMode`), dokładne dopasowanie; zniszczony dom jest błędem warunku |
| `woodcutterMode` | `"plantAndFell"`, `"fellOnly"` lub `"plantOnly"` | tryb drwala (`House::woodcutterMode`), dokładne dopasowanie; zniszczony dom jest błędem warunku |
| `closedForWorker`, `hasWorker` | `true` / `false` | dom zamknięty dla pracownika (`House::closedForWorker`); dom ma przypisanego pracownika (`House::worker`); zniszczony dom jest błędem warunku |
| `noTakeOut` | lista kluczy towarów, może być pusta | towary z flagą „bez wyniesienia” (`House::notTakeOut`), dokładne dopasowanie zbioru, kolejność bez znaczenia; nieznany towar jest błędem przekładu; zniszczony dom jest błędem warunku |
| `workState` | `"empty"`, `"idle"` lub `"work"` | stan animacji domu (`House::workState`), dokładne dopasowanie; zniszczony dom jest błędem warunku |

**`"area": [x0, y0, x1, y1]`.** Podmiot bez `id`: prostokąt kafli, brzegi włącznie (`x0 <= x1`, `y0 <= y1`).

| Warunek | Wartość | Znaczenie |
|---|---|---|
| `treesMin`, `treesMax` | liczba ≥ 0 | liczba kafli z rosnącym lub dorosłym drzewem (sadzonka wliczona, pniak nie) `>=` / `<=` n; `treesMin <= treesMax` |
| `saplingsMin`, `saplingsMax` | liczba ≥ 0 | liczba kafli z sadzonką `>=` / `<=` n; `saplingsMin <= saplingsMax` |

**`"units": "<typ>"` i `"groups": "<typ>"`.** Podmiot bez `id`: liczba żywych jednostek albo oddziałów wojskowych danego typu (klucz z `units.json`; `groups` tylko rodzaj `warrior`). Oddział ma typ pierwszego żywego członka, leży w `in`, gdy leży tam ten członek, i liczy się, dopóki ma żywego członka. Zawsze `min` lub `max`.

| Warunek | Wartość | Znaczenie |
|---|---|---|
| `owner` | liczba 0–255 | opcjonalne: tylko jednostki lub oddziały tej ręki |
| `in` | `[x0, y0, x1, y1]` | opcjonalne: tylko w prostokącie, brzegi włącznie |
| `min`, `max` | liczba ≥ 0 | liczba `>=` / `<=` n; `min <= max` |

Warunki grupy: `conditionMin`, `conditionMax` (liczba ≥ 0, `conditionMin <= conditionMax`): kondycja każdego żywego członka w granicach.

**`"hand": <numer>`.** Podmiot bez `id`: liczniki statystyk ręki (`HandStats`, economy-g5-market-panel.md ST1–ST3). Ręka spoza slotów graczy jest porażką sprawdzenia. Wartości są dokładne, a typ jest kluczem z `houses.json` lub `units.json` (nieznany typ jest błędem wczytania sceny).

| Warunek | Wartość | Znaczenie |
|---|---|---|
| `statsHouses` | obiekt typ domu → `{ "quantity", "wip", "open" }`, co najmniej jedno pole, niepusty | ukończone domy, plany i place budowy, ukończone domy niezamknięte dla pracownika |
| `houseUnlocked` | obiekt typ domu → `true`/`false`, niepusty | czy ręka może budować dany typ domu |
| `statsUnits` | obiekt typ jednostki → `{ "quantity", "training" }`, co najmniej jedno pole, niepusty | żywe jednostki, jednostki w kolejkach szkół |
| `outcome` | `"none"`, `"won"` albo `"lost"` | wynik ręki z celów misji (`World::handOutcome`): `none` to gra trwa, ręka bez celów zostaje `none` |
| `citizensLost`, `warriorsLost`, `unitsKilled`, `citizensTrained`, `warriorsEquipped`, `housesBuilt`, `housesLost`, `housesDestroyed`, `housesSelfDemolished`, `warfareProduced` | liczba ≥ 0 | liczniki wierszy wyników (`HandStats`, ADR-0025 G5), dokładne dopasowanie; reguły liczenia w komentarzu `HandStats` |
| `chartSamples` | liczba ≥ 0 | próbki historii wykresów ręki (`World::handChart`, ADR-0025 G6): jedna w ticku 1 i jedna w każdym ticku podzielnym przez okres (150, a 30 przy `"defaultGoals": "fight"`); 0 dla ręki bez domu, placu budowy i jednostki w ticku 1 |
| `troopHungryCount` | liczba ≥ 0 | zdarzenia `TroopHungry` ręki od ticku 0 do ticku sprawdzenia (powiadomienie o głodnym oddziale, B-039), dokładne dopasowanie; liczy je ewaluator z `World::lastEvents` każdej obserwacji |

**`"tile": [x, y]`.** Podmiot bez `id`: jeden kafel. Kafel poza mapą jest porażką sprawdzenia, nie błędem pliku.
Dom ze zleceń planu nie ma `id` w scenariuszu, więc jego stan budowy czyta się przez kafel, na którym stoi.

| Warunek | Wartość | Znaczenie |
|---|---|---|
| `deposit` | `none`, `<zasób>:<etap>`, `iron:exhausted`, `gold:exhausted` | złoże na kaflu; zasób `stone`, `coal`, `iron`, `gold`, etap 0–5 (wyczerpane żelazo i złoto mają etap 0) |
| `kind` | nazwa rodzaju terenu, np. `tkStone` | rodzaj terenu lewego górnego wierzchołka kafla (nazwy z `terrain_kinds.json`; nieznana nazwa jest błędem wczytania sceny, nie parsera) |
| `overlay` | `none`, `dig1`–`dig4`, `road`, `wineSoil` | nakładka kafla (kopanie, droga, zaorana ziemia winnicy przed polem) |
| `lock` | `none`, `house`, `fenced`, `digged`, `roadWork`, `fieldWork` | blokada kafla |
| `mineSite` | `none`, `iron`, `gold`, `both` | pod jaką kopalnię nadaje się kafel (bity miejsc pod kopalnie) |
| `field` | `none`, `corn`, `wine` | pole na kaflu (`none`: brak pola) |
| `passable` | obiekt `{"walk" \| "wolf" \| "fish" \| "crab": true / false}`, co najmniej jeden klucz | przechodniość kafla dla danego rodzaju ruchu (`World::passability().passable`); pamięć podręczna nadąża za zmianą terenu i pól w ticku na jego końcu, a pola i teren ze scenariusza liczą się już od ticku 0 |
| `fieldStage` | liczba 0–255 | etap pola; kafel bez pola jest błędem |
| `fieldAge` | liczba 0–255 | wiek pola (255: dojrzałe); kafel bez pola jest błędem |
| `object` | liczba 0–255 | obiekt terenu na kaflu |
| `houseState` | `none`, `fenced`, `wood`, `stone`, `done` | stan budowy domu pokrywającego kafel (`none`: żaden dom) |
| `progressMin`, `progressMax` | liczba ≥ 0 | postęp budowy tego domu `>=` / `<=` n; brak domu jest błędem; `progressMin <= progressMax` |
| `healthMin`, `healthMax` | liczba ≥ 0 | zdrowie tego domu `>=` / `<=` n; brak domu jest błędem; `healthMin <= healthMax` |
| `plan` | `none`, `house`, `road`, `corn`, `wine` | plan na kaflu: `none` to żaden plan, inna wartość to plan tego rodzaju |
| `explored`, `visible` | `true` / `false` | mgła wojny (ADR-0029): kafel odkryty / widoczny dla ręki `forHand` (jej własne źródła i źródła rąk, które widzą ją jako sojusznika) (`FogState::isExplored`, `isVisible`); w trybie `classic` odkryty znaczy widoczny |
| `seenHouse` | `true` / `false` | pamięć mgły (ADR-0029, S6): ręka `forHand` pamięta dom innej ręki (nie swój ani sojusznika, od którego dostaje widok), którego obrys obejmuje kafel (`FogState::seenHouses`); zapis zostaje, gdy dom zniknie z widoku, i znika, gdy ręka zobaczy obrys zniszczonego domu; w trybie `classic` zawsze `false` |
| `remembered` | `true` / `false` | pamięć mgły (ADR-0029, S9a): ręka `forHand` ma zapis wyglądu kafla (`FogState::seenTileAt`); zapis powstaje, gdy kafel zmienia się poza jej widokiem, i znika, gdy go znów zobaczy; w trybie `classic` zawsze `false` |
| `seenObject` | liczba 0–255 | obiekt kafla tak, jak go widzi ręka `forHand` (`World::seenTile`: zapamiętany, a bez zapisu żywy; 255 to brak obiektu) |
| `seenOverlay` | jak `overlay` | nakładka kafla tak, jak ją widzi ręka `forHand` (jak `seenObject`) |
| `seenHeight` | liczba 0–255 | wysokość lewego górnego wierzchołka kafla (w jednostkach symulacji 0–255, nie Remake'a) tak, jak ją widzi ręka `forHand` (ADR-0029, S9b, `World::seenVertex`: zapamiętana, a bez zapisu żywa); wierzchołek jest odkryty/widoczny, gdy odkryty/widoczny jest którykolwiek z kafli wokół niego |
| `seenVertexKind` | nazwa rodzaju terenu, jak `kind` | rodzaj terenu tego wierzchołka tak, jak go widzi ręka `forHand` (jak `seenHeight`) |
| `forHand` | liczba 0–255, opcjonalne, `0` | klucz wpisu kafla, nie warunek: ręka, której mgłę czyta `explored`/`visible`/`seenHouse`/`remembered`/`seenObject`/`seenOverlay`/`seenHeight`/`seenVertexKind`; nazwa `hand` jest zajęta przez podmiot „ręka”, więc nie nadaje się |

**Pułapka: `by` z `orderDone: true`.** Rozkaz z `tick: t` działa dopiero w ticku `t+1`, a w ticku 0 oddział nie ma
jeszcze żadnego rozkazu, więc `{ "by": N, "group": …, "orderDone": true }` zalicza się już w ticku 0, zanim rozkaz
zostanie zastosowany. Używaj `at` albo `during`, terminu `by` liczonego po rozkazie, albo łącz `orderDone` z innym
warunkiem (np. `inside`, `onSlots`).

Słownik rośnie z potrzebami scenariuszy; każdy nowy warunek dostaje wiersz w tym README.

## `checks`, `slow`, `knownBug`, `saveAt`

**`checks`** nadpisuje wspólne kontrole (następna sekcja) i dodaje granicę liczby postojów; pola opcjonalne.

| Pole | Wartość | Znaczenie |
|---|---|---|
| `stallTicks` | liczba ≥ 1 | próg postoju w tickach zamiast domyślnego |
| `stall` | `false` | wyłącza kontrolę postoju (postój zamierzony); nie łączy się z `stallTicks` |
| `maxStalls` | `{ "ticks": n, "count": m }`, `n` ≥ 1, `m` ≥ 0, oba wymagane | w całym biegu co najwyżej `m` epizodów postoju trwających co najmniej `n` ticków, liczonych po wszystkich jednostkach z akcją marszu. Epizod to ciąg ticków, w których jednostka nie zmienia kafla, kafla docelowego kroku ani postępu kroku; liczy się raz, gdy osiągnie `n`. Działa też przy `stall: false`. Pułap, nie dolna granica: poprawa ruchu nie czerwieni testu, więc po niej obniża się wartość ręcznie |

**`slow: true`** wskazuje scenariusz dłuższy niż ok. 1 s. Każdy taki plik jest osobnym przypadkiem testowym (`slow scenario <nazwa pliku>`) z tagiem
`[slow]`, który szybki zestaw (`ctest -LE "slow|gpu"`) pomija.

**`knownBug: "<opis>"`** oznacza scenariusz, który odtwarza otwarty błąd (wpis w backlogu (`docs/backlog.md`)). Dopóki scenariusz nie
przechodzi, test tylko ostrzega: wynik z listą niezaliczonych kontroli trafia do wyjścia, a `ctest` zostaje zielony.
Gdy scenariusz zacznie przechodzić, test zgłasza błąd („passes now: remove knownBug”). `knownBug` dotyczy wyniku
całego pliku: `expect` razem ze wspólnymi kontrolami.

**`saveAt: [t1, t2, ...]`** dodaje punkty zapisu do kontroli zapisu i wczytania, którą test pliku wykonuje zawsze w jednym
własnym ticku (w połowie biegu). W każdym z podanych ticków (stan świata po `t` tickach, jak `at: t`) test zapisuje świat, wczytuje go do
nowego scenariusza i sprawdza: wczytany świat jest w ticku `t`, jego `stateHash` równa się hashowi zapisanego, ponowny zapis daje te
same bajty, a bieg wznowiony z wczytanego stanu kończy się tym samym hashem co bieg ciągły (czyli takim, jaki daje przebieg bez
zapisu). Tick po końcu biegu to błąd. Użycie: zapis w oknie, w którym stan ma żywe liczniki (np. rozkaz z `tick: t` jest
zastosowany w stanie `t+1`, więc `saveAt: [t+1, t+2]` łapie członków, którzy jeszcze nie ruszyli).

## Wspólne kontrole

Ogólny test robi je dla każdego pliku, także bez `expect` (`docs/design/scenario-tests.md` E8).

| Kontrola | Warunek |
|---|---|
| powtórka | drugi bieg z pliku daje ten sam hash stanu co pierwszy po każdych 10 tickach (10, 20, …) |
| zapis i wczytanie | świat zapisany w połowie biegu i wczytany do świeżo wczytanego scenariusza kończy bieg hashem biegu ciągłego |
| teren | żadna żywa jednostka nie stoi na kaflu nieprzechodnim dla swojej klasy przechodniości (sprawdzane w każdym ticku) |
| postój | jednostka z akcją marszu nie stoi bez zmiany kafla, kafla docelowego kroku i postępu kroku dłużej niż próg |
| zajętość | po każdym ticku siatki kafli i wierzchołków świata (`World::occupancy`, `World::vertexOccupancy`) są równe odbudowanym z jednostek (`rebuild`, porównanie `==`, więc podwójne wejście też jest błędem); zgłaszana raz, od pierwszego ticku różnicy (F-164) |

**Kontrolery AI.** Ręka z `players[].ai` ma w biegach swój kontroler: bieg ze świeżo wczytanego pliku tworzy go od
nowa, wczytanie zapisu odtwarza go ze stanem z zapisu. Powtórka odtwarza dziennik rozkazów bez
kontrolerów, bo rozkazy AI są już w dzienniku.

**Zapis w połowie biegu.** Punkt zapisu to połowa ticku ostatniego rozkazu, a więc przed nim: po wczytaniu został do
wydania co najmniej jeden rozkaz i sprawdza się mapa `id`. Gdy wszystkie rozkazy są w ticku 0 albo ich nie ma: połowa
biegu.

**Próg postoju: 100 ticków (10 s).** Dziewięciu mieczników `march_obstacle` czeka przed jednokaflowym przejściem
najwyżej 46–60 ticków (zmierzone: próg 45 zgłasza postój, 60 nie), więc 100 to ok. dwukrotny zapas ponad najdłuższe
czekanie w uczciwym tłoku, a jednostka naprawdę uwięziona przekracza każdy próg. Scenariusz z dłuższym, uzasadnionym
czekaniem podaje `checks.stallTicks`; z postojem zamierzonym `checks.stall: false`.

**Długość biegu.** Do największego z: ostatnich ticków `expect` (dla `during` ostatni tick przedziału) i ticków
rozkazów, plus próg postoju, gdy kontrola postoju działa (marsz zaczęty w ostatnim ticku może jeszcze utknąć).

**Zgłaszanie błędów.** Ogólny test wypisuje jeden wiersz na błąd, w postaci `<plik>: <treść>`, a przy `knownBug` w
ostrzeżeniu. Każdy wiersz nazywa kontrolę, tick i jednostkę albo wartość:

| Źródło | Przykład |
|---|---|
| `expect` | `march_obstacle.json: expect[1] at 120: group west alive = 7, expected 9` |
| `expect`, `by` / `during` | `expect[0] at 500 (by 500): unit scout at (12,3), expected inside [20,0,29,15]` |
| teren | `terrain at tick 87: unit #4 (sword_fighter) at (13,8) stands on a tile it cannot pass` |
| postój | `stall at tick 143: unit #5 (sword_fighter) at (11,10) has not stepped for 101 ticks (limit 100)` |
| zajętość | `occupancy at tick 40: the world's tile or vertex grid differs from a rebuild from its units` |
| powtórka | `replay at tick 120: hash <a> differs from the first run's <b>` |
| zapis i wczytanie | `save/load: saved at tick 200, the hash at tick 1000 is <a>, the continuous run's is <b>` |

Na kontrolę idzie najwyżej pięć wierszy; reszta jest ucięta wierszem „more failures of this check are not listed”.
Błąd terenu jest zgłaszany raz na jednostkę, błąd postoju raz na postój.

## Ścisłość

Każdy błąd ma plik i miejsce: w JSON wiersz, kolumnę i ścieżkę (`groups[2].type`); w siatce wiersz i kolumnę.
Przekład podaje `<plik>: <miejsce>: <co>`, np. `terrain.legend.M.tile`.

**Parser** (`scenario_file.cpp`):

| Błąd |
|---|
| nieznany klucz na dowolnym poziomie; powtórzony klucz w obiekcie |
| brak wymaganego klucza (w tym `count`, `columns`, `facing`, `seed`, `terrain`) |
| `format` inny niż `1` |
| zły typ lub wartość spoza zakresu |
| legenda: znak nie jest widocznym ASCII, duplikat znaku |
| siatka: pusta, wiersze różnej długości, znak spoza legendy |
| `players`: powtórzony `hand` |
| `id` powtórzone między `houses`, `units` i `groups` |
| `orders`: zero lub kilka rodzajów; malejący `tick`; `facing` poza `walk`; `halt`/`storm` z wartością inną niż `true` |
| `orders`: nieznany `group` albo `group` niebędący oddziałem; `attackHouse` na jednostkę; `attackUnit` na dom |
| `controller` (ręka) i `construction` (dom): „unsupported, the simulation has no such state yet” |
| `houses[].wares`, `output*` / `input*`: pusty obiekt, powtórzony towar, `wares` z licznikiem 0; `area`: `treesMin > treesMax`, `saplingsMin > saplingsMax`, zły prostokąt; `tile`: nieznana nazwa w `overlay`, `lock`, `field`, `houseState` lub `plan`, pusty `passable` lub nieznany klucz w nim, `progressMin > progressMax`, `healthMin > healthMax`, zły `[x, y]` |

**Przekład** (`scenario.cpp`):

| Błąd |
|---|
| nieznany kafel (nazwa), nieznany rodzaj terenu w palecie, nieistniejący numer kafla |
| nieznany obiekt (nazwa) |
| `owner` bez gracza o tym `hand`; `hand` ≥ 27 |
| `at` poza siatką (dla domu, jednostki i oddziału) |
| nieznany typ domu |
| nieznany typ jednostki; typ `warrior` albo bez `scriptUnitId` w `units` („warriors go in groups”) |
| typ oddziału nieznany, niebędący `warrior` albo bez `scriptGroupId` |
| `houses[].wares` lub warunek `outputMin` / `outputMax` / `inputMin` / `inputMax`: nieznany towar („unknown ware”) |
| `houses[].wares`: dom nie przyjmuje towaru („house does not accept <ware>”: magazyn przyjmuje każdy, inny dom tylko swoje wejścia i wyjścia) |
| warunek `output*` / `input*`: towar nie jest slotem wyjścia / wejścia tego typu domu (magazyn: dowolny towar) |
| ostrzeżenie importu (`MissionTerrainStats::warnings`), odrzucony dom, brak miejsca dla jednostki |
| import ulokował inną liczbę domów, jednostek lub oddziałów; oddział bez wszystkich członków (`count`) |

Ostrzeżenie importu nigdy nie jest cichą stratą: zawsze błąd scenariusza.

## Jak napisać test

Nowy scenariusz to nowy plik JSON, bez kodu i bez zmian w `tests/CMakeLists.txt`: ogólny test
`tests/content/scenario_files_test.cpp` rejestruje przy starcie z każdego `*.json` z tego katalogu przypadki (szybkie pliki w 6 częściach, każdy plik
`slow` osobno), a CMake (`CONFIGURE_DEPENDS`) sam zauważa nowy plik i odkrywa testy od nowa po zbudowaniu.

1. Zapisz scenariusz w `tests/data/scenarios/<nazwa>.json` (kopia przykładu powyżej) z sekcją `expect`.
2. Uruchom `ctest --preset debug -L scenario` (etykieta z tagu `[scenario]`). Szybki zestaw `-LE "slow|gpu"` obejmuje
   scenariusze bez `slow`.
3. Scenariusz, który ujawnia błąd, dostaje `knownBug` i wpis w backlogu (`docs/backlog.md`).

Test wymaga `KR_KAM_REMAKE_DIR` (dane gry); bez niego przypadki ogólnego testu są pomijane (`SKIP`), nie
nieudane.

Zasady:

- Oczekiwania liczbowe z researchu Remake'a podaj w `description` albo w `knownBug` z odsyłaczem do raportu.
- Warunek, którego słownik `expect` nie opisze, zostaje testem w C++ w `tests/content/scenario_<temat>_test.cpp`
  (wpis do listy testów `content` w `tests/CMakeLists.txt`). Szkielet z narzędziami z `scenario_support.hpp`:

```cpp
#include "scenario_support.hpp"

#include <catch2/catch_test_macros.hpp>

using kr::content::ScenarioRun;
using kr::game::testing::loadTestScenario;
using kr::game::testing::runToTick;

TEST_CASE("opis oczekiwania", "[game][scenario]") {
    auto scenario = loadTestScenario("march_obstacle");
    ScenarioRun run(scenario);
    runToTick(run, scenario, 900);
    // asercje przez publiczny odczyt scenario.world; id z scenario.ids.find("west")
}
```

| Narzędzie (`tests/content/scenario_support.hpp`) | Działanie |
|---|---|
| `loadTestScenario(name)` | wczytuje `tests/data/scenarios/<name>.json`; bez `KR_KAM_REMAKE_DIR` test jest pomijany (`SKIP`) |
| `ScenarioRun run(scenario)` | kursor rozkazów od bieżącego ticka |
| `runToTick(run, scenario, tick)` | biegnie, aż `tickCount() == tick`; cofać się nie można |
| `scenario.ids` | `id` → `EntityId` domu, jednostki albo oddziału |
| `stateHash(world)` | hash stanu do porównań |
| `saveToMemory(world)` / `loadFromMemory(bytes, scenario)` | zapis i wczytanie; po wczytaniu nowy `ScenarioRun` |
## Podgląd w grze

```
kam_reimagined --scenario tests/data/scenarios/march_obstacle.json
```

| Element | Działanie |
|---|---|
| `--scenario` | świat ze scenariusza zamiast mapy; wyklucza się z `--map`, `--map-seed`, `--map-size`, `--terrain-editor` |
| F5 / F6 / F7 / F8 | tempo ×1 / ×3 / ×6 / ×10 |
| `seed` z pliku | seed świata |
| `--hand N` | ręka sterowana; nadpisuje `localHand`. Ręka bez sterowania człowieka: ostrzeżenie i pierwsza ręka człowieka |
| `--seed N` | nadpisuje `seed` z pliku (podany do `loadScenario` przy budowie świata) |
| `description` | w tytule okna |

Paleta trafia przy buildzie z `assets_src/scenarios/` do `data/scenarios/palette.json` obok exe
(`src/app/CMakeLists.txt`); nową nazwę dopisuje się w `assets_src/scenarios/palette.json`.
