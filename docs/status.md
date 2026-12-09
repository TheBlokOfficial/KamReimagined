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
| F3 | Render | Obiekty mapy (drzewa, pnie, sadzonki, zboże, wino, kamień) w szarej mgle rysowane z pamięci gracza (`m_seenView`), nie z żywego świata; etap zamrożony, animacja zostaje, ścięty las stoi do ponownego zobaczenia ([badanie](recon/fog-memory-recon/trees-research.md), przekazanie w [c1d-details](recon/minimap-camera-recon/c1d-details.md)) | ~100/10 | | | |
| F4 | Sim/Render | Jednostka zabita w trakcie kroku umiera w miejscu: animacja śmierci (szkielet) nie może sunąć z kafla na kafel; najpierw ustalić przyczynę (stan kroku w `sim` po śmierci czy przesunięcie kroku/interpolacja w renderze) i przekazać ją właścicielowi; zachowanie Remake jako wzór | ? | | | |
| F2 | Render | Jednostki na granicy widoczności: część sprite'a nad szarą mgłą płynnie wymazywana (alfa z przejścia mgły) zamiast wyszarzana; budynki i obiekty dalej wyszarzane | ? | | | |
| HD1 | Render | Płynny ruch (jak „HD movements” w Remake): z obecnej interpolacji za `--smooth-units` zrobić ustawienie z checkboxem, domyślnie wyłączone; kierunek i krok z bieżącego ticka; potem pociski, wyjście z domu i krawędź mgły jako HD2–HD3; podział i rozmiary w [badaniu](recon/smooth-anim-recon/research.md) (razem ~850/200); animacje w B-083 | ? | | | |
| P2c | UI | Linie wykresu wyników gładkie przy skali niecałkowitej (np. x1,5 na 4K): dziś schodkowe, bo rysowane bez wygładzania krawędzi, a przy skali niecałkowitej być może też w teksturze pikseli logicznych (deviations #16; do potwierdzenia); rysować je w pikselach fizycznych z wygładzaniem | ? | | | |
| C1c | UI | Klasyczna minimapa jako reguła meczu: checkbox w panelu jednej gry obok dynamicznej mgły, przez parametry startu do zapisu (jak mgła), znika z ustawień gry; domyślnie przycięta; po C1b ([mapa, sekcja Scope addition](recon/minimap-camera-recon/c1b-map.md)) | 330/80 | | | |
| C3 | Dokumentacja | Minimapa: ADR-0032 do stanu po C1d (ramka = odkryty prostokąt + margines 8 kafli śledzony na bieżąco, granica kamery tylko rośnie); sprawdzić zgodność minimap.md i deviations #66 (C1d je poprawił); ustawienie klasycznej minimapy zostaje; po C1c | 250/60 | | | |

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 12.

## Audyt

Ostatni audyt ryzyk: `35e12fc3` (07.12, AU, sesja 167; raporty w historii gita, katalog `recon/au-audit-recon/`).
Pokrył od `627dc3c`: stan `sim` w zapisie i haszu, zagrożenia determinizmu w `sim`, `ai`, `content` i `data`, parsery
danych, długi bieg misji z AI, zdarzeniami i mgłą dynamiczną z zapisem w połowie. Poza zakresem z założenia: render,
menu i UI. Przegląd determinizmu nie przeczytał dokładnie plików bez trafień wyszukiwania. Nieaudytowane: wszystko od
markera do `main`.
