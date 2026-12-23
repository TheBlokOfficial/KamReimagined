# Status

Fazy, etapy i plasterki; jedyne miejsce ze stanem realizacji. Rzeczy zauważone, ale niezaplanowane, są w
[backlogu](backlog.md), decyzje w [rejestrze ADR-ów](decisions/README.md), odstępstwa i kierunki produktu w
[deviations.md](design/deviations.md).

## Fazy

Wersja po zamknięciu fazy według [ADR-0036](decisions/0036-version-numbering-to-1-0.md); obecna 0.5.0.

| Faza | Zakres | Status | Wersja |
|---|---|:---:|:---:|
| 0–3 | Pierwszy obraz, świat z misji, wojsko, gospodarka | ✓ | |
| 4: Pętla gry | Menu, cele misji, zapis i wczytanie, dźwięk | ✓ | |
| 5: Przeciwnik | AI i zdarzenia misji (wstrzymane, wracają z kampaniami), mgła wojny | ✓ | |
| 6: Fundament | Paczka ZIP, audyt ryzyk, importer zasobów | ✓ | 0.2 |
| 7: Pętla meczu | Lobby, zwycięstwo, wyniki, rewanż | ✓ | 0.3 |
| 8: Multiplayer | Lockstep przez ENet, serwer dedykowany | ✓ | 0.4 |
| 9: Rdzeń | Porządki w `Shell`, `Application` i `World` przed edytorem ([projekt](design/core-split.md)) | ✓ | |
| 10: Edytor | Edytor map z paneli gry ([zakres i projekt](design/editor.md)), [format mapy](design/map-format.md), [nakładki](design/gizmo.md) | ✓ | 0.5 |
| 11: Generator | Generator map od układu graczy w dół ([ustalenia i materiały](design/editor-generator.md#generator)) | | 0.6 |
| 12: Autonomiczne AI | Własne AI v1 przez `PlayerView` ([szkic](design/skirmish-ai.md)), turnieje AI kontra AI, powtórki ([projekt](design/replays.md)) | | 0.7 |
| Kandydat | Tylko stabilizacja: pełny audyt, długie biegi determinizmu | | 0.9 |
| Wydanie | Kompletna potyczka ([ADR-0054](decisions/0054-scope-of-1-0.md)) | | 1.0 |
| Dalej: kampanie | Kampanie TSK i TPR, rozbudowa edytora; wstrzymane etapy: AI ([0030](decisions/0030-enemy-ai.md), 12/14) i zdarzenia ([0031](decisions/0031-mission-events.md), 7/11) | | |
| Dalej: reszta | Import z oryginału i zamienniki (przy publikacji), serwer pośredniczący, czat głosowy | | |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie`; `?` to plasterek niezmapowany. W kolejce są
tylko plasterki bieżącej fazy; drobiazgi do późniejszych faz czekają w [backlogu](backlog.md).

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| 11.6n | Generator: drobne obiekty | Z bliska mapy są puste: krzaki, kamyki, pnie, suche drzewa, grzyby i trzciny tam, gdzie mają powód (przy lesie, pod skałą, nad wodą), spokojniejszy środek łąki, rzadsze drzewa na skraju lasu; na mapach ręcznych 65–95 na 1000 kratek, u nas 0 ([pomiar](recon/generator-recon/map-character.md)); nie zabierają miejsca pod miasto | 400/150 | | | |
| 11.6h | Generator: widoczne szwy | Ślady maszyny, niezależne od rdzenia: cienka linia trawy między ziemią góry a ziemią łąki oraz proste krawędzie ziemi (`owner-green-line.webp`), pas rudy u stopy jałowej góry i złoże obrastające sąsiada ([przyczyny](recon/generator-recon/rock-edges.md), punkty 1, 2 i 5), pole węgla wyglądające jak wycięte górą, z równym odstępem dookoła (`owner-coal-cut-by-mountain.webp`), za blady węgiel (2,2 na kafel, ręczne 2,6), ostre ciemne brzegi przy niektórych rzekach; fałdy gruntu wyraźniejsze i o różnej sile na różnych mapach; zrzuty w `screenshots/generator/` | 1300/350 | | | |
| 11.6m | Generator: nowy rdzeń | Projekt od nowa tego, jak powstaje mapa, z pytaniem wprost, co wyrzucamy: najpierw jeden zamysł całej mapy, z niego miejsca i drogi (którędy się idzie, gdzie jest ciasno, a gdzie otwarcie, co przyciąga wzrok), dopiero potem góry, rzeki, przepaście i złoża, które te miejsca tworzą. 2–3 warianty i szybki prototyp samego układu bez grafiki do oceny właściciela. Od razu osobna szerokość i wysokość przeprawy z zadaniem i mapy na 8 i więcej graczy, które dziś wyglądają jak mozaika ([mosty](recon/generator-recon/bridges.md)). Źródła: [idea](design/generator-idea.md), [najmocniejsze kompozycje](recon/generator-recon/map-character.md), [rzeki i pasma](recon/generator-recon/rivers-ridges.md), przykład w `screenshots/generator/composition-reference.webp` | 1500/300 | | | |
| 11.6k | Generator: charakter mapy | [Pomiar, plasterki i decyzje](recon/generator-recon/map-character.md): łąka i ziemia z jedną podstawą, step, śnieg; suwak klimatu; potem nowy ślepy test | 900/300 | | | |
| 11.6g | Generator: sceny | Reszta [projektu](design/generator-scenes.md) (S2, S3, S5–S7) i góry według [brzegów skał](recon/generator-recon/rock-edges.md): trawa przy rudzie, trzy równe miejsca pod kopalnie, mniejszy główny masyw; przejrzeć po 11.6m, bo rdzeń zmienia ich podstawę | ? | | | |
| 11.6i | Generator: skarpy | Po 11.6m. Skarpa jako forma granicy między obszarami ([pomiar i mapa](recon/generator-recon/scarps.md)); potem przepaść jako przegroda (czarny wąwóz o skalnych brzegach, z mostem) jako cecha nielicznych map, które są na niej zbudowane, jeden rodzaj mostu na mapę, i w głębi wielkich gór i potoki lawy jako rzadki akcent | 1800/350 | | | |
| 11.6e | Generator: uczciwość i warstwy | Podobna ilość rudy i miejsc na kopalnie u każdego gracza z ustawieniem balansu (symetryczna, uczciwa, różnorodna), ruda bliższa sąsiadowi niż właścicielowi (3 graczy na 36 mapach), reszta pomiarów planu, zapis na warstwy | ? | | | |
| 11.5c | Warstwy: edytor | Plasterki 3–5 z projektu: plik, panel, warstwy generatora | 2400/1350 | | | |
| 11.3 | Generator: grunt | Limity nachylenia z kodu do plików danych, pierwszy z trzech plasterków stałych reguł ([mapa](recon/data-rules-recon/map.md)) | ? | | | |
| 11.4 | Generator: grunt | Wygląd malowanego terenu: twarda krawędź piasku i wody przy skale, powtarzalna siatka kafli na dużej skale | ? | | | |
| 11.9 | Większe mapy | Pomiar obecnego A* na dużych mapach, potem szukanie tras blokami (z daleka tylko osiągalność i szacunek, dokładnie tylko najbliższy odcinek) i zniesienie limitu 256; zaczyna się od rozpoznania i projektu | ? | | | |

G5 (trasy i zajętość jednostek) i G6 (warstwy AI) wchodzą z fazą 12. Zakres i kolejność do 1.0:
[ADR-0054](decisions/0054-scope-of-1-0.md).

## Audyt

Marker: `efcae56b` (23.12, koniec fazy 10; poważne uwagi poprawione). Nieaudytowane od markera do `main`: `mapgen`, `mapdoc`
(warstwy, podmiana mapy), strona generatora w `game`, szum w `core`, mgła w `render`. Same poprawki po audycie mają zielone testy, ale osobnego przeglądu nie miały.
