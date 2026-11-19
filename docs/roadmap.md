# Roadmapa

Co trwa, co dalej i co czeka na decyzję właściciela projektu. Fazy 0 (pierwszy obraz), 1 (świat z misji), 2 (wojsko)
i 3 (gospodarka) są zamknięte. Rzeczy zauważone, ale jeszcze nie zaplanowane, są w [backlogu](backlog.md), a decyzje
w [rejestrze ADR-ów](decisions/README.md). Stan faz zmienia tylko właściciel projektu.

## Gospodarka

Faza zamknięta (sesja 111). Każdy etap ma swój ADR i notatkę projektową, a odstępstwa od Remake'a są w
[deviations.md](design/deviations.md). Błędy znalezione w grze trafiają do sesji poprawek.

| Etap | Zakres | ADR | |
|---|---|---|---|
| G1 | Towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu | [0015](decisions/0015-economy-g1.md) | ✓ |
| G2 | Budowa: plan domu, robotnicy, plac budowy, drogi i pola, menu budowy | [0018](decisions/0018-economy-g2.md) | ✓ |
| G3 | Pozostałe łańcuchy produkcji | [0019](decisions/0019-economy-g3.md) | ✓ |
| G4 | Ludzie: szkoła, koszary, głód, karczma, myśli | [0020](decisions/0020-economy-g4.md) | ✓ |
| G5 | Rynek, dystrybucja, statystyki, pełny panel domu | [0021](decisions/0021-economy-g5.md) | ✓ |

## Czeka na właściciela

- Karczma na TSK20: misja ją blokuje, a odblokowuje dopiero skrypt misji, który działa dopiero w fazie 4. Czy wcześniej
  dodać namiastkę (tabelę odblokowań misji w danych)?
- Decyzja o [odstępstwach szturmu](design/combat-recon/storm-collision.md).
- Termin sesji przeglądu kodu (niżej).

## Przegląd kodu

Ostatni przegląd kodu: `c45fb84`. Część poprawek z niego jest wciąż otwarta
([sesja 45](sessions/2026-10-27-combat-review.md)). Nieprzejrzany zakres `c45fb84..main` to około 25 tys. dodanych
linii w `src`. Ta sesja napisze też testy logiki z §10 i §11 notatek produkcji i logistyki G1.

## Dalej

Faza 4 to grywalna misja: warunki zwycięstwa, skrypty, AI i mgła wojny. Faza 5 to pełna gra z menu, zapisem z UI,
dźwiękiem i kampanią. Później edytor map i multiplayer. AI i edytor to odstępstwa #10 i #11 w
[deviations.md](design/deviations.md).
