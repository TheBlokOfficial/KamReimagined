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
| Dokumentacja stanu podsystemów | | 5/7 | ✓ (D3, D4, D7 odłożone do potrzeby) |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| P0 | UI | Zwój ustawień w grze po scaleniu nadal odbiega od Remake (zrzuty właściciela 09.12): u nas pergamin ~1,6x szerszy i ~1,3x wyższy niż treść, prawa i dolna część pusta; w Remake zwój obejmuje treść ciasno (~330x310 px przy skali 1x), a przycisk Zamknij leży przy dolnej krawędzi. Sprawdzić rozmiar i przycinanie guiMain 18 (natywny rozmiar sprite'a kontra forma 670x640 z [badania](recon/ingame-settings-recon/research.md)), skalowanie tła i fallback rxGui 409; także kolor etykiet suwaków (u nas biały, inny font). W tej samej paczce: poprawka B-063 (`PanelUi::showsMinimap()`) chowa minimapę w panelu bocznym, gdy otwarta jest zakładka Opcje albo okno ustawień; w Remake minimapa w panelu zostaje widoczna, chowa się tylko pod stronami na cały ekran (wyniki). Przyczyna: minimapa jest rysowana osobno w `GameUi::draw`, poza drzewem widżetów, więc nie zna widoczności stron. Poprawka: minimapa jako widżet panelu (jak `TKMMinimapView` w Remake), flaga `showsMinimap()` usunięta ([mapowanie](recon/ingame-settings-recon/p0-mapping.md)) | 620/190 | | | |
| P1 | Symulacja | Chatka drwala pokazuje drwala po wyjściu głodnego pracownika ([diagnoza](recon/woodcutter-anim-recon/diagnosis.md)) | 220/120 | | | |
| P2 | UI | Kreska wykresów wyników i wierność wykresu z Remake; wysokość wiersza memo 20 (kampanie 16); pozycja jedzących w karczmie ([wykresy i memo](recon/results-memo-recon/research.md), [karczma](recon/inn-eaters-recon/diagnosis.md)) | ~330/120 | | | |
| P3 | UI | Panel budynku, po kolei w jednym pliku: Warownia H-C1, wspólne przyciski H-C2 (z kliknięciem w obraz), drwal F1, warsztaty F3, targ F4; kolejność składników tylko w prezentacji ([wspólne](recon/house-panel-recon/common.md), [strony](recon/house-panel-recon/pages.md)) | rozmiary w notatkach | | | |
| P4 | Gra | Wpisy dziennika dla zdarzeń domów (brak pracownika, wyczerpanie, zamówienie), zapis kontenera 6→7 ([diagnoza](recon/message-log-recon/diagnosis.md)) | 550/245 | | | |
| P5 | Render | Skala UI: najpierw sharp bilinear (rozmycie przy 1,5x), potem Auto = wysokość/1440 co 0,25 i presety 1–2 co 0,25; opis odstępstwa #16 ([badanie](recon/ui-scale-recon/research.md)) | 900/150 + 700/120 | | | |
| P6 | Audio | Wszystkie 9 języków mowy w paczce, język za tekstem (jak Remake), zmiana na żywo bez restartu jako odstępstwo ([badanie](recon/speech-locales-recon/research.md)) | 210/140 | | | |
| P7 | Symulacja | Przejścia terenu przy wydobyciu kamienia: śnieg i ostre krawędzie ([diagnoza](recon/stone-mining-recon/diagnosis.md)) | 350/165 | | | |
| P8 | Platforma | Przejścia okna przy pełnym ekranie: wyjście z pełnego ekranu najpierw pokazuje pasek tytułu, potem skacze do zapamiętanego rozmiaru; przy oknie zmaksymalizowanym wejście i wyjście dają animację zoomu w lewy górny róg, a okno po wyjściu jest małe i dopiero się maksymalizuje. Najpierw badanie (`src/platform/src/window.cpp`, kolejność zmian stylu, rozmiaru i stanu maksymalizacji; [badanie](recon/fullscreen-recon/research.md)) | 330/90 | | | |
| K1 | Kod | Tylko gołe odsyłacze w komentarzach (~50–80, bez powodu słowami): odtworzyć powód albo usunąć; lista w [przeglądzie](recon/comment-cleanup-recon/survey.md). Reszta znika przy okazji zmian (CLAUDE.md, Comments) | ? | | | |
| D7 | Dokumentacja | UI, menu, dźwięk; odłożony, aż praca nad UI go wymusi | — | | | |
| D4 | Dokumentacja | Mgła i minimapa, krótko; odłożony, aż praca nad mgłą go wymusi | — | | | |
| D3 | Dokumentacja | AI przeciwnika: co z modułu `ai` zostaje; odłożony do pracy nad autonomicznym AI | — | | | |
| F-164c | Symulacja | Brakujący scenariusz F-164 dla ścieżki logistyki (głodny tragarz w domu wysłany przez przebieg logistyki); prawdopodobnie nowe słownictwo `units[].insideHouse` ([handover](recon/f164-occupancy-recon/fix-handover.md)) | ? | | | |

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 12.

## Audyt

Ostatni audyt ryzyk: `35e12fc3` (07.12, AU, sesja 167; raporty w historii gita, katalog `recon/au-audit-recon/`).
Pokrył od `627dc3c`: stan `sim` w zapisie i haszu, zagrożenia determinizmu w `sim`, `ai`, `content` i `data`, parsery
danych, długi bieg misji z AI, zdarzeniami i mgłą dynamiczną z zapisem w połowie. Poza zakresem z założenia: render,
menu i UI. Przegląd determinizmu nie przeczytał dokładnie plików bez trafień wyszukiwania. Nieaudytowane: wszystko od
markera do `main`.
