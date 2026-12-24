# Strategia: wiedza właściciela o grze

Jak grać, według właściciela: kontry, nawyki, błędy. Każda reguła wskazuje fakt, na którym się opiera. Wejście dla heurystyk AI i oceny map ([enemy-ai.md](enemy-ai.md)).

## Czas pokoju i tempo gry

- **Bez czasu pokoju wygrywa rush.** Opiera się na: wróg bez wojska i bez obrony w pierwszych minutach jest łatwiejszy do zniszczenia niż koszt wczesnej armii.
- **Z klasycznym czasem pokoju gra rozstrzyga jedna bitwa.** Opiera się na: ok. 2 godzin gospodarki, potem jedna bitwa, po której zwycięzca w ok. 15 minut rozbiera przegranego ([#90](deviations.md#d90), [#89](deviations.md#d89)).

## Dynamiczna mgła wojny

- **Nieznane pozycje wroga wymuszają podział armii na kilka przejść.** Opiera się na: przy mgle gracz nie widzi, które przejście wróg obsadził ani którędy pójdzie ([#12](deviations.md#d12), [#90](deviations.md#d90)).
- **Małe straże zwiadowcze przy przejściach** pozwalają ocenić czas i wielkość ataku. Opiera się na: widzenie jednostek działa tylko w ich zasięgu, a bez straży atak jest widoczny dopiero na bazie ([#12](deviations.md#d12)).

- **Otwarty teren przy wiosce to darmowe wybicie cywilów.** Opiera się na: przy mgle gracz nie widzi rajdu albo nie zdąża wrócić wojskiem ([#12](deviations.md#d12)).

## Wioska i przejścia

- **Wioska zostaje zwarta wokół startu.** Opiera się na: cywile noszą surowce pieszo, więc daleka kopalnia jest nieefektywna i nie ma jak jej bronić.
- **Kto przechodzi przez obstawiony most, przegrywa.** Opiera się na: łucznicy ostrzeliwują przechodzących; przy jedynym przejściu żadna strona nie ruszy i gra staje.
- **Przejść powinno być trochę więcej, niż da się obsadzić.** Opiera się na: wtedy można niepostrzeżenie przerzucić armię na inne przejście, a obrońca jednym nie obroni całej strony.
- **Jedno przejście trzyma jedna armia; ogranicza uwaga gracza, nie liczba wojska.** Opiera się na: każda kolejna armia to osobne miejsce do pilnowania.
- **Kto może tanio zamknąć własną wioskę, nie wychodzi na środek.** Opiera się na: środek nie daje surowców, więc wart jest tyle, o ile łatwiej bronić się tam niż przy domu.
- **Wojsko rozdzielone na kilka punktów przeżywa przegraną bitwę.** Opiera się na: po utracie jednego punktu zostają inne i następna linia, a po utracie całej armii wieś jest bez obrony.
- **Sojusznik sam wśród wrogów ginie od razu.** Opiera się na: kilku sąsiadów atakuje naraz, a pomoc nie zdąża.

## Kontry

- **Ukryta kawaleria przeciw łucznikom.** Opiera się na: mgła ukrywa kawalerię do chwili zbliżenia się na zasięg widzenia ([#12](deviations.md#d12)).
- **Pikinierzy przeciw kawalerii.** Opiera się na: wiedza właściciela z gry; liczby w danych jednostek, TODO: wskazać źródło.
