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

1. **Audyt ryzyk** zamiast pełnego przeglądu kodu (niżej): prawie skończony, została jedna krótka sesja.
2. **Wojsko 1:1 z Remake'iem.** Właściciel chce na razie ruch i walkę wojska dokładnie jak w Remake'u r16397. Lista
   różnic B1–B17 do wyboru jest w [sim-differences.md](design/army-fidelity-recon/sim-differences.md). Do tego
   brakujące funkcje z [ui-gaps.md](design/army-fidelity-recon/ui-gaps.md): skok kamery po kliknięciu obrazka
   jednostki, dzielenie i łączenie oddziałów (w `sim` brak obu komend, przyciski w panelu są na stałe wyłączone).
   Właściciel zdecydował (sesja 112): cofamy B1 (#28), B4 i B5 (#19, #18, razem), B15 oraz #17, #21, #22, #23 i #24;
   zostają B12–B14 i #13, a propozycje szturmu ze storm-collision.md odpadają. Martwy kod trybu alternatywnego
   (pasy, `shieldLeader`, `rowDepart`) usuwamy przy okazji. Kolejka: cofnięcia, skok kamery, komenda podziału,
   komenda łączenia, przycisk podziału, tryb łączenia.
3. **Research fazy 4** (menu główne, cele misji z `.dat`, drzewo odblokowań budynków), potem notatka projektowa i ADR.

## Audyt ryzyk

Ostatni przegląd kodu: `c45fb84` (27.10). Od niego do `main` doszło ok. 27,8 tys. linii w `src`. Sesja 113 zrobiła
przeglądy ryzyk i długi test determinizmu na misji TSK04 (zielony). Sesja 114 scaliła poprawki:
- logistyka po wczytaniu zapisu nie rusza już o tick wcześniej, a głodny tragarz czekający na miejsce w karczmie idzie
  jeść w tym samym ticku, z zapisem i bez;
- losowania logistyki nie zależą od biblioteki standardowej;
- odcisk układu zapisu obejmuje brakujące pola (wersja 72);
- parsery mają poprawki i testy złych danych;
- poprawki z sesji 45 i 9 nowych scenariuszy G1 są w kodzie.

Strzały łuczników są teraz rysowane w ticku wystrzału, więc warto rzucić okiem, czy w grze wyglądają dobrze. Ostatnia
sesja audytu dopisuje sprawdzanie wczytywanego zapisu i robi pełny test. Potem znacznik przechodzi na `main`, a
kolejne audyty idą na koniec każdej fazy ([notatka sesji 114](sessions/2026-11-19-risk-audit-2.md)).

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
