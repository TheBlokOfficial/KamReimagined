# Remake: towary (lista, ceny rynkowe, koszty uzbrojenia, ikony)

Źródło: repo Remake'a `D:\Projekty\kam_remake_ref` (`c24539f`), odczyt. Główny plik `src/res/KM_ResWares.pas` (318 linii,
dalej `W:n`), uzupełnienia `src/res/KM_ResTypes.pas` (`T:n`) i `KM_TextIDs.inc` (`X:n`). Changelog po r16397 nie dotyczy
towarów. Znacznik: **O** = Observable, **I** = Internal. Liczby cen przeliczone ręcznie z formuł (nie z uruchomienia
kodu), zaokrąglone do 3 miejsc.

## 1. Lista towarów, kolejność, grupy

**I** Enum `TKMWareType`: `wtNone`, 28 towarów, potem 3 aliasy `wtAll`, `wtWarfare`, `wtFood` (`T:12-23`). Numer enum =
id + 1. **O** Kolejność towarów (id 0-27) steruje kolejnością w UI (ikony i nazwy są indeksowane `351 + id` i
`30 + id`, pkt 3) i jest zgodna z kolejnością oryginału (`WARE_ID_TO_TYPE`, `W:60-66`).

| id | enum | towar | id | enum | towar |
|---|---|---|---|---|---|
| 0 | `wtTrunk` | pień | 14 | `wtPig` | świnia |
| 1 | `wtStone` | kamień | 15 | `wtSkin` | skóra (surowa) |
| 2 | `wtTimber` | deska | 16 | `wtWoodenShield` | drewniana tarcza |
| 3 | `wtIronOre` | ruda żelaza | 17 | `wtIronShield` | żelazna tarcza |
| 4 | `wtGoldOre` | ruda złota | 18 | `wtLeatherArmor` | skórzana zbroja |
| 5 | `wtCoal` | węgiel | 19 | `wtIronArmor` | żelazna zbroja |
| 6 | `wtIron` | żelazo | 20 | `wtAxe` | topór |
| 7 | `wtGold` | złoto | 21 | `wtSword` | miecz |
| 8 | `wtWine` | wino | 22 | `wtLance` | lanca |
| 9 | `wtCorn` | zboże | 23 | `wtPike` | pika |
| 10 | `wtBread` | chleb | 24 | `wtBow` | łuk |
| 11 | `wtFlour` | mąka | 25 | `wtCrossbow` | kusza |
| 12 | `wtLeather` | skóra (wyprawiona) | 26 | `wtHorse` | koń |
| 13 | `wtSausage` | kiełbasa | 27 | `wtFish` | ryba |

Polskie nazwy z angielskich identyfikatorów; właściwe napisy gry są w `text.*.libx` (pkt 3), nie sprawdzałem ich treści.

Grupy i aliasy:

| Pojęcie | Definicja | Źródło | Znacznik |
|---|---|---|---|
| zakres ważnych towarów | `wtTrunk..wtFish` (28) | `T:29-30,37,41` | I |
| `wtAll` / `wtWarfare` / `wtFood` | pseudo-towary tylko do UI (filtr, ikona, napis); `IsValid` zwraca fałsz; w tabelach id mapują się na 0 | `W:53-57,193-196` | I |
| uzbrojenie (warfare) | enum `wtWoodenShield..wtHorse` = id 16-26 (11 pozycji, razem z koniem) | `T:32,35,38,42` | O |
| broń (weapon) | `wtWoodenShield..wtCrossbow` = id 16-25 (10 pozycji, bez konia); tylko tu są koszty wytworzenia | `T:33-34`, `W:72` | O |
| żelazne uzbrojenie | tarcza żelazna, zbroja żelazna, miecz, pika, kusza (id 17, 19, 21, 23, 25) | `T:44` | O |
| jedzenie (food) | tylko `wtWine`, `wtBread`, `wtSausage`, `wtFish` (id 8, 10, 13, 27); zboże, mąka, świnia nie są „jedzeniem” | `T:39` | O |

**I** Zapis: mnożniki cen rynku zapisywane w kolejności enum od `wtNone` do `wtFood` (32 wartości `Single`) po znaczniku
`WaresCustomData` (`W:240-257`). Tylko dla map z własnymi cenami; domyślnie wszystkie 1 (`W:124,231-237`).

## 2. Cena rynkowa i koszty uzbrojenia

**I** Cena bazowa to wartość wyliczana raz w konstruktorze (`W:209-210`), nie dana z pliku. Efektywna cena =
`cena bazowa × mnożnik`, mnożnik ograniczony do 0,01-100, domyślnie 1 (`W:146-155`). Mnożnik zmieniany tylko
skryptem/mapą; zmiana nie przelicza cen towarów pochodnych (wyliczenie jest jednorazowe). Skrót `rate` = `PRODUCTION_RATE`
(sztuk na minutę, zmierzone na mapie testowej jako liczba/120 min, `W:85-93`); składnik własny = `1/rate`.

**O** Stała `MARKET_TRADEOFF_FACTOR = 2.2` ("X resources buys 1 resource of equal value", `W:51`): przy wymianie koszt
towaru docelowego jest mnożony przez 2,2 (`src/houses/KM_HouseMarket.pas:148-149,164-165`). Pełna formuła kursu, czas
i limity to osobny wycinek (E22, nie czytane tutaj).

Stałe dodatków (`W:280-284`, **I**): `NON_RENEW = 1,25` (mnożnik, surowce nieodnawialne), `TREE_ADDN = 0,15`,
`WINE_ADDN = 0,1`, `IRON_ORE_ADDN = 0,2`, `GOLD_ORE_ADDN = 0,3`.

Cena bazowa (`W:287-314`), w kolejności obliczania = kolejność enum (każdy składnik pochodny jest liczony wcześniej):

| id | towar | rate (szt/min) | 1/rate | wzór (`W` linia) | cena |
|---|---|---|---|---|---|
| 0 | pień | 88/120 = 0,733 | 1,364 | `1/rate + 0,15` (287) | **1,514** |
| 1 | kamień | 414/120 = 3,45 | 0,290 | `1/rate × 1,25` (288) | **0,362** |
| 2 | deska | 390/120 = 3,25 | 0,308 | `1/rate + ½ pień` (289) | **1,065** |
| 3 | ruda żelaza | 160/120 = 1,333 | 0,750 | `1/rate × 1,25 + 0,2` (290) | **1,138** |
| 4 | ruda złota | 160/120 = 1,333 | 0,750 | `1/rate × 1,25 + 0,3` (291) | **1,238** |
| 5 | węgiel | 155/120 = 1,292 | 0,774 | `1/rate × 1,25` (292) | **0,968** |
| 6 | żelazo | 218/120 = 1,817 | 0,550 | `1/rate + ruda żelaza + węgiel` (293) | **2,656** |
| 7 | złoto | 330/120 = 2,75 | 0,364 | `1/rate + ½ (ruda złota + węgiel)` (294) | **1,466** |
| 8 | wino | 120/120 = 1 | 1,000 | `1/rate + 0,1` (295) | **1,100** |
| 9 | zboże | 138/120 = 1,15 | 0,870 | `1/rate` (296) | **0,870** |
| 10 | chleb | 336/120 = 2,8 | 0,357 | `1/rate + ½ mąka` (298) | **1,162** |
| 11 | mąka | 162/120 = 1,35 | 0,741 | `1/rate + zboże` (297) | **1,610** |
| 12 | skóra wyprawiona | 324/120 = 2,7 | 0,370 | `1/rate + ½ skóra surowa` (301) | **2,311** |
| 13 | kiełbasa | 510/120 = 4,25 | 0,235 | `1/rate + ⅓ świnia` (302) | **1,529** |
| 14 | świnia | 84/180 = 0,467 | 2,143 | `1/rate + ½·4·zboże` (299) | **3,882** |
| 15 | skóra surowa | 84/180 = 0,467 | 2,143 | `1/rate + ½·4·zboże` (300) | **3,882** |
| 16 | drewniana tarcza | 180/120 = 1,5 | 0,667 | `1/rate + deska` (303) | **1,731** |
| 17 | żelazna tarcza | 155/120 = 1,292 | 0,774 | `1/rate + żelazo + węgiel` (304) | **4,398** |
| 18 | skórzana zbroja | 180/120 = 1,5 | 0,667 | `1/rate + skóra wyprawiona` (305) | **2,978** |
| 19 | żelazna zbroja | 155/120 = 1,292 | 0,774 | `1/rate + żelazo + węgiel` (306) | **4,398** |
| 20 | topór | 200/120 = 1,667 | 0,600 | `1/rate + 2 deski` (307) | **2,729** |
| 21 | miecz | 195/120 = 1,625 | 0,615 | `1/rate + żelazo + węgiel` (308) | **4,239** |
| 22 | lanca | 200/120 = 1,667 | 0,600 | `1/rate + 2 deski` (309) | **2,729** |
| 23 | pika | 195/120 = 1,625 | 0,615 | `1/rate + żelazo + węgiel` (310) | **4,239** |
| 24 | łuk | 200/120 = 1,667 | 0,600 | `1/rate + 2 deski` (311) | **2,729** |
| 25 | kusza | 195/120 = 1,625 | 0,615 | `1/rate + żelazo + węgiel` (312) | **4,239** |
| 26 | koń | 69/120 = 0,575 | 1,739 | `1/rate + 4 zboże` (313) | **5,217** |
| 27 | ryba | 122/120 = 1,017 | 0,984 | `1/rate × 1,25` (314) | **1,230** |

**O** Ceny rządzą kursem wymiany w rynku (patrz E22): relacja cen, nie wartości absolutne. Zaokrąglenia i typ (`Single`)
wpływają na kurs; dla zgodności z kursem trzeba odtworzyć wzory, nie same wyniki (**I**).

**O** Koszty wytworzenia uzbrojenia `WARFARE_COSTS` (`W:72-83`), „wyrównane do prawej" dla wyświetlania w UI (dwa
sloty, pierwszy pusty = `wtNone`):

| towar | slot 1 | slot 2 | wniosek (ilości) |
|---|---|---|---|
| drewniana tarcza | brak | deska | 1 deska |
| żelazna tarcza | węgiel | żelazo | 1 węgiel + 1 żelazo |
| skórzana zbroja | brak | skóra wyprawiona | 1 skóra |
| żelazna zbroja | węgiel | żelazo | 1 węgiel + 1 żelazo |
| topór | deska | deska | 2 deski |
| miecz | węgiel | żelazo | 1 węgiel + 1 żelazo |
| lanca | deska | deska | 2 deski |
| pika | węgiel | żelazo | 1 węgiel + 1 żelazo |
| łuk | deska | deska | 2 deski |
| kusza | węgiel | żelazo | 1 węgiel + 1 żelazo |

Zgodność z cenami: wzory cen w pkt 2 używają dokładnie tych składników (`W:303-312`). Koń (id 26) nie ma kosztu
w tej tabeli (hodowla, nie warsztat).

**O** `PRODUCTION_LAG` (`W:99-111`): minuty od przejęcia domu do stabilnej produkcji; **I** dane pomocnicze (balans/AI, w tym
pliku nie widać użycia): pień 6, wino 4, zboże 5, świnia 6, skóra surowa 6, koń 6, reszta 1. Komentarz podaje przedziały
zależne od środowiska (pnie 1-15, wino 1-8, zboże 1-11, `W:99-104`).

## 3. Pozostałe właściwości widoczne dla gracza

| Właściwość | Wartość | Źródło | Znacznik |
|---|---|---|---|
| ikona towaru | indeks `351 + id` (28 ikon: 351-378) w atlasie GUI | `W:161` | O |
| ikona `wtAll` / `wtWarfare` / `wtFood` | 657 / 658 / 659 | `W:162-164` | O |
| ikona nieznanego | 41 (znak zapytania) | `W:166` | O |
| nazwa (indeks tekstu) | `30 + id` (`TX_RESOURCES_NAMES__27 = 30`, 28 kolejnych wpisów 30-57) | `W:174`, `X:32` | O |
| nazwy aliasów | wpisy 276 („All wares"), 277 („Warfare"), 278 („Food") | `X:299-301` | O |
| brak tekstu | tytuł `N/A`, gdy pseudo-towar spoza listy | `W:184-190` | I |
| kolor na wykresie wyników | tablica 28 kolorów (autor naospor, kamclub.ru) | `W:130-143` | O (Remake) |

Kolory wykresów (28 wartości `TColor` w kolejności id) są tylko w `W:134-140`; to dodatek ekranu wyników Remake'a, nie
oryginału, wartości pomijam (opcjonalne, do odczytu z pliku, gdyby wykresy były potrzebne).

**Nie ma w tym pliku:** jadalności, wartości odżywczej ani kolejności wyboru jedzenia (to logika karczmy i kondycji,
wycinki E20-E21); wagi/rozmiaru towaru; maksymalnej pojemności magazynu; opisów (poza nazwą). Jadalność wynika jedynie
pośrednio z `WARES_FOOD` (pkt 1).

## Attention

- Ikony `351..378` to indeksy w atlasie GUI (RX); nie sprawdzałem, który plik `.rx` ani czy istnieje przesunięcie między
  oryginałem a Remake'iem. Do weryfikacji przy imporcie zasobów (ADR-0003).
- `WARE_TY_TO_ID` mapuje `wtNone`, `wtAll`, `wtWarfare`, `wtFood` na 0 (`W:53-57`): nie można odróżnić ich od pnia po samym id.
- Kolumny rate: `PRODUCTION_RATE` to średnie z jednej mapy testowej (`W:85-87`), nie reguła gry; są wejściem tylko dla cen.
