# Roadmapa

Plan pracy na poziomie sesji. Architekt aktualizuje go na koniec każdej sesji. Następna sesja zaczyna się od sekcji „Następna sesja”.

## Następna sesja (28): plan sektora walki

Decyzja użytkownika (sesja 27): kolejny sektor to walka. Sesja 28 jest pierwszą z dwóch sesji wycinka z nowym ADR-em
(kontrakt, Pipeline): research Remake'a → notatka projektowa `docs/design/combat.md` → design review → ADR walki
`Accepted` → lista wycinków implementacji (cel, pliki, szacunek linii) w tej sekcji. Start: [raport sesji
27](sessions/2026-10-23-ui-closures.md).

Zakres do zbadania (Observable, liczby i czasy z r16397):
- rozkaz ataku: prawy przycisk na wrogu (dziś `GroupMarch::start` odmawia, „atak to ADR walki”), atak domu;
- wejście oddziału w walkę: wykrywanie wrogów w pobliżu, samoczynne starcie, wyjście z walki (miękka reguła,
  „Kierunki produktu”);
- walka wręcz: trafienie, obrażenia, obrona, premie typów jednostek, kolejność i czasy animacji;
- strzelcy: zasięg, pociski, celność, czas lotu;
- punkty życia i kondycja, śmierć (animacja, usunięcie z grupy), śledzenie celu i `AbandonWalk` (z ADR-0009);
- panel oddziału: pasek HP, teksty aktywności poza 196/197, podpowiedź flagi „Owner”.

Research: jeden moduł na brief (kontrakt, Rozmiar briefów). Kandydaci w kopii referencyjnej:
`src/units/actions/KM_UnitActionFight.pas`, `src/units/KM_UnitWarrior.pas`, `src/units/KM_UnitGroup.pas` (część
o ataku), `src/KM_Projectiles.pas`, `src/units/tasks/KM_UnitTaskAttackHouse.pas`, statystyki w
`src/res/KM_ResUnits.pas`; istniejące: [rozkazy grupy](research/kam-remake/group-orders.md),
[chód](research/kam-remake/unit-walk.md).

## Stan gry

Faza 0 („pierwszy obraz z gry”: teren z oryginalnej mapy wyrenderowany z naszych paczek zasobów) spełniona w sesji 6. Szczegółowa historia po sesjach: sekcja „Historia” niżej.

| Obszar | Co działa | Dokumenty |
|---|---|---|
| Fundamenty | `core`: Fixed, Philox4x32-10 + `RandomStream`, StateHasher, archiwa `Save`/`Load`/`Hash`; `data`: czytniki `.rxx` i JSON; `sim`: szkielet encji (`EntityId<T>`, `Pool<T>`, `visit`) | [ADR-0001](decisions/0001-tech-stack.md), [ADR-0002](decisions/0002-simulation-core.md), [ADR-0003](decisions/0003-asset-pipeline.md), [ADR-0005](decisions/0005-json.md); [przegląd rdzenia](design/reviews/simulation-core.md) |
| Teren | model terenu i generator w `sim`; render warstw, animacji i światła wody, wygląd kafla z rogów; czytnik `.map` (148 map kampanii); kamera jak w Remake'u (`zbFull`); woda nearest bez uśredniania | [ADR-0004](decisions/0004-terrain.md), [ADR-0006](decisions/0006-terrain-appearance.md); [przegląd terenu](design/reviews/terrain.md); research: [zasoby terenu](research/kam-remake/terrain-resources.md), [kamera](research/kam-remake/camera.md), [.map](research/kam-remake/map-file.md) |
| Obiekty mapy i skrypt misji | obiekty mapy (`mapelem.dat`, animacja, cienie, zboże i winorośl), czytnik `.dat` misji, nakładki, drogi, pola, KillByRoad, spłaszczanie pod drogami | research: [obiekty mapy](research/kam-remake/map-objects-render.md), [nakładki](research/kam-remake/tile-overlays.md), [sprite'y obiektów](research/kam-remake/sprites-mapelem.md) |
| Domy | domy z misji (`insertBuiltHouse`, blokady kafli, kolory graczy); 12749 domów wstawionych na 148 misjach kampanii, 2 odrzucone | [ADR-0007](decisions/0007-houses.md); [przegląd](design/reviews/houses.md); research: [umieszczenie](research/kam-remake/house-placement.md), [render](research/kam-remake/house-render.md) |
| Jednostki | jednostki i oddziały z misji (reguły rozstawienia, przechodniość, `WalkConnect`, siatka zajętości); 94074 jednostki na 148 misjach | [ADR-0008](decisions/0008-units.md); [przegląd](design/reviews/units.md); research: [rozstawienie](research/kam-remake/unit-placement.md), [render](research/kam-remake/unit-render.md) |
| Ruch | W1–W9 gotowe: chód po trasie, A*, zwierzęta, marsz oddziałów z `SEND_GROUP`, mijanie, spychanie, rozładowanie zatorów | [ADR-0009](decisions/0009-movement.md); [przegląd](design/reviews/movement.md); research: [chód](research/kam-remake/unit-walk.md), [ścieżki](research/kam-remake/pathfinding.md), [rozkazy grupy](research/kam-remake/group-orders.md), [zwierzęta](research/kam-remake/animal-movement.md) |
| UI w grze | U0–U7 gotowe (sesje 22–27): panel, zakładki, zaznaczanie, panel oddziału, marsz myszą | [ADR-0010](decisions/0010-in-game-ui.md); [notatka](design/ui.md); [przegląd](design/reviews/ui.md); research `gui-*` w [kam-remake](research/kam-remake/README.md) |

## Kierunki produktu (decyzje użytkownika)
- **AI przeciwnika:** przebudowa, [deviations.md #10](design/deviations.md). Własny ADR przed implementacją.
- **Edytor map:** proceduralne warstwy-generatory, ręczne narzędzia Remake'a jako wykończenie, [deviations.md #11](design/deviations.md). Wymaga własnego formatu mapy.
- **Mgła wojny:** dynamiczna, [deviations.md #12](design/deviations.md); szczegóły do ustalenia, bez implementacji. Do tego czasu każdy kod dotykający widoczności zostawia na nią miejsce: widoczność per gracz i kafel jako dwa stany (odkryty na zawsze, widoczny teraz), a `render` i UI pytają o nią przez widok tylko do odczytu, bez flagi „odkryty” wbitej w dane encji.
- **Miękkie reguły rozgrywki** (decyzje zachowania, które nie zmieniają grafiki ani tożsamości gry, np. kiedy oddział
  wchodzi w walkę i czy może z niej wyjść): implementacja jak w oryginale, ale każda taka reguła jest jedną wymienną
  funkcją lub parametrem danych, bez rozproszenia po kodzie ruchu i walki. Kandydat na odstępstwo do omówienia:
  wyjście oddziału z wymuszonej walki ([deviations.md](design/deviations.md), kandydaci).
- **Zasoby:** jedynym źródłem jest instalacja KaM Remake (zawiera grafikę oryginału i dodatki Remake'a); importer w projekcie buduje z niej paczki przy buildzie, wersja Remake'a zamrożona. Projekt prywatny, bez publikacji. Szczegóły: [ADR-0003](decisions/0003-asset-pipeline.md).

## Ustalenia architekta (D1, aktualne)
- Sprite'y jednostek bez referencji w tabelach używanych przez grę, w tym machiny oblężnicze (sloty 28–29 `unit.dat`, id 8001..9270), importer nazywa `units/unreferenced/<id>`; gra ich nie używa.
- Sprite'y obiektów mapy współdzielone między gatunkami: aliasy w JSON-ie definicji, bez duplikowania PNG.
- `researcher` nie czyta binariów (brak powłoki). Wartości tabel `.dat` weryfikuje kod: czytniki `.dat` ze zrzutem i asercjami pokrycia.
- glad2 jest wygenerowany raz i dołączony w `third_party/glad/` (generator wymaga Pythona przy configure). Polecenie generatora: `third_party/glad/README.md`.
- Kafel bazowy rodzaju, `TER_KIND_ORDER` i reguły przejść: `assets_src/terrain/terrain_kinds.json` i `terrain_transitions.json` (`computedLayers`).
- Wygląd kafla z rogów: [ADR-0006](decisions/0006-terrain-appearance.md) pkt 3.
- Gra czyta w runtime formaty Remake'a (`.map`, `.dat` misji, `.rxx`, `mapelem.dat`, `tiles.json`) jako skrót prototypu. Docelowo: własny wersjonowany format mapy i misji (ta sama serializacja co zapisy gry), a `.map` + `.dat` stają się wejściem importera; tłumaczenie z `game/original_map*` i `game/mission_terrain*` przechodzi do importera bez zmiany reguł. ADR formatu mapy razem z encjami w `sim`.
- Reguły gry z danych: `assets_src/objects/map_objects.json` (KillByRoad, etapy pól), `assets_src/terrain/overlays.json` (kafle dróg i kopania), flaga `factorable` w `terrain_kinds.json`.
- Sprite'y są wyrównane do siatki 1/40 kafla (pełny piksel przy zoomie 1); przy zoomie ≠ 1 stopa obiektu może odstawać od terenu o 1 px.
- Instancja sprite'a: numer sprite'a 24 bity (globalny w archiwach renderera) + indeks koloru gracza 8 bitów ([ADR-0007](decisions/0007-houses.md) pkt 4).
- Import misji trzyma własne blokady kafli; `World` dostaje domy wyłącznie przez `insertBuiltHouse` ([ADR-0007](decisions/0007-houses.md) pkt 2–3).
- Listę domów do rysowania buduje `game` z widoku `World`; tam wejdzie filtr mgły wojny ([deviations.md #12](design/deviations.md)).
- Progi wysokości przechodniości porównujemy w jednostkach Remake'a, po dokładnym odwróceniu przeliczenia wysokości ([ADR-0004](decisions/0004-terrain.md) pkt 10). Test kampanii pilnuje identycznych flag i `WalkConnect` w obu skalach.
- W regułach rozstawienia wymiary mapy są w naszej liczbie kafli: W = MapX − 1 wartości Remake'a. Dopuszczalne są wszystkie kafle 0..W−1.
- Jednostki rysujemy z `Units_a.rxx`; geometria jest identyczna z `Units.rxx`, co pilnuje test.

## Backlog

Otwarta i odłożona praca, pogrupowana według obszaru.

### Rozgrywka (`sim`)

- **Odłożone z jednostek** ([ADR-0008](decisions/0008-units.md), Konsekwencje): głód, przypisanie obywateli do domów,
  myśli, pasek HP (zaznaczenie i UI rozkazów: ADR-0010).
- **Odłożone z ruchu** (ADR-0009, Konsekwencje): drogi cywilów, szturm i atak, kolejka tras i wariant hierarchiczny.
  Śledzenie celu-jednostki i `AbandonWalk` przechodzą do ADR-u walki.
- **Odłożone z domów** ([ADR-0007](decisions/0007-houses.md), Konsekwencje):
  - `EnsureWalkable`: bez niego 267 kafli kampanii traci próg wysokości `hpWalking`; dotyczy także dróg;
  - śnieg na domach, rysowanie rynku;
  - stany domu z robotnikiem (Idle/Work, licznik animacji z opóźnieniem 1 ticku, dym), towary, budowa (maska postępu);
  - uszkodzenia (`SET_HOUSE_DAMAGE`) i ogień, „ostatni dom” skryptu;
  - właściciel kafli, dom jako źródło widzenia;
  - drobne: test zapisu domu przy krawędzi mapy.
- **Odłożone z sesji 8** do czasu, aż będą potrzebne:
  - bit nakładki w `TerrainDirtyMask`, gdy `sim` zacznie zmieniać nakładki;
  - padające drzewa razem ze ścinaniem.

### Wygląd

- **Płoty pól i winnic** (brak widoczny dla gracza; ustalone w sesji 17): pola i winnice z misji nie mają płotu, bo
  nie ma go ani w `sim`, ani w renderze, a `GUI.rxx` nie jest importowany.
  - Zachowanie Remake'a: płot nie jest zapisany w mapie ani w stanie gry, tylko wyliczany z pól przy każdej zmianie
    kafla. Rodzaj płotu: pszenica, winnica albo plac budowy. Bok kafla dostaje płot, gdy sąsiad nie jest polem tego
    samego rodzaju (`KM_Terrain.pas:5007-5048`). Sprite'y z `GUI.rxx`: pszenica 461/465, winnica 462/466, a przy
    budowie domu deski 463/467 i sznurek planu 105/117. Rysowanie po wysokości krawędzi kafla
    (`KM_RenderTerrain.pas:1341`), po nakładkach terenu. Research: [tile-overlays.md](research/kam-remake/tile-overlays.md)
    pkt 7 i ustalenie o płotkach, [terrain-render-layers.md](research/kam-remake/terrain-render-layers.md).
  - Wycinek: import tych sprite'ów z `GUI.rxx` (ADR-0003); czysta funkcja rodzaju i boków płotu z terenu (rozpoznawanie
    pól już jest: `isField` w `src/game/src/mission_terrain.cpp`, `cropField` w `passability.hpp` bez rozróżnienia
    pszenicy i winnicy); rysowanie w renderze. Szacunek 200–300 linii, bez ADR-u; wygląd ocenia użytkownik.
  - Budowa dróg, pól i winnic przez robotnika (plan na kafelku, robotnik buduje) jeszcze nie istnieje; dziś wszystkie
    pochodzą z importu misji. Gdy dojdzie, ta sama warstwa płotów rysuje plac budowy i plan.
  - **Odłożone (sesja 20)** do czasu, aż `sim` będzie znał rodzaj pola (budowa pól przez robotnika, wzrost upraw).
    Dziś pszenicę od winnicy odróżnia tylko `game` (`OriginalMap.look`, `TileLook.baseTile` z flagami
    `TileDefinition.corn/.wine` w `data`), a `sim::TerrainView` nie ma id kafla. Płot liczony teraz w `render` z listy
    startowej trzeba by przepisać, gdy pola zmienią się w grze. Przed rysowaniem brakuje researchu `RenderFence`
    (`KM_RenderTerrain.pas:864-887`, `:1341`): który sprite (461/465, 462/466) na który bok, kotwica i wysokość końców
    krawędzi. Projekt z mapy kodu: klasyfikator rodzaju i maski boków jako czysta funkcja, numery sprite'ów
    w `assets_src/terrain/fences.json`, warstwa rysowana między terenem a sprite'ami świata (`application.cpp:641-642`),
    wysokość z `spriteLiftAt`; ok. 300 linii produkcyjnych w dwóch wycinkach.
  - Wznowienie po budowie pól przez robotnika ([raport sesji 26](sessions/2026-10-23-ui-u6b.md), „Następne sesje” pkt 3).
- **Propozycja: wygładzanie animacji jak opcje Remake'a „HD movements” + „HD animations”**
  ([animation-interpolation.md](research/kam-remake/animation-interpolation.md)): import klatek pośrednich z
  `Units.rxa`, `Houses.rxa`, `Trees.rxa` i mapy `data/defines/interp.dat` (zmiana [ADR-0003](decisions/0003-asset-pipeline.md)
  pkt 6, który dziś pomija `.rxa`); render: klatka poprzedniego ticku i podklatka `floor(8·alpha)`, fallback na klatkę
  oryginału. Wycinek po W6; najpierw domknąć pytania otwarte raportu (granice id, układ `interp.dat`).
- **Skala UI w opcjach** (wybór skali 1–4; [deviations.md](design/deviations.md) #16): czeka na decyzję użytkownika
  o przyjęciu, potem wycinek (przywrócenie skali całkowitej w `game`, `ui`, `render`; historia: commit `4370590` ją
  usunął). Niski priorytet. Szczegóły i przyczyna różnicy (świadomość DPI): [raport sesji 26](sessions/2026-10-23-ui-u6b.md).
- **Tryby okna:** pełny ekran i okno bez ramki, z ograniczeniem kursora do okna w pełnym ekranie jak w KaM Remake.

### UI: drobne domknięcia

Z [raportu sesji 26](sessions/2026-10-23-ui-u6b.md), „Otwarte” (pozostałe pozycje z sesji 17, 18 i 21: w ich raportach):

- brak `sfxCantPlace` (brak dźwięku);
- deselect podpowiedzi zakładki bez testu;
- `\n` w tekstach `ui`;
- hotspot kursora 9;
- `--hand` bez skutku, dopóki misje nie ustawiają kontrolerów rąk;
- skróty z Ctrl na polskim układzie (AltGr);
- `UiSprite` z `tiled`;
- `addSprites` na pustej klatce;
- podpowiedź flagi „Owner” i teksty aktywności poza 196/197: zablokowane przez `sim` (brak nazw rąk i stanów walki);
- wartości `FewerRows`/`MoreRows` w `ui::ArmyButton` oznaczają liczbę jednostek w rzędzie, nie rzędów (nazwy zostały,
  komentarze poprawione).

### Kamera

- Szerokość paska bocznego w widoku kamery w U5 (ADR-0010 pkt 5); blokada przewijania w pauzie, gdy
  pojawi się pauza.

### Infrastruktura i proces

- Odłożone do czasu, aż będą potrzebne do kolejnego widocznego kroku: importer `tools/asset_import` i `assets_src/` w pełnym zakresie, własny format mapy, hash hierarchiczny z chunkami `terrainRoot`, research Q-T4/Q-T5/Q6/Q-C5, nity z review RNG, `GenerateAddnData` (edytor i mapy bez ADDN).
- **Proces** ([przegląd sesji 12–13](process/optimizer/reviews/2026-10-21-a74a6657.md)): `reviewer` (code review) zostaje
  (15 z 27 przeglądów zmieniło kod, 10 poprawek poprawności, 5,2% kosztu sesji). Do decyzji architekta: brief
  recenzenta podaje, że testy przeszły; bez przeglądu małych diffów renderu lub danych. Wycinki `implementer`
  regularnie przekraczają ~600 linii (W4: ~720, 160k) — dzielić brief wcześniej.

## Historia

Zapis przebiegu prac, nie do czytania na starcie sesji. Aktualny stan: „Stan gry”, otwarta praca: „Backlog”.

### Faza 0: fundamenty (w toku)
Cel: deterministyczny rdzeń, przyjęte decyzje architektoniczne, działający import zasobów i model terenu.
Wyjście z fazy: pierwszy obraz z gry, czyli teren z oryginalnej mapy wyrenderowany z naszych paczek zasobów.
Stan: kryterium („teren z oryginalnej mapy wyrenderowany”) spełnione w sesji 6 z `Tileset.rxx` czytanym bezpośrednio; importer jest odłożony.

| Obszar | Stan |
|---|---|
| ADR-0001 stos, ADR-0003 pipeline zasobów | Accepted (sesja 2; ADR-0003 §4 zmieniony przez ADR-0004) |
| ADR-0002 rdzeń symulacji | Accepted, rewizja 2 po przeglądzie (sesja 3) |
| ADR-0004 teren | Accepted (sesja 3) |
| Przeglądy projektu: [rdzeń](design/reviews/simulation-core.md), [teren](design/reviews/terrain.md) | Gotowe (sesja 3) |
| `core`: Fixed, Philox4x32-10 + `RandomStream`, StateHasher, strumienie binarne | Gotowe (Philox w sesji 3) |
| `data`: czytnik `.rxx` (zlib, limity alokacji), test na prawdziwych danych | Gotowe (sesja 3) |
| Research mapy sprite'ów: [jednostki](research/kam-remake/sprites-units.md), [domy](research/kam-remake/sprites-houses.md), [obiekty](research/kam-remake/sprites-mapelem.md) | Gotowe; układy `.dat` zgodne z rozmiarami plików, wartości tabel niezweryfikowane |
| Research [zasobów terenu](research/kam-remake/terrain-resources.md) (złoża, pola, spłaszczanie) | Gotowe (sesja 3) |
| Prototyp terenu (sesja 4): `platform` (GLFW, GL 4.6), `sim` (teren, generator, komendy, `TerrainDirty`), `render` (tablica kafli, vertex pulling, światło Remake'a, picker, podświetlenie), `game` (pętla 10 Hz, kamera, edycja) | Gotowe; ocena wizualna zatwierdzona (sesja 10) |
| Poprawki po ocenie (sesja 5): nearest, zoom całkowity 1–4, wysokość 0..255 = 4,5 kafla, bardziej górzysty generator | Gotowe, scalone do `main` (sesja 6) |
| ADR-0005 JSON (yyjson), ADR-0006 wygląd terenu (warstwy, animacje, mapy oryginału) | Accepted (sesja 5) |
| Research: [maski](research/kam-remake/terrain-mask-selection.md), [sprite'y masek](research/kam-remake/terrain-mask-sprites.md), [render warstw](research/kam-remake/terrain-render-layers.md), [ADDN](research/kam-remake/terrain-addn-conversion.md), [.map](research/kam-remake/map-file.md) | Gotowe (sesja 5) |
| `data`: czytniki JSON (ADR-0005) | Gotowe, scalone do `main` (sesja 6) |
| `data`: czytnik `.map` (oba formaty); 148 map kampanii się wczytuje, warstwy przejść ma 5 z nich | Gotowe, scalone do `main` (sesja 6) |
| Render i wygląd terenu (ADR-0006): `data::TileLook`, tłumaczenie warstw `.map`, render warstw, animacji i światła wody, wygląd z rogów (`Combo`, `RandomTiling`, maski Soft2/8 z pliku danych), opcja `--map` w grze | Gotowe, `feat/terrain-layers` scalone do `main` (sesja 6) |
| Odczyt `Tileset.rxx`: 5449 sprite'ów, tablica tekstur 1066 warstw | Gotowe (sesja 6) |
| Przekątna kafla NW–SE (render, picking); stabilny test `platform.Clock` | Gotowe, scalone do `main` (sesja 7) |
| Kamera jak w Remake'u (`zbFull`): [research](research/kam-remake/camera.md), zoom ciągły 0,01–8, 40 px/kafel przy zoomie 1, granice z `TopPad`, kółko, PageUp/PageDown/Backspace, przewijanie krawędzią | Gotowe, scalone do `main` (sesja 7); ocena wizualna zatwierdzona (sesja 10) |
| Woda: nearest jak reszta terenu i jak w Remake'u, bez uśredniania dithera ([deviations.md #9](design/deviations.md) wycofane) | Gotowe, scalone do `main` (sesja 10) |
| Obiekty mapy (sesja 8): czytnik `mapelem.dat`, obiekt na kaflu w `sim`, `render`: atlas sprite'ów, renderer batchowy, warstwa obiektów (animacja, cienie z `Trees_a.rxx`, zboże i winorośl), [research](research/kam-remake/map-objects-render.md) | Gotowe, scalone do `main`; ocena wizualna zatwierdzona (sesja 10) |
| Skrypt misji i nakładki (sesja 8): czytnik `.dat` misji, nakładka na kaflu w `sim`, drogi (`SET_STREET`, `SET_STOCK`), pola, KillByRoad, spłaszczanie pod drogami; render dróg i etapów kopania, [research](research/kam-remake/tile-overlays.md) | Gotowe, scalone do `main`; ocena wizualna zatwierdzona (sesja 10) |
| Szkielet encji: `core` `SaveArchive`/`LoadArchive`/`HashArchive` nad jednym `visit`; `sim` `EntityId<T>`, `Pool<T>`, `visit` terenu i świata | Gotowe, scalone do `main` (sesja 9) |
| Domy z misji ([ADR-0007](decisions/0007-houses.md), research [umieszczenie](research/kam-remake/house-placement.md), [render](research/kam-remake/house-render.md), [przegląd](design/reviews/houses.md)) | Gotowe, scalone do `main` (sesja 9); ocena wizualna zatwierdzona (sesja 10). `data`: czytnik `houses.dat`, `houses.json` (plany, kopalnie, ukryte akcje), kolory graczy, paleta `pal0.bbm`; `sim`: `TileLock`, `House`, `insertBuiltHouse`; import `SET_HOUSE`/`SET_STOCK` (walidacja, blokady, droga pod wejściem, usunięcie obiektów, spłaszczanie), kolory z misji; `render`: wspólna lista i przebieg dla obiektów i domów (`WorldSpriteLayer`), kolor gracza na flagach. Na 148 misjach kampanii: 12749 domów wstawionych, 2 odrzucone |
| Czytniki `.dat` domów i jednostek, importer zasobów | Domy (sesja 9) i `unit.dat` (sesja 10, wspólny `data::AnimLoop`) gotowe; importer odłożony |
| Jednostki z misji ([ADR-0008](decisions/0008-units.md), research [rozstawienie](research/kam-remake/unit-placement.md), [render](research/kam-remake/unit-render.md), [przegląd](design/reviews/units.md)) | Gotowe, scalone do `main` (sesja 11); ocena wizualna zatwierdzona (sesja 12); długi z przeglądów zamknięte (sesja 12: walidacja `key`, `nonUnitDatRecords` w danych, asercje `WorldSpriteLayer`, kontrola zajętości co 64 ticki). `data`: `units.json` (typy, render, sekcja `rules`: `maxCondition`, `defaultFishCount`, `fishType`), czytnik typów, poprawki statystyk; `sim`: przechodniość walk/wolf/fish/crab i `WalkConnect` jako cache pochodne, nadpisanie flag kafla z id kafla oryginału (`Terrain::tileBases`), reguły rozstawienia (spirala, szyk całkowity, `findPlace`), `Unit`, `Group`, siatka zajętości, snapshot do interpolacji; `game`: import w kolejności pliku (`SET_UNIT`, `SET_GROUP`, `SET_UNIT_BY_STOCK`, `*_FOOD`), lista rysowania jednostek, flag i zwierząt z przycięciem do widoku z marginesem 2 kafli i miejscem na filtr mgły; `render`: lista archiwów (Trees, Houses, Units), klucz sortowania w 1/5 px, jeden stabilny sort. Na 148 misjach kampanii: 94074 jednostki (11671 zwierząt), 6392 oddziały, 25 jednostek bez miejsca, 9 stoi na kaflach zablokowanych potem przez drogi misji (jak w Remake'u) |
| Projekt ruchu ([ADR-0009](decisions/0009-movement.md), research [chód](research/kam-remake/unit-walk.md), [ścieżki](research/kam-remake/pathfinding.md), [rozkazy grupy](research/kam-remake/group-orders.md), [zwierzęta](research/kam-remake/animal-movement.md), [przegląd](design/reviews/movement.md)) | Accepted (sesja 12); sesja 13: W1, W2, W3, W5 scalone do `main` (`movement.json` i czytnik, krok i `WalkAction` po trasie, zajętość od `next` i `VertexOccupancy`, wędrówka i śmierć zwierząt, ziarno meczu `--seed`, przydział członków do miejsc); testy 425/425; sesja 15: W4 (A*, `walkUnitTo`, `closestTile`) scalone, 438/438; sesja 16: poprawki zwierząt (#14) i `--smooth-units`, W6 (rozkazy grupy, marsz z `SEND_GROUP`) scalone, 460/460; 141 z 202 grup kampanii staje do W8; ocena wizualna W3 i marszu otwarta. Reszta: wycinki niżej |
| UI w grze ([ADR-0010](decisions/0010-in-game-ui.md), [notatka](design/ui.md), [przegląd](design/reviews/ui.md), research `gui-*` w [kam-remake](research/kam-remake/README.md)) | Accepted (sesja 22); implementacja: wycinki U0–U7 niżej, w „UI w grze: wycinki U0–U7” |

### UI w grze: wycinki U0–U7

Start: [raport sesji 26](sessions/2026-10-23-ui-u6b.md), „Następne sesje” pkt 1. ADR-0010 zrealizowany (U0–U7
scalone); zostają domknięcia z „Otwarte” i propozycja skali UI w opcjach ([deviations.md](design/deviations.md) #16).
Tabela niżej to historia wycinków.

Specyfikacja: [ADR-0010](decisions/0010-in-game-ui.md); liczby i testy: [przegląd](design/reviews/ui.md) §2 („Co
przypiąć testami”) i research `docs/research/kam-remake/gui-*.md`, które implementerzy czytają według briefu. Sesja 22
zakończyła research, notatkę [ui.md](design/ui.md), przegląd i ADR; sesja 23 scaliła U0–U3 i część `sim` z U7 (uwagi do
briefów: [raport sesji 23](sessions/2026-10-22-ui-implementation.md), „Następne sesje”). Pkt 0–3 niżej (Stan po sesji 14)
są historią sesji 15–21; otwarta praca jest w „Backlogu”.

| U | Cel | Moduły | Zależy od | Linie prod. |
|---|---|---|---|---|
| U0 ✓ | `Application`: wydzielenie sesji gry i warstwy wejścia (kolejność UI → świat → kamera), bez zmiany zachowania | `game` | — | 200 |
| U1 ✓ | czytniki `.fntx` (wszystkie atlasy, prostokąty glifów, `LineSpacing`), `.libx` i `locales.txt`; test na prawdziwych danych z liczbami metryk | `data` | — | 300 |
| U2 ✓ | `render::UiDrawList` i `UiRenderer` (przebieg ekranowy, blend bevelu, nożyce), atlas UI (`GUI.rxx` + flagi `Houses_a` 1159–1163), dwa kolory zaznaczenia w tabeli graczy, publiczny komparator kolejności sprite'ów, test nieprzezroczystości teł 407/554/404; poprawka komentarza `rxx_file.hpp:14-15` | `render` | — | 400 |
| U3 ✓ | `platform`: klawisze (`,` `.` `=`/`-` oddzielone od numerycznych, Alt, Tab, Enter, Delete), modyfikatory, kursor systemowy z RGBA, ukrycie, `setCursorPosition` w pikselach bufora | `platform` | — | 150 |
| U4a ✓ | `ui`: tekst (pomiar, zawijanie, tagi koloru, wyrównanie) jako czyste funkcje z testami; nowy moduł w CMake z testem granicy `ui` bez `kr/sim/` | `ui` | U1 | 250 |
| U4b ✓ | `ui`: drzewo widgetów, układ w pikselach logicznych, hit-test, stany przycisku, pasek podpowiedzi; testy układu z liczbami | `ui` | U2, U4a | 400 |
| U5a ✓ / U5b ✓ | U5a: ramka panelu po stronie `game`; U5b: drzewo `ui` w ramce (`PanelUi`), zakładki `bsGame` z podpowiedziami, przechwytywanie kolumny panelu, klik w zakładkę odznacza. Skala S usunięta (S = 1, deviations #15 wycofane) | `game` | U0, U2, U3, U4b | 350 |
| U6a ✓ | zaznaczanie: `bodyBounds`, hit-test na liście ostatniej klatki, stan zaznaczenia, flaga zaznaczonej grupy, kursor `Info` | `game`, `render` | U5 | 300 |
| U6b ✓ | panel oddziału: model, przyciski, `armyMultiplier`, klawisze, teksty, flaga i zwój | `game`, `ui` | U6a | 400 |
| U7 ✓ | marsz myszą: `World::canGroupWalkTo`, wybór kierunku (`GroupMarch`), rozkaz, ścieżka zwolnienia | `game` | U6a | 250 |

✓ = scalone do `main` (U0–U3 w sesji 23, U4a, U4b, U5a w sesji 24, U5b, U6a, U7 w sesji 25, U6b w sesji 26); raport sesji 26: [2026-10-23-ui-u6b.md](sessions/2026-10-23-ui-u6b.md). Każdy wycinek: osobna gałąź `feat/ui-<u>`, `reviewer` przed merge,
testy `test-writer`a z przeglądu §2 przy U1, U4a, U4b, U6b, U7. Ocena wyglądu przez użytkownika po U6b.

### Wycinki ruchu: W1–W9

([ADR-0009](decisions/0009-movement.md); pola, przebiegi i testy T1–T16 w
[przeglądzie](design/reviews/movement.md) §3–§12, który implementerzy czytają według briefu). Każdy ~600 linii
z testami, osobna gałąź `feat/movement-<wN>`, `reviewer` przed merge.

| W | Cel | Pliki (główne) | Zależy od | Testy |
|---|---|---|---|---|
| W1 ✓ | `movement.json` i `data::readMovementRules`; tabela ticków kroku `N/D/Ns/Ds` per typ; pola akcji `Stay` | `assets_src/units/`, `src/data` | — | T1 |
| W2 ✓ | `Unit::next/step/stepTotal/exchanging`, `WalkAction` po zadanej trasie (kody kierunków), zajętość od `next`, `VertexOccupancy`, `logicalTile`, snapshot, zapis i hash | `src/sim` | W1 | T2–T5 |
| W3 ✓ | **Widoczne:** zwierzęta wędrują (`Steer`, `Stay` 10, zakleszczenie, `VanishTask`, domena `Animal`, faza 5) | `src/sim`, `src/game` (lista rysowania) | W2 | T13 (zwierzę), T14 |
| W5 ✓ | Przydział członków do miejsc (koszt, dokładny solver ≤ 25, zachłanny powyżej) jako czysta funkcja | `src/sim` | — (równolegle z W1–W3) | T12 |
| W4 ✓ | `Pathfinder` (koszty z danych, cele z dystansem, `canStepDiagonal` wydzielone z `walk_connect`, test `WalkConnect`, kształt remisów z ADR pkt 8), `WalkAction` z trasy, spirala do 256 | `src/sim` | W2 | T6, T7 |
| W6 ✓ | **Widoczne:** oddziały z `SEND_GROUP` maszerują na start misji (stan rozkazu grupy, `orderGroupWalk`, korekta co 7, obrót, `Halt`, `Formation`; import w `game`) | `src/sim`, `src/game` | W4, W5 | T11, T13 |
| W7 ✓ | Komendy `OrderGroup*` z kodekiem, `acceptsGroupOrder`, `OrderSource`, puste `combatHooks` | `src/sim` | W6, decyzja #13 | T15, T16 |
| W8 ✓ | **Widoczne:** mijanie i spychanie (wczesne wyjścia, wymiana + slide w `game`, pchnięcie, `getOutOfTheWay`, `JamMeter`, `Waiting`) | `src/sim`, `src/game` | W4 | T8 (część), T9, T10 |
| W9 ✓ | Rozładowanie zatorów: W9a unik, krok w bok, `SmoothDiagSideStep`; W9c `ChangeWalkTo`; W9b obejście, nowa przeszkoda | `src/sim` | W8 | T8 (reszta) |

✓ = scalone do `main` (W1–W3, W5 w sesji 13, W4 w sesji 15, W6 w sesji 16, W7 w sesji 17, W8 w sesji 18 jako
W8a–c, W9a i W9c w sesji 19, W9b w sesji 20).

### Stan po sesji 14

**Stan po sesji 14:** obecny, ale błędny plik danych naszych reguł (`units.json`, `movement.json`, `overlays.json`,
`map_objects.json`, `houses.json`, `player_colors.json`) kończy start gry błędem; brak pliku nadal tylko ostrzega.
Research: [unit-walk-animation.md](research/kam-remake/unit-walk-animation.md),
[animation-interpolation.md](research/kam-remake/animation-interpolation.md). Wersją wzorcową zachowania jest wydanie
r16397, nie nowszy checkout Remake'a ([README researchu](research/kam-remake/README.md)). Decyzje użytkownika:
[deviations.md](design/deviations.md) #13 i #14 przyjęte; interpolacja pozycji jednostek ma być opcją, domyślnie
wyłączoną (jak w Remake'u: bez niej klatka i pozycja zmieniają się razem co tick, więc stopy się nie ślizgają).

0. **W4 dokończyć:** `feat/movement-w4` ma jeden commit `wip` (~720 linii, niezweryfikowany: agent stanął na limicie
   tur przy 160k). Nowy agent (nie wznowienie) z briefem: build i testy w worktree, brakujące punkty briefu W4
   (tworzenie `WalkAction` z trasy, testy T6, T7), zastąpienie commita `wip` commitami `feat(sim)`; potem
   `reviewer` i merge.
1. **Poprawki ruchu zwierząt i wyglądu** (po W4, bo te same pliki `animal_steer.cpp`, `unit_walk.cpp`):
   - przekątna w Steerze bez dodatkowego ticku; tick bez ruchu tylko przy zawróceniu po przekątnej właśnie przebytej
     (#14, [ADR-0009](decisions/0009-movement.md) pkt 9); test pierwszego ruchu (tick 11) i zawrócenia;
   - `animStep = 0` na starcie Steera (research Q2);
   - `game`: interpolacja pozycji jednostek jako opcja, domyślnie wyłączona (`unit_sprites.cpp`, `poseOf`);
   - potem ocena wizualna W3 przez użytkownika na OER07
     (`--map "<KaM Remake>\Campaigns\On Foreign Lands - Empire Reborn\OER07\OER07.map"`).
2. W8 (mijanie i spychanie; W6 i W7 scalone), potem W9.
3. **Długi (zamknięte w sesji 21):** wersjonowanie zapisu świata ([ADR-0002](decisions/0002-simulation-core.md)
   pkt 10), DLL obok testów i równoległy `ctest`, usunięte scalone gałęzie i worktree. Pola uprawne w przechodniości
   były już od sesji 11 (`cropField`).
