# ADR-0003: Pipeline zasobów i własny format

- **Status:** Accepted (2026-10-18, rewizja 4: 2026-10-20)
- **Data:** 2026-10-18
- **Poziom decyzji:** D2; źródło zasobów i brak publikacji to decyzja użytkownika (D3, sesja 9)
- **Zmieniony przez:** ADR-0004 (§4 teren), ADR-0033, ADR-0035

## Kontekst
- **Źródło:** instalacja KaM Remake zawiera całą grafikę oryginału (przetworzoną) i dodatki narysowane przez autorów
  Remake'a (śnieg na domach, ikony edytora, maski przejść, kafle). Oryginalna instalacja KaM nie jest potrzebna.
  Porównanie: [original-assets.md](../research/kam-remake/original-assets.md). Formaty:
  [data-formats.md](../research/kam-remake/data-formats.md), inwentarz: [asset-inventory.md](../research/kam-remake/asset-inventory.md).
- **Licencje:** grafika należy do TopWare i autorów Remake'a. Projekt jest prywatny i nie jest publikowany, więc
  zasoby mogą być dołączane do builda, ale nie trafiają do repozytorium.
- **Formaty Remake'a są niewygodne:** sprite'y mają numery zamiast nazw, animacje są w binarnych `.dat`, część danych
  jest zahardkodowana w kodzie Remake'a.
- **Zamrożenie:** gra nie może zmieniać wyglądu, gdy Remake wyda nową wersję.

## Decyzja

| Warstwa | Gdzie | Format | Rola |
|---|---|---|---|
| **Wejście** | instalacja KaM Remake poza repo (ścieżka w konfiguracji builda) | `data\Sprites\*.rxx` (+ `*_a.rxx`), `data\defines\*.dat`, `data\gfx\pal0.bbm`, `tiles.json`, `.fntx`, `.libx`, dźwięki, mapy i misje | Tylko importer czyta formaty Remake'a. |
| **Dane własne** | `assets_src/` w repo | JSON | Nasze pliki danych: definicje, reguły, wartości zahardkodowane w Remake'u. Bez grafiki i bez plików skopiowanych z Remake'a. |
| **Runtime** | `build/<preset>/…/data/` (generowane, nie w repo) | Własne paczki: atlasy, maski drużyn, indeks z nazwami semantycznymi | To, co ładuje gra i co trafia do instalacji. |

1. **Importer** (`tools/asset_import`) jest częścią projektu i krokiem builda: z instalacji Remake'a i `assets_src/`
   buduje paczki runtime. Uruchamia się, gdy paczek brak albo zmienił się importer, `assets_src/` lub ścieżka wejścia;
   da się go też uruchomić ręcznie. Opcja zrzutu PNG służy tylko do podglądu i testów.
2. **Ścieżka do Remake'a:** zmienna cache CMake `KR_KAM_REMAKE_DIR` (domyślnie ze zmiennej środowiskowej o tej samej
   nazwie). Ścieżki użytkownika nie zapisujemy w repo.
3. **Zamrożenie wersji:** importer sprawdza, że instalacja to wersja przyjęta za wzorzec (dziś r16397: rozmiary i sumy
   kontrolne czytanych plików, lista w `assets_src/`). Inna wersja przerywa import z komunikatem; zmiana wzorca to
   świadoma decyzja z aktualizacją listy.
4. **Nazwy semantyczne:** sprite'y dostają nazwy, np. `units/serf/walk/n/03`, zamiast numerów. Mapa „numer → nazwa”
   pochodzi z tabel animacji `unit.dat`, `houses.dat`, `mapelem.dat` ([sprites-houses.md](../research/kam-remake/sprites-houses.md) i pokrewne).
5. **Teren:** importer zachowuje oryginalne kafle (w tym przejścia i klatki animacji) oraz maski; szczegóły w
   [ADR-0004](0004-terrain.md).
6. **`.rxa` pomijamy.** Klatki interpolowane można odtworzyć później we własnym pipeline.
7. **Do czasu importera** gra czyta pliki Remake'a w runtime (skrót prototypu, [overview.md](../architecture/overview.md), „Ustalenia przekrojowe”).
8. **Mapy:** gra nie czyta plików Remake'a w runtime; wybrane mapy importer kopiuje do `Maps/` instalacji gry z listy w `assets_src/` ([ADR-0024](0024-main-menu.md)).

## Rozważone alternatywy
- **Import z oryginalnej instalacji KaM:** wymaga odtworzenia algorytmów packera Remake'a i nie daje dodatków
  Remake'a; Remake zawiera wszystko, czego potrzebujemy. Może wrócić, gdyby projekt miał być publikowany.
- **Zasoby po imporcie w repo (Git LFS):** limity LFS, cudza grafika na serwerach GitHuba; zbędne, skoro import jest
  krokiem builda.
- **Zasoby po imporcie w stałym katalogu obok repo:** dodatkowy stan do pilnowania i kopii zapasowych; build odtworzy
  je z instalacji Remake'a, a zamrożenie zapewnia sprawdzenie wersji.
- **`.rxx` w runtime na stałe:** wiąże nas z numeracją Remake'a. Zostaje tylko jako skrót prototypu.

## Konsekwencje
- Build gry wymaga instalacji Remake'a we wzorcowej wersji. Testy na prawdziwych danych używają tej samej ścieżki.
- Pierwszy importer obejmie to, co gra już czyta w runtime (teren, obiekty, domy), a potem jednostki, GUI, czcionki,
  dźwięki.
- Pliki danych w `assets_src/` opisują fakty (np. właściwości kafli) własnymi słowami i strukturą, a nie jako kopie
  plików Remake'a.
