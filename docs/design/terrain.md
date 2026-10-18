# Teren, siatka świata i skala mapy

> Status: szkic. Szczegółowy projekt powstanie jako ADR-0004 po researchu (lista na końcu).

## Obserwacje z oryginału (screeny edytora i debugu KaM Remake r16397)
- **Etykieta na środku kafla:** `ID-rotacja-[C]-8`, np. `37-0-C-8`.
  - `C` pojawia się na części kafli; to prawdopodobnie kafel **postawiony ręcznie** (edytor ma opcję „Zastąp płytki dodane ręcznie”).
  - Ostatnia liczba (8) jest nieznana, może to poziom blendowania.
- **Terrain Kinds:** każdy kafel pokazuje **własne** 4 rodzaje terenu w swoich rogach (np. 0, 34, 35, 215).
  To prawdopodobnie ID kafla reprezentującego dany rodzaj.
  Wspólny wierzchołek sąsiednich kafli dostaje więc 4 osobne wpisy, które mogą się nie zgadzać. Stąd niejednoznaczność.
- **Wysokość:** osobny tryb debugu pokazuje wartość w wierzchołkach.
- **Obiekty** (drzewa, rośliny, kamienie, gałęzie) i **zwierzęta** (wilki itp.) stoją i poruszają się **na wierzchołkach** siatki, nie na środkach kafli.
- **Pędzel terenu w edytorze:**
  - ~30 rodzajów w 6 grupach: trawy, piach/mieszane, bagno/woda, śnieg/lód, kamień/góry, złoża/lawa;
  - 6 rodzajów masek przejść: brak, Soft1–3, Straight, Gradient;
  - rozmiar pędzla, kształt (koło/kwadrat);
  - opcje: „Losowe elementy”, „Zastąp płytki dodane ręcznie”, „Obiekty na teren”, „Napraw pędzle”.
- **Paleta płytek:**
  - wszystkie kafle oryginału (z dziurami), w tym ręczne przejścia: brzegi wody, wodospady, krawędzie gór, złoża, drogi;
  - pod spodem duży blok przejść **dodanych przez Remake** (trawa/piach/śnieg/ziemia);
  - opcje: rotacja i „Losowy kierunek”.
- **Paleta obiektów:** numerowane obiekty, pędzel z gęstością, wiek drzew, „Zastąp obiekty”.
- **Kolory graczy:** 27 slotów w edytorze.
- **Panel debug** (warto mieć podobny):
  - nakładki: ID terenu, rodzaje, nakładki, wysokość, jam meter, ID obiektów, wiek drzew i pól, tile lock, właściciel, jednostka na kaflu i wierzchołku;
  - render: animacje, oświetlenie, cienie, warstwy 1–3, siatka;
  - gra: prędkość ×300, pauza i savepoint przed tickiem N, własny seed.

## Kluczowy wniosek: logika żyje na wierzchołkach, grafika na kaflach („dual grid”)
Jednostki, obiekty i zwierzęta zajmują wierzchołki, a tekstury rysuje się na kaflach pomiędzy nimi.
Przyjmujemy to jako zasadę modelu:

- **Komórka logiczna = wierzchołek siatki.** Przechowuje rodzaj terenu, wysokość, obiekt, przechodniość, zajętość, właściciela, mgłę wojny.
- **Kafel graficzny = kwadrat między 4 wierzchołkami.** Jego wygląd jest **w całości wyliczany** z rodzajów terenu jego 4 rogów (klasyczny *dual-grid autotiling*).
- Każdy wierzchołek ma **jeden** rodzaj terenu. Niezgodność rogów sąsiednich kafli jest niemożliwa z definicji.
- Przechodniość, możliwość budowy i zasoby (kamień, złoto…) wynikają z rodzaju terenu wierzchołka (właściwości rodzaju w danych), a nie z ID kafla.

## Zasady renderowania terenu
1. **Oryginalna grafika ma pierwszeństwo.** Z `tiles.json` budujemy tabelę: rodzaje w 4 rogach (z rotacjami) → lista oryginalnych kafli.
   - Kafel jednolity losuje wariant deterministycznie (hash pozycji).
   - Kafel przejściowy używa oryginalnego kafla przejścia, jeśli taki istnieje.
2. **Blend proceduralny tylko jako wyjątek** tam, gdzie oryginał nie ma kafla. Używa oryginalnych masek Soft/Straight/Gradient.
3. **Graf dozwolonych przejść:** edytor i generator nie stawiają obok siebie rodzajów bez ręcznego przejścia i wstawiają teren pośredni. Kombinacje 3+ rodzajów są eliminowane u źródła.
4. **Opcjonalne nadpisanie wariantu kafla** (odpowiednik „płytki dodanej ręcznie”). Dozwolone tylko warianty zgodne z rogami.
5. **Wysokość i cieniowanie w vertex shaderze:** przesunięcie Y, rozjaśnianie wzniesień i przyciemnianie dolin według formuły z oryginału.
6. **Konwersja oryginalnych map:** rodzaj wierzchołka wybieramy z 4 sąsiednich kafli (głosowanie, przy remisie priorytet rodzaju). Raport konwersji wskazuje miejsca niejednoznaczne.

## Skala mapy: do 1024×1024
Remake ma limit 256×256 i według dyskusji na jego GitHubie większe mapy miały problemy z wydajnością. Cel: **512×512, docelowo 1024×1024** (to 16× więcej komórek niż 256²).

| System | Wymaganie |
|---|---|
| Pamięć | 1024² ≈ 1 mln wierzchołków. Dane per wierzchołek w zwartych tablicach SoA (kilkanaście–kilkadziesiąt B, czyli dziesiątki MB). Mgła wojny ~1 MB na gracza. |
| Pathfinding | **Hierarchiczny:** podział na chunki (np. 32×32), graf portali między chunkami (HPA*), A* tylko lokalnie. Spójność obszarów (flood fill) jako szybki test osiągalności. Inkrementalna aktualizacja tylko zmienionych chunków (budowa, drogi). Deterministyczne rozstrzyganie remisów. |
| Grupy wojsk | Rozważyć flow fields dla wielu jednostek z tym samym celem. |
| Logistyka | Koszt trasy tragarzy z grafu hierarchicznego (drogi), bez pełnego A* dla każdej oferty. |
| Render | Teren w chunkach z osobnymi buforami i cullingiem. Przebudowa tylko zmienionych chunków. |
| Symulacja | Aktualizacje „co N-ty kafel” (wzrost roślin itp.) przeliczone tak, by tempo było niezależne od rozmiaru mapy. |
| Współrzędne | `u16` na oś; fixed-point pozycji z zapasem na 1024. |

## Research potrzebny przed ADR-0004
- Potwierdzić, czy w Remake'u komórka logiczna (jednostki, przechodniość) to wierzchołek, czy kafel, oraz jak liczona jest przechodniość z kafli.
- Znaczenie `C` i ostatniej liczby w etykiecie, rodzaje wyświetlane jako liczby (0/34/35/215).
- Pokrycie tabeli przejść: które pary i kombinacje rogów mają oryginalne kafle.
- Formuła oświetlenia i cieni wzgórz w `KM_RenderTerrain`.
- Woda, lawa i animacje przy przejściach.
- Co dokładnie było wąskim gardłem przy dużych mapach w Remake'u (wątki na GitHubie).
