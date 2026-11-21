# Roadmapa

Co trwa, co dalej i co czeka na decyzję właściciela projektu. Fazy 0–3 (pierwszy obraz, świat z misji, wojsko,
gospodarka) są zamknięte; stan faz zmienia tylko właściciel. Rzeczy zauważone, ale niezaplanowane, są w
[backlogu](backlog.md), decyzje w [rejestrze ADR-ów](decisions/README.md), odstępstwa od Remake'a i kierunki produktu
w [deviations.md](design/deviations.md).

## Najbliższe sesje

1. **Wycinek 6 [ADR-0023](decisions/0023-house-roles.md).** Luka w sprawdzaniu wczytanego zapisu: `pairPossible`
   dla pary źródło–cel bez trybu dostawy i test przypadku F2. Jeden mały wycinek na początek sesji. Program porządków
   w kodzie jest poza tym zamknięty (sesja 121, wnioski w [code-quality-recon](design/code-quality-recon/)).
2. **Wojsko 1:1 z Remake'iem r16397.** Cofamy różnice B1 (#28), B4 z B5 (#19, #18), B15 oraz #17, #21, #22, #23 i #24;
   zostają B12–B14 i #13 ([sim-differences.md](design/army-fidelity-recon/sim-differences.md)). Przy okazji znika
   martwy kod trybu alternatywnego (pasy, `shieldLeader`, `rowDepart`); po nim pathfinding (`laneMaskFor` w
   `planRoute`) i rozwiązywanie zatorów (`unit_interaction.cpp`) nie wiedzą nic o oddziałach, więc ruch jest wspólny
   dla wszystkich jednostek. Rodzaj jednostki sprawdzamy w jednym miejscu (pomocnicze `isAnimal`, `isWarrior`) zamiast
   `owner == kNatureOwner` w około 23 miejscach i ręcznych sprawdzeń rodzaju; przy tym sprawdzamy, czy test
   `group.empty()` jako „cywil” nie łapie wyposażonego żołnierza z `joinsGroupOnExit`. Brakujące funkcje z
   [ui-gaps.md](design/army-fidelity-recon/ui-gaps.md): skok kamery po kliknięciu obrazka jednostki oraz dzielenie i
   łączenie oddziałów (w `sim` brak obu komend). Kolejka: cofnięcia, skok kamery, komenda podziału, komenda łączenia,
   przycisk podziału, tryb łączenia.
3. **Research fazy 4:** menu główne, cele misji z `.dat`, drzewo odblokowań budynków; potem notatka projektowa i ADR.

## Audyt ryzyk

Ostatni przegląd kodu: `c667e43` (20.11). Nieprzejrzany zakres to głównie przeprowadzki kodu z sesji 117–121,
sprawdzone zrzutem hasha. Bez osłony hasha zostały tabele scenariuszy (pilnują ich testy parsera i zestaw
scenariuszy), poprawki kontraktu ticka, sterownik scenariusza w `game` i panele domu. Kolejny audyt na koniec fazy.

## Fazy

| Faza | Zakres | |
|---|---|---|
| 4: Pętla gry | Menu główne (lista map, wczytaj, opcje, wyjście), start misji z menu, cele misji z `.dat`, ekran zwycięstwa i porażki z powrotem do menu, menu pauzy z zapisem i wczytaniem, drzewo odblokowań budynków jako dane mapy, dźwięk | · |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10), osobny ADR): jedno AI z mądrzejszą taktyką, postawa i harmonogram ataków z ustawień misji (w TSK i TPR z `SET_AI_*`); zdarzenia misji w deklaratywnym formacie, poziomy trudności jako dane misji, mgła wojny ([#12](design/deviations.md#d12)) | · |
| 6: Kampania | Kampanie TSK i TPR: mapa kampanii, briefingi, postęp | · |
| Dalej | Własny format mapy, edytor z generatorem map proceduralnych (na nich opiera się rozgrywka) i strategia AI do potyczek na nich, multiplayer, kiedyś czat głosowy | · |

**Faza 4, do pamiętania.** `WorldBuilder` powstaje tu, do startu misji z menu. Zapis z UI musi opróżnić albo zapisać
kolejkę komend `m_pending` ([notatka sesji 115](sessions/2026-11-20-risk-audit-3.md)). Karczma zablokowana na TSK20
odblokuje się z drzewem odblokowań.

**Dźwięk.** Biblioteka audio jest budowana i dostarczana z grą, gracz nic nie instaluje. Porównanie technologii przed
ADR-em ocenia też gotowość na czat głosowy: mikrofon w tym samym backendzie co odtwarzanie, mikser strumieni PCM,
wątek audio poza symulacją, później Opus oraz redukcja echa i szumu. Głos szedłby osobnym, zawodnym kanałem, nie
przez komendy lockstepu.

**Skrypty.** PascalScriptu Remake'a nie przenosimy. Blokady budynków, cele, poziom trudności i ustawienia AI są
właściwościami mapy, misji i zapisu; zdarzenia z kampanii TSK i TPR trafiają przy imporcie do małego deklaratywnego
formatu. Innych kampanii Remake'a ani map fanów nie obsługujemy.

## Czeka na właściciela

- Sprawdzenie w grze paneli domów po sesji 121: magazyn (komórki, trójkąty lewym i prawym), rynek (komórki, ramki),
  koszary (siatka broni, czy nie przesunęła się o piksel; komórka rekruta), szkoła i koszary (przyciski wyboru
  jednostki, podpowiedzi na końcach listy, Shift, Ctrl i prawy przycisk przy szkoleniu).
- Rzut oka, czy strzały łuczników rysowane w ticku wystrzału wyglądają w grze dobrze.
- Wybór biblioteki audio po porównaniu technologii w fazie 4 (nowa zależność wymaga zgody w briefie).
- Stare worktree agentów w `.claude/worktrees/` (ponad sto): usunąć czy zostawić.
