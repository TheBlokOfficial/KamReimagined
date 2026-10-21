# Roadmapa

Plan pracy na poziomie sesji. Architekt aktualizuje go na koniec każdej sesji. Następna sesja zaczyna się od sekcji „Następna sesja”.

## Faza 0: fundamenty (w toku)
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
| Jednostki z misji ([ADR-0008](decisions/0008-units.md), research [rozstawienie](research/kam-remake/unit-placement.md), [render](research/kam-remake/unit-render.md), [przegląd](design/reviews/units.md)) | Gotowe, scalone do `main` (sesja 11); ocena wizualna w sesji 12. `data`: `units.json` (typy, render, sekcja `rules`: `maxCondition`, `defaultFishCount`, `fishType`), czytnik typów, poprawki statystyk; `sim`: przechodniość walk/wolf/fish/crab i `WalkConnect` jako cache pochodne, nadpisanie flag kafla z id kafla oryginału (`Terrain::tileBases`), reguły rozstawienia (spirala, szyk całkowity, `findPlace`), `Unit`, `Group`, siatka zajętości, snapshot do interpolacji; `game`: import w kolejności pliku (`SET_UNIT`, `SET_GROUP`, `SET_UNIT_BY_STOCK`, `*_FOOD`), lista rysowania jednostek, flag i zwierząt z przycięciem do widoku z marginesem 2 kafli i miejscem na filtr mgły; `render`: lista archiwów (Trees, Houses, Units), klucz sortowania w 1/5 px, jeden stabilny sort. Na 148 misjach kampanii: 94074 jednostki (11671 zwierząt), 6392 oddziały, 25 jednostek bez miejsca, 9 stoi na kaflach zablokowanych potem przez drogi misji (jak w Remake'u) |

## Ustalenia architekta (D1, aktualne)
- Sprite'y jednostek bez referencji w tabelach używanych przez grę, w tym machiny oblężnicze (sloty 28–29 `unit.dat`, id 8001..9270), importer nazywa `units/unreferenced/<id>`; gra ich nie używa.
- Sprite'y obiektów mapy współdzielone między gatunkami: aliasy w JSON-ie definicji, bez duplikowania PNG.
- `kam-researcher` nie czyta binariów (brak powłoki). Wartości tabel `.dat` weryfikuje kod: czytniki `.dat` ze zrzutem i asercjami pokrycia.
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

## Kierunki produktu (decyzje użytkownika)
- **AI przeciwnika:** przebudowa, [deviations.md #10](design/deviations.md). Własny ADR przed implementacją.
- **Edytor map:** proceduralne warstwy-generatory, ręczne narzędzia Remake'a jako wykończenie, [deviations.md #11](design/deviations.md). Wymaga własnego formatu mapy.
- **Mgła wojny:** dynamiczna, [deviations.md #12](design/deviations.md); szczegóły do ustalenia, bez implementacji. Do tego czasu każdy kod dotykający widoczności zostawia na nią miejsce: widoczność per gracz i kafel jako dwa stany (odkryty na zawsze, widoczny teraz), a `render` i UI pytają o nią przez widok tylko do odczytu, bez flagi „odkryty” wbitej w dane encji.
- **Miękkie reguły rozgrywki** (decyzje zachowania, które nie zmieniają grafiki ani tożsamości gry, np. kiedy oddział
  wchodzi w walkę i czy może z niej wyjść): implementacja jak w oryginale, ale każda taka reguła jest jedną wymienną
  funkcją lub parametrem danych, bez rozproszenia po kodzie ruchu i walki. Kandydat na odstępstwo do omówienia:
  wyjście oddziału z wymuszonej walki ([deviations.md](design/deviations.md), kandydaci).
- **Zasoby:** jedynym źródłem jest instalacja KaM Remake (zawiera grafikę oryginału i dodatki Remake'a); importer w projekcie buduje z niej paczki przy buildzie, wersja Remake'a zamrożona. Projekt prywatny, bez publikacji. Szczegóły: [ADR-0003](decisions/0003-asset-pipeline.md).

## Następna sesja (12): ocena jednostek i projekt ruchu

**Stan po sesji 11:** na `main` są jednostki z misji; testy 392/392.

1. **Ocena wizualna użytkownika:** jednostki, oddziały z flagami i zwierzęta na TSK01 i jednej mapie TPR (polecenie: `kam_reimagined.exe --map "<KaM Remake>/Campaigns/The Shattered Kingdom/TSK01/TSK01.map"` z `KR_KAM_REMAKE_DIR`). Poprawki po ocenie przed nową pracą.
2. **Sesja projektu ruchu jednostek** (dwie sesje wg [workflow §4](workflow.md)): `kam-researcher` (ruch między kaflami, szukanie ścieżki, omijanie, `SEND_GROUP`, ruch zwierząt; co widzi gracz i liczby) → `design-reviewer` → ADR ruchu z listą wycinków implementacji w tej sekcji. Zapis jednostek ma już akcję i zadanie; ADR dopisuje pola postępu ruchu.
3. **Drobne długi z przeglądów sesji 11** (do zrobienia przy okazji, bez osobnej sesji):
   - parser `units.json` przyjmuje pustą listę typów i nie sprawdza formatu `key`;
   - lista slotów `unit.dat` niebędących typami (28, 29, 38–40) jest w kodzie;
   - `WorldSpriteLayer` nie wykrywa `addHouses`/`finishFrame` bez `beginFrame`;
   - debug `World::tick` porównuje siatkę zajętości z przebudową co tick (koszt O(mapa));
   - brak znaku nowej linii na końcu `tests/render/world_sprite_layer_test.cpp` i `sprite_gpu_test.cpp`.
4. **Odłożone z jednostek** ([ADR-0008](decisions/0008-units.md), Konsekwencje): `SEND_GROUP` i rozkazy, ruch zwierząt,
   głód, przypisanie obywateli do domów, myśli, zaznaczenie, pasek HP.
5. **Odłożone z domów** ([ADR-0007](decisions/0007-houses.md), Konsekwencje):
   - `EnsureWalkable`: bez niego 267 kafli kampanii traci próg wysokości `hpWalking`; dotyczy także dróg;
   - śnieg na domach, rysowanie rynku;
   - stany domu z robotnikiem (Idle/Work, licznik animacji z opóźnieniem 1 ticku, dym), towary, budowa (maska postępu);
   - uszkodzenia (`SET_HOUSE_DAMAGE`) i ogień, „ostatni dom” skryptu;
   - właściciel kafli, dom jako źródło widzenia;
   - drobne: test zapisu domu przy krawędzi mapy.
6. **Odłożone z sesji 8** do czasu, aż będą potrzebne:
   - bit nakładki w `TerrainDirtyMask`, gdy `sim` zacznie zmieniać nakładki;
   - padające drzewa razem ze ścinaniem.
7. Kamera, do zrobienia, gdy pojawi się UI: szerokość paska bocznego (224 px) w widoku kamery; blokada przewijania w pauzie.

Odłożone do czasu, aż będą potrzebne do kolejnego widocznego kroku: importer `tools/asset_import` i `assets_src/` w pełnym zakresie, własny format mapy, hash hierarchiczny z chunkami `terrainRoot`, research Q-T4/Q-T5/Q6/Q-C5, nity z review RNG, `GenerateAddnData` (edytor i mapy bez ADDN).
