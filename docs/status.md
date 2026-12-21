# Status

Fazy, etapy i plasterki; jedyne miejsce ze stanem realizacji. Rzeczy zauważone, ale niezaplanowane, są w
[backlogu](backlog.md), decyzje w [rejestrze ADR-ów](decisions/README.md), odstępstwa i kierunki produktu w
[deviations.md](design/deviations.md).

## Fazy

Wersja po zamknięciu fazy według [ADR-0036](decisions/0036-version-numbering-to-1-0.md); obecna 0.4.0.

| Faza | Zakres | Status | Wersja |
|---|---|:---:|:---:|
| 0–3 | Pierwszy obraz, świat z misji, wojsko, gospodarka | ✓ | |
| 4: Pętla gry | Menu, cele misji, zapis i wczytanie, dźwięk | ✓ | |
| 5: Przeciwnik | AI i zdarzenia misji (wstrzymane do fazy 13), mgła wojny | ✓ | |
| 6: Fundament | Paczka ZIP, audyt ryzyk, importer zasobów | ✓ | 0.2 |
| 7: Pętla meczu | Lobby, zwycięstwo, wyniki, rewanż | ✓ | 0.3 |
| 8: Multiplayer | Lockstep przez ENet, serwer dedykowany | ✓ | 0.4 |
| 9: Rdzeń | Porządki w `Shell`, `Application` i `World` przed edytorem ([projekt](design/core-split.md)) | | |
| 10: Edytor | Edytor map z paneli gry, format mapy z warstwami terenu i moduł nakładek ([projekt](design/editor-generator.md)) | | 0.5 |
| 11: Generator | Generator map od układu graczy w dół ([projekt](design/editor-generator.md#generator)) | | 0.6 |
| 12: Autonomiczne AI | AI v1 przez `PlayerView`, turnieje AI kontra AI, powtórki ([projekt](design/replays.md)) | | 0.7 |
| 13: Kampanie | Kampanie TSK i TPR, rozbudowa edytora; wznowienie wstrzymanych etapów: AI ([0030](decisions/0030-enemy-ai.md), 12/14) i zdarzenia ([0031](decisions/0031-mission-events.md), 7/11) | | 0.8 |
| Kandydat | Tylko stabilizacja: pełny audyt, długie biegi determinizmu | | 0.9 |
| Wydanie | | | 1.0 |
| Dalej | Import z oryginału i zamienniki (przy publikacji), serwer pośredniczący, czat głosowy | | |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| 1 | Faza 9 | Mapowanie plasterków fazy 9 do `docs/recon/phase9-recon/` według [core-split.md](design/core-split.md), ADR-0051 i ADR-0052; wpisanie rozmiarów i cięć | 3000/800 | | | |

Kolejność faz przyjęta przez właściciela, do elastycznego dostosowania ([ADR-0034](decisions/0034-roadmap-to-1-0.md)).
Od 21.12 rdzeń jest osobną fazą 9 i generator stoi przed AI, więc edytor, generator, AI i kampanie mają numery 10–13
([ADR-0050](decisions/0050-core-phase-and-generator-before-ai.md)).

## Audyt

Marker: `4e66b37a` (21.12, audyt fazy 8: pola stanu, determinizm, parsery, otwarte poprawki, długi bieg MP z zapisem i
powrotem do gry). Nieaudytowane od markera do `main`: nic.
