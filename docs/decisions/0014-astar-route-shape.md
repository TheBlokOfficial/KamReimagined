# ADR-0014: Kształt trasy A*: szukanie od jednostki i kopiec jak w Remake'u

- **Status:** Accepted
- **Data:** 2026-10-30
- **Decyduje:** orkiestrator (zob. [kontrakt](../../.claude/heliotrop/contract.md), sekcja User decisions)

## Kontekst
Trasa z A* ma widoczny kształt: które kafle idą najpierw proste, a które ukosy. Przy remisach kosztu wybór zależy od
kierunku szukania i od kolejności, w jakiej kopiec zdejmuje węzły. Remake szuka od pozycji jednostki do celu i używa
kopca binarnego bez zmniejszania klucza, więc jego trasy nie zawsze są optymalne.
[ADR-0009](0009-movement.md) pkt 8 przyjmował regułę „najpierw proste kroki, ukosy na końcu” i trasy zawsze optymalne,
bez odtwarzania artefaktów kopca. Ta reguła nie oddaje Remake'a: dla celu (-5,-2) Remake zaczyna od ukosów.
Zachowanie i ślady ręczne: [pathfinding.md](../research/kam-remake/pathfinding.md), sekcja L1b. Podstawa przeglądu:
[movement.md](../archive/reviews/movement.md), pozycje P4 i C1.

Wdrożenie: [pathfinder.cpp](../../src/sim/src/pathfinder.cpp), sesja 54
([raport](../archive/sessions/2026-10/2026-10-30-astar-shape-ranged-facing.md)); zatwierdzone w grze.

## Decyzja
Wyszukiwanie tras w `Pathfinder` działa tak:

1. **Kierunek:** szukanie od kafla jednostki do celu. Trasa powstaje przez odtworzenie rodziców od węzła końcowego
   i jest odwracana; zawiera kafel startu i kafel celu. Start jest rozwijany jako pierwszy (g = 0) i nie trafia do
   kopca. Start może być celem; wtedy trasa ma jeden kafel.
2. **Kolejność sąsiadów:** NW, N, NE, W, E, SW, S, SE. Przekątna zablokowana przeszkodą nie jest przechodnia.
3. **Koszt kroku:** 10 prosto, 14 po przekątnej, czyli `10·max(dx,dy) + 4·min(dx,dy)`. Kary i przechodniość bez
   zmian, dane według [ADR-0009](0009-movement.md) pkt 10.
4. **Heurystyka h:** odległość oktylna do najbliższej komórki celu (dla celu jednokaflowego do tego kafla).
   Remake liczy h do jednej komórki wybranej przy starcie (`fLocB`). Różnica jest wewnętrzna (Internal) i zostaje:
   h do najbliższej komórki nie przeszacowuje odległości do zbioru celu.
5. **Obsługa węzła:**
   - nowy przechodni sąsiad: ustaw rodzica, g = g(rodzica) + koszt kroku, oblicz h, wstaw do kopca;
   - nowy nieprzechodni sąsiad: zamknij, nie rozwijaj;
   - otwarty sąsiad, do którego prowadzi ścieżka o koszcie ściśle mniejszym niż jego g: zmień rodzica i g. Pozycja
     w kopcu się nie zmienia (brak przesiewania);
   - zamknięty węzeł nigdy nie jest otwierany ponownie;
   - koniec: gdy zdjęty z kopca węzeł jest celem; pusty kopiec oznacza brak trasy.
6. **Kopiec binarny min** w tablicy. Porównanie `less(a, b)` = `f(a) < f(b)`, gdzie f = g + h liczone z aktualnych
   wartości węzła. Bez drugiego klucza (np. numeru wstawienia).
   - Wstawienie: element na koniec; dopóki jest ściśle mniejszy od rodzica, rodzic schodzi w dół. Remis nie przesiewa.
   - Zdjęcie: zwracany korzeń; ostatni element na korzeń; zejście do liścia bez porównania z przenoszonym elementem,
     w każdym kroku wybór dziecka lewego, chyba że prawe istnieje i `less(lewe, prawe)` jest fałszem (remis wygrywa
     prawe dziecko); na liściu element przesiewany w górę jak przy wstawieniu.
   - Poprawa kosztu węzła otwartego nie rusza kopca. Węzeł zostaje na dawnym miejscu z niższym kluczem, więc węzły
     o wyższym f mogą być zdjęte przed nim.

## Rozważone alternatywy

| Opcja | Dlaczego nie |
|---|---|
| Szukanie od celu do jednostki, kolejność `(f, h, numer)` | Kształt trasy zależy od kierunku szukania; Remake szuka od jednostki, więc kształty z L1b by się nie zgadzały |
| Kopiec z leniwymi duplikatami i kluczem `(f, h, numer)` (pozycja P4 w [movement.md](../archive/reviews/movement.md)) | Trasy zawsze optymalne, ale kształt przy remisach inny niż w Remake'u; ta różnica jest powodem zmiany |
| Stała reguła „ukosy na końcu” (pozycja C1 w movement.md) | Remake tak nie zawsze robi: dla (-5,-2) ukosy są pierwsze ([pathfinding.md](../research/kam-remake/pathfinding.md), L1b) |
| Kopiec z przesiewaniem po poprawie kosztu (decrease-key) | Zmienia kolejność zdjęć i kształt tras; Remake tego nie robi |
| Heurystyka do jednej komórki z chwili startu (`fLocB`) | Różnica Internal; wybrana wersja nie przeszacowuje odległości do zbioru celu |

## Konsekwencje

- **Zyskujemy:** kształty tras przy remisach jak w Remake'u. Test
  [pathfinder_test.cpp](../../tests/sim/pathfinder_test.cpp) przypina 6 tras z L1b.
- **Tracimy:** trasa nie zawsze jest optymalna. Koszt trasy może być do ~5% wyższy od optymalnego; test kampanii
  sprawdza przedział [Dijkstra, 1,1·Dijkstra], zmierzone maksimum ok. 4,7%.
- **Zmiana wymaga zmiany ADR-u:** kolejność sąsiadów, komparator, sposób wstawiania i zdejmowania oraz heurystyka
  zmieniają trasy widoczne w grze. Każda taka zmiana wymaga aktualizacji tego ADR-u i testów kształtu.
- **Poza zakresem:** kary za zajęte kafle i pasy (`unitPenalty`, `lane` w `pathfinder.cpp`) nie są objęte tym ADR-em.
- **Otwarte (TODO):**
  - liczba rozwiniętych węzłów repliki nie zgadza się z liczbą zdjęć w ręcznych śladach L1b, trasy się zgadzają;
    przyczyna nieustalona;
  - wpływ różnicy h z pkt 4 na kształt tras do domów (cel wieloskopowy) nie został zmierzony;
  - [ADR-0011](0011-combat.md) pkt 13 opisuje zasiew A* z komórek domu i h do startu, czyli poprzedni kierunek
    szukania; wymaga korekty osobnym krokiem.
