# ADR-0006: Wygląd terenu: warstwy przejść, animacje, mapy oryginału

- **Status:** Accepted (2026-10-18, po [przeglądzie](../archive/reviews/terrain-appearance.md))
- **Data:** 2026-10-18
- **Poziom decyzji:** D2

## Kontekst
ADR-0004 pkt 6–11 ustala zasady: pierwszeństwo oryginalnego kafla, maski Remake'a, animacje z `AnimLayers`,
światło wody, zachowanie wyglądu map oryginału. Ten ADR ustala, jak to zrobić w `render` i jak dane trafiają
do renderera. Research: [terrain-mask-selection](../research/kam-remake/terrain-mask-selection.md),
[terrain-mask-sprites](../research/kam-remake/terrain-mask-sprites.md),
[terrain-render-layers](../research/kam-remake/terrain-render-layers.md),
[terrain-addn-conversion](../research/kam-remake/terrain-addn-conversion.md), [map-file](../research/kam-remake/map-file.md).
Fakt z danych: 139 ze 148 map kampanii, w tym TSK i TPR, jest w formacie Remake'a z warstwami przy kaflach.

## Decyzja

| # | Obszar | Decyzja |
|---|---|---|
| 1 | Opis wyglądu kafla | `data::TileLook`, neutralny typ w `data` (czytnik `.map` go produkuje, `render` konsumuje): kafel bazowy (id, rotacja), `blendingLvl` 0..15, do 3 warstw. Warstwa = rodzaj terenu, obraz maski (0..19: 5 rodzajów masek × 4 obrazy), rotacja, 4 bity rogów (bit 0 NW, 1 NE, 2 SE, 3 SW). Remake'owe `genInfo` i stare ID sprite'ów (rev ≤ 10745) tłumaczy `data` przy wczytaniu mapy. Wygenerowanych sprite'ów przejść nie tworzymy. |
| 2 | Źródło wyglądu | Kolejność: (a) override z `sim` (`TileOverride`, etapy złóż i pól, gdy powstaną), (b) wygląd **zapisany** z pliku mapy, (c) wygląd **wyliczony** z 4 rodzajów rogów. Zapisany wygląd obowiązuje, dopóki 4 rogi kafla są równe migawce rodzajów z chwili wczytania mapy; porównanie zastępuje unieważnianie zdarzeniem i daje ADR-0004 pkt 8 bez zgubionych zmian. Zmiana wysokości nie rusza wyglądu. Kafel z rogiem `Custom` (wodospady, mosty) nie ma wyglądu wyliczonego: zostaje zapisany, a bez zapisanego dostaje kafel 0. Zapisany wygląd i migawka należą do warstwy prezentacji (`game` wczytuje je z mapy i przekazuje do `render`), nie do `sim`. Zapis w save'ach dojdzie razem z save'ami. |
| 3 | Wyliczanie z rogów | Kolejność: kafel z `Combo` dla układu rogów (jednolity, 1 róg, połowa, 3 rogi; wariant jednolitego z `RandomTiling` wybierany hashem z ADR-0004 pkt 8). Układy przekątne i pary bez `Combo`: warstwy z `GetMaskType` według `TER_KIND_ORDER`, bezpośrednio z rodzajów wierzchołków (bez głosowania sąsiadów, bo rodzaj żyje w wierzchołku). Rodzaj maski i `blendingLvl` dla wyliczonych kafli pochodzą z pliku danych (domyślnie Soft2 i 8). |
| 4 | Dane | Tabele Remake'a (`BASE_TERRAIN`, `TER_KIND_ORDER`, `Combo`, `RandomTiling`, maski, kafle specjalne) są w `assets_src/terrain/*.json`, a właściwości kafli w `tiles.json` (czytniki w `data`). |
| 5 | GPU | Opis wyglądu jest teksturą `RGBA16UI` per kafel, 64 bity, układ przypięty testem: R = id bazy (10 b) \| rotacja << 10 \| `blendingLvl` << 12; G, B, A = warstwa: rodzaj (5 b) \| obraz maski << 5 \| rotacja << 10 \| rogi << 12, rodzaj 0 (Custom) = brak warstwy. Aktualizacja prostokątami z `TerrainDirty`, poszerzonymi o 1 kafel (zmiana wierzchołka dotyczy 4 kafli). Tablica tekstur zawiera wszystkie potrzebne sprite'y `Tileset.rxx`: kafle, 20 masek i klatki animacji. Jeden przebieg shadera składa kafel: baza → animacje → warstwy → światło. |
| 6 | Warstwa w shaderze | Kolor = teksel kafla `BASE_TERRAIN[rodzaj]`, alfa = R maski (Gradient: A maski), oba w UV obróconym rotacją warstwy. Alfa × alfa rogów: róg z bitem = 1, bez bitu = `1 − blendingLvl/15`; `blendingLvl = 0` wyłącza alfę rogów. Alfa rogów interpolowana liniowo w trójkątach z przekątną NW–SE (jak Remake), liczona w środku teksela kafla (zasada #8 z [deviations.md](../design/deviations.md)). Warstwa rodzaju Custom jest pomijana. |
| 7 | Animacje | Klatka `Anims[(tick div Frames) mod n] − 1`, gdzie `tick` to numer ticku symulacji przekazywany do renderera przez `game` (faza globalna). Źródło: animacje kafla bazowego; gdy baza ich nie ma, pierwsza warstwa, której `BASE_TERRAIN[rodzaj]` ma animację (semantyka ścieżki VBO Remake'a, domyślnej na PC). Klatki rysowane nad bazą z rotacją źródła, pod warstwami, bez alfy rogów. Wszystkie `AnimLayers` źródła, w kolejności. |
| 8 | Światło wody | Flaga `Water` z `tiles.json` kafla bazowego kafla, którego NW jest wierzchołkiem; `clamp(s·1,3 + 0,1, −1, 1)` po wstępnym clampie. Brzeg mapy zawsze −1. |
| 9 | Mapy oryginału | Siatka pliku X×Y to wierzchołki, czyli (X−1)×(Y−1) kafli u nas. Wysokość `round(h·17/10)` (ADR-0004 pkt 10). Rodzaje wierzchołków z chunka `ADDN/TILE`, a bez niego z `GenerateAddnData` (ADR-0004 pkt 11) jako czysta funkcja w `data`; ostatni wiersz i kolumna wierzchołków dostają Grass jak przy zapisie ADDN w Remake'u. `game` składa z tego teren `sim` oraz wygląd zapisany i migawkę rodzajów dla `render`. Wygląd z pliku jako zapisany (pkt 2). |

## Rozważone alternatywy

| Opcja | Dlaczego nie |
|---|---|
| Generowanie 580 sprite'ów przejść przy ładowaniu (jak Remake) | Kafel i maska w shaderze dają ten sam piksel bez kopii w pamięci i bez legacy-tabel ID. |
| Wygląd zawsze wyliczany z rogów, różnice jako override w `sim` | Prawie każdy kafel mapy oryginału ma własny wariant i rotację, więc override byłby wszędzie. Wygląd nie jest stanem rozgrywki. |
| Alfa rogów per piksel ekranu | Niespójne z cieniowaniem per teksel (#8). |
| Animacje wg ścieżki immediate Remake'a | Ścieżka VBO jest domyślna na PC, więc to ją gracz widział. |

## Konsekwencje
- `render` dostaje `TileLook`, kompozycję warstw, animacje i flagi `Water` z `tiles.json`; `game` wczytuje mapę i podaje `sim` teren, a `render` wygląd zapisany.
- Przy przekątnych i brakujących parach generator i edytor rysują maski; mapy oryginału wyglądają jak zapisano.
- Sprawdzone testem na danych: maski Gradient są białe, więc AND z kaflem nie zmienia koloru; alfa klatek animacji ma tylko wartości 0 i 255.
- Otwarte: domyślny rodzaj maski do oceny wizualnej; światło interpolowane dwuliniowo, a alfa rogów w trójkątach (porównanie z Remake'iem przy mapie oryginału).
