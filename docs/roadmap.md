# Roadmapa

Co trwa, co dalej i co czeka na decyzję właściciela projektu. Fazy 0 (pierwszy obraz), 1 (świat z misji) i 2 (wojsko)
są zamknięte, trwa faza 3, gospodarka. Rzeczy zauważone, ale jeszcze nie zaplanowane, są w [backlogu](backlog.md),
a decyzje w [rejestrze ADR-ów](decisions/README.md). Stan faz zmienia tylko właściciel projektu.

## Gospodarka

Etapy G1 ([ADR-0015](decisions/0015-economy-g1.md)), G2 ([ADR-0018](decisions/0018-economy-g2.md)) i G3
([ADR-0019](decisions/0019-economy-g3.md)) są zamknięte: towary, tragarze i magazyn, budowa domów i dróg oraz
wszystkie łańcuchy produkcji. Jedyne znane odstępstwo G3 to dojrzałe pole z misji gotowe do zbioru od razu (#36).

G4, czyli ludzie ([ADR-0020](decisions/0020-economy-g4.md), [notatka projektowa](design/economy-g4-people.md)), jest
zamknięty: szkoła, koszary z uzbrajaniem i punktem zbiórki, karczma, karmienie wojska, głód i śmierć głodowa, bąbelki
myśli i panel jednostki, wszystko przypięte scenariuszami ze zmierzonymi tickami. Odstępstwa G4 to #37, #38 i #40.
Jedyna reguła bez scenariusza to „od 2430 karczma nic nie podaje”, bo głodna jednostka nie może do niej dojść.

G5 ([ADR-0021](decisions/0021-economy-g5.md), [notatka projektowa](design/economy-g5-market-panel.md)): projekt gotowy
(rynek w wersji Remake'a, dystrybucja z kartą proporcji, statystyki, pełny panel domu). Przycisk szczegółowych
statystyk jest wycięty (#41). Rynek zostanie później przebudowany, G5 się na to nie przygotowuje.

Rynek działa od początku do końca (sesja 104): tabela proporcji, stan i komendy, strona rynku w panelu, dostawy do
rynku z limitem 10 w drodze, oferty wyjścia, wymiana, anulowanie i rysowanie rynku w świecie (korpus, budowa i
najliczniejszy towar). Ramki wyboru towaru na stronie rynku to zastępcze kolorowe obwódki, bo nie znalazłem
oryginalnego sprite'a. W sesji 105 doszła strona statystyk (trzecia zakładka) z licznikami domów i jednostek oraz
słownik scenariuszy rynku.

**Znaleziony błąd:** zapis i wczytanie gry z działającym handlem na rynku nie jest deterministyczne (hash po wczytaniu
różni się od ciągłej gry). Przez to scenariusze rynku (5b) czekają na poprawkę.

**Czeka na sprawdzenie w grze:** postaw rynek, wybierz towary, ustaw ilość, tragarze przynoszą towar i pojawia się
wynik, anulowanie odsyła towar do magazynu, rynek i jego towar są widoczne na mapie. Strona statystyk: postaw dom,
widać `+1`, po ukończeniu liczba; szkolenie podnosi liczbę jednostek przy ukończeniu nauki; pusty warsztat bez
pracownika zmienia liczbę jednostki na pomarańczową.

**Następny krok:** poprawka zapisu rynku, potem scenariusze rynku (5b).

| Etap | Zakres | Research | |
|---|---|---|---|
| G1 | Towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu | E1–E11, E17, E18 | ✓ |
| G2 | Budowa: plan domu, robotnicy, plac budowy, drogi i pola, menu budowy | E12–E15 | ✓ |
| G3 | Pozostałe łańcuchy produkcji | E16, E23 | ✓ |
| G4 | Ludzie: szkoła, koszary, głód, karczma, myśli | E19–E21 | ✓ |
| G5 | Rynek, dystrybucja, statystyki, pełny panel domu | E22, E24, E25 | ▶ |

Numery E odsyłają do [inwentarza researchu](design/economy-recon/remake-inventory.md).

Kolejka G5 w kolejności realizacji (pliki i zależności w notatce, §8). Przed każdym slice'em sim idzie slice mapujący.

| Slice | Cel | |
|---|---|---|
| 1 | Narzędzie i tabela proporcji rynku, test par | ✓ |
| 2a, 3 | Rynek: stan i komendy, strona rynku | ✓ |
| 2b, 4 | Rynek: dostawy, wymiana, anulowanie, rysowanie rynku | ✓ |
| 14a | Statystyki: liczniki domów (przed kolejką, bez zależności) | ✓ |
| 15 | Statystyki: strona (para z 14a) | ✓ |
| 5a | Rynek: słownik scenariuszy | ✓ |
| — | Poprawka: zapis i wczytanie rynku | ▶ |
| 5b | Rynek: scenariusze | · |
| 6a, 6b | Tryb dostaw: komenda, przycisk (dostawa, zamknięty) | · |
| 7 | Tragarze w drodze, źródło magazyn i koszary | · |
| 8a | Reguły przyjmowania per typ domu | · |
| 8b | „Zabierz” (czeka na właściciela) | · |
| 9a, 9b | Tryb dostaw: słownik i scenariusze | · |
| 23, 24 | Flagi przyjmowania: magazyn, koszary (w tym rekruci) | · |
| 10, 11 | Dystrybucja: tabela i komenda, strona proporcji | · |
| 12 | Szum ofert wg proporcji, przypadek A | · |
| 13a, 13b | Dystrybucja: słownik i scenariusze | · |
| 25 | Przełącznik towaru w warsztacie zbroi | · |
| 14b | Statystyki: liczniki jednostek | ✓ |
| 16 | Statystyki: klik | · |
| 17a, 17b | Statystyki: słownik i scenariusze | · |
| 18, 19, 20 | Zamknięcie dla pracownika, reakcja pracownika, kontrola paneli | · |
| 21 | Tryby drwala (czeka na właściciela) | · |
| 22a, 22b | Słownik i scenariusze: pracownik, drwal, panel | · |

## Czeka na właściciela

- Karczma na TSK20: misja ją blokuje, a odblokowuje dopiero skrypt misji, który działa dopiero w fazie 4. Czy wcześniej
  dodać namiastkę (tabelę odblokowań misji w danych)?
- Tryb dostaw „zabierz” (slice 8b) i tryby drwala, tylko ścinanie i tylko sadzenie (slice 21), w
  [kierunkach produktu](design/product-directions.md).
- Decyzja o [odstępstwach szturmu](design/combat-recon/storm-collision.md).
- Termin sesji przeglądu kodu (niżej).

## Przegląd kodu

Ostatni przegląd kodu: `c45fb84`. Część poprawek z niego jest wciąż otwarta
([sesja 45](sessions/2026-10-27-combat-review.md)). Nieprzejrzany zakres `c45fb84..main` to około 23 tys. dodanych
linii w `src`. Ta sesja napisze też testy logiki z §10 i §11 notatek produkcji i logistyki G1.

## Dalej

Faza 4 to grywalna misja: warunki zwycięstwa, skrypty, AI i mgła wojny. Faza 5 to pełna gra z menu, zapisem z UI,
dźwiękiem i kampanią. Później edytor map i multiplayer. AI i edytor to odstępstwa #10 i #11 w
[deviations.md](design/deviations.md).
