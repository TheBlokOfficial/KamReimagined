# Design review: testy scenariuszowe i prędkość gry

Przedmiot: [docs/design/scenario-tests.md](../../design/scenario-tests.md) przed ADR-em. Wejście: notatka,
[game-speed.md](../../research/kam-remake/game-speed.md), mapy kodu `docs/code-maps/scenario-setup.md`
i `game-loop-speed.md` (tymczasowe), kod `main` @ 9ec5af7 w zakresach z briefu. Wymagania właściciela (jeden opis
scenariusza dla `ctest` i gry, `--scenario`, własny format tekstowy, F5–F8 x1/x3/x6/x10, testy w tempie CPU) przyjęte
jako dane.

## Werdykty

| Element | Klasa | Werdykt | Uwagi |
|---|---|---|---|
| E1 Składanie świata bez okna | Internal | **keep** z uzupełnieniem | „Dane symulacji” muszą objąć dane importu mapy (§2, F3) |
| E2 Format scenariusza (JSON, siatka + legenda) | Internal | **keep** format, **replace** przekład | przekład przez `MissionScript` w pamięci, nie bezpośrednio do pól `OriginalMap` (F1); doprecyzować układ współrzędnych (F4) |
| E3 Wykonawca, harmonogram | Internal | **keep** z doprecyzowaniem | semantyka `tick` (F5), wspólna funkcja wstawiania z E4 (F6) |
| E4 `--scenario` w grze | Internal | **keep** z doprecyzowaniem | hook ticka w `GameSession` przyjmuje jedną komendę bez ręki (F6); seed scenariusza (F9) |
| E5 Prędkość gry | Observable | **keep** z uzupełnieniem | brak reguły przełącznika z researchu (F7); limit 5 × mnożnik zostaje (pyt. 3) |
| E6 Wskaźnik prędkości | Observable | **keep** z poprawką | tempo zegara jest w researchu (F8); widoczność czasu gry: **open** |
| Wycinki | — | **replace** podział | wycinki 2 i 4 za duże lub niespójne (§5) |

## 1. Odpowiedzi na pytania notatki

**P1. Bramka rozkazów a ręce AI.** `enqueue(hand, …)` wystarcza; osobne źródło „skrypt” jest zbędne.
- Źródło wynika z kontrolera ręki (`orderSourceOf`, `group_order_gate.hpp:13-15`): `Human` → `Player`, `Ai` → `Ai`.
  Bramka (`group_order_gate.cpp:5-17`) traktuje `Ai` i `Script` identycznie, a `Player` różni się tylko
  `blockPlayerOrders`, którego dziś nic nie ustawia. Nawet po dodaniu AI rozkaz scenariusza dla ręki `Ai` przejdzie tę
  samą bramkę co rozkaz skryptu.
- Rozkaz scenariusza to „klik gracza w ticku N”, więc `Player` przez rękę `Human` jest właściwy: test sprawdza tę samą
  ścieżkę co gra (bramka, walidacja `orderGroupWalk`). `OrderSource::Mission` (omija bramkę) nie wolno używać.
- Do README: rozkaz dla grupy wręcz w walce jest odrzucany bez śladu, jak klik gracza. Formatu kontrolera ręki nie
  dodawać do czasu AI; pole `controller` = błąd „nieobsługiwane” (zgodnie ze ścisłością E2).

**P2. `MapFile` w pamięci + `loadOriginalMap`.** Tak dla terenu, ale z dwiema poprawkami; dla bytów — nie (F1).
- Za: jedno źródło rodzajów terenu, obiektów, nakładek i `SavedTerrainLook` dla renderera w E4; bezpośrednie
  wypełnianie `Terrain` wymagałoby osobnego generowania wyglądu.
- F2: przeciążenie bez misji (`original_map.cpp:121-136`) **nie ustawia `tileBase`**, a przechodniość gry dla map
  z misją pochodzi z `setTileBases` (`original_map.cpp:97-112,163`, ADR-0004 pkt 3). Scenariusz z przeciążenia
  bez misji miałby inną przechodniość niż ta sama mapa w grze.
- F2: `loadOriginalMap` odrzuca mapę bez `vertexKinds` (ADDN) (`original_map.cpp:46-48`). Paleta notatki daje tylko id
  kafla; loader musi wyznaczyć rodzaj każdego wierzchołka. Brak reguły w notatce.
- Wniosek (F1): przekład buduje `MapFile` **i** `data::MissionScript` w pamięci (`SET_CURR_PLAYER`, `SET_HOUSE`,
  `SET_UNIT`, `SET_GROUP`, `SET_ALLIANCE`) i woła przeciążenie z misją (`original_map.hpp:164`). Wtedy domy dostają
  drogę przy wejściu, spłaszczenie i usunięcie obiektów (`insertBuiltHouse` tego nie robi, scenario-setup.md §2),
  oddziały ten sam układ formacji co `SET_GROUP` (`mission_terrain.cpp:216-217`), jednostki to samo ustępowanie,
  `tileBase` i kolory graczy z `player_colors.json`. To jest naprawdę „bez nowej ścieżki”; wypełnianie
  `MissionGroup::members` ręcznie powielałoby układ formacji z `mission_terrain`. Ścisłość: każde
  `MissionTerrainStats::warnings`, `housesRejected`, `unitsRejected` → błąd scenariusza. Zgodne też z overview.md
  „Format map i misji”: scenariusz pozostaje frontem importera `.map` + `.dat` i przejdzie z nim do własnego formatu.

**P3. Limit 5 × mnożnik czy nadrabianie.** Limit 5 × mnożnik (keep).
- Bez stanu długu; przy x1 identyczny z dzisiejszym `FixedStepLoop` (`fixed_step_loop.cpp:27-32`). Przy x10 i 60 FPS
  potrzeba ~1,7 ticka na klatkę, limit 50 zadziała dopiero przy klatce > 0,5 s.
- Nadrabianie Remake'a (dług od chwili zmiany prędkości, do 101 ticków na wywołanie) daje po długim przycięciu serię
  przyspieszenia ponad nominał; to jest widoczne (Observable), choć marginalne. Rekomendacja: zostać przy odrzucaniu
  i wpisać jedną linię propozycji do `deviations.md` („po przycięciu gra nie nadrabia zaległych ticków”), żeby
  odstępstwo było jawne. Zapisać limit jako „0,5 s czasu gry na klatkę”, nie magiczne 5.

## 2. Ustalenia wymagające zmiany notatki

| # | Waga | Element | Problem | Zmiana |
|---|---|---|---|---|
| F1 | major | E2 przekład (`scenario-tests.md:53-57`) | Domy, jednostki, oddziały wpisywane wprost do `OriginalMap` omijają reguły misji: brak drogi przy wejściu, spłaszczenia, czyszczenia obiektów; układ członków oddziału trzeba by liczyć drugi raz | Przekład emituje `MissionScript` w pamięci i woła `loadOriginalMap(map, transitions, mission, rules)`; ostrzeżenia i odrzucenia ze statystyk → błąd |
| F2 | major | E2 teren | Przeciążenie bez misji nie ustawia `tileBase`; brak `vertexKinds` = błąd | Wynika z F1 (przeciążenie z misją). Dopisać regułę rodzaju wierzchołka: paleta podaje `kind` przy nazwie kafla (albo rogi z `tiles.json`); wierzchołek (x, y) bierze rodzaj kafla, którego jest lewym górnym rogiem, ostatni wiersz i kolumna od sąsiada |
| F3 | major | E1 (`:19-21`, w toku) | Przeciążenie z misją potrzebuje `MissionTerrainRules`: `tiles.json` (KaM), `map_objects.json`, `terrain_kinds.json`, `houses.json`, `player_colors.json`, `unit.dat`; scenario-setup.md §1 opisuje `tiles.json` jako „tylko render/import mapy” | Wartość E1 obejmuje dane importu mapy i reguły misji, nie tylko `World`; przekazać to do trwającego wycinka 1 |
| F4 | major | E2 współrzędne | Nieustalone: wiersze = kafle czy rekordy wierzchołków `MapFile` (`map_file.hpp:17-20`); `at` domu = który kafel planu (wejście jak `SET_HOUSE` czy `sim::House::x,y`); `at` oddziału = flaga; jednostka `height` (Remake 0..150 skalowane ×1,7, `original_map.hpp:121-123`); 0- czy 1-bazowe; nazwy kierunków | Ustalić w notatce i README: wiersze = kafle (loader dokłada wiersz i kolumnę wierzchołków), współrzędne 0-bazowe kafli, `at` domu = argument `SET_HOUSE`, wysokość w jednostkach Remake'a, kierunki `N NE E SE S SW W NW` |
| F5 | major | E3 (`:58-61,69-72`) | „Przed tickiem o numerze `tick`” jest dwuznaczne: `World::tick` najpierw robi `++m_tick`, komendy stosuje na końcu (faza 8, `world.cpp:433,444-455`). Od tego zależy warunek wznowienia po `loadWorld` (`>` czy `>=` `tickCount()`) | Definicja: rozkaz z `tick: t` jest kolejkowany, gdy `tickCount() == t`, działa na końcu ticka t+1; `t = 0` przed pierwszym tickiem. Wznowienie: pierwszy rozkaz z `tick >= tickCount()`. Rozkazy w kolejności niemalejącego `tick`, remis = kolejność w pliku (malejący `tick` = błąd). README: w odróżnieniu od `SEND_GROUP` (przed tickiem 1, źródło `Mission`) marsz z `tick: 0` rusza w ticku 2 |
| F6 | major | E3/E4 (`:83`) | `GameSession::TickCommandSource` = `std::optional<sim::Command>()` bez ręki, jedna komenda na tick (`game_session.hpp:30`, `game_session.cpp:31-35`); rozkazy scenariusza potrzebują ręki i wielu na tick. Osobna implementacja wstawiania w grze i w `ScenarioRun` rozjedzie test i podgląd | Jedna funkcja `issueDueOrders(World&, harmonogram, kursor)` w `kr/game/scenario.hpp`, wołana przed każdym `World::tick()` przez `ScenarioRun::advance` i `GameSession::simulateTick`; zmiana hooka w `game_session.*` wpisana do wycinka 4b |
| F7 | minor | E5 tabela | Brak reguły z researchu (game-speed.md:16, Obs): ponowne wciśnięcie klawisza bieżącej prędkości wraca do x1 | Dopisać wiersz; logika jako czysta funkcja (`nextSpeed(current, key)`) z małym testem: F7 przy x6 → x1, F5 przy x1 → x1, F6 przy x10 → x3 |
| F8 | minor | E6 (`:109`) | „Tempo animacji zegara: TODO (research nie podaje)” jest błędne: game-speed.md:60 — klatka co 100 ms czasu rzeczywistego, niezależnie od prędkości | Wpisać: 16 klatek (556–571), jedna na 100 ms czasu rzeczywistego, z czasu niezeskalowanego |
| F9 | minor | E4 | Nieustalone: `--seed` przy `--scenario` (scenariusz ma `seed`), `--hand` vs „ręka 0”, wykluczenie z `--map-size`, `--map-seed`, `--terrain-editor` | Seed i ręka lokalna ze scenariusza; `--seed`/`--hand` nadpisują; pozostałe wykluczone jak `--map` |
| F10 | minor | E2 paleta (`:51`) | `tests/data/scenarios/palette.json` nie trafia obok exe, a `--scenario` potrzebuje palety w grze | Paleta do `assets_src/` (np. `assets_src/scenarios/palette.json`, ładowana z `dataDir`); same scenariusze mogą zostać w `tests/data/scenarios/` |
| F11 | minor | E2 przykład (`:40,59`) | `enemyOf` nic nie zmienia: wszystkie pary rąk startują `Enemy` (`world.hpp:82-85`); jednostki bez `id`, a `attackUnit` przyjmuje id jednostki; nie wiadomo, w kogo celuje `attackUnit` z id grupy | `allyOf` (jednostronne, jak `SET_ALLIANCE`), domyślnie wrogowie; opcjonalne `id` dla jednostek; jedna przestrzeń id dla domów, jednostek i grup (duplikat = błąd); id grupy jako cel = jej aktualny lider w chwili kolejkowania |
| F12 | minor | E2 ścisłość | JSON nie ma komentarzy, a nieznany klucz = błąd, więc agent nie opisze celu scenariusza; „miejsce” błędu w JSON-ie to ścieżka, nie linia | Pole `description` (tekst, też do tytułu okna w E4); błąd podaje ścieżkę JSON (`groups[2].type`) albo wiersz/kolumnę siatki |
| F13 | minor | E3 test zapisu | Test „zapis w połowie = bieg ciągły” wykryje zepsute mapowanie id scenariusza → `EntityId` po `loadWorld` tylko wtedy, gdy po punkcie zapisu jest rozkaz | Punkt zapisu w `march_obstacle` przed co najmniej jednym rozkazem (np. drugi `walk` po zapisie) |
| — | open | E6 | Kiedy widoczny jest sam czas gry `mm:ss` przy x1 i `ShowGameSpeed = false` (research mówi tylko o przesunięciu na `Top = 8`) | Pytanie do researchera przy wycinku 5; do tego czasu wszystkie trzy elementy razem przy prędkości ≠ x1, jak w notatce |

## 3. Determinizm, zapis, granice modułów

- Determinizm: harmonogram to dane, kolejność kolejkowania = kolejność pliku (F5), mapy id budowane w kolejności
  wstawiania, seed ze scenariusza. Mnożnik zmienia tylko liczbę ticków na klatkę, stan i hash bez zmian. Mnożnik jako
  liczba całkowita; konfigurowalne ułamkowe mnożniki z fazy 5 jako ułamek całkowity (licznik/mianownik), bez `float`.
- Zapis: kolejka `World` nie jest zapisywana (`loadWorld` ją odrzuca), a wykonawca kolejkuje tuż przed `tick()`, więc
  zapis między wywołaniami `advance` niczego nie gubi. Mapa id scenariusza → `EntityId` żyje w wykonawcy i po
  `loadWorld` do świata z tego samego `loadScenario` pozostaje ważna, o ile zapis zachowuje sloty i generacje puli
  (zapis obejmuje pule z wolnymi slotami, `world_save.hpp:29-32`; potwierdza to test z F13). Zapis gry z UI (faza 5)
  przy `--scenario` musi dodatkowo nieść ścieżkę i hash scenariusza poza `World`; dopisać jako odłożone.
- Granice: `scenario_file` w `data` (zależy tylko od `core`, nazwy i liczby, bez typów `sim`), przekład i wykonawca
  w `game` (DEPS `core platform data sim render ui`) — zgodne z overview.md. Do `sim` nic nie przecieka: rozkazy idą
  przez `World::enqueue`, byty przez `populateWorld`. JSON parsuje istniejący yyjson; nowej zależności brak.

## 4. Łatwość pisania scenariuszy przez agentów

- Mocne strony: siatka znaków czytelna w diffie, nazwy z palety i klucze `units.json`/`houses.json`, ścisłość bez
  cichych braków, jedno README.
- Ryzyka: off-by-one współrzędnych i dwuznaczne `at` domu (F4), semantyka `tick` (F5), ciche odrzucenie rozkazu przez
  bramkę (P1), brak komentarzy (F12). README powinno mieć jeden kompletny, działający przykład (`march_obstacle`)
  i tabelę: pole → jednostka → odpowiednik w `.dat` (`SET_HOUSE`, `SET_GROUP`, `SEND_GROUP`).

## 5. Wycinki

| Wycinek | Ocena | Propozycja |
|---|---|---|
| 1 (E1, ~250) | realny | uzupełnić zakres o dane z F3, dopóki trwa |
| 2 (E2 + E3, ~300) | za duży: ścisły parser JSON z błędami ze ścieżką (8 sekcji, legenda, 6 rodzajów rozkazów) to sam ~250–300 linii; przekład (siatka → `MapFile` + `vertexKinds`, `MissionScript`, mapy id, ścisłość statystyk) i wykonawca ~200 | **2a** `data::scenario_file` + `scenario_file_test.cpp` (~250); **2b** paleta, przekład, `issueDueOrders`, `ScenarioRun`, README (~200) |
| 3 (~150 testów) | realny; zależy od 2b | z F13 |
| 4 (E4 + E5, ~150) | łączy dwie niezależne rzeczy; prędkość nie zależy od E1 ani E2 | **4a** F5–F8, `nextSpeed`, skalowanie czasu i limitu (`application.*`, `fixed_step_loop.*`, test `nextSpeed`), od razu po ADR-ze; **4b** `--scenario` + hook ticka z F6 (`application.*`, `game_session.*`, `command_line_test.cpp`) po 2b |
| 5 (E6, ~100) | realny; po 4a | z F8 |
| 6 | ok | — |

Zależności po zmianie: 2a po ADR; 2b po 1 i 2a; 3 po 2b; 4a po ADR; 4b po 2b; 5 po 4a.
