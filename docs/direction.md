# Kierunek

Jedyny dokument, który wiąże agentów co do kierunku. Zmienia się tylko wtedy, gdy właściciel potwierdzi zmianę. Cała
reszta w `docs/design/` to propozycje, które mogą być błędne.

## Cel

Potyczki, do których chce się wracać: ludzie w sieci lokalnej i komputerowi przeciwnicy, którzy są prawdziwym wyzwaniem.
Zakres wersji 1.0: [ADR-0054](decisions/0054-scope-of-1-0.md).

## Teraz

**Zakład.** Budujemy generator map od nowa, element po elemencie, zaczynając od rzeźby gruntu.

**Gotowe, gdy** właściciel uzna w grze, że mapy z nowego generatora są warte rozegrania (założenie agenta, do
potwierdzenia).

**Dowody.** Przegląd z 25.12: w 21,5 godziny powstało pięć projektów rdzenia generatora. Stary generator jest wycięty, został
panel i płaska mapa ze startami. Rzeźbę ręcznych map zmierzyliśmy w
[dziesięciu miejscach](recon/generator-recon/ground-relief.md); to próbka, nie reguła.

**Następna decyzja właściciela.** Która z trzech sił tła rzeźby gruntu jest właściwa.

## Decyzje właściciela

| Data | Decyzja | Dlaczego |
|---|---|---|
| 26.12.2026 | Generator powstaje od nowa, zostaje tylko jego panel | generator ma być zrobiony porządnie |
| 26.12.2026 | Każdy element projektujemy z właścicielem i sprawdzamy najpierw sam, potem z sąsiednimi; agent rusza dopiero po zgodzie właściciela | |
| 26.12.2026 | Wzorem są ręcznie robione mapy; badamy tylko element, nad którym pracujemy | |
| 26.12.2026 | Rzeźba gruntu jest pierwsza: spokojna tam, gdzie zaczynają gracze, dziksza dalej | na starcie musi być gdzie budować |

## Hipotezy

| Hipoteza | Skąd | Co by ją obaliło |
|---|---|---|
| Plan układu mapy przed terenem to dobra podstawa generatora | praktyka innych gier i własny research | mapy z planem nie wygrywają z mapami bez planu w ocenie na ślepo |
| Generator ma działać bez przepisów na całe mapy | wniosek agenta z 23.12 po uwadze właściciela, że nie chce sztywnego podziału na mapy z rzeką i bez rzeki; research zalecał przepisy | mapy z przepisem wyglądają lepiej i nadal się od siebie różnią |
| Sceny wycięte z ręcznych map dadzą mapom brakujący środek | przegląd z 25.12 | mapa z wklejonymi scenami nie wygrywa wyraźnie w ocenie na ślepo |