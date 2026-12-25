# Kierunek

Jedyny dokument, który wiąże agentów co do kierunku. Zmienia się tylko wtedy, gdy właściciel potwierdzi zmianę. Cała
reszta w `docs/design/` to propozycje, które mogą być błędne.

## Cel

Potyczki, do których chce się wracać: ludzie w sieci lokalnej i komputerowi przeciwnicy, którzy są prawdziwym wyzwaniem.
Zakres wersji 1.0: [ADR-0054](decisions/0054-scope-of-1-0.md).

## Teraz

**Zakład.** Najpierw naprawiamy współpracę z agentami, potem wracamy do generatora i robimy go porządnie.

**Gotowe, gdy** właściciel po kilku sesjach uzna, że agenci oceniają pomysły, zanim je zapiszą, i że widać, dokąd zmierza
praca.

**Dowody.** Przegląd z 25.12: uwagi z rozmów trafiały do dokumentów w kilka sekund, a w 21,5 godziny powstało pięć projektów
rdzenia generatora.

**Następna decyzja właściciela.** Kierunek generatora: czy zaczynamy od próby ze scenami wyciętymi z ręcznych map.

## Decyzje właściciela

| Data | Decyzja | Dlaczego |
|---|---|---|
| 25.12.2026 | Najpierw workflow, generator później i porządnie | generator ma być zrobiony porządnie, a dziś nie pozwala na to sposób pracy |

## Hipotezy

| Hipoteza | Skąd | Co by ją obaliło |
|---|---|---|
| Plan układu mapy przed terenem to dobra podstawa generatora | praktyka innych gier i własny research | mapy z planem nie wygrywają z mapami bez planu w ocenie na ślepo |
| Generator ma działać bez przepisów na całe mapy | wniosek agenta z 23.12 po uwadze właściciela, że nie chce sztywnego podziału na mapy z rzeką i bez rzeki; research zalecał przepisy | mapy z przepisem wyglądają lepiej i nadal się od siebie różnią |
| Sceny wycięte z ręcznych map dadzą mapom brakujący środek | przegląd z 25.12 | mapa z wklejonymi scenami nie wygrywa wyraźnie w ocenie na ślepo |