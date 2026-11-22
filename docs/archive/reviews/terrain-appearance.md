# Design review: wygląd terenu (przed ADR-0006, przyjętym 2026-10-18)

Przedmiot: [ADR-0006](../../decisions/0006-terrain-appearance.md) (Accepted), realizacja ADR-0004 pkt 6–11.
Sprawdzone twierdzenia: [terrain-render-layers](../../research/kam-remake/terrain-render-layers.md),
[terrain-mask-sprites](../../research/kam-remake/terrain-mask-sprites.md),
[terrain-mask-selection](../../research/kam-remake/terrain-mask-selection.md),
[terrain-addn-conversion](../../research/kam-remake/terrain-addn-conversion.md), [map-file](../../research/kam-remake/map-file.md),
[deviations.md](../../design/deviations.md) #5, #7, #8, tabela modułów w [overview.md](../../architecture/overview.md).

## 0. Najważniejsze wnioski

1. Główny kierunek ADR-u jest dobry i lepszy niż rozwiązanie Remake'a. Składanie warstw w shaderze zamiast 580
   wygenerowanych sprite'ów, wygląd zapisany obok wyliczanego i wygląd poza `sim` zostają bez zmian.
   Twierdzenia o obserwowalnym zachowaniu (wzór alfy rogów, przekątna NW–SE, kolejność baza → animacje → warstwy,
   źródło animacji wg ścieżki VBO, flaga `Water` i brzeg −1, siatka X×Y wierzchołków) zgadzają się z researchem.
2. **Dwie luki blokują implementację.** (B1) Typ `TileLook` i tłumaczenie `genInfo` muszą leżeć w `data`, bo czytnik
   `.map` w `data` nie może zależeć od `render`. (B2) Brak reguły dla kafli z rogiem `Custom` (wodospady, mosty, kafle
   specjalne): po edycji sąsiedniego wierzchołka wyliczony wygląd zamieniłby taki kafel na kafel 0.
3. Najważniejsza zmiana wnętrza (zalecana): ważność zapisanego wyglądu liczyć z porównania z rodzajami rogów z chwili
   wczytania, a nie unieważniać go zdarzeniem. Stan prezentacji sterowany strumieniem `TerrainDirty` gubi zmiany, gdy
   render nie konsumuje zdarzeń (przewijanie replayu, zminimalizowane okno), i wymaga osobnego zapisu w save'ach.
4. Dwa odstępstwa widoczne dla gracza nie mają pełnej nazwy w rejestrze: alfa rogów liczona per teksel (wpis #8 mówi
   tylko o świetle i zaciemnieniu krawędzi) oraz układy z 3–4 rodzajami, w których Combo Remake'a gubi róg (wpis #5
   mówi tylko o przekątnych).

## 1. Tabela werdyktów

| # | Element ADR-0006 | Klasa | Werdykt | Uzasadnienie (skrót) |
|---|---|---|---|---|
| E1 | `TileLook` jako opis (baza id+rot, `blendingLvl`, ≤3 warstwy: rodzaj, maska 0..19, rot, rogi) | Internal | **keep** + B1 | Opis jest kompletny względem `RT` i `genInfo`. Nie kopiuje ID wygenerowanych sprite'ów. Typ musi być w `data` (B1). |
| E2 | Wygląd zapisany vs wyliczony, poza `sim` | Internal (efekt Obs) | **keep** (model), **replace** (mechanizm unieważniania) | Model jest słuszny. Unieważnianie zdarzeniem zastąpić porównaniem z rodzajami z wczytania (P1). |
| E3 | Wyliczanie z rogów: Combo, potem warstwy wg `TER_KIND_ORDER` | Observable (nowe mapy, edytor) | **keep** + doprecyzowanie | Zgodne z §5 researchu selekcji. Brakuje: reguły dla 3–4 rodzajów, rotacji z hasha, korekt Combo (minus = +180°, lawa), rogów `Custom` (B2). |
| E4 | Tabele Remake'a w `assets_src/terrain/*.json`, czytniki w `data` | Internal | **keep** | Dane w plikach, zgodnie z CLAUDE.md. Research zaleca wyciąganie skryptem (30×30×3), nie ręcznie. |
| E5 | Tekstura danych per kafel + tablica tekstur, jeden przebieg | Internal | **keep** | 8 MB przy 1024², aktualizacja prostokątami, brak batchowania per warstwa. Lepsze niż 4 przebiegi i immediate mode Remake'a. Układ bitów do przypięcia (P5). |
| E6 | Warstwa: kolor `BASE_TERRAIN`, alfa R maski (Gradient: A), wspólna rotacja | Observable | **keep** + test | Zgodne z `KM_ResSprites:1832-1847`. Remake robi **bitowe AND**, nie mnożenie. Równoważność zachodzi tylko, gdy kafle bazowe mają A=255, a RGB maski Gradient = 255 (P6). |
| E7 | Alfa rogów: wzór `1 − lvl/15`, trójkąty NW–SE, wartość w środku teksela | Observable | **keep** + wpis w rejestrze | Wzór i przekątna zgodne z `RT:545-577,709`. Próbkowanie per teksel to odstępstwo od Remake'a (tam per piksel ekranu). Wpis #8 tego nie obejmuje (P3). |
| E8 | Interpolacja: alfa rogów w trójkątach, światło (#8) dwuliniowo | Observable | **open** | Remake interpoluje oba w tym samym `GL_TRIANGLE_FAN`. Pytanie: czy dwuliniowe światło w #8 to świadoma decyzja? Jeśli nie, użyć trójkątów w obu (O4). |
| E9 | Animacje: klatka z ticku, źródło wg ścieżki VBO, pod warstwami, bez alfy rogów | Observable | **keep** | Zgodne z `RT:323-373`, terrain.md §4 (`AnimStep` +1/tick). Do przypięcia: `Anims` = 0 zostaje 0, a nie −1. |
| E10 | Źródło ticku animacji: numer ticku `sim` | Internal (efekt Obs) | **replace** (tani) | Render dostaje `animTick` od `game`. W grze to tick `sim`, w edytorze własny licznik 10/s. Unika zamrożenia wody w edytorze bez ticku `sim` (P8). |
| E11 | Światło wody: flaga `Water` bazy kafla, którego NW jest wierzchołkiem; ×1,3 + 0,1; brzeg −1 | Observable | **keep** | Zgodne z `KM_Terrain.pas:4557-4569`. Brzeg w naszych współrzędnych: wierzchołki x∈{0,W}, y∈{0,H}. |
| E12 | Mapy oryginału: X×Y wierzchołków → (X−1)×(Y−1) kafli, wysokość `round(h·17/10)` | Observable | **keep** | Zgodne z map-file §6. |
| E13 | Rodzaje z `ADDN/TILE` lub `GenerateAddnData` w `data` | Internal | **keep** + P4, P7 | Funkcja czysta, w dobrym module. Brak: normalizacji ostatniego wiersza i kolumny (Custom/Grass) oraz podziału, kto liczy `TileOverride` przy round-tripie. |
| E14 | Pierwszeństwo wyglądu z `sim` (`TileOverride`, `deposit`, `fieldStage`, nakładki) nad zapisanym | Observable | **open** | ADR-0006 tego nie wymienia, a ADR-0004 pkt 4 i 6 to zakładają. Kopalnia kamienia na mapie oryginału zmienia wygląd kafla z zapisanym wyglądem (P2). |
| E15 | Ścieżka legacy (rev ≤ 10745, surowe ID 4998..5445) | Internal | **open** | Wzór jest tylko wywiedziony z kodu. Pytanie: czy któraś z 148 map kampanii ma rev ≤ 10745? Jeśli żadna, odłożyć (O3). |
| E16 | Rogi jako 4 bity na warstwę | Internal | **keep** (opcja O1) | Działa. Format pliku (2 bity właściciela na róg) jest zwięźlejszy i wyklucza dwa właścicielstwa jednego rogu. |

Wynik: keep 11 (E1, E3, E4, E5, E6, E7, E9, E11, E12, E13, E16), replace 2 (E2 mechanizm, E10), open 3 (E8, E14, E15).

## 2. Obserwowalne: co ADR zachowuje i co trzeba przypiąć

### 2.1 Zgodność z Remake'iem

| Twierdzenie ADR | Research | Zgodne? |
|---|---|---|
| bity rogów 0 NW, 1 NE, 2 SE, 3 SW | `KM_TerrainTypes.pas:14-18` | tak |
| `blendingLvl = 0` wyłącza alfę rogów | `RT:716-719` | tak |
| 20 masek = 5 rodzajów × 4 obrazy | mask-sprites §1 (typy 5–7 i Extra to aliasy) | tak. Tłumaczenie `genInfo` musi przejść przez tabelę aliasów, bo odczyt akceptuje typy 1..7 |
| kafel i maska obracane razem, bez obrotu przy generacji | mask-sprites §3, `:1835-1837` | tak |
| animacja: baza, a bez niej pierwsza warstwa z animacją `BASE_TERRAIN` (VBO) | `RT:366-372` | tak |
| warstwa `Custom` pominięta | `RT:713-714` (w Remake przerywa resztę mapy, to błąd) | tak, odstępstwo od błędu jest słuszne i niewidoczne na poprawnych mapach |
| światło wody i brzeg | `KM_Terrain.pas:4557-4569` | tak |

### 2.2 Odstępstwa widoczne dla gracza

| Odstępstwo | Nazwane? | Rekomendacja |
|---|---|---|
| Przekątne rysowane maską | tak, #5 | bez zmian |
| 3–4 rodzaje na kaflu: Remake (Combo) wybiera „połowę” i gubi róg (selection §2, `P:709`); ADR kieruje „pary bez Combo” do warstw, ale nie mówi wprost o 3+ rodzajach | **nie** | Doprecyzować pkt 3: Combo tylko dla kafli z dokładnie 2 rodzajami w układzie nieprzekątnym; 3+ rodzaje → warstwy. Rozszerzyć #5 na „układy, w których Combo gubi róg” |
| Brak Combo dla pary → maska (Remake: kafel bez zmian) | tak, #1 | bez zmian |
| Alfa rogów stała w obrębie teksela | **nie** (#8 mówi o świetle i krawędzi mapy) | Dopisać do #8 jedną frazę. Przy zoomie 1× różnica jest praktycznie żadna. |
| Głosowanie sąsiadów zastąpione rodzajem wierzchołka | tak, #4 | bez zmian |
| Animacja wg VBO, nie immediate | nie jest odstępstwem (VBO jest domyślna na PC) | bez zmian |

### 2.3 Testy przypinające oryginalne liczby

| Test | Wartości oryginalne |
|---|---|
| `cornerAlpha(lvl)` | lvl 15 → 0; lvl 8 → 0,4667; lvl 1 → 0,9333; lvl 0 → alfa rogów wyłączona |
| interpolacja w kaflu | punkt na przekątnej NW–SE zależy tylko od NW i SE; teksel (0,31) tylko z trójkąta NW-SW-SE |
| klatka animacji | `Anims[(t div Frames) mod n] − 1`, wartość 0 zostaje 0; dwie `AnimLayers` rysowane w kolejności J |
| źródło animacji | baza bez animacji + warstwa 0 bez animacji + warstwa 1 Water → animacja wody z rotacją warstwy 1 |
| światło wody | płaska woda → +0,1; `s` po clampie ×1,3 + 0,1 → clamp; brzeg → −1 bez względu na wodę |
| `genInfo` | `terKind<<10 \| sub<<8 \| maskKind<<4 \| maskType`; typy 5/6/7 i Extra → kanoniczne obrazy b..b+3 |
| rogi z pliku | bajt `corners` (2 bity właściciela na róg, 0 = baza) → bity per warstwa |
| rotacja | rot 1 = obrót 90° w prawo (lewy górny teksel ląduje w prawym górnym). Research oznacza kierunek jako wywiedziony ręcznie: sprawdzić na mapie kampanii z obróconą warstwą |
| Combo | ujemny wpis → +180°; lawa → +90°; przekątne bez tych korekt (dla nas nieistotne, bo przekątne idą maską) |
| `RandomTiling` | rozkład: kafel główny 5/6 + udział w liście; obrót losowy 0..3. U nas oba z hasha `(x, y, mapSeed)`, test na rozkład i stałość |
| obraz | wyrocznia CPU: sprite Remake'a złożony przez AND + alfa-over z interpolacją trójkątną (O2) porównany z odczytem bufora shadera dla wybranych kafli 5 map kampanii |

## 3. Wnętrze: czy lepsze od Remake'a

| Obszar | Remake | ADR-0006 | Ocena |
|---|---|---|---|
| Sprite'y przejść | 580 wygenerowanych sprite'ów, luka indeksu, tabele legacy | maska + kafel w shaderze | lepsze: zero kopii, brak zależności od N sprite'ów `Tileset.rxx` |
| Przebiegi | baza VBO, warstwy immediate, animacje, światło, cień osobno | jeden przebieg | lepsze: stała liczba draw calli na chunk |
| Model wyglądu | ID kafla jako stan terenu, rogi i warstwy niejednoznaczne | rodzaj w wierzchołku (sim), wygląd w prezentacji | lepsze: jedno źródło prawdy |
| Unieważnianie wyglądu | brak (ID kafla to stan) | zdarzenie zmiany rodzaju | **do zmiany** (P1) |
| Konwersja | w malarzu (`TerrainPainter`), zależna od kolejności pętli | czysta funkcja w `data`, deterministyczny tie-break | lepsze |

Nic w ADR-ze nie kopiuje wnętrza Remake'a bez potrzeby. Z Remake'a zostają tylko tabele danych (`Combo`,
`RandomTiling`, `TER_KIND_ORDER`, maski), a to są liczby obserwowalne.

## 4. Granice modułów i determinizm

| Kwestia | Stan w ADR | Ocena |
|---|---|---|
| Gdzie jest typ `TileLook` | „`render` dostaje `TileLook`” (Konsekwencje), ADR-0004 pkt 5: „`render` posiada `TerrainAppearance`” | **B1.** `data` → `core` tylko. Czytnik `.map` w `data` wytwarza wygląd zapisany, więc typ `TileLook`, rozpakowanie `genInfo` i legacy muszą być w `data`. `render` posiada **magazyn** (`TerrainAppearance`) i GPU, a nie typ. Funkcja `computeTileLook(corners, tables, hash)` jest czysta i bez GL, więc najlepiej też w `data` (testowalna bez kontekstu GL, dostępna dla edytora w `game`). |
| Kto liczy `TileOverride` z round-tripu (ADR-0004 pkt 11) | nie powiedziane | `data` nie zna `computeTileFlags` (`sim`). Składanie mapy: `data` parsuje i liczy rodzaje, `game` porównuje flagi z ID kafla (`tiles.json`) z `sim::computeTileFlags` i ustawia `TileOverride` w `sim`, a wygląd zapisany przekazuje do `render`. Dopisać jedno zdanie do pkt 9 (P7). |
| `render` czyta `sim` | dopuszczone tylko do odczytu | OK. Wysokości i rodzaje czytane, nic nie wraca do `sim`. |
| Determinizm | wygląd poza hashem stanu, hash wariantu `(x, y, mapSeed)` | OK. Wygląd jest funkcją (mapa, rodzaje, seed), więc replay odtwarza go bez zapisu. Float w shaderze i w świetle jest dozwolony, bo to nie stan symulacji. |
| `mapSeed` w render | nie powiedziane | `render`/`computeTileLook` potrzebuje seeda mapy. Przekazać jawnie przy tworzeniu magazynu. |

### 4.1 Ukryte sprzężenia

| Sprzężenie | Skutek widoczny | Jak zachować efekt bez sprzężenia |
|---|---|---|
| Wygląd zapisany unieważniany przez zdarzenie `TerrainDirty`, konsumowane przez render | Gdy render pominie zdarzenia (przewijanie replayu bez rysowania, okno zminimalizowane, wczytanie save'a w trakcie), kafel zachowa stary wygląd przy nowych rodzajach | P1: ważność liczona z porównania rogów z migawką rodzajów z wczytania. Bez stanu zależnego od strumienia zdarzeń. |
| Prostokąt `TerrainDirty` w wierzchołkach a aktualizacja tekstury kafli | Zmiana wierzchołka (x,y) zmienia kafle (x−1..x, y−1..y). Światło wierzchołka zależy od (x, y+1) i (x−1, y), a flaga `Water` od kafla (x,y) | Reguła rozszerzenia: prostokąt wierzchołków → kafle ±1 dla wyglądu, wierzchołki ±1 dla światła. Przypiąć testem (P9). |
| Klatka animacji = tick `sim` | Pauza i przyspieszenie gry działają jak w Remake'u (`AnimStep` +1/tick). W edytorze bez ticku woda stoi | P8: `animTick` jako parametr renderu. |
| Światło wody zależy od wyglądu (baza), nie od rodzaju | Zmiana wyglądu bez zmiany rodzaju (np. wyczerpanie złoża) może zmienić światło | To zachowanie Remake'a, zostaje. Prostokąt światła musi obejmować zmiany wyglądu, nie tylko wysokości. |
| Ostatni wiersz i kolumna wierzchołków: `GenerateAddnData` zostawia `Custom`, zapis `ADDN` Remake'a daje `Grass` | Flagi skrajnych kafli liczone z rogów byłyby błędne (U nas te wierzchołki należą do grywalnych kafli). Round-trip masowo dopisałby override na brzegu | P4: przy imporcie skopiować rodzaj z sąsiada wewnętrznego (lub wyprowadzić z ID kafla) przed round-tripem. Przypiąć testem (przypadek (f) z researchu konwersji). |

## 5. Luki blokujące implementację

| # | Luka | Minimalne domknięcie |
|---|---|---|
| B1 | Moduł typu `TileLook` i tłumaczenia `genInfo`/legacy | Jedno zdanie w pkt 1 lub Konsekwencjach: typ i tłumaczenie w `data`, magazyn i GPU w `render`. |
| B2 | Kafle z rogiem `Custom` (kafle specjalne: dokładność 5 w konwersji, ujemne wartości `ADDN`) | Reguła w pkt 2/3: kafel z co najmniej jednym rogiem `Custom` (lub z `TileOverride`) nigdy nie przechodzi na wygląd wyliczony. Zachowuje zapisany albo wygląd override'u. Bez tego edycja obok wodospadu daje kafel 0 (`Combo[Custom,·] = 0`). |

## 6. Propozycje według wpływu

| # | Propozycja | Priorytet | Wpływ | Koszt | Ryzyko |
|---|---|---|---|---|---|
| P1 | **Ważność zapisanego wyglądu z migawki rodzajów.** Przy wczytaniu zachować `loadedKinds` (1 B na wierzchołek, 1 MB przy 1024²). Zapisany wygląd kafla obowiązuje, gdy jego 4 rogi są równe `loadedKinds`, a inaczej obowiązuje wyliczony. Nie trzeba zdarzenia „wyczyść”, a save zapisuje tylko migawkę i wygląd (bez historii). Efekt uboczny: powrót rodzaju A→B→A przywraca oryginalny kafel (lepsze dla cofania w edytorze). Wymaga korekty słowa „czyści” w ADR-0004 pkt 8 dla wyglądu; `TileOverride` w `sim` bez zmian | zalecane | wysoki: usuwa całą klasę błędów stanu prezentacji | niski | niskie |
| P2 | Kolejność źródeł wyglądu: (1) wygląd z `sim` (`TileOverride`, etap `deposit`/`fieldStage` z tabeli danych), (2) zapisany, (3) wyliczony; potem nakładki. Szczegóły (1) po Q1/Q2, ale miejsce w kolejności teraz | zalecane | wysoki przy kopalniach i polach na mapach oryginału | niski (1 wiersz ADR) | niskie |
| P3 | Rejestr: rozszerzyć #8 o alfę rogów per teksel; rozszerzyć #5 o układy 3+ rodzajów; w pkt 3 wprost „Combo tylko dla 2 rodzajów w układzie nieprzekątnym” | zalecane | średni (zgodność z zasadą D3) | niski | brak |
| P4 | Normalizacja rodzajów ostatniego wiersza i kolumny przy imporcie + `Custom` z wartości ujemnych `ADDN` | zalecane | średni (flagi brzegu, liczba override'ów) | niski | niskie |
| P5 | Przypiąć układ `RGBA16UI` (64 bity): słowo 0 = baza 10 b + rot 2 b + `blendingLvl` 4 b; słowa 1–3 = warstwa: rodzaj 5 b (0 = brak) + maska 5 b + rot 2 b + rogi 4 b. Import sprawdza, że liczba kafli `Tileset` < 1024 | zalecane | średni (połowa pamięci względem RGBA32UI, test układu) | niski | niskie |
| P6 | Test importu: wszystkie kafle `BASE_TERRAIN` mają A = 255, a maski Gradient RGB = 255. Jeśli nie, w shaderze odtworzyć AND na całkowitych (`usampler`) albo upiec 5 obrazów Gradient × 29 rodzajów tylko dla tego rodzaju maski | zalecane | średni (poprawność piksela) | niski | niskie |
| P7 | Pkt 9: podział konwersji `data` (parsowanie, rodzaje, `TileLook`) / `game` (round-trip flag, `TileOverride` w `sim`, wygląd do `render`) | zalecane | średni (jasna implementacja) | niski | brak |
| P8 | `animTick` przekazywany do renderu przez `game` (gra: tick `sim`; edytor: własny licznik 10/s) | zalecane | niski–średni | niski | brak |
| P9 | Reguła rozszerzenia prostokątów zmian (wygląd ±1 kafel, światło ±1 wierzchołek) z testem | zalecane | średni (brak artefaktów na szwach) | niski | niskie |
| O1 | Rogi jako właściciel na róg (2 b × 4 = 8 b na kafel), jak w pliku. Wyklucza stan „dwie warstwy na jednym rogu” | opcjonalne | niski | niski | niskie |
| O2 | Wyrocznia CPU w testach: składanie wg Remake'a (AND, alfa-over, Gouraud) porównane z odczytem bufora | opcjonalne | średni (zabezpiecza regresje wyglądu) | średni | niskie |
| O3 | Ścieżkę legacy (rev ≤ 10745) wdrożyć dopiero, gdy test policzy mapy z takimi rewizjami | opcjonalne | niski | ujemny (mniej kodu) | niskie |
| O4 | Ujednolicić interpolację: światło też w trójkątach NW–SE (jak Remake), jeśli dwuliniowe w #8 nie było świadome | opcjonalne | niski (subtelne na kaflach siodłowych) | niski | niskie |

## 7. Pytania otwarte

| # | Pytanie | Do kogo | Blokuje |
|---|---|---|---|
| Q-A1 | Czy dwuliniowa interpolacja światła w #8 była świadomym wyborem, czy skrótem opisu? | użytkownik | nie |
| Q-A2 | Czy w edytorze Remake'a licznik `AnimStep` rośnie (czy woda się animuje)? | kam-researcher | nie (P8 działa w obu przypadkach) |
| Q-A3 | Ile z 148 map kampanii ma rev ≤ 10745 i czy `ADDN` w mapach rev 0 zawiera wartości ujemne? | test na danych | nie |
| Q-A4 | Czy kafle `BASE_TERRAIN` mają A = 255 i czy RGB masek 4989–4992 = 255? | test na danych (już w Konsekwencjach ADR) | nie, jeśli P6 |
| Q-A5 | Jak wyczerpanie złoża i etap pola zmieniają wygląd i rodzaje wierzchołków? | Q1/Q2 z ADR-0004 | tylko P2 (1) |
