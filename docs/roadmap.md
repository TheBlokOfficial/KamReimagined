# Roadmapa

Co trwa i co dalej. Fazy 0–4 (pierwszy obraz, świat z misji, wojsko, gospodarka, pętla gry) są zamknięte; stan faz zmienia
tylko właściciel. Rzeczy zauważone, ale niezaplanowane, są w [backlogu](backlog.md), decyzje w
[rejestrze ADR-ów](decisions/README.md), odstępstwa od Remake'a i kierunki produktu w
[deviations.md](design/deviations.md).

## Najbliższe sesje

1. **Faza 5: implementacja** ([notatka sesji 152](sessions/2026-12-04-campaign-k1-k4-ai-as-player.md)). Mgła
   gotowa (sesje 142–148, S1–S11), minimapa gotowa (sesje 150–151, [ADR-0032](decisions/0032-minimap.md)).
   Kampania (z fazy 6, wyciągnięta wcześniej, żeby testować AI na misjach) gotowa w sesji 152: lista kampanii, mapa
   kampanii z briefingiem, odblokowanie po wygranej ([kod](design/campaign-recon/code-map.md)). Plan sesji (uzgodniony
   w sesji 152):
   1. Przygotowanie: przepisanie ADR-0030 pod AI jako gracza ([#10](design/deviations.md#d10)) z listą komend gracza
      potrzebnych klasycznemu AI; research „macierz misji” (każda misja TSK i TPR: pozycje obronne, ataki, szkolenie,
      budowa, zdarzenia), z której wynika, która misja staje się grywalna po którym plasterku; przejście z
      właścicielem listy plasterków z tym, co każdy pokaże w grze.
   2. AI rdzeń: S1 (kontroler AI jako gracz, oddziały idą na pozycje), S2 (odpowiedź na atak), S3 (ataki); po S3
      pierwsze misje bojowe do testów AI.
   3. Równolegle w osobnych worktree'ach: szkolenie w koszarach (S4) i zdarzenia misji E1–E3.
   4. Dalej: taktyka i mgła dla AI (S5–S7), zdarzenia E4–E7, na końcu budowa miasta przez AI (S8–S12).

   Projekt: ADR-0029
   mgła wojny ([#12](design/deviations.md#d12)), ADR-0030 AI przeciwnika ([#10](design/deviations.md#d10)) i ADR-0031
   zdarzenia misji, wszystkie Accepted. Kolejność, listy plasterków w ADR-ach:
   - (a) [mgła S1–S11](decisions/0029-fog-of-war.md): zrobiona;
   - (a2) [minimapa](decisions/0032-minimap.md): zrobiona (sesje 150–151);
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
