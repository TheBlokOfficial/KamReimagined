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

1. **Porządek w kodzie** (niżej): mapa ciepła i architektura całościowa gotowe (sesja 117), dalej cięcia i
   refaktor `sim`.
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
   osobnych ADR-ów). Przegląd znalazł trzy rzeczy w kodzie, osobne małe wycinki: komendy w kolejności kanonicznej
   (ręka, potem kolejność wydania), bo kolejność kolejki rozjedzie multiplayer (zmiana zachowania, sprawdzana
   scenariuszami); zapis odrzucany przy niepustej kolejce komend (dziś nikt nie zapisuje z gry); asercja pustego
   brudnego prostokąta na końcu ticka.
4. Cięcia, w kolejności z mapy ciepła. Zrobione (sesja 118, hash bajt w bajt): flaga logistyki ustawiana w jednym
   miejscu, kafel drzwi i wejścia przez wspólne helpery `data`, jedno `isIdle`, a z `world.cpp` zapis i
   sprawdzanie stanu (2630 → 1864 linii). Wcześniej `application.cpp` (930 → 536 linii). Sesja 119: wspólne „idź do
   drzwi i wejdź” oraz „wyjdź, jeśli w środku” (`door_walk.hpp`) i jeden `doorOf` zamiast 26 kopii wyliczenia kafla
   pod wejściem. Zostało cięcie B `world.cpp`: cykl życia domu, pola i komendy do trzech plików `world_*.cpp`, mapa
   gotowa w [world-cut-b.md](design/code-quality-recon/world-cut-b.md). Każde cięcie sprawdza ukryty test zrzutu
   hasha (`[.hash-dump]`) przed i po.
5. Stan `World` w strukturach należących do systemów, `WorldBuilder` do budowy świata i wąski `WorldView` do odczytu.
   Przed fazą 4 tylko tyle, ile faza 4 potrzebuje (`WorldBuilder` do startu misji z menu); reszta później, przy
   okazji pracy nad danym systemem.
6. Cel dostawy jako typ zamiast drabin `isMarket`/`isBarracks`, stan ról domów poza `House` (ADR, zmiana formatu
   zapisu) razem z panelami domów i `game_input.cpp`, scenariusze jako osobna biblioteka ze słownikiem w tabeli
   (nie dotyka hasha; idzie równolegle z krokami 4–5). Granicę ustala
   [ADR-0022](decisions/0022-content-module.md): nowy moduł `content` z importem misji i scenariuszami. Zrobione
   (sesja 119): S0 rekord wyglądu terenu z `render` do `data`, S1a moduł i import misji, S1b scenariusze z parserem.
   Dalej: S2 podział plików według zadań, S3 tabela rozkazów, S4 tabela oczekiwań, S5 wąski interfejs scenariusza w
   `GameSession`.

**Ocena i punkt końca** (właściciel, sesja 119). Same cięcia nie zmniejszają kodu: dziesięć commitów refaktoru dało
netto +156 linii w `src/` (nowe pliki, include'y, wspólne nagłówki), a `src/` urosło z 56 312 do 56 583 linii razem
z poprawkami równoległych sesji. Zysk jest gdzie indziej: mniejsze pliki dla agentów (`world.cpp` 2630 → 1752,
`game` 11,4 → 6,9 tys. linii), jedno miejsce na mechanikę zamiast kopii i zero ryzyka dla gry dzięki zrzutowi hasha.
Kod powinien realnie schudnąć dopiero w S3–S4 i kroku 6, gdzie usuwamy powieloną logikę; jeśli tam nie schudnie,
coś idzie źle. Program kończy się na cięciu B, S2–S5, kroku 6 i kroku 5 w zakresie potrzebnym fazie 4. Potem
ponowny przebieg mapy ciepła dla porównania z raportem z sesji 117; jeśli najgorętsze miejsca znikną, wracamy do
gry zamiast polerować dalej.

## Audyt ryzyk

Ostatni przegląd kodu: `c667e43` (20.11). Nieprzejrzany zakres: około 2330 linii dodanych w 99 plikach, prawie
same przeprowadzki kodu z sesji 117–119, sprawdzone zrzutem hasha. Audyt z sesji 113–115 jest zamknięty:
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
