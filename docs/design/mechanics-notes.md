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

## Surowce i teren (rozmowa 2026-10-21)
- **Węgiel** to pole na terenie (ciemna plama z miękkim brzegiem), nie góra. Potrzebny do przetapiania surowego złota
  i żelaza oraz do kucia zbroi, mieczy, tarcz, pik i kusz. W edytorze Remake'a ilość widać na etykiecie pola.
- **Kamień** to jedyna przeszkoda, która znika: każde wydobycie obniża wysokość i natężenie kamienia, aż zostaje trawa.
- **Most, mur z cegieł, palisada z desek nad przepaścią** to kafle lub elementy mapy stawiane tylko w edytorze;
  gracz ich nie buduje.
- Edytor Remake'a pokazuje ilość surowca na każdej górze i złożu.

## Problemy Remake'a: teren i mapy
| Problem | Przyczyna | Kierunek usprawnienia |
|---|---|---|
| Po wydobyciu kamienia zostaje płaskie podwyższenie, na którym nie da się postawić domu ani drogi (da się po nim przejść) | Jedna mapa wysokości: gra nie wie, jak wyglądał grunt pod kamieniem | Warstwa gruntu pod kamieniem, [deviations.md #15](deviations.md) |
| Losowe mapy wyglądają jak szum | Parametry generatora opisują ilości i szum, nie relacje (strefy, bariery, przejścia) | [map-generator-notes.md](map-generator-notes.md) |
| Mało jakościowych map ręcznych | Edycja kafel po kaflu jest pracochłonna | Edytor warstwowy, [deviations.md #11](deviations.md) |

## Problemy Remake'a: AI
| Problem | Kierunek usprawnienia |
|---|---|
| AI widzi cały świat mimo mgły wojny i atakuje wprost na bazę gracza | Percepcja przez mgłę, pamięć, zwiad: [ai-notes.md](ai-notes.md) |
| AI nie robi zwiadu (gracz wysyła zwykle jednego konia) | jw. |
| AI nie produkuje konnicy i nie umie nią grać; ludzie objeżdżają armię i atakują łuczników od tyłu, ustawiają piki jako osłonę | Mapa zagrożenia, manewry, wybór celu po kontrze: [ai-notes.md](ai-notes.md) |

## Problemy oryginału (kandydaci do usprawnień)
| Problem | Przyczyna | Kierunek usprawnienia |
|---|---|---|
| Masakryczne korki przy 100–200 tragarzach | Każdy idzie do **najbliższego** magazynu, który ma towar; zwykle jest jeden magazyn | Wybór źródła po koszcie: odległość + obciążenie magazynu/kolejka + zatłoczenie trasy |
| Na drodze szerokiej na 2 kratki wszyscy idą jedną stroną | Ścieżka matematycznie najkrótsza, bez względu na to, kto już na niej stoi | Koszt kafla zależny od zatłoczenia (bieżący ruch / jam meter), preferencja pasa (ruch prawostronny na szerokich drogach) |
| Brak alternatywnych tras | Pathfinding nie rozkłada ruchu | Okresowe przeliczanie tras z uwzględnieniem ruchu, rozkład na równoległe drogi |

Każde z tych usprawnień po akceptacji trafia do [deviations.md](deviations.md).
