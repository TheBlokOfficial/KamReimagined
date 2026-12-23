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
| 11.6g | Generator: sceny | Złoża startowe układane razem z krajobrazem: węgiel wstęgą u stóp góry z kopalniami, własny kształt góry, oszczędny akcent; najpierw poprawić [projekt](design/generator-scenes.md) według [recenzji](design/reviews/generator-scenes-review.md) i [pomiaru](recon/generator-recon/coal-scenes.md) i zapisać ADR, potem pierwszy plasterek | 1500/600 | | | |
| 11.6k | Generator: charakter mapy | Cała mapa ma rozpoznawalny charakter (łąka, las, sucha ziemia, tundra, zima i to, co pomiędzy): podstawa gruntu, drzewa i poszycie wynikają z klimatu, zamiast łąki z plamami ziemi wokół gór; śnieg | ? | w toku | | |
| 11.6l | Generator: przestrzeń i drogi | Mapa ułożona z perspektywy gracza, który przez nią idzie: którędy prowadzi droga, dokąd się nią dojdzie, gdzie jest ciasno, a gdzie wychodzi się na otwartą przestrzeń; dziś plan pilnuje przejść, balansu i odległości, a kształt przestrzeni między nimi jest przypadkowy. Zaczyna się od obejrzenia map ręcznych pod tym kątem i projektu z wariantami; jeden z przykładów dobrej kompozycji, nie wzorzec: `screenshots/generator/composition-reference.webp` | ? | | | |
| 11.6h | Generator: brzegi skał i złóż | Pas rudy u stopy jałowej góry, złoże obrastające sąsiada, pierścień i pasy ziemi wokół gór, kamień, którego nie da się wydobyć (ziarno 11, 4 graczy: 156 z 344 kafli, przez postrzępiony południowy brzeg złoża w `homes.cpp`), trzy równe miejsca pod kopalnie zamiast całego przodu, główny element 5–14 % mapy ([przyczyny i decyzje](recon/generator-recon/rock-edges.md)); po 11.6g | ? | | | |
| 11.6i | Generator: skarpy | Skarpa jako forma granicy między obszarami ([pomiar i mapa](recon/generator-recon/scarps.md)); potem przepaść jako przegroda (czarny wąwóz o skalnych brzegach, z mostem) jako cecha nielicznych map, które są na niej zbudowane, jeden rodzaj mostu na mapę, i w głębi wielkich gór i potoki lawy jako rzadki akcent | 1800/350 | | | |
| 11.6j | Generator: fałdy gruntu i wody | Fałdy gruntu dłuższe i wyraźniejsze, mniej drobnych plamek (na arkuszu nadal słabe); duże jeziora i morza całkiem płaskie, na rzekach przypadkowe ostre grzbiety; fałdowanie rzek, jezior i mórz według map ręcznych | ? | w toku | | |
| 11.6f | Generator: sens mostów | Każda przeprawa ma w planie zadanie (główna droga, flanka, łącznik sojuszników), a ich liczba z tego wynika; powtórzone i bez zadania odpadają; rzeki 5–8 kratek, zaokrąglone rogi wody, lżejszy łuk mostu, przejście ziemne wysoko nad wodą ([wzór](recon/generator-recon/bridges.md)) | 1200/500 | | | |
| 11.6d | Generator: kompozycja | Plasterek 3 [szkicu](design/generator-sketch.md) (rzeki i pasma prowadzone przez szkic, z [mapy rzek i grzbietów](recon/generator-recon/rivers-ridges.md)); masyw jako główny element bez „wytłoczki”, mapy na 8 i więcej graczy, które wyglądają jak mozaika, czas generowania 0,65 s zamiast 0,28 s | 1200/500 | w toku | | |
| 11.6c | Generator: rzemiosło | Reszta listy: kształt gór, kamień bez płaskich łat, kępy drzew jednego rodzaju, trzciny, głazy, krzaki; potem nowy ślepy test | 1500/600 | w toku | | |
| 11.6e | Generator: uczciwość i warstwy | Podobna ilość rudy i miejsc na kopalnie u każdego gracza z ustawieniem balansu (symetryczna, uczciwa, różnorodna), ruda bliższa sąsiadowi niż właścicielowi (3 graczy na 36 mapach), reszta pomiarów planu, zapis na warstwy | ? | | | |
| 11.5c | Warstwy: edytor | Plasterki 3–5 z projektu: plik, panel, warstwy generatora | 2400/1350 | | | |
| 11.3 | Generator: grunt | Limity nachylenia z kodu do plików danych, pierwszy z trzech plasterków stałych reguł ([mapa](recon/data-rules-recon/map.md)) | ? | | | |
| 11.4 | Generator: grunt | Wygląd malowanego terenu: twarda krawędź piasku i wody przy skale, powtarzalna siatka kafli na dużej skale | ? | | | |
| 11.8 | Generator: proporcje | Mapy prostokątne: szerokość i wysokość zamiast jednego boku w `mapgen`, `tools/mapgen` i na stronie generatora | ? | | | |
| 11.9 | Większe mapy | Pomiar obecnego A* na dużych mapach, potem szukanie tras blokami (z daleka tylko osiągalność i szacunek, dokładnie tylko najbliższy odcinek) i zniesienie limitu 256; zaczyna się od rozpoznania i projektu | ? | | | |

G5 (trasy i zajętość jednostek) i G6 (warstwy AI) wchodzą z fazą 12. Zakres i kolejność do 1.0:
[ADR-0054](decisions/0054-scope-of-1-0.md).

## Audyt

Marker: `efcae56b` (23.12, koniec fazy 10; poważne uwagi poprawione). Nieaudytowane od markera do `main`: `mapgen`, `mapdoc`
(warstwy, podmiana mapy), strona generatora w `game`, szum w `core`, mgła w `render`. Same poprawki po audycie mają zielone testy, ale osobnego przeglądu nie miały.
