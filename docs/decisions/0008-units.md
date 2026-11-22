# ADR-0008: Jednostki: dane, stan w symulacji, wstawienie z misji, render

- **Status:** Accepted (2026-10-20)
- **Data:** 2026-10-20
- **Poziom decyzji:** D2

## Kontekst
Mapy kampanii mają gotowe jednostki, grupy wojska i zwierzęta (`SET_UNIT`, `SET_GROUP`). Pierwszy krok: po wczytaniu
misji stoją tam, gdzie w KaM Remake, z tym samym kierunkiem, klatką, flagą grupy, kolorem i kolejnością rysowania.
Bez ruchu, zadań, głodu i walki, ale model przyjmuje je bez przebudowy. Zachowanie i liczby:
[unit-placement.md](../research/kam-remake/unit-placement.md), [unit-render.md](../research/kam-remake/unit-render.md),
[sprites-units.md](../research/kam-remake/sprites-units.md). Przegląd: [reviews/units.md](../archive/reviews/units.md).
Encje: [ADR-0002](0002-simulation-core.md) pkt 4–9. Wzorzec: [ADR-0007](0007-houses.md).

## Decyzja

1. **Dane typu jednostki:**
   - `assets_src/units/units.json`: typy ze stałym `id` (`sim::UnitType`), kluczem, rodzajem (`citizen`, `warrior`,
     `animal`), numerem rekordu `unit.dat`, id skryptu `SET_UNIT` i `SET_GROUP` (dwie osobne numeracje, oba opcjonalne),
     przechodniością (`walk`, `wolf`, `fish`, `crab`), typem grupy wojska (flaga) i poprawkami statystyk
     `{field, from, to}` stosowanymi tylko wtedy, gdy plik ma wartość `from` (inaczej ostrzeżenie).
   - Sekcja `render` tego pliku: klatki stojące per kierunek, offsety flagi per typ grupy i kierunek, progi stadiów ryby.
   - `unit.dat` (`data::readUnitDat`): statystyki i pętle animacji. Sloty 28–29 (machiny) i 38–40 pomijamy.
2. **Stan w `sim`:**
   - Jedna `Pool<Unit>` dla ludzi i zwierząt: typ, właściciel (`kNatureOwner` dla zwierząt), kafel, kierunek
     (N..NW), `animStep`, kondycja, HP, `fishCount`, grupa, akcja i zadanie jako warianty POD (na start `Stay`
     i brak zadania). Postęp ruchu między kaflami dojdzie z ADR-em ruchu.
   - `animStep` jest stanem `sim`, bo zależy od historii akcji. Start: klatka stojąca kierunku.
   - `Pool<Group>`: właściciel, kierunek, jednostek w rzędzie, `bornTick`, lista członków w kolejności (chorąży =
     `members[0]`). Klatka flagi = `tick − bornTick`, bez licznika inkrementowanego co tick; `bornTick` grup z misji
     daje klatkę 1 w pierwszym ticku gry, jak `fTicker` Remake'a (unit-placement.md, uzupełnienie O6).
   - Zajętość: per kafel slot jednostki + 1 (0 = wolny). Cache pochodny z puli: bez zapisu i hasha, odbudowa przy
     wczytaniu, w debug porównanie z przebudową. Od ADR-0009 pkt 1 liczona z kafla zarezerwowanego `next`, obok
     cache wierzchołków przekątnych.
   - Przechodniość: cache flag per kafel (`walk`, `wolf`, `fish`, `crab`) z czystej funkcji kafla i jego otoczenia
     (flagi rogów z danych kafli, obiekt, wysokość, blokada kafla). `WalkConnect`: ID obszaru z flood filla po
     8 sąsiadach, przekątna tylko bez blokady przekątnej w obiekcie wspólnego rogu; 0 = nieprzechodni lub wyspa
     jednokaflowa. Oba pochodne, bez zapisu. Reguły: unit-placement.md, uzupełnienia O1–O2.
   - `World::insertUnit` i `World::insertGroup` wstawiają atomowo i pilnują niezmienników „zajętość ⇔ pula”
     i „`unit.group` ⇔ `group.members`”. Nie walidują miejsca.
   - Snapshot do interpolacji według ADR-0002 pkt 8; wstawienie ustawia `kNoInterpolate`.
3. **Reguły rozstawienia** są czystymi funkcjami `sim` (posłużą też rekrutacji i rozkazom): spirala offsetów
   (`GetPositionFromIndex`; 51 w rozstawieniu, 256 w rozkazach, [ADR-0009](0009-movement.md) pkt 6), szyk grupy (`GetPositionInGroup2`) z całkowitą macierzą obrotu zamiast trygonometrii,
   wyszukanie miejsca (w mapie, przechodnie dla typu, wolne, ten sam `WalkConnect` co kafel żądany).
4. **Wstawienie z misji:** jeden przebieg importu w kolejności komend pliku, z roboczą siatką zajętości
   i przechodniością przeliczaną po zmianach domów, więc jednostka postawiona wcześniej odrzuca późniejszy dom,
   a późniejsza widzi dom.
   - `SET_UNIT`, `SET_GROUP`, `SET_UNIT_BY_STOCK`, `SET_UNIT_FOOD`, `SET_GROUP_FOOD`. Jednostka bez miejsca nie
     powstaje (ostrzeżenie w logu, jak Remake). Błędne parametry (brak kierunku, 0 w rzędzie, typ spoza tabeli):
     ostrzeżenie i pominięcie komendy.
   - Kondycja początkowa z `RandomStream` (domena `MapInit`, podmiot = numer komendy) z rozkładem Remake'a:
     `1350 + (27·n + 50) / 100`, `n ∈ 0..2000`. Inna sekwencja niż Park-Miller Remake'a jest wewnętrzna.
   - Przechodniość importu liczy wysokości 0..100 jak Remake. Zgodność z przechodniością `World` pilnuje test
     kampanii (te same flagi i `WalkConnect` w obu skalach), nie asercja w `World`: drogi misji powstają po
     jednostkach, więc jednostka może stać na kaflu, który droga lub spłaszczenie potem zablokowały, jak w Remake'u.
   - Wynik: listy jednostek i grup w kolejności pliku; `game` wstawia domy, potem jednostki i grupy.
5. **Render:**
   - Listę jednostek i flag buduje `game` z widoku `World` i snapshotu (tu wejdzie filtr mgły wojny).
   - Wspólna lista sprite'ów obejmuje archiwum `Units` obok Trees i Houses; renderer przyjmuje listę archiwów.
   - Klucz sortowania w 1/5 px (obiekty i domy: dotychczasowy klucz × 5). Jednostka: z klatki stojącej bieżącej
     akcji, bez wysokości terenu. Flaga: klucz chorążego ∓ 0,01 kafla (za jednostką dla SE, S, SW, W).
   - Kolejność przy remisie jak w Remake'u: obiekty mapy, potem dla każdego gracza jednostki, flagi, domy, na końcu
     zwierzęta; jeden sort stabilny po całej liście.
   - Wysokość: interpolacja dwuliniowa z 4 wierzchołków w punkcie stóp (inaczej niż domy).
   - Klatka: `Step[animStep mod Count]` akcji; ryba: akcja ze stadium `fishCount`. Krok `-1` nie rysuje niczego.
   - Kolor drużyny z maski bez progu id z domów; zwierzęta bez koloru. Cienie z `Units_a.rxx`. Instancja sprite'a
     bez nowych pól.

## Rozważone alternatywy

| Opcja | Dlaczego nie |
|---|---|
| Hierarchia klas jednostek (jak Remake) | ADR-0002 pkt 7: dane + warianty POD, trywialny zapis i hash. |
| Bit zajętości zamiast slotu | Ruch, walka i wybór myszą pytają „kto stoi na kaflu”. |
| Siatka zajętości w zapisie i hashu | Jest funkcją pozycji jednostek; hash puli wystarcza. |
| Licznik flagi inkrementowany co tick | `bornTick` daje tę samą fazę bez zapisu co tick. |
| Jednostki wstawiane w `sim` po imporcie domów | Jednostka przed domem w pliku nie odrzuciłaby domu jak w Remake'u. |
| Rozstawienie tylko w imporcie | Druga implementacja przy rekrutacji i rozkazach. |
| `WalkConnect` później | Członkowie grup stawaliby po drugiej stronie rzeki, ryby powstawałyby na lądowych żądaniach. |
| Odtworzenie Park-Millera z ziarnem 4 | Sekwencja zależy od wcześniejszych wywołań przy wczytaniu; ADR-0002 pkt 5 odrzuca RNG Remake'a. |
| Klucz sortowania w całych pikselach | 0,01 kafla to 0,4 px: flaga remisowałaby z chorążym. |

## Konsekwencje
- Mapy kampanii pokazują jednostki, oddziały z flagami i zwierzęta na pozycjach z Remake'a.
- Luki pierwszego kroku, do roadmapy: `SEND_GROUP` i rozkazy, ruch zwierząt, głód, przypisanie obywateli do domów,
  myśli, zaznaczenie, pasek HP.
- Pomiar na 148 misjach kampanii: 94074 jednostki (w tym 11671 zwierząt), 6392 oddziały; 25 jednostek bez miejsca,
  9 stoi na kaflach zablokowanych potem przez drogi misji (jak w Remake'u).
- Zapis jednostek obejmuje akcję i zadanie od początku; ADR ruchu dopisuje pola postępu i warianty akcji.
