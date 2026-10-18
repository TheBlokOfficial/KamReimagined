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

## Następna sesja (4)

Kolejność z zależnościami. Kroki w jednym punkcie idą równolegle. Każdy brief mieści się w ~150k tokenów.

1. **Czytniki `.dat` w `data`** (`cpp-implementer`, trzy osobne briefy lub jeden na wspólny wzorzec + dwa kolejne): `unit.dat`, `houses.dat`, `mapelem.dat` wg raportów sprite'ów. Każdy z testem na prawdziwych danych (`KR_KAM_REMAKE_DIR`), który sprawdza rozmiar, liczbę rekordów i pokrycie sprite'ów z raportu. Narzędzie zrzutu do JSON (`tools/dat_dump` albo tryb importera) pozwala zweryfikować otwarte pytania z raportów (kolejność kierunków, `walk_tool`/`walk_booty`, `ResProductionX`, `Step[]` obiektów statycznych).
2. **`tiles.json` i `.map` w `data` + prototyp konwersji map** (`cpp-implementer`), równolegle z 1. Algorytm dokładności z ADR-0004 pkt 11, pomiar round-tripu na mapach kampanii (Q3 z ADR-0004).
3. **Szkielet `sim`** (`cpp-implementer`, po review briefu przez architekta), równolegle z 1–2: `World`, fazy ticku, kolejka komend `(hand, seq)`, pule z `EntityId<T>`, `Archive` (save/load/hash) i hash hierarchiczny wg ADR-0002. Strażnik duplikatów kluczy RNG i `KR_RNG_TRACE`. Podzielić na dwa briefy: (a) World + komendy + pule, (b) Archive + hash.
4. **Research** (`kam-researcher`, równolegle): Q-T4 (kadencja logistyki) i Q-T5 (`f(tileIndex)`) z ADR-0002; Q6 (mgła wojny) z ADR-0004; Q-C5 (potwierdzenie rozkazu w MP).
5. **Importer `tools/asset_import`** po punkcie 1: `.rxx` + mapy nazw → `assets_src/`. Przed pierwszym pushem sprawdzić rozmiar i limit Git LFS.
6. Drobne: nity z review RNG (test `between` pełnego zakresu względem strumienia referencyjnego, `chance(num>den)`, `chance(num<0)`, komentarz o przekręceniu `drawCount`).

Decyzje użytkownika (D3, nie blokują): odstępstwa #6 (szum na krawędziach masek) i #7 (filtrowanie tekstur) w [deviations.md](design/deviations.md). Domyślnie jak w Remake'u.

Poza sesją 4: cooker, renderer terenu, pathfinding (ADR), mgła wojny (ADR).
