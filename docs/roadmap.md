# Roadmapa

Co trwa i co dalej. Fazy 0–4 (pierwszy obraz, świat z misji, wojsko, gospodarka, pętla gry) są zamknięte; stan faz zmienia
tylko właściciel. Rzeczy zauważone, ale niezaplanowane, są w [backlogu](backlog.md), decyzje w
[rejestrze ADR-ów](decisions/README.md), odstępstwa od Remake'a i kierunki produktu w
[deviations.md](design/deviations.md).

## Najbliższe sesje

1. **Faza 5: implementacja** ([notatka sesji 147](sessions/2026-12-03-phase5-fog-s7-s9.md)). Sesje
   142–147: mgła S1–S8 i S9a, mgła per ręka z kierunkowym dzieleniem, widzenie domu tylko z jego pracownikiem, render
   (wszystko pod mgłą, drzewa z regułą stopy), wrogie budynki i teren jako ostatnio widziane; S9b-sim czeka na
   sprawdzenie i merge, dalej S9b-draw, S10a, S11a, S11b, S10b, a potem minimapa przycięta do odkrytego obszaru
   ([#66](design/deviations.md#d66), [research](research/kam-remake/minimap.md); dalej notatka projektowa i
   plasterki). Projekt: ADR-0029
   mgła wojny ([#12](design/deviations.md#d12)), ADR-0030 AI przeciwnika ([#10](design/deviations.md#d10)) i ADR-0031
   zdarzenia misji, wszystkie Accepted. Kolejność, listy plasterków w ADR-ach:
   - (a) [mgła S1–S5](decisions/0029-fog-of-war.md) (rdzeń, render jako pierwszy widoczny efekt, dane i słownictwo
     scenariuszy, bramki, wybór trybu), potem S6–S11;
   - (b) [zdarzenia misji](decisions/0031-mission-events.md): research R0b zrobiony
     ([czasy skryptów](research/kam-remake/mission-script-timing.md)), dalej mapowanie i E1–E3
     (pierwszy widoczny komunikat w TSK04), E4–E5b, E6 po mgle S1/S3/S4, E7, E8 po plasterkach AI;
   - (c) [AI](decisions/0030-enemy-ai.md): S1a–S6, S7 po mgle S4/S6/S7, potem S8–S12 (budowa miasta na końcu; AI
     kampanii głównie szkoli i uzbraja).

   Wczesne plasterki mgły oraz zdarzeń i AI dotykają różnych plików, więc mogą iść równolegle w osobnych
   worktree'ach.

## Fazy

| Faza | Zakres | |
|---|---|---|
| 4: Pętla gry | Menu główne (lista map, wczytaj, opcje, wyjście), start misji z menu, cele misji z `.dat`, ekran zwycięstwa i porażki z powrotem do menu, menu pauzy z zapisem i wczytaniem, drzewo odblokowań budynków jako dane mapy, dźwięk | ✓ |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10), osobny ADR): jedno AI z mądrzejszą taktyką, postawa i harmonogram ataków z ustawień misji (w TSK i TPR z `SET_AI_*`); zdarzenia misji w deklaratywnym formacie, mgła wojny ([#12](design/deviations.md#d12)) | · |
| 6: Kampania | Kampanie TSK i TPR: mapa kampanii, briefingi, postęp | · |
| Dalej | Własny format mapy, edytor z generatorem map proceduralnych (na nich opiera się rozgrywka) i strategia AI do potyczek na nich, multiplayer, kiedyś czat głosowy | · |

**Dźwięk.** Pod przyszły czat głosowy: mikrofon w tym samym backendzie co odtwarzanie (miniaudio), mikser strumieni
PCM, wątek audio poza symulacją, później Opus oraz redukcja echa i szumu (nowe zależności). Głos szedłby osobnym,
zawodnym kanałem, nie przez komendy lockstepu.

**Skrypty.** PascalScriptu Remake'a nie przenosimy. Blokady budynków, cele i ustawienia AI są
właściwościami mapy, misji i zapisu; zdarzenia z kampanii TSK i TPR trafiają przy imporcie do małego deklaratywnego
formatu. Innych kampanii Remake'a ani map fanów nie obsługujemy.

## Audyt ryzyk

Ostatni przegląd kodu: `627dc3c` (01.12, audyt fazy 4, [raporty](design/reviews/)). Nieaudytowane: mgła S1–S9a, S2b–S2c, widzenie domów, mgła per ręka z dzieleniem i render obiektów (sesje 142–147). Kolejny audyt na koniec fazy 5.
