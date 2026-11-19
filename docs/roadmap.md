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

Sesja 112 (architektoniczna) ustaliła kierunek i nowy podział faz. Przed fazą 4 idą dwie lub trzy sesje
porządkowe, w tej kolejności:

1. **Audyt ryzyk** zamiast pełnego przeglądu kodu (niżej).
2. **Wojsko 1:1 z Remake'iem.** Właściciel chce na razie ruch i walkę wojska dokładnie jak w Remake'u r16397. Lista
   różnic B1–B17 do wyboru jest w [sim-differences.md](design/army-fidelity-recon/sim-differences.md). Do tego
   brakujące funkcje z [ui-gaps.md](design/army-fidelity-recon/ui-gaps.md): skok kamery po kliknięciu obrazka
   jednostki, dzielenie i łączenie oddziałów (w `sim` brak obu komend, przyciski w panelu są na stałe wyłączone).
   Kolejka: skok kamery, komenda podziału, komenda łączenia, przycisk podziału, tryb łączenia.
3. **Research fazy 4** (menu główne, cele misji z `.dat`, drzewo odblokowań budynków), potem notatka projektowa i ADR.

## Audyt ryzyk

Ostatni przegląd kodu: `c45fb84` (27.10). Od niego do `main` doszło ok. 27,8 tys. linii w `src` (sim 13,0 tys.,
game 6,1 tys., data 5,6 tys., ui 2,2 tys., render 1,0 tys.), których nie czytał żaden reviewer. Pełnego przeglądu
nie robimy. Jedna sesja sprawdza to, czego gra nie pokazuje od razu: czy każde pole stanu `sim` jest w zapisie i w
hashu, zagrożenia determinizmu (kolejność kontenerów haszowanych, `float`, adresy), parsery danych, długi test
determinizmu na prawdziwej misji (dwa przebiegi i zapis z wczytaniem w połowie), otwarte poprawki z
[sesji 45](sessions/2026-10-27-combat-review.md) oraz testy logiki z §10 i §11 notatek produkcji i logistyki G1. Potem
znacznik przechodzi na `main`, a kolejne audyty idą na koniec każdej fazy.

## Fazy

| Faza | Zakres | |
|---|---|---|
| 4: Pętla gry | Menu główne (lista map, wczytaj, opcje, wyjście), start misji z menu, cele misji z `.dat`, ekran zwycięstwa i porażki z powrotem do menu, menu pauzy z zapisem i wczytaniem, drzewo odblokowań budynków jako dane mapy | · |
| 5: Przeciwnik | Nowe AI (odstępstwo #10, osobny ADR), zdarzenia misji w deklaratywnym formacie, poziomy trudności jako dane misji, mgła wojny | · |
| 6: Kampania | Kampanie TSK i TPR: mapa kampanii, briefingi, postęp | · |
| Dalej | Własny format mapy, edytor z generatorem map proceduralnych (na nich opiera się rozgrywka), multiplayer | · |

Skryptów PascalScript Remake'a nie przenosimy. Blokady i odblokowania budynków, cele, poziom trudności i ustawienia
AI są właściwościami mapy, misji i zapisu. Zdarzenia z oryginalnych kampanii TSK i TPR trafiają do małego
deklaratywnego formatu przy imporcie. Inne kampanie Remake'a i mapy fanów nie są obsługiwane.

## Czeka na właściciela

- Dźwięk: etap fazy 4 czy później? Wymaga nowej zależności (biblioteki audio), więc i zgody.
- Które różnice wojska B1–B17 z [listy](design/army-fidelity-recon/sim-differences.md) cofamy. Propozycje szturmu
  ze [storm-collision.md](design/combat-recon/storm-collision.md) przy kierunku „1:1” odpadają, chyba że właściciel
  zdecyduje inaczej.
