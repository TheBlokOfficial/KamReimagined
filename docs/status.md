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
| 11: Generator | Generator map budowany od nowa, element po elemencie | | 0.6 |
| 12: Autonomiczne AI | Własne AI v1 przez `PlayerView` ([szkic](design/skirmish-ai.md)), turnieje AI kontra AI, powtórki ([projekt](design/replays.md)) | | 0.7 |
| Kandydat | Tylko stabilizacja: pełny audyt, długie biegi determinizmu | | 0.9 |
| Wydanie | Kompletna potyczka ([ADR-0054](decisions/0054-scope-of-1-0.md)) | | 1.0 |
| Dalej: kampanie | Kampanie TSK i TPR, rozbudowa edytora; wstrzymane etapy: AI ([0030](decisions/0030-enemy-ai.md), 12/14) i zdarzenia ([0031](decisions/0031-mission-events.md), 7/11) | | |
| Dalej: reszta | Import z oryginału i zamienniki (przy publikacji), serwer pośredniczący, czat głosowy | | |

## Plasterki

Kolejka: najwyżej trzy plasterki, każdy służy obecnemu zakładowi z [direction.md](direction.md). Zrobiony od razu wychodzi z
tabeli (historia w gicie, zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie`; `?` to plasterek niezmapowany.

**Generator powstaje od nowa** (właściciel, 26.12): stary kod jest wycięty (tag `generator-old`), został panel, a nowy kładzie
łąkę, miejsca startowe i laski przy nich. Plasterki starego generatora odpadły. Każdy element projektujemy z właścicielem, a agenta wysyłamy dopiero po jego
zgodzie.

| # | Etap | Cel | Wejście | Rozmiar | Status | Sesja | Audyt |
|---|---|---|---|:---:|:---:|:---:|:---:|
| 11.14 | Generator | Rzeka: 1b działająca, przez całą mapę i zakończona jeziorem, zaraz po niej dowolne składy drużyn (drużyna wybierana dla każdego gracza w panelu, np. 5 na 1; dziś tylko podział po równo), potem 1c wygląd brzegów i wody; dalej skarpy, na końcu rozwidlenie i dwie rzeki ([notatka](handoff.md)) | `docs/design/generator-river.md`, `src/mapgen/src/starts.hpp`, `docs/recon/generator-recon/river-banks.md`, `src/mapgen/CLAUDE.md` | 1b 1500/850, 1c 700/300 | w toku | | |
| 11.10 | Generator | Lasek przy starcie działa w różnych rodzajach; poprawić po uwagach właściciela z gry: proste odcinki brzegu ziemi, zbyt równy rozstaw w luźnym lesie, słabo widoczne drobiazgi; usunąć nieużywane `othersOnEarth` po lasach mieszanych. Małe kępy i lasy z dala od startów później | `docs/design/generator-grove.md`, `src/mapgen/src/grove.cpp`, `src/mapgen/CLAUDE.md` | ? | czeka na uwagi | | |
| 11.12 | Generator | Skała z kamieniem, od małych ozdobnych po duże startowe; projekt z właścicielem, potem kod ([notatka](handoff.md)) | `src/mapgen/CLAUDE.md`, `docs/recon/generator-recon/rock-edges.md`, `src/mapgen/src/calm_ground.cpp` | ? | | | |

G5 (trasy i zajętość jednostek) i G6 (warstwy AI) wchodzą z fazą 12. Zakres i kolejność do 1.0:
[ADR-0054](decisions/0054-scope-of-1-0.md).

## Audyt

Marker: `efcae56b` (23.12, koniec fazy 10; poważne uwagi poprawione). Nieaudytowane od markera do `main`: `mapgen`, `mapdoc`
(warstwy, podmiana mapy), strona generatora, „Płaski teren”, „Warstwy” i pędzel drzew w `game`, szum w `core`, mgła i światło gruntu w `render`. Same poprawki po audycie mają zielone testy, ale osobnego przeglądu nie miały.
