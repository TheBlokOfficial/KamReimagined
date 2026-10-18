# Roadmapa

Plan pracy na poziomie sesji. Architekt aktualizuje go na koniec każdej sesji. Następna sesja zaczyna się od sekcji „Następna sesja”.

## Faza 0: fundamenty (w toku)
Cel: deterministyczny rdzeń, przyjęte decyzje architektoniczne, działający import zasobów i model terenu.
Wyjście z fazy: pierwszy obraz z gry, czyli teren z oryginalnej mapy wyrenderowany z naszych paczek zasobów.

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
| Czytniki `.dat`, importer zasobów, konwersja map, renderer terenu | Do zrobienia |

## Ustalenia architekta z sesji 3 (D1)
- Sprite'y jednostek bez referencji w `unit.dat` (~1 022, prawdopodobnie machiny oblężnicze) importer zapisuje jako `units/unreferenced/<id>.png`.
- Sprite'y obiektów mapy współdzielone między gatunkami: aliasy w JSON-ie definicji, bez duplikowania PNG.
- `kam-researcher` nie czyta binariów (brak powłoki). Wartości tabel `.dat` weryfikuje kod: czytniki `.dat` ze zrzutem i asercjami pokrycia.
- Propozycja `session-doctor` (sesja 3): agent `ref-extractor` do mechanicznego wyciągania tabel. Odłożona: binaria pokrywają czytniki `.dat` z punktu 1. Wracamy do niej, jeśli research w sesji 4 znów przekroczy budżet na tabelach z Pascala.

## Następna sesja (4): namacalny prototyp terenu

**Zmiana kierunku (decyzja użytkownika, sesja 3):** fundamenty wystarczą. Sesja 4 ma dać działający program, który widać i który da się klikać. Dokumenty i research powstają tylko wtedy, gdy prototyp ich potrzebuje.

**Cel sesji:** okno z terenem z oryginalnych kafli `Tileset.rxx`, losowo wygenerowany świat (wysokości, trawa, kamienie) z oświetleniem według formuły Remake'a, kamera, wskazanie kafla myszą i jego zmiana. To jest wyjście z fazy 0 („pierwszy obraz z gry”), wcześniej, niż zakładał poprzedni plan.

Kolejność z zależnościami. Kroki w jednym punkcie idą równolegle. Każdy brief mieści się w ~150k tokenów.

1. **Równolegle:**
   - (a) **`platform` + pętla w `app`** (`cpp-implementer`, zależności przez `build-doctor`): GLFW 3.4 i glad2 przez FetchContent (ADR-0001), okno, kontekst GL 4.6 core z debug output, wejście (mysz, klawiatura, scroll), zegar. Pętla: stały tick 10 Hz z akumulatorem, render w tempie klatek z `alpha` do interpolacji. Bez singletonów.
   - (b) **Teren w `sim`** (`cpp-implementer`): stan wg ADR-0004 (W×H kafli, (W+1)×(H+1) wierzchołków z `kind: u8`, `height: u8`, SoA), deterministyczny generator świata (Philox, domena `MapGen`, szum całkowitoliczbowy, bez `float`), komendy zmiany terenu przez kolejkę na tick, `TerrainDirty{rect}` publikowane po ticku. Testy: ten sam seed daje ten sam hash.
2. **Renderer terenu w `render`** (`cpp-implementer`, po 1): `Tileset.rxx` → `GL_TEXTURE_2D_ARRAY` (jedna warstwa na kafel, próbkowanie sharp bilinear wg deviations.md #7, przyciąganie kamery do pikseli przy zoomie całkowitym) czytany wprost czytnikiem `data` (tymczasowy skrót dozwolony w ADR-0003). Dane mapy jako tekstury danych (wysokość, rodzaj, wygląd kafla `u16`: numer + rotacja), vertex pulling z `gl_VertexID`, bez buforów wierzchołków. Światło liczone w shaderze z wysokości wg formuły z ADR-0004 pkt 10, kwantyzowane do pikseli kafla. Rysowanie tylko widocznych fragmentów mapy. Aktualizacja tekstur danych z `TerrainDirty` przez `glTexSubImage2D`. Bez szwów między kaflami z założenia (tablica tekstur z `CLAMP_TO_EDGE`, współrzędne teksela przycięte do [0.5, 31.5] w obrębie kafla, brak mipmap, wierzchołki z tych samych całkowitych współrzędnych), bez hacka powiększania kafli. Test: przemiatanie przesunięcia i zoomu z jaskrawym kolorem tła, a żaden piksel tła nie może być widoczny wewnątrz mapy. Wygląd kafla z rodzaju: na start tylko kafle bazowe i rotacja; przejścia z ADR-0004 pkt 6 w kolejnym kroku.
3. **`game`: kamera i picker** (`cpp-implementer`, po 2): przesuwanie, płynny zoom, picker dokładny z wysokościami (arytmetyka całkowita, przegląd kolumny od dołu ekranu w górę), klik → komenda → sim → dirty → GPU. Prosty tryb edycji: podnieś/obniż wierzchołek, zmień rodzaj.
4. **Weryfikacja wizualna:** zrzut ekranu z uruchomionego programu, porównanie z Remake'em na tej samej mapie (tryb edytora Remake'a jako wzorzec wyglądu oświetlenia).
5. **Jeśli zostanie czas:** czytnik `.map` + `tiles.json` w `data` i wczytanie mapy kampanii z konwersją wg ADR-0004 pkt 11. To pierwszy test konwersji na żywym obrazie.

Odłożone do czasu, aż będą potrzebne do kolejnego widocznego kroku: czytniki `.dat`, importer `tools/asset_import` i `assets_src/`, szkielet encji w `sim` (`EntityId<T>`, `Archive`, hash hierarchiczny), research Q-T4/Q-T5/Q6/Q-C5, nity z review RNG.

Następny widoczny krok po sesji 4 (wstępnie): przejścia między rodzajami terenu, animowana woda, potem obiekty mapy (drzewa, kamienie) jako sprite'y z dynamicznym batchowaniem. Wtedy wracają czytnik `mapelem.dat` i mapa nazw obiektów.

Decyzje użytkownika (D3, nie blokują): odstępstwo #6 (szum na krawędziach masek) w [deviations.md](design/deviations.md), domyślnie bez szumu. Rozstrzygnięte w sesji 3: #7 sharp bilinear, #8 cieniowanie per teksel.
