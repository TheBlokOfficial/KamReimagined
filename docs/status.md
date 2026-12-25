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
| 11.6s | Generator | [Czas generowania](design/generator-slices.md#generation-time): przy 12 graczach do 42 s | ? | | | |
| 11.6r | Generator | [Elementy jako moduły](design/generator-slices.md#elements-as-modules): warianty, warsztat jednego elementu, przełączniki | ? | | | |
| 11.6m | Generator | [Reszta planu ołówkiem](design/generator-slices.md#pencil-plan): K2b-2 ([mapa](recon/generator-recon/pencil-k2b-map.md)) i K3b, miara „Closing cost” | 3000/1300 | | | |
| 11.6o | Generator | [Reszta zamiany planu w teren](design/generator-slices.md#plan-into-terrain) | ? | | | |
| 11.6p | Generator | [Morze jako brzeg mapy](design/generator-slices.md#sea) w planie, po ocenie szkiców | ? | | | |
| 11.6k | Generator | [Charakter mapy i śnieg](design/generator-slices.md#character) | 900/300 | | | |
| 11.6q | Generator | [Zwierzęta](design/generator-slices.md#animals): wilki, kraby, zwierzęta wodne, a na części map ryby | ? | | | |
| 11.6g | Generator | [Góry, skarpy i przepaście](design/generator-slices.md#mountains-and-barriers) | ? | | | |
| 11.6e | Generator | [Uczciwość i opcje mapy](design/generator-slices.md#fairness-and-options) | ? | | | |
| 11.6t | Generator | [Generowanie krok po kroku w edytorze](design/generator-slices.md#generation-step-by-step-in-the-editor) | ? | | | |

G5 (trasy i zajętość jednostek) i G6 (warstwy AI) wchodzą z fazą 12. Zakres i kolejność do 1.0:
[ADR-0054](decisions/0054-scope-of-1-0.md).

## Audyt

Marker: `efcae56b` (23.12, koniec fazy 10; poważne uwagi poprawione). Nieaudytowane od markera do `main`: `mapgen`, `mapdoc`
(warstwy, podmiana mapy), strona generatora w `game`, szum w `core`, mgła w `render`. Same poprawki po audycie mają zielone testy, ale osobnego przeglądu nie miały.
