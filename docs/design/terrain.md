# Teren: wymagania i kierunek

> Status: szkic. Szczegółowy projekt powstanie jako ADR-0004 po researchu (lista na końcu).

## Jak to działa w oryginale
- **Siatka kafli** (komórka 40 px na ekranie), **wysokość w wierzchołkach** (u8, zakres KaM 0..100).
- **Głębia przez wysokość:** wyższy wierzchołek jest przesuwany na ekranie w górę o `height / 33,333`, więc siatka się deformuje.
- **Cieniowanie:** wyższe miejsca są rozjaśniane, doliny przyciemniane, a jasność jest interpolowana po kaflu. Formuła do potwierdzenia.
- **Wygląd kafla = ręcznie narysowany kafel z tilesetu** (597 sztuk) z rotacją. Część z nich to **przejścia między konkretnymi parami terenów**, narysowane przez grafików. Dla wielu par (np. piach–ziemia, śnieg–piach) takich kafli nie ma.
- **KaM Remake** łata braki, nakładając na kafel bazowy do 3 warstw z **maskami generowanymi przy ładowaniu**. Warstwa należy do wybranych rogów. Efekt jest generyczny i odstaje od oryginalnych przejść.
- **Niejednoznaczność modelu Remake'a:** ten sam stan opisują jednocześnie:
  - ID kafla bazowego (z którego `tiles.json` wyprowadza rodzaje terenu w rogach, `CornersTerKinds`)
  - warstwy z własnymi rodzajami i przypisaniem do rogów
  - flagi (np. `isCustom`)

  Te same rodzaje terenu można więc zapisać na kilka sposobów, a „jaki teren jest w rogu” trzeba wnioskować.

## Zasady dla Reimagined
1. **Jedno źródło prawdy: rodzaj terenu w wierzchołku.** Mapa przechowuje dla każdego wierzchołka **rodzaj terenu** i **wysokość**.
   Wygląd kafla jest **wyliczany** i nigdy nie jest zapisywany jako niezależna dana.
2. **Oryginalna grafika ma pierwszeństwo.** Z `tiles.json` budujemy **tabelę przejść**: kombinacja rodzajów w 4 rogach (z rotacjami) → lista oryginalnych kafli, które ją rysują.
   - Kafel jednolity (4 takie same rogi) losuje deterministycznie (hash pozycji) jeden z wariantów danego terenu.
   - Kafel przejściowy bierze oryginalny kafel przejścia, jeśli dla tej kombinacji istnieje.
3. **Fallback tylko tam, gdzie oryginał nie ma kafla:** blend proceduralny na oryginalnych maskach. To jawnie oznaczony wyjątek, a nie zasada.
4. **Graf dozwolonych przejść.** Z tabeli przejść wynika, które pary terenów mają ręczne przejścia. Edytor i generator świata pilnują sąsiedztwa: gdy dwa rodzaje nie mają przejścia, automatycznie wstawiają teren pośredni (np. trawa → ziemia → piach), tak jak robiłby to grafik.
   Kombinacje 3+ rodzajów na jednym kaflu są wtedy rzadkie albo eliminowane u źródła, a nie „blendowane na siłę”.
5. **Opcjonalne nadpisanie wariantu:** pole „wariant kafla” na wypadek, gdy autor mapy chce konkretny oryginalny kafel. Jest to wybór spośród kafli zgodnych z rogami, więc nie łamie zasady 1.
6. **Wysokość i cieniowanie w vertex shaderze** według formuły z oryginału. Sprite'y biorą wysokość interpolowaną w swojej pozycji, a kolejność rysowania to algorytm malarza po Y stóp.
7. **Konwersja oryginalnych map:** `CornersTerKinds` kafla bazowego daje rodzaje w rogach, a warstwy Remake'a nadpisują swoje rogi. Wynik to nasz model wierzchołkowy.

## Research potrzebny przed ADR-0004
- **Pokrycie tabeli przejść:** które pary i kombinacje rogów mają oryginalne kafle, a których brakuje (z `tiles.json`).
- **Znaczenie etykiet w narzędziu debug Remake'a:**
  - etykieta na środku kafla `84-1-8` to prawdopodobnie ID kafla – rotacja – ?;
  - turkusowe liczby w wierzchołkach (31–48, zmieniają się płynnie, siatka wygina się zgodnie z nimi) to **najpewniej wysokości**, a nie ID terenu. Do potwierdzenia.
- **Formuła oświetlenia i cieni wzgórz** w `KM_RenderTerrain`.
- **Woda i lawa:** jak animacje łączą się z przejściami.
