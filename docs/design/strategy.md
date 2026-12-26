# Strategia: wiedza właściciela o grze

Jak grać, według właściciela: kontry, nawyki, błędy. Każda reguła wskazuje fakt, na którym się opiera. Wejście dla heurystyk AI i oceny map ([enemy-ai.md](enemy-ai.md)).

## Czas pokoju i tempo gry

- **Bez czasu pokoju wygrywa rush.** Opiera się na: wróg bez wojska i bez obrony w pierwszych minutach jest łatwiejszy do zniszczenia niż koszt wczesnej armii.
- **Z klasycznym czasem pokoju gra rozstrzyga jedna bitwa.** Opiera się na: ok. 2 godzin gospodarki, potem jedna bitwa, po której zwycięzca w ok. 15 minut rozbiera przegranego ([#90](deviations.md#d90), [#89](deviations.md#d89)).

## Dynamiczna mgła wojny

- **Nieznane pozycje wroga wymuszają podział armii na kilka przejść.** Opiera się na: przy mgle gracz nie widzi, które przejście wróg obsadził ani którędy pójdzie ([#12](deviations.md#d12), [#90](deviations.md#d90)).
- **Małe straże zwiadowcze przy przejściach** pozwalają ocenić czas i wielkość ataku. Opiera się na: widzenie jednostek działa tylko w ich zasięgu, a bez straży atak jest widoczny dopiero na bazie ([#12](deviations.md#d12)).

- **Otwarty teren przy wiosce to darmowe wybicie cywilów.** Opiera się na: przy mgle gracz nie widzi rajdu albo nie zdąża wrócić wojskiem ([#12](deviations.md#d12)). Bardzo łatwo też wkraść się do wioski i zniszczyć ją za darmo albo objechać przeciwnika: odkryty teren zostaje widoczny, ale co się na nim dzieje, widać dopiero, gdy dojdzie tam własna jednostka (właściciel, 2026-12-26).

## Wioska i przejścia

- **Wioska zostaje zwarta wokół startu.** Opiera się na: cywile noszą surowce pieszo, więc daleka kopalnia jest nieefektywna i nie ma jak jej bronić.
- **Kto przechodzi przez obstawiony most, przegrywa.** Opiera się na: łucznicy ostrzeliwują przechodzących; przy jedynym przejściu żadna strona nie ruszy i gra staje.
- **Przejść powinno być trochę więcej, niż da się obsadzić.** Opiera się na: wtedy można niepostrzeżenie przerzucić armię na inne przejście, a obrońca jednym nie obroni całej strony.
- **Przejść (most, bród, każde inne) ma być ani za mało, ani za dużo.** Opiera się na (właściciel, 2026-12-26): przy za małej liczbie obie strony obsadzają wszystkie i gra staje, bo przechodzący ma gorzej niż broniący; przy za dużej wróg wchodzi niepostrzeżenie, co zabija taktykę. Przy właściwej liczbie przejść i otwartych przestrzeni jest napięcie: trzeba trzymać kilka miejsc, a atak większą siłą na jedno pomaga się przebić i zmusza przeciwnika do ściągania tam wojsk z innych przejść.
- **Rzeki i góry zamykają otwarty teren; rzeka zwykle dzieli wrogów, nie sojuszników.** Opiera się na: wiedza właściciela z gry (2026-12-26).
- **Poza liczbą przejść liczą się ich szerokość, odległość między nimi i to, czy jedno upilnuje jedna jednostka.** Założenie asystenta, niepotwierdzone w grze; odległość decyduje, jak szybko obrońca przerzuci wojsko. Właściwa liczba przejść jest nieznana; mapy ręczne są mierzone w `docs/recon/generator-recon/starts-and-borders.md` (plik w trakcie pisania).
- **Komputerowy gracz powinien znać przejścia na swojej granicy, pilnować ich i wybierać, gdzie uderzyć, a co osłabić.** Wniosek asystenta, niepotwierdzony w grze.
- **Jedno przejście trzyma jedna armia; ogranicza uwaga gracza, nie liczba wojska.** Opiera się na: każda kolejna armia to osobne miejsce do pilnowania.
- **Kto może tanio zamknąć własną wioskę, nie wychodzi na środek.** Opiera się na: środek nie daje surowców, więc wart jest tyle, o ile łatwiej bronić się tam niż przy domu.
- **Wojsko rozdzielone na kilka punktów przeżywa przegraną bitwę.** Opiera się na: po utracie jednego punktu zostają inne i następna linia, a po utracie całej armii wieś jest bez obrony.
- **Sojusznik sam wśród wrogów ginie od razu.** Opiera się na: kilku sąsiadów atakuje naraz, a pomoc nie zdąża.

## Kontry

- **Ukryta kawaleria przeciw łucznikom.** Opiera się na: mgła ukrywa kawalerię do chwili zbliżenia się na zasięg widzenia ([#12](deviations.md#d12)).
- **Pikinierzy przeciw kawalerii.** Opiera się na: wiedza właściciela z gry; liczby w danych jednostek, TODO: wskazać źródło.
