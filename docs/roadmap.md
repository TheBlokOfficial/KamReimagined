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
| Prototyp terenu (sesja 4): `platform` (GLFW, GL 4.6), `sim` (teren, generator, komendy, `TerrainDirty`), `render` (tablica kafli, vertex pulling, światło Remake'a, picker, podświetlenie), `game` (pętla 10 Hz, kamera, edycja) | Gotowe, czeka na ocenę wizualną użytkownika |
| Poprawki po ocenie (sesja 5): nearest, zoom całkowity 1–4, wysokość 0..255 = 4,5 kafla, bardziej górzysty generator | Gotowe, scalone do `main` (sesja 6) |
| ADR-0005 JSON (yyjson), ADR-0006 wygląd terenu (warstwy, animacje, mapy oryginału) | Accepted (sesja 5) |
| Research: [maski](research/kam-remake/terrain-mask-selection.md), [sprite'y masek](research/kam-remake/terrain-mask-sprites.md), [render warstw](research/kam-remake/terrain-render-layers.md), [ADDN](research/kam-remake/terrain-addn-conversion.md), [.map](research/kam-remake/map-file.md) | Gotowe (sesja 5) |
| `data`: czytniki JSON (ADR-0005) | Gotowe, scalone do `main` (sesja 6) |
| `data`: czytnik `.map` (oba formaty); 148 map kampanii się wczytuje, warstwy przejść ma 5 z nich | Gotowe, scalone do `main` (sesja 6) |
| Render i wygląd terenu (ADR-0006): `data::TileLook`, tłumaczenie warstw `.map`, render warstw, animacji i światła wody, wygląd z rogów (`Combo`, `RandomTiling`, maski Soft2/8 z pliku danych), opcja `--map` w grze | Gotowe, `feat/terrain-layers` scalone do `main` (sesja 6) |
| Odczyt `Tileset.rxx`: 5449 sprite'ów, tablica tekstur 1066 warstw | Gotowe (sesja 6) |
| Przekątna kafla NW–SE (render, picking); stabilny test `platform.Clock` | Gotowe, scalone do `main` (sesja 7) |
| Kamera jak w Remake'u (`zbFull`): [research](research/kam-remake/camera.md), zoom ciągły 0,01–8, 40 px/kafel przy zoomie 1, granice z `TopPad`, kółko, PageUp/PageDown/Backspace, przewijanie krawędzią | Gotowe, scalone do `main` (sesja 7); czeka na ocenę wizualną |
| Woda (sesja 8): dither wody uśredniany przy każdym zoomie, także w kaflach i warstwach przejść ([deviations.md #9](design/deviations.md), decyzja tymczasowa; reguła wycofana w sesji 9); sharp bilinear odrzucony | Gotowe, scalone do `main` |
| Obiekty mapy (sesja 8): czytnik `mapelem.dat`, obiekt na kaflu w `sim`, `render`: atlas sprite'ów, renderer batchowy, warstwa obiektów (animacja, cienie z `Trees_a.rxx`, zboże i winorośl), [research](research/kam-remake/map-objects-render.md) | Gotowe, scalone do `main`; czeka na ocenę wizualną |
| Skrypt misji i nakładki (sesja 8): czytnik `.dat` misji, nakładka na kaflu w `sim`, drogi (`SET_STREET`, `SET_STOCK`), pola, KillByRoad, spłaszczanie pod drogami; render dróg i etapów kopania, [research](research/kam-remake/tile-overlays.md) | Gotowe, scalone do `main`; czeka na ocenę wizualną |
| Szkielet encji: `core` `SaveArchive`/`LoadArchive`/`HashArchive` nad jednym `visit`; `sim` `EntityId<T>`, `Pool<T>`, `visit` terenu i świata | Gotowe, scalone do `main` (sesja 9) |
| Domy z misji ([ADR-0007](decisions/0007-houses.md), research [umieszczenie](research/kam-remake/house-placement.md), [render](research/kam-remake/house-render.md), [przegląd](design/reviews/houses.md)) | Gotowe, scalone do `main` (sesja 9); czeka na ocenę wizualną. `data`: czytnik `houses.dat`, `houses.json` (plany, kopalnie, ukryte akcje), kolory graczy, paleta `pal0.bbm`; `sim`: `TileLock`, `House`, `insertBuiltHouse`; import `SET_HOUSE`/`SET_STOCK` (walidacja, blokady, droga pod wejściem, usunięcie obiektów, spłaszczanie), kolory z misji; `render`: wspólna lista i przebieg dla obiektów i domów (`WorldSpriteLayer`), kolor gracza na flagach. Na 148 misjach kampanii: 12749 domów wstawionych, 2 odrzucone |
| Czytniki `.dat` domów i jednostek, importer zasobów | Domy gotowe (sesja 9); zostają jednostki i importer (odłożone) |

## Ustalenia architekta (D1, aktualne)
- Sprite'y jednostek bez referencji w `unit.dat` (~1 022, prawdopodobnie machiny oblężnicze) importer zapisuje jako `units/unreferenced/<id>.png`.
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

## Kierunki produktu (decyzje użytkownika)
- **AI przeciwnika:** przebudowa, [deviations.md #10](design/deviations.md). Własny ADR przed implementacją.
- **Edytor map:** proceduralne warstwy-generatory, ręczne narzędzia Remake'a jako wykończenie, [deviations.md #11](design/deviations.md). Wymaga własnego formatu mapy.
- **Mgła wojny:** dynamiczna, [deviations.md #12](design/deviations.md); szczegóły do ustalenia, bez implementacji. Do tego czasu każdy kod dotykający widoczności zostawia na nią miejsce: widoczność per gracz i kafel jako dwa stany (odkryty na zawsze, widoczny teraz), a `render` i UI pytają o nią przez widok tylko do odczytu, bez flagi „odkryty” wbitej w dane encji.
- **Zasoby:** jedynym źródłem jest instalacja KaM Remake (zawiera grafikę oryginału i dodatki Remake'a); importer w projekcie buduje z niej paczki przy buildzie, wersja Remake'a zamrożona. Projekt prywatny, bez publikacji. Szczegóły: [ADR-0003](decisions/0003-asset-pipeline.md).

## Następna sesja (10): ocena wizualna i jednostki z misji

**Stan po sesji 9:** praca sesji 9 jest na `main`; mapa kampanii ładuje się z domami.

1. **Ocena wizualna użytkownika** (`kam_reimagined --map "<KaM>\Campaigns\The Shattered Kingdom\TSK01\TSK01.map"`):
   - domy: pozycja na terenie, kolejność z drzewami, flagi i kolory graczy, spłaszczony teren i droga pod wejściem;
   - zaległe z sesji 8: kafel 40 px razem ze sprite'ami, drzewa, cienie, zboże, winorośl, drogi (kształty i obroty zakrętów oraz skrzyżowań względem oryginału);
   - zaległe z sesji 7: przekątna NW–SE na wzgórzach, zaciemnienie brzegu (#8).
2. **Woda bez uśredniania (#9 wycofane):** usunąć uśrednianie dithera wody z shadera terenu (`src/render/src/terrain_shaders.hpp`, `waterBaseAt`, `ditherMean` i wykrywanie tekseli dithera przy ładowaniu, jeśli nic innego go nie używa) i testy GPU dithera; woda nearest jak reszta terenu ([deviations.md #9](design/deviations.md)).
3. **Jednostki z misji:** kandydat na wycinek: czytnik `unit.dat`, `SET_UNIT`/`SET_GROUP`, pula jednostek, snapshot do interpolacji ([ADR-0002](decisions/0002-simulation-core.md) pkt 8), render jednostek w tej samej liście co obiekty i domy.
4. **Odłożone z domów** ([ADR-0007](decisions/0007-houses.md), Konsekwencje):
   - `EnsureWalkable`: bez niego 267 kafli kampanii traci próg wysokości `hpWalking`; dotyczy także dróg;
   - śnieg na domach, rysowanie rynku;
   - stany domu z robotnikiem (Idle/Work, licznik animacji z opóźnieniem 1 ticku, dym), towary, budowa (maska postępu);
   - uszkodzenia (`SET_HOUSE_DAMAGE`) i ogień, „ostatni dom” skryptu;
   - właściciel kafli, dom jako źródło widzenia;
   - drobne: sortowanie sprite'ów alokuje co klatkę; test zapisu domu przy krawędzi mapy.
5. **Odłożone z sesji 8** do czasu, aż będą potrzebne:
   - bit nakładki w `TerrainDirtyMask`, gdy `sim` zacznie zmieniać nakładki;
   - padające drzewa razem ze ścinaniem.
6. Kamera, do zrobienia, gdy pojawi się UI: szerokość paska bocznego (224 px) w widoku kamery; blokada przewijania w pauzie.

Odłożone do czasu, aż będą potrzebne do kolejnego widocznego kroku: importer `tools/asset_import` i `assets_src/` w pełnym zakresie, własny format mapy, hash hierarchiczny z chunkami `terrainRoot`, research Q-T4/Q-T5/Q6/Q-C5, nity z review RNG, `GenerateAddnData` (edytor i mapy bez ADDN).
