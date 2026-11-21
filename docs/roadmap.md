# Roadmapa

Co trwa, co dalej i co czeka na decyzję właściciela projektu. Fazy 0 (pierwszy obraz), 1 (świat z misji), 2 (wojsko)
i 3 (gospodarka) są zamknięte. Rzeczy zauważone, ale jeszcze nie zaplanowane, są w [backlogu](backlog.md), decyzje
w [rejestrze ADR-ów](decisions/README.md), a odstępstwa od Remake'a i kierunki produktu w
[deviations.md](design/deviations.md). Stan faz zmienia tylko właściciel projektu.

## Gospodarka

Faza zamknięta (sesja 111). Każdy etap ma swój ADR i notatkę projektową. Błędy znalezione w grze trafiają do sesji
poprawek. Karczma zablokowana na TSK20 odblokuje się z drzewem odblokowań w fazie 4.

| Etap | Zakres | ADR | |
|---|---|---|---|
| G1 | Towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu | [0015](decisions/0015-economy-g1.md) | ✓ |
| G2 | Budowa: plan domu, robotnicy, plac budowy, drogi i pola, menu budowy | [0018](decisions/0018-economy-g2.md) | ✓ |
| G3 | Pozostałe łańcuchy produkcji | [0019](decisions/0019-economy-g3.md) | ✓ |
| G4 | Ludzie: szkoła, koszary, głód, karczma, myśli | [0020](decisions/0020-economy-g4.md) | ✓ |
| G5 | Rynek, dystrybucja, statystyki, pełny panel domu | [0021](decisions/0021-economy-g5.md) | ✓ |

## Najbliższe sesje

Sesja 112 (architektoniczna) ustaliła kierunek i nowy podział faz. Audyt ryzyk jest zamknięty (niżej). Przed fazą 4
idą sesje porządkowe, w tej kolejności:

1. **Wycinek 6 ADR-0023** (niżej, „Porządek w kodzie”): luka w sprawdzaniu wczytanego zapisu, jeden mały wycinek
   na początku sesji, potem od razu wojsko.
2. **Wojsko 1:1 z Remake'iem.** Właściciel chce na razie ruch i walkę wojska dokładnie jak w Remake'u r16397. Lista
   różnic B1–B17 do wyboru jest w [sim-differences.md](design/army-fidelity-recon/sim-differences.md). Do tego
   brakujące funkcje z [ui-gaps.md](design/army-fidelity-recon/ui-gaps.md): skok kamery po kliknięciu obrazka
   jednostki, dzielenie i łączenie oddziałów (w `sim` brak obu komend, przyciski w panelu są na stałe wyłączone).
   Właściciel zdecydował (sesja 112): cofamy B1 (#28), B4 i B5 (#19, #18, razem), B15 oraz #17, #21, #22, #23 i #24;
   zostają B12–B14 i #13, a propozycje szturmu ze storm-collision.md odpadają. Martwy kod trybu alternatywnego
   (pasy, `shieldLeader`, `rowDepart`) usuwamy przy okazji. Kolejka: cofnięcia, skok kamery, komenda podziału,
   komenda łączenia, przycisk podziału, tryb łączenia.
3. **Research fazy 4** (menu główne, cele misji z `.dat`, drzewo odblokowań budynków), potem notatka projektowa i ADR.

## Porządek w kodzie

Sesja 116 zbadała jakość i modułowość kodu ([notatki](design/code-quality-recon/)). Moduły zależą od siebie
poprawnie, ale wewnątrz `sim` i `game` brakuje projektu całości: `World` jest jedną klasą, z której każdy system
widzi i zmienia cały stan, a każdy dom z własną mechaniką edytował ręcznie około 8 wspólnych miejsc (pole w `House`,
zapis, walidacja, komenda, scenariusz, panel). Właściciel przyjął program naprawy. To głównie cięcia i przeprowadzki
kodu bez zmiany zachowania (zapis i hash bajt w bajt), nie przepisywanie; refaktor `sim` rusza po zmergowaniu
równoległej sesji poprawek. Kolejność:

1. ✓ Mapa ciepła: narzędzie `tools/heat_map/` (lizard plus macierz dostępu do pól i współzmiany w gicie), raport
   [heat-map.md](design/code-quality-recon/heat-map.md) z kolejnością cięć. `world.cpp` jest gorący siedem razy
   bardziej niż drugi plik.
2. ✓ Opis gry prosto z mostu, [game.md](design/game.md): zatwierdzony jako prototypowy opis rozgrywki, wskaźnik w
   CLAUDE.md. Warunki zwycięstwa uzupełni research fazy 4.
3. ✓ Architektura całościowa: [sim.md](architecture/sim.md) (kolejność ticka jako kontrakt, właściciel każdego
   stanu, wzorzec systemu, kolejność zapisu; po przeglądzie, ADR-0002 poprawiony) i propozycja
   [game-map.md](architecture/game-map.md) z miejscem na brakujące części (nowe moduły `ai`, `content`, `editor`, do
   osobnych ADR-ów). Trzy znalezione przez przegląd poprawki są zrobione (sesja 120): komendy w ticku idą w
   kolejności kanonicznej (ręka, potem kolejność wydania), zapis wymaga pustej kolejki komend (asercja i
   `hasPendingCommands()` dla wołającego) i asercja pustego brudnego prostokąta na końcu ticka. Hash się nie zmienił.
4. ✓ Cięcia, w kolejności z mapy ciepła (hash bajt w bajt przy każdym). Sesja 118: flaga logistyki w jednym miejscu,
   wspólne helpery kafla drzwi, jedno `isIdle`, zapis i sprawdzanie stanu poza `world.cpp`; wcześniej
   `application.cpp` (930 → 536 linii). Sesja 119: `door_walk.hpp` i jeden `doorOf` zamiast 26 kopii. Sesja 120:
   cięcie B, cykl życia domu, pola i komendy w `world_houses.cpp`, `world_fields.cpp`, `world_commands.cpp`.
   `world.cpp` ma teraz 972 linie (było 2630).
5. Stan `World` w strukturach należących do systemów, `WorldBuilder` do budowy świata i wąski `WorldView` do odczytu.
   Nie robimy go jako porządku: `WorldBuilder` powstanie w fazie 4 (start misji z menu), reszta czeka w backlogu na
   pracę nad danym systemem.
6. Role domów: [ADR-0023](decisions/0023-house-roles.md). W sesji 121 zrobione: flagi danych `scarceOffer`,
   `beastAnimSet`, `statsSlot` (zamiast skanu kuźni, nazw domów w renderze i tabeli `kStatsPlan`), wyliczany
   `DeliveryKind` z pełnymi `switch`ami (nowy rodzaj nie skompiluje się bez obsługi w każdym miejscu), wspólna
   rezerwacja i zwolnienie celu dostawy oraz wspólne komórki towarów i wybór jednostek w panelu domu (−85 linii).
   Wycinki 4, 5 i 7 odpadły (zero zysku albo więcej kodu), tak samo tabela deskryptorów paneli. Został wycinek 6
   (sprawdzanie wczytanego zapisu z `pairPossible` i testem F2); helper `stepChoice` poszedł do backlogu.
   Scenariusze ([ADR-0022](decisions/0022-content-module.md), moduł `content`) są zamknięte: S0–S4 w sesjach 119–120,
   w sesji 121 S5 (`GameSession` nie zna już typów scenariusza, sterownik używa `content::ScenarioRun`) i domknięcie
   tabeli rozkazów (bez wyjątków dla SetMarketWares).

**Ocena i punkt końca** (właściciel, sesja 119). Same cięcia nie zmniejszają kodu: dziesięć commitów refaktoru dało
netto +156 linii w `src/` (nowe pliki, include'y, wspólne nagłówki), a `src/` urosło z 56 312 do 56 583 linii razem
z poprawkami równoległych sesji. Zysk jest gdzie indziej: mniejsze pliki dla agentów (`world.cpp` 2630 → 1752,
`game` 11,4 → 6,9 tys. linii), jedno miejsce na mechanikę zamiast kopii i zero ryzyka dla gry dzięki zrzutowi hasha.
Kod powinien realnie schudnąć dopiero w S3–S4 i kroku 6, gdzie usuwamy powieloną logikę; jeśli tam nie schudnie,
coś idzie źle. S3–S4 dały razem tylko −6 linii (sesja 120), więc tabele słownika porządkują, ale nie odchudzają.
Ocena z sesji 121 ([heat-map-2.md](design/code-quality-recon/heat-map-2.md),
[assessment-sim.md](design/code-quality-recon/assessment-sim.md),
[assessment-content-game.md](design/code-quality-recon/assessment-content-game.md)): czytelność lekko na plus
(kopie usunięte, `world.cpp` 2220 → 805 NLOC, słowo scenariusza w połowie miejsc), modułowość `sim` bez zmian
(`World` ma te same pola, macierz dostępu identyczna, ciepło rozłożone na więcej plików). Kod nie maleje, bo zamiana
drabiny na rodzaj idzie linia za linię, a każdy wycinek strukturalny dokłada nagłówki i helpery; maleje tylko tam,
gdzie znika prawdziwa kopia (panele −85, runner −35). Sesja 121 dała netto +91 linii w `src/`. Właściciel wybrał
wariant A: kod jest akceptowalny, więc krótkie domknięcie i powrót do gry; stan w strukturach systemów (wariant B)
wraca dopiero, gdy praca nad danym systemem tego zażąda (backlog). Właściciel zamknął program (sesja 121): został
tylko wycinek 6, bo to poprawność, nie porządek. `WorldBuilder` powstanie w fazie 4, gdy będzie potrzebny do startu
misji z menu.

## Audyt ryzyk

Ostatni przegląd kodu: `c667e43` (20.11). Nieprzejrzany zakres: przeprowadzki kodu z sesji 117–121 sprawdzone zrzutem
hasha (w sesji 121 doszło +694/−603 linii w `src/`). Wyjątki bez osłony hasha: tabele scenariuszy S3–S4 i domknięcie
tabeli rozkazów (pilnują ich testy parsera i zestaw scenariuszy), trzy poprawki kontraktu ticka, sterownik
scenariusza w `game` (sprawdzony ręcznie `--scenario`) i panele domu (sprawdza właściciel w grze). Audyt z sesji 113–115 jest zamknięty:
poprawki determinizmu logistyki, odcisk układu zapisu (wersja 72), parsery, resztki z sesji 45, scenariusze G1 oraz
sprawdzanie wczytywanego zapisu (zły zapis jest odrzucany zamiast wczytany). Pełny test na `main` jest zielony
(1084 testy). Kolejne audyty idą na koniec każdej fazy.

Strzały łuczników są teraz rysowane w ticku wystrzału, więc warto rzucić okiem, czy w grze wyglądają dobrze. Trzy
przypadki G1 czekają na słownictwo scenariuszy (ponowne FindHome co 20 ticków, fazy postoju przy dostawie, tragarz
zostający na drodze); w fazie 4 zapis z UI musi opróżnić albo zapisać kolejkę komend `m_pending`
([notatka sesji 115](sessions/2026-11-20-risk-audit-3.md)).

## Fazy

| Faza | Zakres | |
|---|---|---|
| 4: Pętla gry | Menu główne (lista map, wczytaj, opcje, wyjście), start misji z menu, cele misji z `.dat`, ekran zwycięstwa i porażki z powrotem do menu, menu pauzy z zapisem i wczytaniem, drzewo odblokowań budynków jako dane mapy, dźwięk | · |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10), osobny ADR): jedno AI z mądrzejszą taktyką, postawa i harmonogram ataków z ustawień misji (w TSK i TPR z `SET_AI_*`); zdarzenia misji w deklaratywnym formacie, poziomy trudności jako dane misji, mgła wojny ([#12](design/deviations.md#d12)) | · |
| 6: Kampania | Kampanie TSK i TPR: mapa kampanii, briefingi, postęp | · |
| Dalej | Własny format mapy, edytor z generatorem map proceduralnych (na nich opiera się rozgrywka) i strategia AI do potyczek na nich, multiplayer, kiedyś czat głosowy | · |

**Dźwięk.** Biblioteka audio jest budowana razem z grą i z nią dostarczana, jak każda zależność: gracz nic nie
instaluje. Porównanie technologii przed ADR-em ocenia też gotowość na czat głosowy: przechwytywanie mikrofonu w tym
samym backendzie co odtwarzanie, mikser przyjmujący strumienie PCM (głos gracza to jeszcze jeden strumień), osobny
wątek audio poza symulacją, a później kodek Opus i redukcja echa i szumu. Czat głosowy szedłby osobnym, zawodnym
kanałem sieciowym, nie przez komendy lockstepu.

Skryptów PascalScript Remake'a nie przenosimy. Blokady i odblokowania budynków, cele, poziom trudności i ustawienia
AI są właściwościami mapy, misji i zapisu. Zdarzenia z oryginalnych kampanii TSK i TPR trafiają do małego
deklaratywnego formatu przy imporcie. Inne kampanie Remake'a i mapy fanów nie są obsługiwane.

## Czeka na właściciela

- Wybór biblioteki audio po porównaniu technologii w fazie 4 (nowa zależność wymaga zgody w briefie).
- Sprawdzenie w grze paneli domów po sesji 121: magazyn (komórki, trójkąty lewym i prawym), rynek (komórki, ramki),
  koszary (siatka broni, czy nie przesunęła się o piksel; komórka rekruta), szkoła i koszary (przyciski wyboru
  jednostki, podpowiedzi na końcach listy, Shift, Ctrl i prawy przycisk przy szkoleniu).
