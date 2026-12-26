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

**Następna decyzja właściciela.** Czy próbka lasku ze ściółką i jego projekt wchodzą do kodu.

## Decyzje właściciela

| Data | Decyzja | Dlaczego |
|---|---|---|
| 26.12.2026 | Generator powstaje od nowa, zostaje tylko jego panel | generator ma być zrobiony porządnie |
| 26.12.2026 | Każdy element projektujemy z właścicielem i sprawdzamy najpierw sam, potem z sąsiednimi; agent rusza dopiero po zgodzie właściciela | |
| 26.12.2026 | Wzorem są ręcznie robione mapy; badamy tylko element, nad którym pracujemy | |
| 26.12.2026 | Rzeźba gruntu jest pierwsza: spokojna tam, gdzie zaczynają gracze, dziksza dalej | na starcie musi być gdzie budować |
| 26.12.2026 | Kształt łąki z trzeciej próbki jest przyjęty jako baza; dalej poprawiamy go już w generatorze | wygląda wystarczająco dobrze, a element da się później zmienić bez burzenia reszty |
| 26.12.2026 | Generator składa się z osobnych elementów i ma jedną krótką stronę „jak dodać element” obok kodu | nowy agent ma przeczytać jedno miejsce i wiedzieć, jak dodać las albo rzekę |
| 26.12.2026 | Kolejność: łąka, rzeka, potem lasek i skała z kamieniem; projekt lasku czeka, aż rzeka będzie zaprojektowana | rzeka wyznacza granice graczy, a reszta się do niej dopasowuje |
| 26.12.2026 | Łąka z pierwszego etapu wystarcza na razie, jej dopracowanie (skos fałd, nierówności, trawa w kępach) jest odłożone; dalej las, góry i inne elementy świata | nie dopracowujemy wiecznie tego samego |
| 26.12.2026 | Projekt konstrukcji generatora wchodzi do kodu, zaczynając od rzeźby łąki ([ADR-0064](decisions/0064-generator-elements.md)) | |
| 26.12.2026 | Każdy gracz dostaje tyle samo spokojnego gruntu, w dowolnym kształcie, rozlanym losowo jak farba; nie musi on otaczać spichlerza | góra startowa obok spichlerza i tak zajmuje miejsce, liczy się ilość |
| 26.12.2026 | Lasek to jeden element w trzech odmianach: gęsty las, luźny las i małe kępy; drzewa stoją na nieregularnej plamie ściółki szerszej niż las | tak wyglądają laski na ręcznych mapach |
| 26.12.2026 | Każdy gracz ma przy starcie lasek, mniejszy lub większy, z podobną liczbą drzew jak inni | drewno jest potrzebne od początku, a nierówny start psuje mecz |
| 26.12.2026 | Generator stawia na starcie spichlerz, trzy pola drogi przed nim, 4 pomocników i 3 budowniczych (liczby wstępne) | |

| 26.12.2026 | Najpierw miejsca drużyn i starty zależne od ziarna, potem granice między wrogami, na końcu ich wypełnienie rzeką lub górami z dość licznymi przejściami; sojusznicy osiedlają się blisko siebie, mapa może nie mieć rzeki | do wroga nie może prowadzić szerokie, otwarte pole |

## Hipotezy

| Hipoteza | Skąd | Co by ją obaliło |
|---|---|---|
| Plan układu mapy przed terenem to dobra podstawa generatora | praktyka innych gier i własny research | mapy z planem nie wygrywają z mapami bez planu w ocenie na ślepo |
| Generator ma działać bez przepisów na całe mapy | wniosek agenta z 23.12 po uwadze właściciela, że nie chce sztywnego podziału na mapy z rzeką i bez rzeki; research zalecał przepisy | mapy z przepisem wyglądają lepiej i nadal się od siebie różnią |
| Sceny wycięte z ręcznych map dadzą mapom brakujący środek | przegląd z 25.12 | mapa z wklejonymi scenami nie wygrywa wyraźnie w ocenie na ślepo |