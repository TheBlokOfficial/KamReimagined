# ADR-0009: Ruch jednostek: krok, szukanie ścieżki, interakcje, rozkazy grupy, zwierzęta

- **Status:** Accepted (2026-10-21)
- **Data:** 2026-10-21
- **Poziom decyzji:** D2

## Kontekst
Jednostki z misji stoją ([ADR-0008](0008-units.md)). Następny widoczny krok to ruch: zwierzęta wędrują, oddziały
z `SEND_GROUP` maszerują na start misji, jednostki mijają się i omijają przeszkody, a później gracz wydaje rozkazy.
Zachowanie i liczby: [unit-walk.md](../research/kam-remake/unit-walk.md),
[pathfinding.md](../research/kam-remake/pathfinding.md), [group-orders.md](../research/kam-remake/group-orders.md),
[animal-movement.md](../research/kam-remake/animal-movement.md). Przegląd z werdyktami per element, tabelami pól
i testami T1–T16: [reviews/movement.md](../archive/reviews/movement.md) (dalej „przegląd”). Model encji:
[ADR-0002](0002-simulation-core.md). Miękkie reguły rozgrywki są wymienne ([roadmapa](../roadmap.md), kierunki produktu).

## Decyzja

1. **Krok między kaflami** (przegląd §3):
   - `Unit` dostaje `next` (kafel zarezerwowany; postój: `next == tile`), `step` i `stepTotal` (`u16`) oraz
     `exchanging`. `step == stepTotal > 0` między tickami oznacza przybycie jeszcze nieprzetworzone; przetwarza je
     następna aktualizacja jednostki, która w tym samym ticku decyduje i robi pierwszy ruch nowego kroku.
   - Ticki kroku per typ liczone raz z `Speed` z `unit.dat`, całkowicie, half-even: `N = 240/S`, `D = 3384/(10·S)`,
     szturm `Ns = 160/S`, `Ds = 2256/(10·S)` (S = 24 → 10/14, S = 40 → 6/8). Stałe w `movement.json`.
   - Rezerwacja `next` i zwolnienie `tile` na początku kroku. `UnitOccupancy` jest pochodna od `next` (zmiana
     ADR-0008 pkt 2). Wierzchołek przekątnej w użyciu to drugi cache pochodny `VertexOccupancy`, zajęty, dopóki
     `tile ≠ next`. Oba bez zapisu i hasha, w debug porównywane z przebudową.
   - Pochodne bez pól: pozycja `Fixed` do snapshotu, `logicalTile()` (`next`, gdy `2·step ≥ stepTotal`).
   - Kolejność w aktualizacji jednostki: przybycie → akcja → nowy krok → ruch (`++step`, `++animStep`) → zadanie.
     Akcja przed zadaniem, więc chód utworzony przez zadanie w ticku T rusza w ticku T+1, jak w Remake'u; członek
     grupy z `SEND_GROUP` przejmuje rozkaz przed akcją i rusza w ticku 1.
   - Boczny slide przy wymianie jest tylko wizualny: tabela w sekcji `render` `units.json`, `sim` daje flagę
     `exchanging` w snapshocie, przesunięcie liczy `game`.
2. **Szukanie ścieżki** (przegląd §4):
   - Jeden A* w `sim` za interfejsem `Pathfinder` (`kr/sim/pathfinder.hpp`), czysta funkcja nad widokami `const`,
     bufory robocze w `World` ze znacznikiem generacji, bez stanu w zapisie. Bez nowego modułu.
   - Koszty Remake'a z danych: 10 prosto, 14 ukośnie, +15 za stojącą jednostkę, +200 za zajętego pracownika i +25 za
     zejście z drogi w trybie omijania, bez kar na kaflu celu; heurystyka oktylna `10·max + 4·min`.
   - Przekątna dozwolona poza `DiagonalBlocked` obiektu na wspólnym rogu: jedna funkcja `canStepDiagonal`, wydzielona
     z `walk_connect` i używana przez A*, `WalkConnect`, Steer i interakcje.
   - Przed A* dokładny test osiągalności przez `WalkConnect` (także dla celu z dystansem).
   - Remisy: całkowity porządek klucza kopca (bez zależności od struktury kopca), kolejność sąsiadów NW, N, NE, W, E,
     SW, S, SE. Kształt trasy przy remisach: pkt 8.
   - Trasa w `WalkAction` jako kody kierunków `u8` z indeksem.
   - Cache tras Remake'a porzucamy: trasa jest funkcją stanu, nie historii zapytań. Budżet węzłów na tick odrzucony,
     bo przesuwa start marszu. Wariant hierarchiczny (HPA* lub ALT) tylko dla map > 256, razem z
     [deviations.md](../design/deviations.md) #3; na mapach ≤ 256 zawsze dokładny A*.
3. **Interakcje przy zajętym kaflu** (przegląd §5): kolejność rozwiązań i progi Remake'a (czekanie bez licznika,
   pchnięcie, wymiana, popchnięty, unik, obejście, krok w bok, `Waiting`); każde rozwiązanie to jedna funkcja
   w stałej kolejności, progi w `movement.json`. Wagi `getOutOfTheWay` całkowite (×1000). `JamMeter` z leniwym
   zanikiem (wartość + epoka per kafel) zamiast skanu terenu. `fDoesWalking` Remake'a to predykat `tile == next`.
4. **Kolejność aktualizacji:** sekwencyjnie z natychmiastową rezerwacją: grupy, potem jednostki po slotach rosnąco,
   potem zwierzęta (fazy 4–5 ADR-0002). Remis o wolny kafel wygrywa niższy slot, niezależny od ręki, więc reguła K1
   z [przeglądu rdzenia](../archive/reviews/simulation-core.md) jest dla ruchu spełniona. Dwufazowe rozwiązywanie
   konfliktów odrzucone (przegląd §5.3).
5. **RNG:** domeny `Animal` (Steer) i `Unit` (wybór kafla przy pchnięciu i kroku w bok) z listy ADR-0002 pkt 5,
   dopisane do `RngDomain` jako `Animal = 2` i `UnitMove = 3`; `subject` = slot, jeden `RandomStream` na aktualizację encji.
6. **Rozkazy grupy** (przegląd §6):
   - `World::orderGroupWalk`, `Halt`, `Formation` jak `OrderWalk` Remake'a: wszyscy członkowie naraz, chorąży na
     miejscu 0, miejsce nieprzechodnie → najbliższe wolne ze spirali do 256 (`positionFromIndex` z głębokością
     parametrem). Grupa nie czeka na wolniejszych; korekta szyku co 7 ticków z fazy `tick − bornTick`, z limitem
     `Round(n^1,07·2,5)` liczonym w stałym przecinku; obrót po dojściu i `Stay(50)`.
   - Przydział członków do miejsc to czysta funkcja: koszt `Round(Sqr(10·octile))` całkowicie; do 25 członków
     dokładny solver z preferencją członków na swoich indeksach przy remisie, powyżej zachłanny algorytm Remake'a
     wiernie.
   - Rozkaz członka to zadanie `MemberOrderTask` (ADR-0002 pkt 7), nie pola klasy wojownika.
   - `SEND_GROUP` parsuje `game` przy imporcie misji i wywołuje `orderGroupWalk(..., OrderSource::Mission)` po
     wstawieniu domów, dróg, jednostek i grup, przed tickiem 1. Nie jest komendą, bo ta wykonałaby się tick za późno.
   - Komendy gracza i AI: `OrderGroupWalk`, `OrderGroupHalt`, `OrderGroupFormation` (append do `sim::Command`).
7. **Bramka rozkazów i miejsce na walkę** (przegląd §8): jedna funkcja `acceptsGroupOrder(GroupOrderContext,
   OrderSource)` w osobnym pliku; woła ją `sim` przy wykonaniu komendy i UI przez widok `World`. Reguła jak w Remake'u
   (melee w walce nie przyjmuje rozkazów gracza i skryptu, łucznicy tak, misja zawsze). `OrderSource` dla gracza i AI
   `sim` wyprowadza z kontrolera ręki. Gracz i AI mają w bramce te same uprawnienia; uprzywilejowana jest tylko
   misja. Do ADR-u walki `inFight` jest zawsze fałszem, a predykaty walki w ruchu
   (`combatHooks`: grupa w walce, widzi wroga, kontrola co 5 i 6 ticków) są puste. Odstępstwo „wyjście z wymuszonej
   walki” zmieni wtedy tylko tę bramkę, `canAbandon()` akcji walki i kontrolę wroga.
8. **Kształt trasy przy remisach:** jak w Remake'u na otwartym terenie: najpierw kroki proste, przekątne na końcu
   trasy, na przykład (5,2) → E, E, E, SE, SE i (2,5) → S, S, S, SE, SE
   ([pathfinding.md](../research/kam-remake/pathfinding.md), uzupełnienie L1). Mechanizm (komparator, reguła rodzica
   przy równym `g`, kierunek przeszukiwania) wybiera implementacja; test przypina te trasy i ich odbicia. Artefaktów
   kopca Remake'a bez decrease-key nie odtwarzamy: nasze trasy są zawsze optymalne. Zastąpione przez [ADR-0014](0014-astar-route-shape.md).
9. **Zwierzęta** (przegląd §7): `Stay` 10 ticków zablokowany, potem `Steer` bez celu: skręt z P = `min(k,10)/10`,
   wagi 6 (±45°) i 1, wymuszony przy zablokowanym kaflu; krok wspólny z chodem. Wejście na przekątną bez dodatkowego
   ticku, jak w r16397; tick bez ruchu tylko przy zawróceniu po przekątnej właśnie przebytej
   ([deviations.md](../design/deviations.md) #14). Pierwszy ruch zwierzęcia z misji w ticku 11. Zakleszczenie > 200 ticków → test
   „utknęło” → śmierć przez `VanishTask`, flagę `dying` i sweep, bez animacji. Człowiek za zwierzęciem czeka bez
   eskalacji.
10. **Dane i moduły:** `assets_src/units/movement.json` (sekcje `speed`, `pathCost`, `interaction`, `outOfTheWay`,
    `jam`, `walk`, `group`, `animal`, przegląd §9.2) czyta `data::readMovementRules` z walidacją zakresów. `sim`:
    krok, akcje `Walk`/`AbandonWalk`/`Steer`/`Stay`, zadania, cache, A*, interakcje, przydział, grupy, bramka,
    komendy. `game`: import `SEND_GROUP`, slide, później komendy z UI.

## Rozważone alternatywy

| Opcja | Dlaczego nie |
|---|---|
| Pozycja we floatach lub `Fixed` jako stan | ADR-0002 pkt 4; licznik całkowity daje dokładnie te same liczby ticków. |
| `StepsPerTile` wspólne dla wszystkich typów | Prędkości z `unit.dat` dają różne `N`/`D`; licznik musiałby być ułamkowy. |
| Zajętość od `tile` | Remake rezerwuje następny kafel na początku kroku; inaczej dwie jednostki wchodzą na ten sam kafel. |
| JPS lub kopiec Remake'a bez decrease-key | JPS ignoruje kary; kopiec Remake'a może dawać trasy nieoptymalne, a nasz klucz jest całkowitym porządkiem. |
| Cache tras jak w Remake'u | Kształt tras zależny od historii zapytań, cache w zapisie i hashu. |
| Osobny moduł pathfindingu | Czyta tylko widoki `sim`; zmiana grafu bez zysku. |
| Dwufazowe rozwiązywanie ruchu (intencje → rezolucja) | Interakcje mutują sąsiadów; przepisanie całej eskalacji bez widocznego zysku. |
| Kolejność aktualizacji Remake'a (ręce, od końca listy) | Przewaga niższej ręki w remisach (K1). |
| Optymalny przydział także powyżej 25 członków | Zmieniłby widoczny przydział dużych oddziałów. |
| `SEND_GROUP` jako komenda | Wykonałaby się na końcu ticku 1, tick później niż w Remake'u. |
| Bramka rozkazów tylko w UI (jak Remake) | Egzekutor komend jej nie sprawdza; w MP rozkaz przychodzi po wejściu w walkę. |
| Reguły walki rozproszone w ruchu | Decyzja o miękkich regułach: jedno miejsce na podmianę. |

## Konsekwencje
- Zmiany w istniejących decyzjach: ADR-0002 pkt 4 (zakres `step`); ADR-0008 pkt 2
  (zajętość od `next`, `VertexOccupancy`, pola akcji `Stay`, czyli zmiana formatu zapisu jednostek), pkt 3 (spirala
  do 256).
- Brak cache tras i remis o kafel rozstrzygany slotem zamiast ręki to zmiany wewnętrzne; ich skutek nie jest
  widoczny w grze jednoosobowej.
- Bramka sprawdzana w `sim` odrzuca w całości rozkaz, który dotarł po wejściu oddziału w walkę; Remake wykonuje go
  częściowo. Różnica widoczna tylko w MP z opóźnieniem: kandydat do deviations.md, implementacja w W7 po decyzji
  użytkownika.
- Poza tym ADR-em: drogi cywilów i `ReturnToWalkable` (ADR zadań), szturm i atak (ADR walki), zaznaczanie i UI
  rozkazów, kolejka żądań tras i wariant hierarchiczny (wydajność map > 256).
- Śledzenie celu-jednostki i `AbandonWalk` nie mają dziś wywołującego; wejdą z ADR-em walki.
- Wycinki implementacji: [roadmapa](../roadmap.md), sekcja „Następna sesja”.
