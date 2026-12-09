# Status

Fazy, etapy i plasterki; jedyne miejsce ze stanem realizacji. Rzeczy zauważone, ale niezaplanowane, są w
[backlogu](backlog.md), decyzje w [rejestrze ADR-ów](decisions/README.md), odstępstwa i kierunki produktu w
[deviations.md](design/deviations.md).

## Fazy

Wersja po zamknięciu fazy według [ADR-0036](decisions/0036-version-numbering-to-1-0.md); obecna 0.2.1.

| Faza | Zakres | Status | Wersja |
|---|---|:---:|:---:|
| 0–3 | Pierwszy obraz, świat z misji, wojsko, gospodarka | ✓ | |
| 4: Pętla gry | Menu główne, start misji z menu, cele misji, ekran zwycięstwa i porażki, menu pauzy z zapisem i wczytaniem, odblokowania budynków, dźwięk | ✓ | |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10)), zdarzenia misji w deklaratywnym formacie, mgła wojny ([#12](design/deviations.md#d12)); AI i zdarzenia wstrzymane do fazy 12 | ✓ | |
| 6: Fundament | Paczka ZIP, przełącznik dojrzałości, audyt ryzyk, dokumentacja wiedzy, importer zasobów etap 1 | ✓ | 0.2 |
| 7: Pętla meczu | Lobby, presety startu, zwycięstwo, wyniki, rewanż | | 0.3 |
| 8: Multiplayer | Lockstep na LAN/IP, wykrywanie rozjazdu, powtórki | | 0.4 |
| 9: Edytor | Własny format mapy, edytor v1 jako plac zabaw dla AI | | 0.5 |
| 10: Autonomiczne AI | AI v1 przez `PlayerView`, turnieje AI kontra AI | | 0.6 |
| 11: Generator | Generator map v1, przeplatany z AI | | 0.7 |
| 12: Kampanie | Rozbudowa edytora, zdarzenia misji, kampanie TSK i TPR | | 0.8 |
| Kandydat | Tylko stabilizacja: pełny audyt, długie biegi determinizmu | | 0.9 |
| Wydanie | | | 1.0 |
| Dalej | Import z oryginału i zamienniki (przy publikacji), serwer pośredniczący, czat głosowy | | |

## Faza 5: etapy

| Etap | ADR | Plasterki | Status |
|---|---|:---:|:---:|
| Mgła wojny | [0029](decisions/0029-fog-of-war.md) | 11/11 | ✓ |
| Minimapa | [0032](decisions/0032-minimap.md) | 9/9 | ✓ |
| Kampania (K1–K4) | | 4/4 | ✓ |
| AI przeciwnika | [0030](decisions/0030-enemy-ai.md) | 12/14 | wstrzymany |
| Zdarzenia misji | [0031](decisions/0031-mission-events.md) | 7/11 | wstrzymany |

## Faza 6: etapy

| Etap | ADR | Plasterki | Status |
|---|---|:---:|:---:|
| Dokumentacja stanu podsystemów | | 5/7 | ✓ (D3, D4, D7 w backlogu, B-082) |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| C4b | UI | Według [ADR-0037](decisions/0037-dynamic-view.md) i [mapy](recon/minimap-camera-recon/c4-map.md): limit oddalenia do wymaksowania obu osi (R6); minimapa z obszaru kamery w proporcji mapy i klik przez regułę krawędzi (R8, R9); usunąć `minimumSize`; po C4a | ~800/220 | w toku | 177 | |
| F4 | Sim | Jednostka zabita w trakcie kroku umiera w miejscu: przyczyna w `sim` — po zabiciu krok dalej biegnie, więc ciało sunie; śmierć ma zatrzymać krok w połowie jak w Remake (pierwszy krok modelu aktora, [porównanie](recon/unit-actor-recon/actor-model-comparison.md)) | ? | | | |
| M1 | Sim | Zatory w ruchu zgodnie z Remake: czekanie przy drzwiach (pusty wiersz `waitDoorway`), sprawdzić przejezdność kafli do odepchnięcia cywila na drodze; scenariusze mierzące czas rozładowania kolumny i zatoru oddziału; potem właściciel decyduje o progach w `movement.json` ([sekcja 5](recon/unit-actor-recon/actor-model-comparison.md)) | ? | | | |
| C1c | UI | „Dynamiczny widok” jako reguła meczu (R1): checkbox w panelu jednej gry obok dynamicznej mgły, przez parametry startu do zapisu (kontener 7→8), znika z ustawień gry; domyślnie włączony; [mapa, sekcja Scope addition](recon/minimap-camera-recon/c1b-map.md) do przemianowania | 330/80 | | | |
| F2 | Render | Jednostki na granicy widoczności: część sprite'a nad szarą mgłą płynnie wymazywana (alfa z przejścia mgły) zamiast wyszarzana; budynki i obiekty dalej wyszarzane | ? | | | |
| HD1 | Render | Płynny ruch (jak „HD movements” w Remake): z obecnej interpolacji za `--smooth-units` zrobić ustawienie z checkboxem, domyślnie wyłączone; kierunek i krok z bieżącego ticka; potem pociski, wyjście z domu i krawędź mgły jako HD2–HD3; podział i rozmiary w [badaniu](recon/smooth-anim-recon/research.md) (razem ~850/200); animacje w B-083 | ? | | | |
| P2c | UI | Linie wykresu wyników gładkie przy skali niecałkowitej (np. x1,5 na 4K): dziś schodkowe, bo rysowane bez wygładzania krawędzi, a przy skali niecałkowitej być może też w teksturze pikseli logicznych (deviations #16; do potwierdzenia); rysować je w pikselach fizycznych z wygładzaniem | ? | | | |
| A1 | Sim | Model aktora: zestaw akcji per rodzaj jednostki (cywil, żołnierz, zwierzę); A1–A4 przed fazą 10 ([porównanie](recon/unit-actor-recon/actor-model-comparison.md)) | ? | | | |
| A2 | Sim | Model aktora: jedno miejsce startu każdej akcji, przerwania zadeklarowane przy akcji | ? | | | |
| A3 | Sim | Model aktora: zadania decydują tylko po końcu akcji (zmiana zapisu); dopiero gdy coś tego wymaga | ? | | | |
| A4 | Sim | Model aktora: chodzenie jako pojedyncze kroki-akcje (zmiana zapisu, największe ryzyko); dopiero gdy coś tego wymaga | ? | | | |

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 12.

## Audyt

Ostatni audyt ryzyk: `35e12fc3` (07.12, AU, sesja 167; raporty w historii gita, katalog `recon/au-audit-recon/`).
Pokrył od `627dc3c`: stan `sim` w zapisie i haszu, zagrożenia determinizmu w `sim`, `ai`, `content` i `data`, parsery
danych, długi bieg misji z AI, zdarzeniami i mgłą dynamiczną z zapisem w połowie. Poza zakresem z założenia: render,
menu i UI. Przegląd determinizmu nie przeczytał dokładnie plików bez trafień wyszukiwania. Nieaudytowane: wszystko od
markera do `main`.
