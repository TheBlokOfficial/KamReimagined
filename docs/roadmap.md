# Roadmapa

Co trwa, co dalej i co czeka na decyzję właściciela projektu. Fazy 0 (pierwszy obraz), 1 (świat z misji) i 2 (wojsko)
są zamknięte, trwa faza 3, gospodarka. Rzeczy zauważone, ale jeszcze nie zaplanowane, są w [backlogu](backlog.md),
a decyzje w [rejestrze ADR-ów](decisions/README.md). Stan faz zmienia tylko właściciel projektu.

## Gospodarka

Etapy G1 ([ADR-0015](decisions/0015-economy-g1.md)), G2 ([ADR-0018](decisions/0018-economy-g2.md)) i G3
([ADR-0019](decisions/0019-economy-g3.md)) są zamknięte: towary, tragarze i magazyn, budowa domów i dróg oraz
wszystkie łańcuchy produkcji. Jedyne znane odstępstwo G3 to dojrzałe pole z misji gotowe do zbioru od razu (#36).

G4, czyli ludzie ([ADR-0020](decisions/0020-economy-g4.md), [notatka projektowa](design/economy-g4-people.md)), ma
wykonaną całą kolejkę plasterków: szkoła z kolejką i panelem, bąbelki myśli, panel jednostki, koszary z rekrutami,
uzbrajaniem i punktem zbiórki, karczma, karmienie wojska, spadek kondycji i śmierć głodowa, pętla głodnych bez karczmy
oraz scenariusze ze zmierzonymi tickami. Odstępstwa G4 to #37, #38 i #40. Przy okazji place budowy dostają, jak
w Remake, najpierw wszystkie deski. Szczegóły ostatniej sesji są w
[notatce sesji 101](sessions/2026-11-15-economy-g4-impl-10.md).

Scenariusze przypinają też progi bąbelków Eat (< 360) i Death (≤ 120), kondycję 1620 żołnierza z koszar oraz granicę
dołączania do oddziału (odległość² ≤ 25 od wyjścia z koszar). Reguła „od 2430 karczma nic nie podaje” zostaje bez
scenariusza, bo głodna jednostka nie może do niej dojść. Kondycja nie wpływa na walkę, tak jak w Remake.

**Następny krok:** właściciel zamyka G4, potem projekt G5.

| Etap | Zakres | Research | |
|---|---|---|---|
| G1 | Towary, dom z wejściami i wyjściami, pracownik, drwal i tartak, drzewa, tragarze, magazyn, drogi cywilów, minimalny panel domu | E1–E11, E17, E18 | ✓ |
| G2 | Budowa: plan domu, robotnicy, plac budowy, drogi i pola, menu budowy | E12–E15 | ✓ |
| G3 | Pozostałe łańcuchy produkcji | E16, E23 | ✓ |
| G4 | Ludzie: szkoła, koszary, głód, karczma, myśli | E19–E21 | ▶ |
| G5 | Rynek, dystrybucja, statystyki, pełny panel domu | E22, E24, E25 | · |

Numery E odsyłają do [inwentarza researchu](design/economy-recon/remake-inventory.md).

## Czeka na właściciela

- Zamknięcie G4.
- Karczma na TSK20: misja ją blokuje, a odblokowuje dopiero skrypt misji, który działa dopiero w fazie 4. Czy wcześniej
  dodać namiastkę (tabelę odblokowań misji w danych)?
- Funkcje spoza oryginału z G1 (tryby drwala, „zabierz”, flagi magazynu) w
  [kierunkach produktu](design/product-directions.md).
- Decyzja o [odstępstwach szturmu](design/combat-recon/storm-collision.md).
- Termin sesji przeglądu kodu (niżej).

## Przegląd kodu

Ostatni przegląd kodu: `c45fb84`. Część poprawek z niego jest wciąż otwarta
([sesja 45](sessions/2026-10-27-combat-review.md)). Nieprzejrzany zakres `c45fb84..main` to około 23 tys. dodanych
linii w `src`. Ta sesja napisze też testy logiki z §10 i §11 notatek produkcji i logistyki G1.

## Dalej

Faza 4 to grywalna misja: warunki zwycięstwa, skrypty, AI i mgła wojny. Faza 5 to pełna gra z menu, zapisem z UI,
dźwiękiem i kampanią. Później edytor map i multiplayer. AI i edytor to odstępstwa #10 i #11 w
[deviations.md](design/deviations.md).
