# Teren: wymagania i kierunek

> Status: szkic wymagań. Szczegółowy projekt powstanie jako ADR-0004 po researchu `KM_RenderTerrain`.

## Jak to działa w oryginale (z opisu użytkownika i researchu)
- **Siatka kafli** (komórka ma 40 px na ekranie). Wysokość jest zapisana **w wierzchołkach** (u8, zakres KaM 0..100).
- **Głębia przez wysokość:** wierzchołek wyższego terenu jest przesuwany na ekranie w górę o `height / 33,333`.
  Siatka się deformuje, więc wzgórza i doliny widać bez prawdziwego 3D.
- **Cieniowanie przez wysokość:** wierzchołki wyżej (i stoki zwrócone do światła) są **rozjaśniane**, a w dolinach **przyciemniane**.
  Jasność jest interpolowana po kaflu. Dokładną formułę (wysokość bezwzględna czy nachylenie względem sąsiadów) trzeba potwierdzić w `KM_RenderTerrain`.
- **Przejścia terenu:** gotowe kafle przejść albo maski generowane przy ładowaniu.

## Problemy oryginału do rozwiązania
1. **Nie da się zblendować trzech (i więcej) rodzajów terenu** w jednym miejscu.
2. Gdy przejście już występuje, tekstura jednego terenu bywa **ucięta na krawędzi kafla**.
3. Każda kombinacja rodzajów wymaga osobnego kafla albo maski (róg / krawędź / ćwiartka).

## Kierunek rozwiązania (Reimagined)
- **Rodzaj terenu w wierzchołkach:** każdy z 4 rogów kafla może mieć inny rodzaj, więc kafel blenduje **do 4 tekstur**.
- **Tekstury bazowe próbkowane w przestrzeni świata**, a nie per kafel. Tekstura jest ciągła ponad granicami kafli, więc nie ma uciętych krawędzi.
- **Wagi z rogów + maska/szum:** kształt przejścia (miękki, poszarpany, prosty) jest parametrem rodzaju terenu, a nie osobną grafiką.
  Maski przejść z oryginału mogą posłużyć jako tekstury szumu, żeby zachować charakter.
- **Wysokość i cieniowanie w vertex shaderze:** przesunięcie Y oraz jasność per wierzchołek według formuły z oryginału, z możliwością strojenia.
- **Spójność ze sprite'ami:** jednostki, budynki i obiekty biorą wysokość interpolowaną w swojej pozycji. Kolejność rysowania: algorytm malarza po Y stóp, jak w oryginale.
- **Konwersja starych map:** `CornersTerKinds` z `tiles.json` daje rodzaj terenu w rogach dla każdego oryginalnego kafla.
- **Generowanie świata** sprowadza się do pól: rodzaj terenu i wysokość w wierzchołkach + obiekty.

## Do ustalenia
- Formuła oświetlenia (research), cienie wzgórz (oryginał używa testu głębi).
- Animowana woda i lawa przy blendowaniu z innymi rodzajami.
- Priorytety rodzajów przy blendowaniu (np. woda zawsze „pod spodem”).
