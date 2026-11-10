# Roadmapa

Co trwa, co dalej i co czeka na decyzję właściciela projektu. Fazy 0 (pierwszy obraz), 1 (świat z misji) i 2 (wojsko)
są zamknięte, trwa faza 3, gospodarka. Rzeczy zauważone, ale jeszcze nie zaplanowane, są w [backlogu](backlog.md),
a decyzje w [rejestrze ADR-ów](decisions/README.md). Stan faz zmienia tylko właściciel projektu.

## Gospodarka

Etapy G1 ([ADR-0015](decisions/0015-economy-g1.md)) i G2 ([ADR-0018](decisions/0018-economy-g2.md)) są zamknięte.
Następny jest G3, pozostałe łańcuchy produkcji: najpierw research i projekt. Nowe panele składa się
z `kr/ui/panel_kit.hpp`, a nową pracę na klatkę dokłada się do fazy z [ADR-0010](decisions/0010-in-game-ui.md).

| Etap | Zakres | Research | |
|---|---|---|---|
| G1 | Towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu | E1–E11, E17, E18 | ✓ |
| G2 | Budowa: plan domu, robotnicy, plac budowy, drogi i pola, menu budowy | E12–E15 | ✓ |
| G3 | Pozostałe łańcuchy produkcji | E16, E23 | · |
| G4 | Ludzie: szkoła, głód, karczma, myśli | E19–E21 | · |
| G5 | Rynek, dystrybucja, statystyki, pełny panel domu | E22, E24, E25 | · |

Numery E odsyłają do [inwentarza researchu](design/economy-recon/remake-inventory.md).

## Czeka na właściciela

- Funkcje spoza oryginału z G1 (tryby drwala, „zabierz”, flagi magazynu) w
  [kierunkach produktu](design/product-directions.md).
- Ocena w grze `shieldLeader` i `rowDepart` (M4) z [sesji 54](sessions/2026-10-30-astar-shape-ranged-facing.md) oraz
  decyzja o [odstępstwach szturmu](design/combat-recon/storm-collision.md).
- Ocena w grze scenariusza marszu przez przejście
  (`kam_reimagined --scenario tests/data/scenarios/march_obstacle.json`) i prędkości gry F5–F8 ze wskaźnikiem.

## Przegląd kodu

Ostatni przegląd kodu: `c45fb84`. Część poprawek z niego jest wciąż otwarta
([sesja 45](sessions/2026-10-27-combat-review.md)), a termin następnej sesji przeglądowej, `c45fb84..main` (około
16 tys. dodanych linii w `src`), wybiera właściciel. Ta sesja napisze też testy logiki z §10 i §11 notatek produkcji
i logistyki G1.

## Dalej

Faza 4 to grywalna misja: warunki zwycięstwa, skrypty, AI i mgła wojny. Faza 5 to pełna gra z menu, zapisem z UI,
dźwiękiem i kampanią. Później edytor map i multiplayer. AI i edytor to odstępstwa #10 i #11 w
[deviations.md](design/deviations.md).
