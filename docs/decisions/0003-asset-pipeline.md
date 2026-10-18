# ADR-0003: Pipeline zasobów i własny format

- **Status:** Accepted (2026-10-18, rewizja 3)
- **Data:** 2026-10-18
- **Poziom decyzji:** D2

## Kontekst
- **Eksport z KaM Remake** daje grafikę jako `.rxx`, `.rxa` albo tysiące plików PNG, a dane domów i jednostek także jako CSV. Formaty: [data-formats.md](../research/kam-remake/data-formats.md). Inwentarz plików i źródeł: [asset-inventory.md](../research/kam-remake/asset-inventory.md).
- **Formaty Remake'a są niewygodne:** sprite'y mają numery zamiast nazw, animacje są opisane w osobnych binarnych `.dat`, część danych jest zahardkodowana w kodzie, a teren to gotowe kafle przejść (np. piach+ziemia w wariantach róg / krawędź / ćwiartka).
- **Plany:** chcemy zmieniać mechaniki i teren (blendowanie, generowanie świata, natywne rozdzielczości), ale bez nowej grafiki.

## Decyzja (proponowana)
Trzy warstwy, każda z jasną rolą:

| Warstwa | Gdzie | Format | Rola |
|---|---|---|---|
| **Import** | poza repo (instalacja KaM Remake, ścieżka jako argument) | surowe `data\sprites\*.rxx` (+ `*_a.rxx`), `data\defines\*.dat`, `tiles.json`, `.fntx`, `.libx`, `sounds.dat`, mapy | Jednorazowe źródło. Tylko narzędzie importu czyta formaty Remake'a. |
| **Źródła** | `assets_src/` w repo (Git LFS dla binariów) | PNG + JSON, uporządkowane semantycznie | Prawda o zasobach: czytelne, edytowalne, porównywalne w diffach. |
| **Runtime** | `build/…/data/*.pak` (generowane, nie w repo) | Własny pakiet: atlasy + binarny indeks | To, co ładuje i dostarcza gra. Szybkie ładowanie, kilka plików. |

1. **Importer** (`tools/asset_import`): surowe pliki instalacji KaM Remake → PNG sprite'ów, maski i JSON z pivotami. Katalog instalacji podaje się jako argument; ścieżki użytkownika nie zapisujemy w repo. Eksport PNG/TXT/CSV **nie** jest wejściem importera: służy jako zestaw testowy (porównanie sprite'ów i pivotów) oraz do szybkich prototypów. Sprite'y dostają nazwy semantyczne, np. `units/serf/walk/n/03.png` zamiast `Units #1234`. Animacje i statystyki z `unit.dat`, `houses.dat`, `mapelem.dat` trafiają do naszych JSON-ów definicji, razem z wartościami zahardkodowanymi w Remake'u.
2. **Układ źródeł:** `assets_src/{units,houses,trees,terrain,gui,fonts,sfx,music,text,maps}/`. Każda encja ma swój katalog z grafikami i jednym plikiem definicji.
3. **Cooker** (`tools/asset_cook`, krok builda): `assets_src/` → atlasy (pakowanie, padding, osobny atlas masek drużyn) + indeks → `*.pak`. Gra nigdy nie czyta PNG ani formatów Remake'a.
4. **Teren:** nie kopiujemy gotowych kafli przejść. Importer wydziela **tekstury bazowe** każdego rodzaju terenu (piach, ziemia, trawa…) i **maski przejść**. Mapa przechowuje **rodzaj terenu w wierzchołkach** (rogach kafli), a blendowanie robi shader (tablica tekstur + maski + szum). Dowolne połączenia rodzajów działają bez ręcznie robionych kafli, co upraszcza generowanie świata. Oryginalne mapy konwertujemy przez `CornersTerKinds` z `tiles.json`. Źródłem kafli jest `Tileset.rxx` (surowy plik jest kanoniczny; eksport PNG wystarcza jako skrót, importer może czytać oba). Szczegóły w osobnym ADR-ze terenu.
5. **`.rxa` pomijamy.** Klatki interpolowane można odtworzyć później we własnym pipeline, jeśli będą potrzebne. Wersja HD z instalacji Steam (`hd\data\gfx\res\*.rx`) to możliwe przyszłe źródło; poza zakresem tego ADR-a, format wymaga sprawdzenia.

## Rozważone alternatywy
- **Używać `.rxx` w runtime na stałe:** najszybciej daje efekt, ale wiąże nas z numeracją i układem Remake'a, utrudnia zmiany i nie rozwiązuje problemu terenu. Odrzucone jako docelowe; może posłużyć jako tymczasowy skrót w prototypie loadera.
- **PNG bezpośrednio w runtime:** tysiące plików i wolne ładowanie. Odrzucone; PNG zostają wyłącznie źródłem.

## Konsekwencje
- Pierwsze narzędzie do napisania to importer surowych `.rxx` → `assets_src/`. Potrzebna jest mapa „numer sprite'a → nazwa semantyczna”. Eksport daje tylko część nazw (bez kierunku i numeru klatki, GUI jako literały), więc pełną mapę wyciąga agent `kam-researcher` z tabel animacji w `unit.dat`, `houses.dat`, `mapelem.dat`. To zadanie badawcze przed importerem.
- `assets_src/` w Git LFS. Przed pierwszym pushem sprawdzamy rozmiar i limit LFS.
- Cooker jest częścią builda, więc gra zawsze dostaje spójne paczki.
