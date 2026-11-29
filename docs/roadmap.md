# Roadmapa

Co trwa i co dalej. Fazy 0–3 (pierwszy obraz, świat z misji, wojsko, gospodarka) są zamknięte; stan faz zmienia
tylko właściciel. Rzeczy zauważone, ale niezaplanowane, są w [backlogu](backlog.md), decyzje w
[rejestrze ADR-ów](decisions/README.md), odstępstwa od Remake'a i kierunki produktu w
[deviations.md](design/deviations.md).

## Najbliższe sesje

1. **Dokończenie menu głównego** ([ADR-0024](decisions/0024-main-menu.md), [notatka](design/main-menu.md)). Plasterki
   M1–M15 zrobione w sesjach 126–129, dopracowanie w sesji 130
   ([notatka](sessions/2026-11-29-menu-polish-phase4-research.md)). Został jeden plasterek: własny plik tekstów
   (etykieta „Pełny ekran (bez ramki)”, błędy wczytania), Azjatyckie czcionki, wysokość sekcji opcji liczona z
   zawiniętego tekstu (dziś długi polski podpis w Rozgrywce wychodzi poza ramkę) i drobne zaległości z notatki sesji 130.
   Siatka strony opcji: propozycja [#56](design/deviations.md#d56) czeka na decyzję. Podgląd minimapy i ikony celów są
   w backlogu (decyzja właściciela, sesja 128).
2. **Notatki projektowe fazy 4.** Research jest gotowy (sesja 130): cele misji, drzewo odblokowań, menu w grze i
   pauza, koniec misji, dźwięk, biblioteka audio ([audio.md](research/tech-stack/audio.md)). Dalej: notatki
   projektowe, przegląd, ADR-y z listą plasterków.

## Fazy

| Faza | Zakres | |
|---|---|---|
| 4: Pętla gry | Menu główne (lista map, wczytaj, opcje, wyjście), start misji z menu, cele misji z `.dat`, ekran zwycięstwa i porażki z powrotem do menu, menu pauzy z zapisem i wczytaniem, drzewo odblokowań budynków jako dane mapy, dźwięk | · |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10), osobny ADR): jedno AI z mądrzejszą taktyką, postawa i harmonogram ataków z ustawień misji (w TSK i TPR z `SET_AI_*`); zdarzenia misji w deklaratywnym formacie, poziomy trudności jako dane misji, mgła wojny ([#12](design/deviations.md#d12)) | · |
| 6: Kampania | Kampanie TSK i TPR: mapa kampanii, briefingi, postęp | · |
| Dalej | Własny format mapy, edytor z generatorem map proceduralnych (na nich opiera się rozgrywka) i strategia AI do potyczek na nich, multiplayer, kiedyś czat głosowy | · |

**Faza 4, do pamiętania.** Składanie meczu z misji powstaje w `content` (`assembleMatch`); `WorldBuilder` w `sim` to
osobny refaktor, nie warunek wstępny. Kolejkę komend `m_pending` zapisujemy razem ze światem
([ADR-0024](decisions/0024-main-menu.md), [notatka sesji 115](archive/sessions/2026-11/2026-11-20-risk-audit-3.md)). Karczma zablokowana na TSK20
odblokuje się z drzewem odblokowań.

**Dźwięk.** Biblioteka audio: miniaudio 0.11.26 (wybór właściciela, sesja 130, po
[porównaniu](research/tech-stack/audio.md)); dodanie jej do budowania to zgoda na tę zależność. Jest budowana i
dostarczana z grą, gracz nic nie instaluje. Pod przyszły czat głosowy: mikrofon w tym samym backendzie co
odtwarzanie, mikser strumieni PCM, wątek audio poza symulacją, później Opus oraz redukcja echa i szumu (nowe
zależności). Głos szedłby osobnym, zawodnym kanałem, nie przez komendy lockstepu. Do sprawdzenia: muzyka Remake'a to
głównie MP2, więc dekoder musi je obsłużyć albo import je przekonwertuje.

**Skrypty.** PascalScriptu Remake'a nie przenosimy. Blokady budynków, cele, poziom trudności i ustawienia AI są
właściwościami mapy, misji i zapisu; zdarzenia z kampanii TSK i TPR trafiają przy imporcie do małego deklaratywnego
formatu. Innych kampanii Remake'a ani map fanów nie obsługujemy.

## Audyt ryzyk

Ostatni przegląd kodu: `c667e43` (20.11). Nieprzejrzany zakres to głównie przeprowadzki kodu z sesji 117–121,
sprawdzone zrzutem hasha. Bez osłony hasha zostały tabele scenariuszy (pilnują ich testy parsera i zestaw
scenariuszy), poprawki kontraktu ticka, sterownik scenariusza w `game`, panele domu oraz zmiany pól zapisu
(wersje 73–75) i komendy podziału i łączenia oddziałów z sesji 123, a także menu i powłoka ekranów z sesji 126 (`content::assembleMatch`
ma testy determinizmu), oraz z sesji 129 kolejka komend w zapisie (wersja 76), kontener zapisu z logiem komend
(testy formatu i powtórki), wczytywanie zapisu w powłoce i autozapis; z sesji 130 klatki w pętli zmiany rozmiaru okna
(symulacja biegnie z tego samego akumulatora). Kolejny audyt na koniec fazy.
