# Notatki o mechanikach (od użytkownika)

Wiedza o tym, jak gra działa i co w niej przeszkadzało. Źródło: rozmowa 2026-10-18. Kolejne research'e uzupełniają ją o liczby z kodu.

## Jednostki i ruch
- **Jednostki chodzą po kafelkach.** Obiekty (drzewa, rośliny) i zwierzęta ambientowe są rysowane na wierzchołkach.
  Trzeba to zweryfikować w kodzie i ewentualnie skorygować model „dual grid” w [terrain.md](terrain.md).
- **Wojsko:** sterowane myszką, łączone w grupy (np. 16 jednostek na jedno kliknięcie), potrafi przejść z jednego końca mapy na drugi.
- **Cywile** (tragarze, budowniczy, pracownicy): poruszają się głównie po drogach, najkrótszą ścieżką przez postawione drogi.

## Przechodniość i budowa
- **Kafel jest nieprzechodni**, gdy:
  - stoi na nim budynek;
  - różnica wysokości między wierzchołkami kafla jest zbyt duża (za stromo).
- **Odstęp budynków:** dwa budynki muszą być oddzielone co najmniej jedną kratką.

## Problemy oryginału (kandydaci do usprawnień)
| Problem | Przyczyna | Kierunek usprawnienia |
|---|---|---|
| Masakryczne korki przy 100–200 tragarzach | Każdy idzie do **najbliższego** magazynu, który ma towar; zwykle jest jeden magazyn | Wybór źródła po koszcie: odległość + obciążenie magazynu/kolejka + zatłoczenie trasy |
| Na drodze szerokiej na 2 kratki wszyscy idą jedną stroną | Ścieżka matematycznie najkrótsza, bez względu na to, kto już na niej stoi | Koszt kafla zależny od zatłoczenia (bieżący ruch / jam meter), preferencja pasa (ruch prawostronny na szerokich drogach) |
| Brak alternatywnych tras | Pathfinding nie rozkłada ruchu | Okresowe przeliczanie tras z uwzględnieniem ruchu, rozkład na równoległe drogi |

Każde z tych usprawnień po akceptacji trafia do [deviations.md](deviations.md).
