# Tryb ruchu alternatywnego: pomiar połączenia elementów (ADR-0012 pkt 13)

Poligon `movement-recon/harness`, Release, seed 1, `--alt-scenarios` (rodziny F, R, D-past, kolumny `splitMembers`,
`pushbackFrac`, `groupDone`; bez opcji bez zmian). Baza `c2ceea1`, HEAD `179511b`. Tabele: `harness/alt_tables.py`. 1268 przebiegów
(1187 + 81 nowych) na wariant.

- **Standard = baza:** CSV bazy i HEAD identyczne co do bajtu (`cmp`; macierz 1187 i 1268).
- Warianty `--movement`: 6× jedna flaga `false`, `rowDepartGap` 3/6/8, stres `pushbackPerMember100: 50`.

## Kolumny

**done** = średni `orderDoneTick` po parach bez timeoutu w obu przebiegach (ref→wariant; w nawiasie lepsze/gorsze o >7 ticków); ref = `std` (tab. 1) albo pełny `alt` (tab. 2). **LD** = Σ`leaderDisplaced` (w nawiasie przebiegi z LD>0).
**P/E/S** = pchnięcia/wymiany/odsunięcia. **TO** = timeouty (3000 ticków). **fail** = przebiegi z niepustym `fail` (w nawiasie
z `leader`). **split** = Σ`splitMembers`. **shared** = Σ`sharedTargets`. Rodziny: A marsz, B/C obroty, D przeszkody, **Dpast** = cel 1/2/3/5 kafli za jeziorem lub górą, n 16/36/60 (48), E punkty pośrednie,
H hipotezy, **F** = dowódca A na slocie obcego B (24), **R** = obrót n=60, rzędy 6/8/10 (9).

## 1. Standard i pełny Alternative

|wariant|rodz.|n|done|LD|P/E/S|TO|fail|split|shared|
|---|---|---|---|---|---|---|---|---|---|
|std|A|592|277→277|45 (40)|2331/446/4577|0|0 (0)|0|0|
|std|B|72|90→90|28 (24)|282/64/580|0|0 (0)|0|0|
|std|C|405|181→181|181 (122)|2303/594/4175|0|0 (0)|0|0|
|std|D|99|649→649|52 (23)|3196/2978/4455|0|0 (0)|363|159|
|std|Dpast|48|1046→1046|146 (37)|7791/5038/8344|0|2 (0)|928|836|
|std|E|3|749→749|0 (0)|79/90/96|0|0 (0)|0|0|
|std|H|16|533→533|9 (7)|295/790/500|0|1 (1)|0|54|
|std|F|24|535→535|21 (16)|469/48/303|0|24 (16)|0|76|
|std|R|9|266→266|11 (6)|150/54/510|0|0 (0)|0|0|
|alt|A|592|277→256 (210/53)|1 (1)|0/2008/3273|0|0 (0)|0|0|
|alt|B|72|90→74 (22/3)|4 (3)|0/242/440|0|0 (0)|0|0|
|alt|C|405|181→165 (137/69)|62 (44)|0/2286/3929|0|0 (0)|0|0|
|alt|D|99|649→671 (37/33)|18 (11)|209/4198/8666|0|0 (0)|76|0|
|alt|Dpast|48|946→1467 (0/39)|121 (21)|1036/14936/14638|9|9 (1)|1|15|
|alt|E|3|749→655 (3/0)|0 (0)|0/110/130|0|0 (0)|0|0|
|alt|H|16|533→618 (8/3)|17 (3)|24/1492/1036|0|1 (1)|0|0|
|alt|F|24|535→491 (10/11)|17 (16)|304/74/42|0|24 (16)|0|76|
|alt|R|9|266→197 (8/0)|0 (0)|0/154/187|0|0 (0)|0|0|

Budżet korekt (max `pushbackCount`/limit): `std` D 0,92, Dpast 1,01; `alt` D 0,24, Dpast 0,23. Dziury `exact` (Σ`exactOffSlotEnd`): Dpast 2 → 65 (timeouty lanes; bez lanes 0), F 151 → 139.
F: oba końce rozkazów dochodzą (TO 0, max koniec 777 → 720 ticków); `fail` 24 w obu trybach (slot B pod dowódcą A jest
nieosiągalny z definicji), więc F rozróżnia tryby tylko czasem.

## 2. Bez jednego elementu (stan przed W2; ref = pełny alt; pominięto −shieldLeader, −rowDepart i alt−lanes−swap: liczby w Werdyktach)

|bez|rodz.|n|done|LD|P/E/S|TO|fail|split|shared|
|---|---|---|---|---|---|---|---|---|---|
|−inexactTargets|D|99|671→701 (1/15)|6 (4)|1781/5000/8784|0|0 (0)|76|159|
|−inexactTargets|Dpast|48|1403→1652 (1/23)|161 (19)|4968/21470/16178|12|12 (4)|0|906|
|−inexactTargets|H|16|618→642 (0/3)|24 (3)|139/1642/999|0|1 (1)|0|54|
|−lanes|A|592|256→263 (65/162)|12 (9)|0/2312/4683|0|0 (0)|0|0|
|−lanes|C|405|165→166 (62/66)|55 (44)|0/2132/4690|0|0 (0)|0|0|
|−lanes|D|99|671→605 (39/13)|17 (10)|361/3942/4805|0|0 (0)|367|0|
|−lanes|Dpast|48|1467→854 (39/0)|1 (1)|1638/3998/8671|0|0 (0)|922|13|
|−lanes|H|16|618→510 (3/4)|0 (0)|29/938/418|0|1 (1)|0|0|
|−lanes|F|24|491→519 (11/10)|20 (16)|347/118/322|0|24 (16)|0|76|
|−swapStanding|A|592|256→260 (28/45)|3 (3)|1623/560/3186|0|0 (0)|0|0|
|−swapStanding|B|72|74→74 (6/5)|4 (3)|136/80/428|0|0 (0)|0|0|
|−swapStanding|C|405|165→171 (27/60)|55 (46)|1589/802/3836|0|0 (0)|0|0|
|−swapStanding|D|99|671→655 (26/27)|20 (12)|1817/2354/8018|0|0 (0)|76|0|
|−swapStanding|Dpast|48|1467→1216 (29/3)|109 (23)|5680/6232/13727|0|8 (0)|1|13|
|−swapStanding|H|16|618→549 (2/2)|17 (3)|207/996/946|0|1 (1)|0|0|
|−swapStanding|F|24|491→488 (2/1)|18 (16)|336/42/43|0|24 (16)|0|76|
|−swapStanding|R|9|197→204 (2/1)|0 (0)|114/60/185|0|0 (0)|0|0|

`−leaderFinish`: 1268 wierszy identycznych z `alt`, także w stresie (limit 5× mniejszy, max pb 1,09).

## 3. `rowDepartGap` (obrót przyciskiem ≥ 90°, 15 przebiegów: R + B n36/n60; `formed` = średni `formedTick`)

|gap|formed|R-n60r8-turn180|P/E/S|korekty|LD|
|---|---|---|---|---|---|
|std|254,8|406|245/80/752|190|17|
|bez R4|226,0|309|0/298/809|0|7|
|3|171,8|237|0/226/340|0|0|
|**4**|177,8|**201**|0/200/276|0|0|
|6|177,2|222|0/148/260|0|0|
|8|172,6|225|0/122/203|0|0|

Zmieniają się tylko B, R i 5 wierszy H. Średnia płaska (±3%), 180° n=60 ma minimum przy 4. `B-n20r5-turn180-formation`:
168 → 84 (próg 144 z review dotyczy n=20).

## Werdykty

| Element (flaga) | Werdykt | Liczby |
|---|---|---|
| P2 `inexactTargets` (pkt 6) | **zostaje** | shared D 159 → 0, Dpast 836 → 15; bez niego D +4,5%, Dpast +18%, TO 9 → 12 |
| W2 `swapStanding` (7) | **zostaje** | bez niego pchnięcia A 0 → 1623, pb 0 → 0,36; A +1,4%, C +3%; z nim koszt D +2,5%, H +13% |
| W1b `shieldLeader` (8) | **zostaje** | LD C 210 → 62, B 17 → 4; koszt czasu C +2,4%, D +0,6%, Dpast +3% |
| R4 `rowDepart` (9) | **zostaje, `rowDepartGap` 4** | R 238 → 197 (−17%), B 80 → 74, H −1,4%; pchnięcia 150 → 0; gap 3/6/8 bez zysku |
| E10 `leaderFinish` (11) | **zostaje** (niemierzalny) | zero różnic w 1268 + stresie; budżet nie jest wyczerpywany; sprawdzić testem jednostkowym |
| F6 `lanes` (10) | **wyłączyć flagą** (`lanes: false`; potwierdzone po W2, sekcja niżej) | 9 timeoutów Dpast n=60 (0 bez lanes lub bez swap); bez lanes D 671 → 605, Dpast 1467 → 854, H 618 → 510; koszt wyłączenia: split D 76 → 367, Dpast 1 → 922, A +2,7% |

**Regresja lanes (przed W2).** 9 timeoutów to n=60 (r8/r12, jezioro i góra); zator tylko przy lanes razem z swap (osobno 0 TO). Cena lanes
przy przeszkodzie względem `std`: lakefar +30%, mountainfar +30%, mountain15 +16%, wallend +16%, za to rozłam 71 → 0 i 50 → 0.
`alt−lanes−swap` był lepszy od `std` w każdej rodzinie (D −4%, Dpast −15%, H −5%), ale zostawiał rozłam.

Alt/`std`: A −8%, B −17%, C −9%, E −13%, R −26%, F −8%; D +3%, H +16%, Dpast +55% (z lanes).

## Po poprawce W2 (32f5a85)

HEAD `2ff4e3b` (sim jak `32f5a85`; różni się tylko ADR-0012), te same 1268 przebiegów, ref `std`. `std` identyczny z poprzednim pomiarem
(poza nazwą `rules`). Warianty: pełny `alt`, `alt−lanes`, `alt−swapStanding`. Przed = tab. 1/2 wyżej.

|wariant|rodz.|done ref→var|TO|split|P/E/S|dziury|
|---|---|---|---|---|---|---|
|std|D / Dpast|649 / 1046|0 / 0|363 / 928|3196/2978/4455 / 7791/5038/8344|0 / 2|
|alt|D|649→670 (37/33)|0|76|230/4084/8660|0|
|alt|Dpast|971→1518 (0/41)|**7** (przed 9)|1|1016/14188/14624|60 (przed 65)|
|alt|H / F|533→610 / 535→489|0 / 0|0 / 0|24/1422/1035 / 303/64/44|0 / 139|
|−lanes|D|649→605 (53/12)|0|367|360/3820/4804|0|
|−lanes|Dpast|1046→943 (35/9)|0|922|1640/3940/8675|0|
|−lanes|H / F|533→508 / 535→520|0 / 0|0 / 0|26/936/418 / 356/116/322|0 / 151|
|−swap|D|649→655 (32/33)|0|76|1817/2354/8018|0|
|−swap|Dpast|1046→1384 (1/46)|0|1|5680/6232/13727|162|

Względem pełnego `alt` (pary bez timeoutu): bez lanes D 670 → 605, Dpast 1518 → 877, H 610 → 508; A 256 → 263, C 165 → 166
(wynik jak przed W2). Bez swap Dpast 1518 → 1250 (ale 8 przebiegów `fail`, pb 1,01 = budżet korekt wyczerpany).
Cena lanes przy przeszkodzie względem `std` (D bez timeoutu): lakefar 952 → 1234 (bez lanes 796), mountainfar 856 → 1116 (736),
mountain15 657 → 760, wallend 722 → 838; rozłam 71 → 0 i 50 → 0 (bez lanes 72 i 50: rozłam wraca).

**Zator został (7 TO, wcześniej 9).** Wszystkie to D-past n=60: lakepast1/2/3/5 (r8, r12) i mountpast2 r12. Poprawka W2 usunęła tylko 2 z 9
timeoutów; średni czas Dpast bez poprawy (1467 → 1518, inne zbiory par), zator swap × lanes został.
Klatka `D-n60r12-lakepast2` (t=700 i 3000): dowódca stoi na slocie; 37 członków nigdy nie stanęło na slocie, 3 mają osiągalny
slot poza nim. Szyk na brzegu jeziora jest zamknięty: wolny slot `o` (59,68) otaczają stojący `U`, a 3 chodzące `w` stoją na wschodnim
końcu rzędu 68 (x 70..72), ogon `s` wisi w rzędach 65..67. Chodzący nie przechodzą przez stojących, zator trwa do 3000
(hipoteza z samej klatki: zamiana ze stojącym vs kara `laneOffPenalty` za zejście z toru; bez śladu pętli).

**Werdykt: `lanes: false`.** Zator pasów F6 × W2 nie zniknął po poprawce (TO 9 → 7, Dpast 1518 vs 877 bez lanes). Wyłączenie
lanes daje 0 timeoutów, D −10%, Dpast −42%, H −17%; płaci rozłamem (D 76 → 367, Dpast 1 → 922) i A +3%. Wyłączenie `swapStanding`
nie jest alternatywą (A, C, R i budżet korekt gorsze). Lanes wraca dopiero po naprawie zatoru dla n=60 przy przeszkodzie
(kryterium: 0 TO w Dpast n=60 przy zachowaniu rozłamu ≈ 0).
