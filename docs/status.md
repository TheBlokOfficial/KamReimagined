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
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie`; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| 11.1 | Generator: projekt | Nota projektowa pierwszego kroku z [ustaleń](design/editor-generator.md#generator): stos warstw w edytorze i podstawowy generator (komponenty etapu 1), 2–3 warianty, potem przegląd i ADR | 1100/300 | | | |
| 11.5 | Generator: warstwy | Podstawowy system warstw w edytorze: stos, panel, ręczne szlify na wierzchu | ? | | | |
| 11.6 | Generator: podstawa | Podstawowy generator od planu do grywalnej mapy, komponenty etapu 1 | ? | | | |
| 11.7 | Generator: wzorce | Zrzuty z gry (`--screenshot`, `--camera`) z map Remake'a: bajorka, plaże, morza, góry, skarpy, kępy, bagna, potoki, wulkany, mosty, wodospady i ich zestawienia; drugi agent wybiera najlepsze bez nazw map, właściciel ogląda finalistów | ? | | | |
| 11.2 | Generator: grunt | Pomiar kosztu przeliczania przejść przy wzroście drzew na mapie 1024x1024 z wieloma drzewami, przed generowanymi lasami | ? | | | |
| 11.3 | Generator: grunt | Limity nachylenia z kodu do plików danych, pierwszy z trzech plasterków stałych reguł ([mapa](recon/data-rules-recon/map.md)) | ? | | | |
| 11.4 | Generator: grunt | Wygląd malowanego terenu: twarda krawędź piasku i wody przy skale, powtarzalna siatka kafli na dużej skale | ? | | | |
| 12.1 | Autonomiczne AI | Gracz komputerowy na mapie z edytora: ustawienia komputera i mapy do 24 graczy przy 12 miejscach w lobby | ? | | | |
| 12.2 | Autonomiczne AI | Bieg samych komputerów z `--map`, dziś człowiek dostaje domyślne miejsce mapy; potrzebne do turniejów | ? | | | |
| 12.3 | Autonomiczne AI | Nazwa stanu jednostki (zadanie, faza, akcja) do diagnozy, razem z nakładką G5 | ? | | | |
| 12.4 | Autonomiczne AI | Klucze `"serf"`, `"builder"`, `"timber"`, `"stone"` z `sim/src/world.cpp` jako role w danych ([mapa](recon/data-rules-recon/map.md)) | 900/190 | | | |
| K1 | Kandydat | Łucznicy strzelają przy odwrocie: najpierw dwa scenariusze z mostem, poprawka, gdy któryś padnie ([diagnoza](recon/archer-retreat-recon/diagnosis.md)) | 900/160 | | | |
| K2 | Kandydat | Czarna klatka przy starcie, zanim pojawi się ekran ładowania ([mapa](recon/ui-pack-recon/map.md)) | 250/35 | | | |
| K3 | Kandydat | Pytanie przy zamykaniu okna w trakcie meczu, także próbnego z edytora, gdzie giną niezapisane zmiany mapy | ? | | | |
| K4 | Kandydat | Werbunek w ratuszu z blokadami jednostek (`World::unitLocked`, `World::townHallMilitiaLocked`); samego werbunku jeszcze nie ma | ? | | | |
| K5 | Kandydat | Wersja zgodności sieci (protokół, symulacja, skrót danych) zamiast dokładnej etykiety buildu | ? | | | |

G5 (trasy i zajętość jednostek) i G6 (warstwy AI) wchodzą z fazą 12. Zakres i kolejność do 1.0:
[ADR-0054](decisions/0054-scope-of-1-0.md).

## Audyt

Marker: `efcae56b` (23.12, koniec fazy 10; poważne uwagi poprawione). Nieaudytowane od markera do `main`: nic poza
dokumentami. Same poprawki po audycie mają zielone testy, ale osobnego przeglądu nie miały.
