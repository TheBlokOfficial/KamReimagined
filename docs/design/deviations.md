# Rejestr zmian względem oryginału

Zasada: **ta sama gra w odczuciu.** Zmieniamy mechaniki i technologię, ale nie dodajemy treści wymagających nowej grafiki.
Każda świadoma zmiana zachowania gry względem KaM / KaM Remake trafia tutaj.

| # | Obszar | Oryginał | Reimagined | Powód | Status |
|---|---|---|---|---|---|
| 1 | Teren | Gotowe kafle przejść (np. piach+ziemia: róg / krawędź / ćwiartka) | Oryginalne kafle przejść i maski Remake'a tam, gdzie kafla brak. Rodzaj terenu w wierzchołkach, kompozycja w shaderze. Mapy oryginału wyglądają identycznie | Dowolne połączenia rodzajów w nowych mapach i generatorze, gładsze przejścia | Przyjęte (ADR-0004) |
| 3 | Skala mapy | Maks. 256×256 | Do 1024×1024 (pathfinding hierarchiczny, render w chunkach) | Większe mapy | Proponowane |
| 4 | Model siatki | ID kafla + rogi per kafel + warstwy (niejednoznaczne) | Logika (jednostki, domy, obiekty, przechodniość) na kaflach. Dual grid tylko dla rodzaju terenu i wysokości; flagi kafla z 4 rogów, w cache | Jedno źródło prawdy rodzaju, brak niezgodnych rogów. Widoczne w edytorze: malowanie rogów zamiast wybierania kafli | Przyjęte (ADR-0004) |
| 2 | Symulacja | Floaty + kontrola tylko stanu RNG | Fixed-point + hash pełnego stanu | Pewny determinizm, wykrywanie desynców | Proponowane (ADR-0002) |
| 5 | Teren: układy przekątne rogów | Przekątne układy rogów (A=D lub B=C) spłaszczane do wariantu „3 rogi”, przez co jeden róg jest tracony | Przekątne układy rysowane maską, bez spłaszczania | Dokładność wyglądu (D-2 z przeglądu terenu) | Przyjęte (ADR-0004) |
| 6 | Teren: szum na krawędziach | Maski przejść bez szumu | Opcjonalny szum na krawędziach masek dla par bez oryginalnego kafla | Propozycja dla nowych i generowanych map (D-4) | **Propozycja, czeka na decyzję użytkownika** (domyślnie: bez szumu) |
| 7 | Teren i sprite'y: skalowanie tekstur | KaM (2000): 1:1 bez skalowania. Remake: skalowanie z filtrowaniem (tryb niepotwierdzony) | **Sharp bilinear** (pixel-art AA): wnętrze teksela jednolite jak przy nearest, wygładzony tylko pas ok. 1 piksela ekranu na granicy tekseli. Płynny zoom; przy zoomie całkowitym kamera przyciągana do pełnych pikseli ekranu, więc obraz jest identyczny z nearest | Ostre teksele bez nierównych rozmiarów i migotania przy niecałkowitym zoomie i przesuwaniu kamery; zgodne z teselowym cieniowaniem (#8) | Przyjęte (decyzja użytkownika, sesja 3) |
| 8 | Teren: rozdzielczość cieniowania | KaM (2000): kafel 32×32 wyświetlany 1:1, więc gradient światła i zaciemnienie krawędzi mapy wypadają na piksele tekstury. KaM Remake przy wysokiej rozdzielczości liczy gradient na pikselu ekranu, więc jest gładki, „wysokiej rozdzielczości” | Światło i zaciemnienie krawędzi mapy kwantyzowane **per teksel** kafla: jasność stała w obrębie każdego teksela 32×32, liczona w jego środku (interpolacja dwuliniowa z rogów), niezależnie od rozdzielczości i zoomu. Tę samą zasadę proponujemy dla mgły wojny (do potwierdzenia w jej ADR-ze) | Wierność odczuciu oryginału z 2000 r. zamiast artefaktu skalowania w Remake'u. Spójny pikselowy styl | Przyjęte (decyzja użytkownika, sesja 3) |

Kandydaci do omówienia: multiplayer (reconnect, obserwatorzy), generator map, natywne rozdzielczości i skalowanie UI, paleta kolorów graczy.
