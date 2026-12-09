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
| C1b | UI | Przywrócić przycinanie minimapy do odkrytego obszaru (tryb nowy; klasyczny = cała mapa), usunięte w C1 (`7605b71c`): ramka rośnie z mgłą w proporcjach mapy, przezroczyste pasy; granice kamery zostają tylko z terenu; prostokąt kamery przycięty do pokazanego obszaru i domknięty; klik na minimapie mapuje na pokazany obszar; ramka nie trafia do zapisu, po wczytaniu liczona z odkrytych kafli; po C2 ([mapa](recon/minimap-camera-recon/c1b-map.md)) | 750/430 | | | |
| C1c | UI | Klasyczna minimapa jako reguła meczu: checkbox w panelu jednej gry obok dynamicznej mgły, przez parametry startu do zapisu (jak mgła), znika z ustawień gry; domyślnie przycięta; po C1b ([mapa, sekcja Scope addition](recon/minimap-camera-recon/c1b-map.md)) | ? | | | |
| C2 | UI | Kamera na starcie misji z `!CENTER_SCREEN` gracza jak w Remake (R4), test parsera; po C1 | 450/80 | | | |
| C3 | Dokumentacja | Minimapa: minimap.md, ADR-0032, deviations #66, usunięcie marginesu z `minimap.json`; ustawienie klasycznej minimapy zostaje; po C1b | 250/60 | | | |
| G1a | Render | Obwódka zaznaczenia kafli: czysta geometria (pierścienie z narożnikami po dwusiecznej, limit ostrza 4h z fazowaniem, krawędzie wewnętrzne wielokaflowych kształtów raz, jak siatka w Remake) i test, bez podpięcia ([mapa](recon/tile-outline-recon/g1-map.md)) | 80/360 | | | |
| G1b | Render | Obwódka: podpięcie geometrii G1a w shaderze i VBO terenu; po G1a | 350/170 | | | |
| P6 | Audio | Wszystkie 9 języków mowy w paczce, język za tekstem (jak Remake), zmiana na żywo bez restartu jako odstępstwo ([badanie](recon/speech-locales-recon/research.md)) | 210/140 | | | |
| P10a | Treść | Podgląd mapy w menu jednej misji jak w Remake (rysowany z `.map` i `.dat` przy wyborze, 191x191 sepia, tylko kafle odkryte dla lokacji): generator w `content` z testem ([badanie](recon/menu-preview-recon/research.md)) | 450/330 | | | |
| P10b | Menu | Podgląd: strona menu i wgranie obrazu (poluzowany warunek rozmiaru w `GameUi::setMinimapImage`) | 900/140 | | | |
| P10c | Menu | Podgląd: znaczniki lokacji jako piksele obrazu z opisem Outline, wybór kliknięciem przy kilku lokacjach ludzkich | 600/160 | | | |
| P2b | UI | Wykres wyników jak w Remake, reszta: przełączanie serii kliknięciem w legendę, podświetlenie po najechaniu, znacznik końca pokoju, reguła przycinania, rozmiar 610x574 z przesunięciem lewego panelu jak w Remake, przełączenia trwają do zamknięcia ekranu ([badanie](recon/results-memo-recon/research.md), [mapa](recon/results-memo-recon/p2b-map.md)) | 351/172 | | | |
| K1 | Kod | Tylko gołe odsyłacze w komentarzach (7 miejsc, bez powodu słowami): odtworzyć powód albo usunąć; lista w [mapie](recon/comment-cleanup-recon/k1-map.md). Reszta znika przy okazji zmian (CLAUDE.md, Comments) | 100/9 | | | |
| D7 | Dokumentacja | UI, menu, dźwięk; odłożony, aż praca nad UI go wymusi | — | | | |
| D4 | Dokumentacja | Mgła i minimapa, krótko; odłożony, aż praca nad mgłą go wymusi | — | | | |
| D3 | Dokumentacja | AI przeciwnika: co z modułu `ai` zostaje; odłożony do pracy nad autonomicznym AI | — | | | |

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 12.

## Audyt

Ostatni audyt ryzyk: `35e12fc3` (07.12, AU, sesja 167; raporty w historii gita, katalog `recon/au-audit-recon/`).
Pokrył od `627dc3c`: stan `sim` w zapisie i haszu, zagrożenia determinizmu w `sim`, `ai`, `content` i `data`, parsery
danych, długi bieg misji z AI, zdarzeniami i mgłą dynamiczną z zapisem w połowie. Poza zakresem z założenia: render,
menu i UI. Przegląd determinizmu nie przeczytał dokładnie plików bez trafień wyszukiwania. Nieaudytowane: wszystko od
markera do `main`.
