# Roadmapa

Co trwa i co dalej. Fazy 0–4 (pierwszy obraz, świat z misji, wojsko, gospodarka, pętla gry) są zamknięte; stan faz zmienia
tylko właściciel. Rzeczy zauważone, ale niezaplanowane, są w [backlogu](backlog.md), decyzje w
[rejestrze ADR-ów](decisions/README.md), odstępstwa od Remake'a i kierunki produktu w
[deviations.md](design/deviations.md).

## Najbliższe sesje

1. **Faza 5: implementacja** ([notatka sesji 150](sessions/2026-12-04-phase5-minimap-m1-m6.md)). Mgła
   gotowa (sesje 142–148, S1–S11). Minimapa przycięta do odkrytego obszaru
   ([#66](design/deviations.md#d66), [ADR-0032](decisions/0032-minimap.md), [projekt](design/minimap.md)): M1–M6
   zrobione (sesja 150); dalej M2b (ostre piksele z grafiki kafla), M7 (tryb klasyczny), M8 (kamera w kadrze
   minimapy), cel: minimapa skończona w następnej sesji; potem zdarzenia misji E1–E3 i AI (przed plasterkami AI przegląd ADR-0030 wg
   kierunku z #10, punkt 5 [starej notatki](sessions/2026-12-03-phase5-fog-s7-s9.md)). Projekt: ADR-0029
   mgła wojny ([#12](design/deviations.md#d12)), ADR-0030 AI przeciwnika ([#10](design/deviations.md#d10)) i ADR-0031
   zdarzenia misji, wszystkie Accepted. Kolejność, listy plasterków w ADR-ach:
   - (a) [mgła S1–S11](decisions/0029-fog-of-war.md): zrobiona;
   - (a2) [minimapa](decisions/0032-minimap.md): M1–M6 zrobione (sesja 150), dalej M2b, M7, M8;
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

Ostatni przegląd kodu: `627dc3c` (01.12, audyt fazy 4, [raporty](design/reviews/)). Nieaudytowane: mgła S1–S11, mgła per ręka, reguły wierzchołka dla domów i obiektów (sesje 142–148). Kolejny audyt na koniec fazy 5.
