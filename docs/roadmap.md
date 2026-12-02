# Roadmapa

Co trwa i co dalej. Fazy 0–4 (pierwszy obraz, świat z misji, wojsko, gospodarka, pętla gry) są zamknięte; stan faz zmienia
tylko właściciel. Rzeczy zauważone, ale niezaplanowane, są w [backlogu](backlog.md), decyzje w
[rejestrze ADR-ów](decisions/README.md), odstępstwa od Remake'a i kierunki produktu w
[deviations.md](design/deviations.md).

## Najbliższe sesje

0. **Poprawki właściciela po sesji 139 (najpierw, jeśli zgłoszone).** Sesja 139 dokończyła fazę 4
   ([notatka](sessions/2026-12-01-phase4-close.md)): zasady zapisu (IG5), jedno źródło ustawień i ustawienia w grze
   (IG6), skala interfejsu ×1/×2/×3 ([#16](design/deviations.md#d16)), głośność efektów jak w Remake'u i dźwięki
   stawiania planów, audyt ryzyk z poprawkami.
1. **Projekt fazy 5** ([notatka sesji 140](sessions/2026-12-02-phase5-research-fog-design.md)). Research całej fazy
   gotowy. Mgła wojny ([#12](design/deviations.md#d12)): notatka projektowa po przeglądzie z prośbą o zmiany; dalej
   poprawki, ADR-0029 i lista plasterków. Potem ADR AI przeciwnika ([#10](design/deviations.md#d10)), zdarzenia misji
   w formacie deklaratywnym i poziomy trudności.

## Fazy

| Faza | Zakres | |
|---|---|---|
| 4: Pętla gry | Menu główne (lista map, wczytaj, opcje, wyjście), start misji z menu, cele misji z `.dat`, ekran zwycięstwa i porażki z powrotem do menu, menu pauzy z zapisem i wczytaniem, drzewo odblokowań budynków jako dane mapy, dźwięk | ✓ |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10), osobny ADR): jedno AI z mądrzejszą taktyką, postawa i harmonogram ataków z ustawień misji (w TSK i TPR z `SET_AI_*`); zdarzenia misji w deklaratywnym formacie, poziomy trudności jako dane misji, mgła wojny ([#12](design/deviations.md#d12)) | · |
| 6: Kampania | Kampanie TSK i TPR: mapa kampanii, briefingi, postęp | · |
| Dalej | Własny format mapy, edytor z generatorem map proceduralnych (na nich opiera się rozgrywka) i strategia AI do potyczek na nich, multiplayer, kiedyś czat głosowy | · |

**Dźwięk.** Pod przyszły czat głosowy: mikrofon w tym samym backendzie co odtwarzanie (miniaudio), mikser strumieni
PCM, wątek audio poza symulacją, później Opus oraz redukcja echa i szumu (nowe zależności). Głos szedłby osobnym,
zawodnym kanałem, nie przez komendy lockstepu.

**Skrypty.** PascalScriptu Remake'a nie przenosimy. Blokady budynków, cele, poziom trudności i ustawienia AI są
właściwościami mapy, misji i zapisu; zdarzenia z kampanii TSK i TPR trafiają przy imporcie do małego deklaratywnego
formatu. Innych kampanii Remake'a ani map fanów nie obsługujemy.

## Audyt ryzyk

Ostatni przegląd kodu: `627dc3c` (01.12, audyt fazy 4, [raporty](design/reviews/)). Kolejny audyt na koniec fazy 5.
