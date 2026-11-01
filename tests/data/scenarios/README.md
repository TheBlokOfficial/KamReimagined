# Scenariusze testowe

Jedyne miejsce specyfikacji formatu scenariusza (`format: 1`). Scenariusz to mały świat zapisany tekstem: teren,
domy, jednostki, oddziały i rozkazy w zadanych tickach. Ten sam plik służy testom (`ctest`) i grze
(`--scenario`).

## Pliki

| Plik | Rola |
|---|---|
| `tests/data/scenarios/<nazwa>.json` | scenariusz (ten katalog) |
| `assets_src/scenarios/palette.json` | nazwy kafli i obiektów, które scenariusz może użyć |
| `src/data/include/kr/data/scenario_file.hpp`, `src/data/src/scenario_file.cpp` | parser: kształt, typy, zakresy, odwołania między id |
| `src/game/include/kr/game/scenario.hpp`, `src/game/src/scenario.cpp` | przekład na świat i wykonawca rozkazów |
| `tests/game/scenario_support.hpp` | pomocnicze funkcje testów scenariuszowych |
| `tests/game/scenario_march_test.cpp` | przykładowy test |
| `docs/design/scenario-tests.md` (E2–E4) | motywacja i decyzje; ten README jest specyfikacją |

Parser nie zna nazw z gry: sprawdza tylko kształt i odwołania w pliku. Nazwy typów, kafli i obiektów rozstrzyga
przekład, który zgłasza błąd przy pierwszej nieznanej nazwie.

## Kompletny przykład: `march_obstacle.json`

Działający plik (test `tests/game/scenario_march_test.cpp` go ładuje). Nowy scenariusz zacznij od kopii tego pliku.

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
| `terrain.legend` | obiekt: znak → wpis | wymagane | patrz „Teren” | `.map` (kafle, wysokości, obiekty) |
| `terrain.rows` | tablica tekstów | wymagane, niepusta | wiersze kafli, od góry | `.map` |
| `players[].hand` | liczba 0–255, musi być < 27 | wymagane | numer ręki; duplikat jest błędem | `SET_CURR_PLAYER` |
| `players[].allyOf` | tablica liczb 0–255 | opcjonalne, pusta | jednostronny sojusz: ta ręka widzi wymienione jako sojuszników | `SET_ALLIANCE p 1` (poprzedzone `SET_CURR_PLAYER`) |
| `houses[].id` | tekst | opcjonalne | nazwa w `ids`; wspólna przestrzeń z `units` i `groups` | — |
| `houses[].type` | klucz z `assets_src/houses/houses.json` (np. `sawmill`, `woodcutter`) | wymagane | typ domu | `SET_HOUSE` (`scriptId`) |
| `houses[].owner` | liczba, musi być `hand` gracza | wymagane | właściciel | `SET_CURR_PLAYER` |
| `houses[].at` | `[x, y]` | wymagane | kafel wejścia | `SET_HOUSE x y` |
| `houses[].stock`, `houses[].construction` | — | błąd „unsupported” | stan domu i budowy jeszcze nieobsługiwany | — |
| `units[].id`, `units[].owner`, `units[].at` | jak dla domu | `id` opcjonalne, reszta wymagana | pojedyncza jednostka | `SET_UNIT` |
| `units[].type` | klucz z `assets_src/units/units.json`, rodzaj inny niż `warrior` (np. `serf`) | wymagane | pojedynczy żołnierz jest błędem | `SET_UNIT` (`scriptUnitId`) |
| `groups[].id`, `groups[].owner` | jak dla domu | `id` opcjonalne, reszta wymagana | oddział | `SET_CURR_PLAYER` |
| `groups[].type` | klucz z `units.json`, rodzaj `warrior` (np. `sword_fighter`, `militia`, `bowman`) | wymagane | tylko wojskowe | `SET_GROUP` (`scriptGroupId`) |
| `groups[].at` | `[x, y]` | wymagane | kafel flagi (lider oddziału) | `SET_GROUP x y` |
| `groups[].count` | liczba 1–65535 | wymagane | liczba członków | `SET_GROUP` …`count` |
| `groups[].columns` | liczba 1–65535 | wymagane | członków w rzędzie | `SET_GROUP` …`unitsPerRow` |
| `groups[].facing` | `N NE E SE S SW W NW` | wymagane | kierunek; indeks na liście (N = 0) jest wartością `direction` | `SET_GROUP` …`direction` |
| `orders[]` | tablica | opcjonalne | patrz „Rozkazy” | `SEND_GROUP` (tylko `walk`, inny czas) |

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

Nazwa spoza palety jest błędem (`unknown tile`, `unknown object`). Nową nazwę dopisz do `palette.json` z id i rodzajem
z `terrain_kinds.json`. Liczby działają bez palety.

## Rozkazy

Każdy rozkaz: `tick`, `group` (id oddziału) i dokładnie jeden rodzaj.

| Rodzaj | Wartość | Dodatkowe pola | Uwagi | Odpowiednik w `.dat` |
|---|---|---|---|---|
| `walk` | `[x, y]` | `facing` (opcjonalne) | bez `facing` oddział zachowuje kierunek | `SEND_GROUP x y dir` (dir `-1` = bez zmiany) |
| `halt` | `true` | — | `false` jest błędem; brak rozkazu zamiast `false` | — |
| `formation` | `{ "turn": n, "rows": m }` | obie pola opcjonalne, domyślnie `0` | `turn` w krokach 45° zgodnie z ruchem wskazówek (−127…127), `rows` zmiana liczby w rzędzie (±32767) | — |
| `attackUnit` | id jednostki lub oddziału | — | oddział = jego lider w chwili kolejkowania | — |
| `attackHouse` | id domu | — | — | — |
| `storm` | `true` | — | jak `halt` | — |

`facing` jest dozwolone tylko przy `walk`. Ticki nie mogą maleć; równe są dozwolone i idą w kolejności pliku.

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
| `controller` (ręka), `stock` i `construction` (dom): „unsupported, the simulation has no such state yet” |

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
| ostrzeżenie importu (`MissionTerrainStats::warnings`), odrzucony dom, brak miejsca dla jednostki |
| import ulokował inną liczbę domów, jednostek lub oddziałów; oddział bez wszystkich członków (`count`) |

Ostrzeżenie importu nigdy nie jest cichą stratą: zawsze błąd scenariusza.

## Jak napisać test

1. Zapisz scenariusz w `tests/data/scenarios/<nazwa>.json` (kopia przykładu powyżej).
2. Napisz `tests/game/scenario_<temat>_test.cpp` i dopisz go do listy testów `game` w `tests/CMakeLists.txt`,
   obok `game/scenario_march_test.cpp`.
3. Szkielet:

```cpp
#include "scenario_support.hpp"

#include <catch2/catch_test_macros.hpp>

using kr::game::ScenarioRun;
using kr::game::testing::loadTestScenario;
using kr::game::testing::runToTick;
using kr::game::testing::stateHash;

TEST_CASE("opis oczekiwania", "[game][scenario]") {
    auto scenario = loadTestScenario("march_obstacle");
    ScenarioRun run(scenario);
    runToTick(run, scenario, 900);
    // asercje przez publiczny odczyt scenario.world; id z scenario.ids.find("west")
}
```

| Narzędzie (`tests/game/scenario_support.hpp`) | Działanie |
|---|---|
| `loadTestScenario(name)` | wczytuje `tests/data/scenarios/<name>.json`; bez `KR_KAM_REMAKE_DIR` test jest pomijany (`SKIP`) |
| `ScenarioRun run(scenario)` | kursor rozkazów od bieżącego ticka |
| `runToTick(run, scenario, tick)` | biegnie, aż `tickCount() == tick`; cofać się nie można |
| `scenario.ids` | `id` → `EntityId` domu, jednostki albo oddziału |
| `stateHash(world)` | hash stanu do porównań |
| `saveToMemory(world)` / `loadFromMemory(bytes, scenario)` | zapis i wczytanie; po wczytaniu nowy `ScenarioRun` |

Zasady:

- Zapis w połowie: punkt przed co najmniej jednym rozkazem, żeby sprawdzić mapę `id`. Wynik ma być hashem biegu
  ciągłego.
- Powtórka: ten sam scenariusz i ten sam ciąg hashów co poprzednio.
- Test dłuższy niż ~1 s dostaje tag `[slow]`.
- Oczekiwania liczbowe z researchu Remake'a podaj z odsyłaczem do raportu.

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
