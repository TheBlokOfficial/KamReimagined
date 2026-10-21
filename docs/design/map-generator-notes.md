# Edytor i generator map: notatki projektowe

> Status: **szkic z rozmowy z użytkownikiem (2026-10-21)**, bez decyzji technicznych. Kierunek:
> [deviations.md #11](deviations.md) (niedestrukcyjny stos warstw-generatorów, ręczne narzędzia jako wykończenie).
> Wymaga własnego formatu mapy ([roadmap.md](../roadmap.md), ustalenia architekta).

## Mapa jako przepis

- Plik mapy trzyma **intencje** („las o gęstości 70% w tym obszarze”, „tędy płynie rzeka”, „tu przeprawa”), seedy
  i ręczne poprawki. Kafle, drzewa i wysokości są **wynikiem** przeliczenia.
- Losowy generator i edytor to ta sama maszyna: generator wypełnia warstwy intencji automatycznie, edytor ręcznie.
  Losową mapę można więc potem poprawiać (przesunąć rzekę, powiększyć las).
- Pierwszy etap tego podejścia już istnieje: wygląd kafla wyliczany z rodzajów terenu w rogach
  ([ADR-0006](../decisions/0006-terrain-appearance.md)).

## Słownik elementów (z ręcznych map społeczności)

Ręczne mapy Remake'a pokazane przez użytkownika (ostatnia misja kampanii TSK, 4v4, FFA na 8, hybryda FFA/drużyny,
3v3 lewo–prawo) składają się z kilku typów elementów; losowe mapy Remake'a to szum bez nich.

| Element | Przykłady | Rola |
|---|---|---|
| Strefa | baza, twierdza, otwarte pole bitwy, sporny środek | gdzie się buduje lub walczy |
| Bariera | rzeka, przepaść, grzbiet skał, mur, fosa, morze | co oddziela strefy |
| Przejście | most, brama w murze, palisada nad przepaścią, przesmyk, bród | jak strefy się łączą |
| Kręgosłup | rzeka przez całą mapę (dzielnik drużyn albo oś centrum) | główna oś kompozycji |
| Widoczne drogi | ziemne ścieżki łączące przeprawy | graf połączeń narysowany na terenie |
| Kieszeń bazy | łuk gór lub lasu otwarty w stronę centrum | osłona bazy |
| Punkt orientacyjny | staw otoczony górami, fort w murach | czytelność, nazywalne miejsca |
| Kształt lądu | wybrzeże z plażą, wyspa | łamie prostokąt mapy |
| Ozdoba ze znaczeniem | wodospad na stopniu wysokości, delta, rozplecione strumienie | naturalność; płycizny dzielą wizualnie bez blokowania ruchu (do sprawdzenia, czy są przechodnie) |
| Ładunek | złoża z ilością, pola węgla, lasy, ryby | ekonomia i sprawiedliwość |

Most, mur z cegieł i palisada z desek nad przepaścią to kafle lub elementy mapy stawiane tylko w edytorze; gracz
ich nie buduje. Generator może je wstawiać bez nowej grafiki.

Symetria w dobrych mapach jest organiczna: podobna wartość stref, różne kształty.

## Kolejność generowania

1. **Szablon:** graf stref (starty, rozbudowa, sporny środek) i połączeń; krawędź ma typ przejścia, granica bez
   krawędzi ma typ bariery (podejście jak w generatorze losowych map Heroes 3).
2. **Rozmieszczenie:** pozycje stref (np. układ siłowy + Voronoi), opcjonalna symetria lustrzana lub obrotowa.
3. **Sieć ścieżek:** drzewo rozpinające + kilka pętli; samo drzewo nie daje flankowania ani objazdów.
4. **Bariery:** góry, rzeki i przepaście tam, gdzie ścieżek nie ma, wzdłuż granic stref.
5. **Wysokości:** pola odległości od grzbietów i ścieżek + szum zamaskowany strukturą, tania erozja; z progami
   przechodniości i zabudowy z [ADR-0004](../decisions/0004-terrain.md).
6. **Rzeki:** spływ w dół do jezior, morza lub krawędzi; w miejscu przecięcia ze ścieżką przeprawa.
7. **Ładunek:** zestaw surowców per start w pasmach odległości ścieżką, złoża sporne.
8. **Rodzaje terenu:** z wysokości, nachylenia i wilgotności, z dozwolonymi przejściami (TODO grafu przejść w ADR-0004).
9. **Lasy i obiekty:** maski wilgotności, z dala od ścieżek, polany; drzewa z próbkowania Poissona.
10. **Wygląd kafli:** ADR-0006.
11. **Walidacja:** połączenie startów (`WalkConnect`), raport sprawiedliwości, naprawa lub ponowne losowanie.

**Przejścia jako prefabrykaty:** generator najpierw wybiera miejsce przejścia, potem lokalnie dopasowuje teren
(prostuje i zwęża rzekę, wyrównuje brzegi), na końcu stawia most, bramę albo palisadę. Wodospad wymusza stopień
wysokości tam, gdzie rzeka przecina grzbiet. Dostępne orientacje kafli przejść ograniczają przebieg rzek w miejscu
przeprawy.

## Edytor: pędzle intencji

| Intencja | Narzędzie | Wynik |
|---|---|---|
| Las, łąka, bagno, góry | pędzel maski z gęstością | drzewa, kafle, wysokość |
| Rzeka, droga | krzywa (spline) z szerokością | koryto, brzegi, droga |
| Przeprawa | punkt na krzywej | most, bród, brama, palisada |
| Start gracza | znacznik | zestaw surowców startowych |
| Złoże | obszar + ilość | góra z rudą, pole węgla |
| Miasto przeciwnika (misje) | obszar + wielkość | domy z city plannera AI ([ai-notes.md](ai-notes.md)) uruchomionego w edytorze |
| „Nic tu nie generuj” | maska | czyste pole pod zabudowę |
| Ręczne poprawki | narzędzia jak w Remake'u | ostatnia warstwa, generatory jej nie nadpisują |

## Zasady techniczne

- **Stabilność przy edycji:** losowość warstwy jako `f(seed warstwy, x, y)` z licznikowego Philoxa w `core`, nie
  kolejne losowania ze strumienia. Zmiana w jednym miejscu nie tasuje reszty mapy; przeliczenie tylko brudnych chunków.
- **Wersjonowanie:** plik trzyma przepis (dla edytora) i wypieczony wynik (dla gry). Gra gra zawsze na wypieczonym;
  każda warstwa ma wersję swojego generatora. Inaczej poprawka generatora zmienia stare mapy i rozjeżdża multiplayer.
- **Konflikty poprawek:** poprawka ręczna, która po zmianie warstwy niżej przestaje pasować (drzewo w nowej rzece),
  jest pokazywana jako konflikt do rozstrzygnięcia. Opcja „zamroź warstwę” zamienia ją w stały wynik.

## Analiza terenu

Osobny moduł: regiony i przesmyki (podejście bibliotek BWTA i BWEM dla StarCrafta). Jeden moduł dla czterech
odbiorców:

1. nakładka w edytorze (regiony, przesmyki, ich szerokość);
2. raport sprawiedliwości;
3. AI (przesmyki, flanki, objazdy);
4. strojenie generatora: metryki policzone z plików `.map` dobrych ręcznych map i losowych map Remake'a (liczba
   regionów, szerokość przesmyków, liczba przepraw, długość rzek, udział otwartej przestrzeni, zamknięcie baz).
   Dobre mapy dają liczbowy cel.

Raport sprawiedliwości liczy:
- długości ścieżek dla **łańcuchów produkcji**, nie dla pojedynczych złóż (węgiel + żelazo → huta → kuźnia,
  węgiel + złoto → monety);
- powierzchnię pod zabudowę teraz i po wydobyciu kamienia;
- liczbę wejść do bazy.

Kamień to przeszkoda tymczasowa: analiza oznacza go osobno i przelicza regiony, gdy wydobycie otworzy przejście.

## Generator losowych map Remake'a (porównanie)

Konfigurator Remake'a: lokalizacje (liczba, promień ochronny, układ prostokątny/pionowy/poziomy/losowy), zasoby
(kamień, złoto, żelazo, zasoby początkowe), przeszkody (rozmiar, gęstość, zmienność, proporcje pustych gór złota
i żelaza, bagna, mokradeł, wody), krajobraz (rodzaje terenu, dwie warstwy „krok / limit”), wysokość (krok, zbocze,
wysokość terenu), obiekty (gęstość, lasy, drzewa), wymiary, ziarno. Interpretacja z UI, nie z kodu.

- Wszystkie parametry opisują ilości i szum, żaden relacje (co oddziela kogo, którędy się idzie).
- Wynik: równy zestaw surowców przy każdym starcie (zostaje u nas), przeszkody bez związku ze startami, brak rzek,
  dróg i przejść, brak hierarchii wizualnej.
- Zostaje: zestaw surowców per start z ilościami, promień ochronny, seed, rozmiar, podgląd minimapy z numerami
  startów, etykiety ilości surowców w edytorze.
- Oryginalny KaM (2000) nie miał generatora losowych map, więc nowy generator nie ma wzorca wierności; obowiązuje
  tylko zasada „bez nowej grafiki”.

Nasz konfigurator (ten sam styl okna): szablon (gracze, drużyny, układ, symetria + odchyłka), połączenia (liczba
dróg, szerokość przesmyków, typy przejść), bariery (rzeki / góry / przepaście, zamknięcie baz), centrum (sporne,
bogactwo), zasoby, krajobraz (biom, wodospady, ozdoby), szczegóły (odpowiedniki „krok / limit / zbocze”).

## Pierwszy wycinek (gdy temat ruszy)

1. Format: przepis + wypieczony wynik.
2. Jedna warstwa: pędzel lasu z seedem i stabilnością przy edycji.
3. Jedna krzywa: droga.
4. Warstwa gruntu pod kamieniem ([deviations.md #15](deviations.md)) jako mały samodzielny punkt.

## Do researchu

- Kafle i obiekty przejść: mosty, mury, palisady, wodospady (orientacje, przechodniość, jak się je składa).
- Przechodniość płycizn i cienkich strumieni.
- Węgiel: ilość per kafel, poziomy wyglądu.
- Kamień: spadek wysokości przy każdym wydobyciu, kafel po wydobyciu (zawsze trawa czy zależny od otoczenia),
  zachowanie oryginalnego KaM (2000).
- Góry złota i żelaza: czy zmieniają teren po wyczerpaniu.
- Znaczenie parametrów generatora Remake'a (niski priorytet: oczekiwania graczy, nie wzorzec).
