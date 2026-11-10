# Roadmapa

Co trwa, co dalej i co czeka na decyzję właściciela projektu, według obszarów prac. Fazy 0 (pierwszy obraz), 1 (świat
z misji) i 2 (wojsko) są zamknięte, trwa faza 3, gospodarka. Rzeczy zauważone, ale jeszcze nie zaplanowane, są
w [backlogu](backlog.md), a decyzje w [rejestrze ADR-ów](decisions/README.md). Stan faz zmienia tylko właściciel
projektu.

## Gospodarka

Etapy G1 i G2 są zamknięte. G1 (sesja 63, [ADR-0015](decisions/0015-economy-g1.md)) dał pętlę drwal → magazyn → tartak
→ magazyn z tragarzami, drogami i minimalnym panelem domu. Testy logiki z §10 i §11 notatek produkcji i logistyki
powstaną w sesji przeglądowej. G2 (sesje 65–79, [ADR-0018](decisions/0018-economy-g2.md), notatki
[symulacji](design/economy-g2-construction.md) i [menu oraz renderu](design/economy-g2-build-ui.md)) dał budowę:
zakładkę budowy z kursorem, plany domów, dróg i pól, robotników z placem, kopaniem i dostawami, odsłanianie domu
w budowie, naprawę, burzenie, gruz oraz pola zboża i winnice. Ostatnie poprawki z oceny w grze opisuje
[notatka sesji 79](sessions/2026-11-10-economy-g2-fixes-3.md).

Następny jest G3, pozostałe łańcuchy produkcji: najpierw research i projekt, po slice'ach S1–S2 z warstwy UI. Funkcje spoza oryginału z G1 (tryby
drwala, „zabierz”, flagi magazynu) czekają na decyzję właściciela w [kierunkach produktu](design/product-directions.md).

| Etap | Zakres | Research | |
|---|---|---|---|
| G1 | Towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu | E1–E11, E17, E18 | ✓ |
| G2 | Budowa: plan domu, robotnicy, plac budowy, drogi i pola, menu budowy | E12–E15 | ✓ |
| G3 | Pozostałe łańcuchy produkcji | E16, E23 | · |
| G4 | Ludzie: szkoła, głód, karczma, myśli | E19–E21 | · |
| G5 | Rynek, dystrybucja, statystyki, pełny panel domu | E22, E24, E25 | · |

Numery E odsyłają do [inwentarza researchu](design/economy-recon/remake-inventory.md).

## Warstwa UI i pętla aplikacji

Ocena z sesji 80: ogólna infrastruktura `sim` (pule, komendy, zapis i hash, scenariusze) jest mocna, a UI i pętla
aplikacji mają jej tylko zalążek. Drzewo widgetów obsługuje jedynie boczny panel, schemat strony panelu i helpery
podpowiedzi są powielone w kilku plikach, a kolejność kroków klatki jest zaszyta w `Application::run`. Ogólnego
silnika nie budujemy; wspólne elementy wyciągamy, gdy pojawia się trzecie użycie. Dwa slice'y idą przed researchem
G3, bo G3–G5 dokładają wiele paneli. S1 jest scalony w sesji 81: nowe panele składa się z `kr/ui/panel_kit.hpp`
(strona, siatka, ikona, podpowiedzi), bez widocznej zmiany w grze. Kolejne kroki (maszyna stanów aplikacji, układy UI w danych,
podział `World`) czekają w backlogu z warunkiem powrotu.

| Slice | Cel | Pliki | Linie | |
|---|---|---|---|---|
| S1 | Toolkit UI: wspólna strona panelu, helper siatki przycisków, wyrównanie w `addLabel`, jeden zestaw fontów i `UiAssets`, usunięcie zdublowanych `addIcon` i `hintWithKey` | `src/ui/` (widgets, panele), `src/game/` (game_ui, panel_ui) | ~200 | ✓ |
| S2 | Jawne, nazwane fazy klatki w pętli (wejście, UI, symulacja, zdarzenia, render) zamiast kolejności zaszytej w `Application::run`; aktualizacja kolejności z ADR-0010 | `src/game/src/application.cpp`, `src/game/` (game_input, game_session) | ~150 | · |

## Wojsko

Faza zamknięta 2026-10-30. Zostały znane błędy ruchu i strzelców, opisane w backlogu. Najbardziej widoczny z nich to
łucznicy, którzy po rozkazie odwrotu dalej strzelają (kampania, mapa 20), podczas gdy w Remake'u przestają od razu.
Na właściciela czekają dwie sprawy: ocena w grze `shieldLeader` i `rowDepart` (M4) z
[sesji 54](sessions/2026-10-30-astar-shape-ranged-facing.md) oraz decyzja o
[odstępstwach szturmu](design/combat-recon/storm-collision.md).

## Testy scenariuszowe

Silnik scenariuszy, prędkość gry i oczekiwania są gotowe ([ADR-0017](decisions/0017-scenario-expectations.md)), tak
samo scenariusze #1–#10 i #12 z [listy](design/scenario-tests.md#lista-scenariuszy). Zostały #11 i #13–#20.
Scenariusze opisują też gospodarkę i budowę i są domyślnym miejscem testów zachowania `sim`. Właściciel ocenia w grze
scenariusz marszu przez przejście (`kam_reimagined --scenario tests/data/scenarios/march_obstacle.json`) oraz
prędkość gry F5–F8 ze wskaźnikiem.

## Przegląd kodu

Ostatni przegląd kodu: `c45fb84`. Część poprawek z niego jest wciąż otwarta
([sesja 45](sessions/2026-10-27-combat-review.md)), a termin następnej sesji przeglądowej, `c45fb84..main` (około
16 tys. dodanych linii w `src`), wybiera właściciel.

## Dalej

Faza 4 to grywalna misja: warunki zwycięstwa, skrypty, AI i mgła wojny. Faza 5 to pełna gra z menu, zapisem z UI,
dźwiękiem i kampanią. Później edytor map i multiplayer. AI i edytor to odstępstwa #10 i #11 w
[deviations.md](design/deviations.md).
