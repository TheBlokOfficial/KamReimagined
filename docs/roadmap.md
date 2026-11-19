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

W sesji 106 naprawiony został zapis gry z rynkiem (wczytany świat tracił tabelę proporcji), rynek dostał scenariusze,
klik w ikonę domu na stronie statystyk przełącza kolejne domy tego typu i przesuwa widok, a tryb dostaw działa:
przycisk w panelu domu (dostawa albo zamknięty, zmiana po 1 s), tragarze w drodze do zamkniętego domu niosą towar
gdzie indziej, a zamknięta szkoła i koszary nie przyjmują nowych mieszkańców. Ratusz przyjmuje złoto najwyżej do 8 sztuk,
licząc to w drodze. Zamknięty magazyn nadal wydaje towary.

W sesji 107 tryb dostaw dostał scenariusze, a magazyn i koszary flagi przyjmowania: klik w towar na stronie magazynu
lub koszar zakazuje jego dostaw (czerwony trójkąt, Shift ustawia wszystkie), klik w pole rekrutów koszar zakazuje
przyjmowania rekrutów, a rekrut w drodze do takich koszar zawraca. Nowy magazyn i nowe koszary przejmują flagi
pierwszego ukończonego. Gotowa jest też symulacja dystrybucji (tabela proporcji gracza, komenda, limit zamówień domu
i obniżanie) oraz suwak w UI; samej strony proporcji jeszcze nie ma, więc dystrybucji nie da się jeszcze zmienić w grze.

**Czeka na sprawdzenie w grze:** rynek (wybór towarów, ilość, dostawy, wynik, anulowanie, widok na mapie); strona
statystyk (`+1`, liczby, pomarańczowy brak pracownika, klik w ikonę domu przesuwa widok i przy kolejnych klikach
przechodzi przez domy, place budowy i plany); przycisk trybu dostaw (po 1 s dom przestaje dostawać towary, tragarz w
drodze zawraca z towarem do innego domu albo magazynu); flagi przyjmowania magazynu i koszar (trójkąt, Shift, tragarze
przestają nosić dany towar, rekruci omijają koszary); strona proporcji (suwaki, położenie nagłówka zgadnięte).

W sesji 108 doszła strona proporcji. W sesji 109 wszystko jest scalone: „zabierz” dla wszystkich domów (produkcja może
zużyć towar wystawiony do wywozu, a tragarz wtedy rezygnuje, jak w Remake'u), wywóz z magazynu i koszar z flagą „nie
wywoź” (pomarańczowy trójkąt, prawy przycisk na towarze magazynu), trzeci stan przycisku dostaw (lewy przycisk w przód,
prawy wstecz), szum ofert wg proporcji, zamknięcie domu dla pracownika (przycisk z ikoną pracownika, czerwony trójkąt,
pracownik wychodzi w następnym kroku, posiłek kończy) oraz scenariusze dystrybucji, statystyk, „zabierz” i zamknięcia.
Szczegóły i otwarte punkty w [notatce sesji 109](sessions/2026-11-18-economy-g5-impl-6.md).

**Czeka na sprawdzenie w grze (nowe):** przycisk dostaw z trzema stanami i wywóz towarów z domu, magazynu i koszar;
flaga „nie wywoź” na stronie magazynu (bez podpowiedzi, brak tekstu 1260); przycisk zamknięcia dla pracownika
(szary, gdy zamknięty albo bez pracownika, nadal klikalny) i wyjście pracownika.

W sesji 110 magazyn odmawia broni tylko wtedy, gdy gracz ma ukończone koszary w trybie dostaw, które ten towar
przyjmują (jak w Remake'u; wcześniej blokowały go każde koszary, także plac budowy). Strona koszar dostała pomarańczowy
trójkąt „nie wywoź” (prawy przycisk, Shift dla wszystkich). Tryby drwala są przyjęte w wersji Remake'a i działają w
symulacji: „tylko ścinanie” przy pełnym wyjściu nic nie robi, „tylko sadzenie” bez miejsca zgłasza wyczerpanie. Strony
drwala w panelu jeszcze nie ma. Wolne testy kampanii znów przechodzą (testom brakowało tabeli etapów pól, gra działała
dobrze). Szczegóły w [notatce sesji 110](sessions/2026-11-18-economy-g5-impl-7.md).

**Czeka na sprawdzenie w grze (sesja 110):** trójkąt „nie wywoź” na stronie koszar; broń trafia do magazynu, gdy
koszary są zamknięte, w trybie „zabierz” albo mają ten towar zakazany.

W sesji 111 domknięta została cała kolejka G5: scenariusze wywozu z magazynu i koszar oraz reguły broni w magazynie,
strona drwala z trzema trybami i ich scenariusze, przełącznik drewna i skóry w warsztacie zbroi (klik w wiersz towaru,
czerwony trójkąt; tragarz w drodze zawraca), ikona karczmy na przycisku głodnego pracownika i ogień na uszkodzonych
domach (osiem poziomów narastająco, tylko ukończone domy). Pełny test przechodzi. Szczegóły w
[notatce sesji 111](sessions/2026-11-19-economy-g5-impl-8.md).

**Czeka na sprawdzenie w grze (sesja 111):** strona drwala (odstępy wpisów trybów dobrane na oko, bo Remake ich nie
podaje), przełącznik w warsztacie zbroi, ikona karczmy przy głodnym pracowniku (także na przycisku zamknięcia, który
nadal da się kliknąć) i ogień na uszkodzonym domu.

**Następny krok:** po sprawdzeniu w grze właściciel zamyka G5; wtedy kolej na sesję przeglądu kodu albo kolejny etap.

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
| — | Poprawka: zapis i wczytanie rynku | ✓ |
| 5b | Rynek: scenariusze | ✓ |
| 16 | Statystyki: klik | ✓ |
| 6a, 6b | Tryb dostaw: komenda, przycisk (dostawa, zamknięty) | ✓ |
| 7 | Tragarze w drodze, pominięcie zamkniętej szkoły i koszar | ✓ |
| 8a | Reguły przyjmowania per typ domu (brakowało tylko ratusza) | ✓ |
| 8b-1 | „Zabierz”: zwykłe domy, rynek, szkoła, scenariusze | ✓ |
| 8b-2, 8b-3 | „Zabierz”: wywóz z magazynu i koszar, flaga „nie wywoź”, UI | ✓ |
| 8b-4a | „Zabierz”: słownik flagi „nie wywoź” | ✓ |
| 8b-5 | Reguła broni w magazynie jak w Remake'u, trójkąt „nie wywoź” na stronie koszar | ✓ |
| 8b-4b | „Zabierz”: scenariusze wywozu z magazynu i koszar | ✓ |
| 9a, 9b | Tryb dostaw: słownik i scenariusze | ✓ |
| 23, 24 | Flagi przyjmowania: magazyn, koszary (w tym rekruci), słownik i scenariusze | ✓ |
| 10, 11a | Dystrybucja: tabela i komenda, suwak w UI | ✓ |
| 11b | Dystrybucja: strona proporcji | ✓ |
| 12a, 12b | Szum ofert wg proporcji w przebiegu i w wyborze celu tragarza | ✓ |
| 13a, 13b | Dystrybucja: słownik i scenariusze (bez przypadku A) | ✓ |
| 25 | Przełącznik towaru w warsztacie zbroi | ✓ |
| 14b | Statystyki: liczniki jednostek | ✓ |
| 17a, 17b | Statystyki: słownik i scenariusze | ✓ |
| 18, 19 | Zamknięcie dla pracownika, reakcja pracownika | ✓ |
| 20 | Kontrola paneli: głodny pracownik, ogień na domach | ✓ |
| 21a | Tryby drwala: komenda, plan pracy, zapis | ✓ |
| 21b | Tryby drwala: strona w panelu, słownik i scenariusze | ✓ |
| 22a, 22b | Słownik i scenariusze: zamknięcie dla pracownika (drwal po 21) | ✓ |

## Czeka na właściciela

- Karczma na TSK20: misja ją blokuje, a odblokowuje dopiero skrypt misji, który działa dopiero w fazie 4. Czy wcześniej
  dodać namiastkę (tabelę odblokowań misji w danych)?
- Decyzja o [odstępstwach szturmu](design/combat-recon/storm-collision.md).
- Termin sesji przeglądu kodu (niżej).

## Przegląd kodu

Ostatni przegląd kodu: `c45fb84`. Część poprawek z niego jest wciąż otwarta
([sesja 45](sessions/2026-10-27-combat-review.md)). Nieprzejrzany zakres `c45fb84..main` to około 25 tys. dodanych
linii w `src`. Ta sesja napisze też testy logiki z §10 i §11 notatek produkcji i logistyki G1.

## Dalej

Faza 4 to grywalna misja: warunki zwycięstwa, skrypty, AI i mgła wojny. Faza 5 to pełna gra z menu, zapisem z UI,
dźwiękiem i kampanią. Później edytor map i multiplayer. AI i edytor to odstępstwa #10 i #11 w
[deviations.md](design/deviations.md).
