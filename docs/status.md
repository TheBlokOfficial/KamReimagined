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

**Generator powstaje od nowa** (właściciel, 26.12): stary kod jest wycięty (tag `generator-old`), został panel i płaska mapa ze
startami. Plasterki starego generatora odpadły. Każdy element projektujemy z właścicielem, a agenta wysyłamy dopiero po jego
zgodzie.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| 11.8 | Generator | Rzeźba łąki, równa ilość spokojnego gruntu dla każdego gracza, polecenie do zdjęć i strona „jak dodać element”; potem nierówności i trawa w kępach ([projekt](design/generator-structure.md)) | 900/450 | w toku | | |
| 11.9 | Edytor | Okienko „Warstwy” z ukrywaniem gór i obiektów; tylko podgląd, mapa się nie zmienia. Potem: wybrany krzak, kwiat lub inny mały obiekt sieje się z gęstością, a najmniejszy pędzel stawia zawsze jeden (właściciel, 26.12) | 1500/350 | w toku | | |
| 11.10 | Generator | Lasek: kępy drzew z gęstym środkiem i nieregularnym brzegiem; po nim skała z kamieniem | ? | | | |

G5 (trasy i zajętość jednostek) i G6 (warstwy AI) wchodzą z fazą 12. Zakres i kolejność do 1.0:
[ADR-0054](decisions/0054-scope-of-1-0.md).

## Audyt

Marker: `efcae56b` (23.12, koniec fazy 10; poważne uwagi poprawione). Nieaudytowane od markera do `main`: `mapgen`, `mapdoc`
(warstwy, podmiana mapy), strona generatora w `game`, szum w `core`, mgła i światło gruntu w `render`. Same poprawki po audycie mają zielone testy, ale osobnego przeglądu nie miały.
