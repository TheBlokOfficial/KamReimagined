# Testy scenariuszowe i prędkość gry

Notatka projektowa przed ADR-em, po [design review](../archive/reviews/scenario-tests.md). Wejście:
[game-speed.md](../research/kam-remake/game-speed.md) (research Remake'a), mapy kodu `docs/code-maps/game-loop-speed.md`
i `docs/code-maps/scenario-setup.md` (tymczasowe), [notatka sesji 2026-10-31](../archive/sessions/2026-10/2026-10-31-scenario-tests.md).

## Cel

- Testy zachowania na ścieżce gry: mały świat z opisu scenariusza, składany tą samą funkcją co w grze, N ticków bez
  okna, asercje przez publiczny odczyt `World`, uruchamiane w `ctest`.
- Agent pisze scenariusz bez edytora: teren, obiekty, domy (z zawartością, gdy `sim` ją dostanie), jednostki,
  oddziały, rozkazy w zadanych tickach.
- Ten sam scenariusz da się obejrzeć w grze (`--scenario <plik>`) w tempie x1, x3, x6 albo x10 (F5–F8, jak w Remake'u).

## Elementy

### E1. Składanie świata bez okna — Internal

`kr/game/world_assembly.hpp` (scalone, `958a562`): `loadSimData(dataDir, kamDir)` → `SimData` (dane do budowy
`World`), `buildWorld(OriginalMap&, SimData, seed)`. Brak danych to błąd zwrócony wołającemu. Gra używa tego API.

Uzupełnienie w wycinku 2b: wczytanie bez okna także danych importu mapy i reguł misji (`MissionTerrainRules`:
`tiles.json` z KaM, `map_objects.json`, `terrain_kinds.json`, `houses.json`, `player_colors.json`, `unit.dat`), żeby
przekład scenariusza (E2) działał w teście tak jak w grze.

### E2. Format scenariusza — Internal

Plik JSON `tests/data/scenarios/<nazwa>.json`. Parser do zwykłej struktury w `data` (`kr/data/scenario_file.hpp`,
tylko nazwy i liczby, bez typów `sim`), przekład na świat w `game`.

```json
{
  "format": 1,
  "description": "Nine swordsmen march east through a one-tile mountain pass.",
  "seed": 1,
  "localHand": 0,
  "terrain": {
    "legend": { ".": "grass", "M": "mountain", "T": { "tile": "grass", "object": "tree" }, "1": { "tile": "grass", "height": 30 } },
    "rows": [
      "........MMMMMM..........",
      "........MM..MM..........",
      "........................"
    ]
  },
  "players": [ { "hand": 0 }, { "hand": 1, "allyOf": [0] } ],
  "houses": [ { "id": "barracks", "type": "barracks", "owner": 0, "at": [4, 10] } ],
  "units": [ { "id": "serf1", "type": "serf", "owner": 0, "at": [2, 2] } ],
  "groups": [ { "id": "west", "type": "sword_fighter", "owner": 0, "at": [3, 8], "count": 9, "columns": 3, "facing": "E" } ],
  "orders": [ { "tick": 10, "group": "west", "walk": [20, 8], "facing": "E" } ]
}
```

**Współrzędne i jednostki**

| Pole | Znaczenie |
|---|---|
| `rows` | wiersze kafli, od góry; wymiar mapy = liczba wierszy × długość wiersza (równe długości). Wierzchołki: loader dokłada ostatni wiersz i kolumnę |
| `at`, `walk` | `[x, y]` kafla, od 0; trafiają bez zmian do argumentów misji (importer liczy kafle od 0) |
| `at` domu | argument `SET_HOUSE` (kafel wejścia) |
| `at` oddziału | kafel flagi (lider), argument `SET_GROUP` |
| `height` | jednostki wysokości Remake'a, jak w `.map` |
| `facing` | `N NE E SE S SW W NW` |
| `allyOf` | jednostronny sojusz, jak `SET_ALLIANCE`; domyślnie wszyscy są wrogami |

**Teren.** Legenda mapuje znak na nazwę z palety albo na obiekt `{tile, height, object}`, gdzie wartość to nazwa
z palety albo liczba (oryginalny id kafla lub rekordu `mapelem.dat`). Paleta `assets_src/scenarios/palette.json`
(trafia obok exe, potrzebna w grze) podaje przy nazwie kafla jego id i rodzaj terenu, a przy nazwie obiektu id
`mapelem.dat`. Rodzaj wierzchołka (x, y) to rodzaj kafla, którego wierzchołek jest lewym górnym rogiem; ostatni
wiersz i kolumna biorą rodzaj sąsiedniego kafla. Typy domów i jednostek to klucze `key` z `houses.json`
i `units.json`.

**Przekład.** Loader buduje w pamięci `MapFile` (kafle, wysokości, obiekty, rodzaje wierzchołków) oraz
`data::MissionScript` (`SET_CURR_PLAYER`, `SET_HOUSE`, `SET_UNIT`, `SET_GROUP`, `SET_ALLIANCE`) i woła
`loadOriginalMap` z misją (`original_map.hpp:164`), potem `buildWorld`. Domy dostają drogę przy wejściu, spłaszczenie
i czyszczenie obiektów, oddziały ten sam układ formacji, teren te same `tileBase`, przechodniość i wygląd co mapa
z misją w grze. Scenariusz jest drugim frontem importera `.map` + `.dat`, bez nowej ścieżki do `sim`.

**Identyfikatory.** Domy, jednostki i grupy mają opcjonalne `id` w jednej przestrzeni nazw; duplikat to błąd.
Wykonawca mapuje `id` → `EntityId` w kolejności wstawiania.

**Rozkazy.** Lista `{tick, group, <rodzaj>}`: `walk` (kafel, opcjonalny `facing`), `halt`, `formation` (`turn`,
`rows`), `attackUnit` (id jednostki albo grupy; grupa = jej lider w chwili kolejkowania), `attackHouse` (id domu),
`storm`. Rozkaz idzie przez `World::enqueue(hand, …)` z ręką właściciela grupy, jak klik gracza (źródło `Player`,
ta sama bramka). Bramka może rozkaz odrzucić bez śladu, jak klik gracza (np. grupa wręcz w walce).

**Ścisłość.** Błąd z nazwą pliku i ścieżką JSON (`groups[2].type`) albo wierszem i kolumną siatki przy: nieznanym
kluczu, nieznanej nazwie, znaku spoza legendy, wierszach różnej długości, malejącym `tick`, duplikacie `id`. Każde
ostrzeżenie i odrzucenie z importu (`MissionTerrainStats::warnings`, `housesRejected`, `unitsRejected`) to błąd
scenariusza. Pola przewidziane, ale bez stanu lub obsługi (`stock` domu, stan budowy, `controller` ręki) → błąd
„nieobsługiwane”, nigdy cichy brak. `stock` dochodzi z G1, `controller` z AI.

**Opis dla agentów.** `tests/data/scenarios/README.md`: jedyne miejsce specyfikacji formatu, z kompletnym działającym
przykładem (`march_obstacle`) i tabelą pole → jednostka → odpowiednik w `.dat` (`SET_HOUSE`, `SET_GROUP`,
`SEND_GROUP`).

### E3. Wykonawca scenariusza — Internal

`kr/game/scenario.hpp`:

- `loadScenario(ścieżka, dane)` → świat, harmonogram rozkazów, mapa `id` → `EntityId`.
- `issueDueOrders(World&, harmonogram, kursor)`: kolejkuje wszystkie rozkazy z `tick == tickCount()`, w kolejności
  pliku. Rozkaz z `tick: t` działa więc na końcu ticka t+1 (`World` stosuje kolejkę na końcu ticka); `t = 0` znaczy
  przed pierwszym tickiem. W odróżnieniu od `SEND_GROUP` (przed tickiem 1, źródło `Mission`) marsz z `tick: 0` rusza
  w ticku 2. Ta jedna funkcja służy testom i grze.
- `ScenarioRun::advance(n)`: `n` razy `issueDueOrders`, potem `World::tick()`.

Harmonogram jest danymi scenariusza, nie stanem świata: po `loadWorld` do świata z tego samego `loadScenario`
wykonawca wznawia od pierwszego rozkazu z `tick >= tickCount()`. Mapa `id` → `EntityId` zostaje ważna, bo zapis
zachowuje sloty i generacje puli. Format zapisu się nie zmienia.

W teście bez okna ticki idą jeden za drugim, bez zegara: to jest przyspieszenie testów, ograniczone tylko CPU. Test
dłuższy niż ~1 s dostaje `[slow]`.

Wsparcie testów `tests/game/scenario_support.hpp`: wczytanie (`SKIP` bez `KR_KAM_REMAKE_DIR`), bieg do ticka, hash
stanu; zapis i wczytanie w połowie daje na końcu ten sam hash co bieg ciągły (punkt zapisu przed co najmniej jednym
rozkazem, żeby sprawdzić mapę `id`); powtórka daje ten sam ciąg hashów.

### E4. `--scenario` w grze — Internal

- `kr_game --scenario <plik>`: świat z E3 zamiast mapy. Wyklucza się z `--map`, `--map-size`, `--map-seed`,
  `--terrain-editor`.
- Seed i ręka lokalna ze scenariusza (`seed`, `localHand`, domyślnie 0); `--seed` i `--hand` je nadpisują.
- `GameSession::simulateTick` woła `issueDueOrders` przed każdym `World::tick()`. Obecny hook
  `TickCommandSource` (jedna komenda bez ręki na tick) zostaje zastąpiony.
- Gracz może wydawać własne rozkazy obok skryptu. `description` w tytule okna.
- Zapis gry z UI (faza 5) przy `--scenario` musi nieść ścieżkę i hash scenariusza poza `World`: odłożone.

### E5. Prędkość gry — Observable

| Zachowanie (Remake r16397) | U nas |
|---|---|
| F5 = x1, F6 = x3, F7 = x6, F8 = x10 | tak; klawisze i mnożniki stałe (zmiana z menu opcji w fazie 5) |
| Wciśnięcie klawisza bieżącej prędkości wraca do x1 | tak; czysta funkcja `nextSpeed(current, key)` z testem: F7 przy x6 → x1, F5 przy x1 → x1, F6 przy x10 → x3 |
| Tick 100 ms przy x1 | bez zmian (`FixedStepLoop`) |
| Więcej ticków na czas rzeczywisty; kamera, przewijanie i zoom z czasu klatki | mnożnik skaluje tylko czas podany do `GameSession::advance`; `m_input.update` dostaje czas niezeskalowany |
| CPU nie nadąża → gra zwalnia, ticki nie są pomijane | limit 0,5 s czasu gry na klatkę (5 ticków × mnożnik); nadwyżka ponad limit odrzucana jak dziś przy x1 |
| Po długim przycięciu nadrabia do 101 ticków na wywołanie | nie nadrabia: propozycja [#32](deviations.md) |
| Start gry i misji: x1 | tak, także `--scenario` |
| Prędkość w zapisie gry | odłożone do zapisu z UI (faza 5) |
| Pauza (P) zachowuje prędkość | pauzy u nas nie ma; poza zakresem |

Symulacja nie zna prędkości: mnożnik (liczba całkowita) zmienia tylko liczbę ticków na klatkę, więc determinizm i hash
stanu się nie zmieniają. Ułamkowe mnożniki z fazy 5 jako ułamek całkowity, bez `float`.

### E6. Wskaźnik prędkości — Observable

Zegar GUI.rxx 556–571 (16 klatek, jedna na 100 ms czasu rzeczywistego, z czasu niezeskalowanego) w (232, 8),
etykieta `x3` (`fntMetal`, format `##0.##`) w (265, 48), czas gry `HH:mm:ss` (`fntOutline`, tick/10 s od startu
misji, godziny co najmniej dwie cyfry, odświeżany co 100 ms czasu rzeczywistego) w (265, 80). Wszystkie trzy widoczne,
gdy prędkość ≠ x1; przy x1 ukryte. Opcje `ShowGameSpeed` i `ShowGameTime` (w Remake'u domyślnie wyłączone, sam czas
przy x1 na `Top = 8`) dochodzą z menu opcji; [game-speed.md](../research/kam-remake/game-speed.md) §4. Etykiety
w `ui::UiTree` przez `PanelUi`.

### E7. Oczekiwania w pliku scenariusza — Internal

Decyzja: [ADR-0017](../decisions/0017-scenario-expectations.md). Scenariusz niesie własne warunki zaliczenia; jeden
ogólny test w `ctest` wczytuje każdy plik z `tests/data/scenarios/`, więc nowy test to nowy plik JSON. Test w C++
zostaje dla warunków, których słownik nie opisze.

Sekcja `expect`: lista wpisów `{ <czas>, <podmiot>, <warunki> }`. Nazwy pól ustala implementer według odczytu `World`;
poniżej zakres, który słownik musi pokryć.

| Część | Wartości | Znaczenie |
|---|---|---|
| czas | `at: t` | warunek prawdziwy w ticku `t` |
| | `by: t` | warunek prawdziwy w którymś ticku `≤ t` (termin) |
| | `during: [t0, t1]` | warunek prawdziwy w każdym ticku przedziału |
| podmiot | `group`, `unit`, `house` (id z pliku) | — |
| oddział | liczba żywych (dokładnie albo `min`/`max`), rozkaz zakończony, wszyscy na slotach szyku i bezczynni, wszyscy w prostokącie, odległość każdego członka od domu albo kafla w `[min, max]` | — |
| jednostka | żywa / martwa, kafel, w prostokącie | — |
| dom | zniszczony, uszkodzenia `≥ n` | — |

Błąd wskazuje plik, indeks wpisu, tick i wartość rzeczywistą. Słownik rośnie z potrzebami scenariuszy (gospodarka:
zawartość domu, towary w magazynie) — każdy nowy warunek z wpisem w README formatu.

Pola sterujące plikiem: `slow: true` (scenariusz dłuższy niż ~1 s idzie do przypadku z tagiem `[slow]`),
`knownBug: "<opis>"` (odtworzenie zgłoszonego błędu: wynik widoczny w wyjściu testu, szybki zestaw nie robi się
czerwony; gdy scenariusz zacznie przechodzić, test każe usunąć `knownBug`).

W grze `--scenario` po ticku ostatniego oczekiwania wynik (zaliczony / które wpisy nie) trafia do logu i tytułu okna.

### E8. Wspólne kontrole każdego scenariusza — Internal

Ogólny test robi je dla każdego pliku, bez wpisów w `expect`:

| Kontrola | Warunek |
|---|---|
| powtórka | dwa biegi dają ten sam ciąg hashów (co 10 ticków) |
| zapis i wczytanie | zapis w połowie biegu (przed ostatnim rozkazem, jeśli jest) i wczytanie kończą się hashem biegu ciągłego |
| teren | żadna jednostka nie stoi na kaflu nieprzechodnim |
| postój | jednostka z rozkazem marszu nie stoi bez kroku dłużej niż próg (`checks.stallTicks`, domyślnie ustala implementer; scenariusz może kontrolę wyłączyć, gdy postój jest zamierzony) |

Progi bez liczby z researchu ustala orkiestrator lub implementer i zapisuje w scenariuszu (decyzja właściciela,
2026-11-01).

### E9. Seria seedów — odłożone

Ten sam scenariusz na wielu seedach (np. 100) i statystyka wyników (np. odsetek zwycięstw oddziału) zamiast hasha.
Hash jednego biegu nadal sprawdza E8. Do zrobienia po liście wojska.

## Lista scenariuszy

Kolejność według decyzji właściciela (2026-11-01). „Błąd” = odtworzenie otwartego problemu z `knownBug`, dopóki nie
zostanie naprawiony. Oczekiwania liczbowe z odsyłaczem do researchu.

| # | Scenariusz | Oczekiwanie | Źródło |
|---|---|---|---|
| 1 | `march_obstacle` | szyk za przejściem (jest; po E7 oczekiwania w JSON) | — |
| 2 | marsz kolumną przez przejście | nikt nie stoi za kolegami ponad próg postoju | błąd, roadmapa Odłożone → Wojsko |
| 3 | obejście góry | każdy żołnierz rusza w ciągu progu od rozkazu; oddział nie dzieli się na dwie strony | błąd, [raport 54](../archive/sessions/2026-10/2026-10-30-astar-shape-ranged-facing.md) |
| 4 | łucznicy na stojący cel; cel ginie z pociskami w locie | strzały, koniec rozkazu (`followTarget`) | błąd (niesprawdzone), raport 54 |
| 5 | łucznicy przy odwrocie | strzelanie w czasie wycofania według researchu | błąd, raport sesji 53 |
| 6 | strzelcy tuż przy wrogim domu, rozkaz ataku na dom | odchodzą na najbliższy kafel w odległości 4–10,99 i strzelają | [#19](deviations.md), [combat-archer-house-route.md](../research/kam-remake/combat-archer-house-route.md) §3 |
| 7 | jak 6, ale bez trasy na odległość (zamknięci górami) | stoją 20 ticków i kończą zadanie, jak w oryginale | #19, [combat-house-attack.md](../research/kam-remake/combat-house-attack.md) |
| 8 | wróg bliżej niż 4 kafle od łucznika | łucznik do niego nie strzela | [combat-fight.md](../research/kam-remake/combat-fight.md) |
| 9 | cel na granicy zasięgu (10,99 i tuż poza) | strzela / podchodzi | combat-archer-house-route.md |
| 10 | wręcz 9 na 9, różne typy | walka się kończy, zwycięzca, czas z researchu | combat-fight.md |
| 11 | atak na oddział: cel odchodzi; rozkaz w trakcie walki | luki C20, C21 | [raport 45](../archive/sessions/2026-10/2026-10-27-combat-review.md) |
| 12 | wojownik walczący z cywilem, nadchodzi wrogi wojownik | przełącza się na wojownika | [#20](deviations.md) |
| 13 | dom niszczony w trakcie ataku | rozkaz się kończy, oddział stoi | combat-house-attack.md |
| 14 | zapis w trakcie walki, z pociskami w locie | hash po wczytaniu jak bieg ciągły (E8 w scenariuszu walki) | determinizm |
| 15 | zmiana szyku (obrót, rzędy), zatrzymanie w marszu, oddział jednoosobowy | sloty i kierunek | ADR-0009 |
| 16 | sojusz `allyOf`: sojusznik nie jest atakowany; rozkaz ataku na własny dom odrzucony | brak walki | ADR-0011 |
| 17 | marsz na kafel nieprzechodni | zachowanie według researchu ruchu | [group-orders.md](../research/kam-remake/group-orders.md) |
| 18 | dwa oddziały mijają się w przejściu | obaj dochodzą, nikt nie utyka | — |
| 19 | atak na dom wręcz | dom zniszczony, czas | combat-house-attack.md |
| 20 | duża bitwa 4×20 na 4×20 (`slow`) | koniec walki, E8 | — |
| — | szturm | czeka na decyzję o odstępstwach szturmu | [storm-collision](../archive/recon/combat-recon/storm-collision.md) |

Gospodarka: scenariusze z G1 (drwal → tartak → magazyn z tragarzami), potem G2 (budowa, drogi); format dostaje
`stock` i `construction` razem z `sim`.

## Wycinki

| # | Cel | Pliki | Szacunek | Po |
|---|---|---|---|---|
| 1 | E1 | `world_assembly.*`, `application.cpp` | scalone | — |
| 2a | parser `scenario_file` ze ścisłością i błędami ze ścieżką; testy parsera | `src/data/…/scenario_file.*`, `tests/data/scenario_file_test.cpp` | ~250 | ADR |
| 2b | dane importu bez okna (E1), paleta, przekład (`MapFile` + `MissionScript`), `issueDueOrders`, `ScenarioRun`, README formatu | `world_assembly.*`, `src/game/…/scenario.*`, `assets_src/scenarios/palette.json`, `tests/data/scenarios/README.md` | ~200 | 2a |
| 3 | `march_obstacle` (trawa, blok gór z jednym przejściem, 9 mieczników ręki 0 na zachodzie, marsz na wschód, drugi rozkaz po punkcie zapisu), `scenario_support.hpp`, test: wszyscy na slotach, nikt nie utknął, hash po zapisie i powtórce | `tests/data/scenarios/march_obstacle.json`, `tests/game/scenario_support.hpp`, `tests/game/scenario_march_test.cpp` | ~150 testów | 2b |
| 4a | E5: F5–F8, `nextSpeed`, skalowanie czasu i limitu | `application.*`, `fixed_step_loop.*`, test `nextSpeed` | ~100 | ADR, decyzja #32 |
| 4b | E4: `--scenario`, hook ticka z `issueDueOrders` | `application.*`, `game_session.*`, `tests/game/command_line_test.cpp` | ~120 | 2b |
| 5 | E6: wskaźnik prędkości | `panel_ui.*` lub `game_ui.*` | ~100 | 4a |
| 6 | lista następnych scenariuszy z Odłożone → Wojsko, z właścicielem projektu | ta notatka, „Lista scenariuszy” | zrobione | 3 |
| 7a | E7 w parserze: `expect`, `checks`, `slow`, `knownBug`; testy parsera | `src/data/…/scenario_file.*`, `tests/data/scenario_file_test.cpp` | ~150 | ADR-0017 |
| 7b | E7 i E8: ocena oczekiwań, ogólny test po wszystkich plikach, wspólne kontrole, oczekiwania `march_obstacle` w JSON (bez dublowania w C++), README formatu | `src/game/…/scenario.*` (lub nowy `scenario_expect.*`), `tests/game/scenario_*`, `tests/data/scenarios/README.md` | ~250 | 7a |
| 7c | wynik oczekiwań w grze `--scenario` (log, tytuł okna) | `game_session.*` / `application.*` | ~60 | 7b |
| 8+ | scenariusze z listy, po kilka na wycinek, w kolejności listy; scenariusz, który ujawni błąd, dostaje `knownBug` i wpis w roadmapie | `tests/data/scenarios/*.json` | — | 7b |
