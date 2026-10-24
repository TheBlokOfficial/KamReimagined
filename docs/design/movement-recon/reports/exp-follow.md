# Poligon: „podążaj za dowódcą” zamiast rozdzielania się przy górze

Kod: worktree `../exp-follow` (bez commitu), wariant z `KR_EXP_FOLLOW`; harness `../exp-follow-harness`. CSV: `exp-follow/<wariant>.csv`
(1427 przebiegów: macierz 1187 + S 240). Klatki: `exp-follow/frames/{F0,F6k0p40}-{S-n36r6-mount25-s0,D-n36r6-mountain15}.txt`.
F0 = baseline bit w bit (1187 wierszy identycznych z `baseline.csv`); powtórka klatek bez `NONDETERMINISTIC`.

## Metryka podziału

Scenariusz z jedną przeszkodą między startem a celem (marsz na N) ma `splitRect`. Po ostatnim rozkazie każdy krok
członka na kafel w wierszach `y0..y1` przeszkody liczy się jako lewy (`x < x0`) albo prawy (`x > x1`); strona członka
= większość kroków (remis → lewa), brak kroków → brak strony. `splitMembers` = członkowie ze stroną różną od strony
dowódcy (suma po oddziałach), `splitFraction` = `splitMembers` / członkowie ze stroną. Walidacja na F0: góra
symetryczna dzieli oddział w pół (n36r6: 18/36, n60r8: 32/60), przesunięcie o 5 → 0, o 2 → częściowo. Przy skale
1×1 i 3×3 (`D-rock`) liczy też zwykłe mijanie przeszkody węższej od szyku.

## Rodzina S

Góra (Stone + wysokości) albo jezioro, szerokość 9/15/25/41 × głębokość 7 (wiersze 75–81), środek na linii marszu
lub przesunięty o 2/5 w prawo; marsz (64,108) → (64,48), 60 kafli; n ∈ {9,16,25,36,60}, W domyślne i szerokie (9/10/12).

## Warianty

| | Opis |
|---|---|
| F0 | każdy członek A* do swojego slotu |
| F1 | trasa dowódcy liczona przy rozkazie; członek: A* do najbliższego kafla trasy → trasa → zejście na kaflu trasy najbliższym slotowi |
| F2k*p* | jeden A*, kara `p` za wejście na kafel dalej niż `k` (Czebyszew) od trasy dowódcy; strefa wokół `orderTile` (promień szyku + 1) bez kary |
| F4k*p* | „pasy”: trasa dowódcy przesunięta o offset członka względem dowódcy w chwili rozkazu; kara poza pasem |
| F6k*p* | F4, a gdy pas członka przecina kafel nieprzechodni — wolny jest też korytarz dowódcy (F5: zawsze) |

Dowódca: ten sam żołnierz, idzie sam na `orderTile` (jego pas = trasa grupy); rola nie jest przekazywana.
Stan całkowity, remisy stałe.

## Porównanie (S, 240 przebiegów; formed = średni formedTick, gdy oba uformowane)

| Wariant | split (wiersze) | formed | dowódca do slotu | sumOverhead | pchn./wymiany/kroki w bok | stalled | fail | A* węzły |
|---|---|---|---|---|---|---|---|---|
| F0 | 1440 (140) | 1006 | 780 | 1,166 | 4709/6874/23346 | 970k | 0 | 3,0M |
| F1 | 0 | 1275, 32 bez szyku | 680 | 1,363 | 20383/25362/32468 | 2151k | 32 | 0,2M |
| F2k1p40 | 0 | 1094 | 680 | 1,198 | 3370/6926/46395 | 1552k | 0 | 4,0M |
| F2k3p40 | 0 | 1097 | 744 | 1,195 | 5028/10578/35844 | 1491k | 0 | 3,1M |
| F4k0p40 | 263 (51) | 1014 | 680 | 1,192 | 2776/6292/11922 | 774k | 0 | 5,8M |
| F5k0p40 | 0 | 1017 | 686 | 1,181 | 2946/4564/24988 | 929k | 0 | 2,5M |
| **F6k0p40** | **0** | **991** | **680** | 1,177 | 2227/3544/22662 | 839k | 0 | 2,4M |
| F6k1p40 | 0 | 1075 | 727 | 1,190 | 4005/6728/32539 | 1237k | 0 | 2,3M |

Kara p = 20/40/100 daje prawie to samo. F6k0 według szerokości:
w=25/41 formed 1078 → 1045, w=9 890 → 911; jezioro jak góra. F1 = kolejka gęsiego, limit korekt się wyczerpuje (`offslot`).

## Reszta macierzy (1187 przebiegów, F6k0p40 względem F0)

| Grupa | F0 → F6k0 (formed) | Uwagi |
|---|---|---|
| całość | Σformed ×0,976; gorzej >10%: 49, lepiej: 140 | F2k1 ×1,23 (389 gorzej), F5 ×1,07, F1 ×1,98 i 23 porażki dowódcy |
| A (otwarte) | 276 → 266 | pasy = sztywne przesunięcie bloku, mniej przecięć |
| B (obrót w miejscu) | 90 → 90, bez zmian | trasa dowódcy pusta |
| C | 180 → 174 | |
| D-wallgap* / corridor* | 608 → 580 / 682 → 674 | przesmyk: pas zablokowany → korytarz dowódcy |
| H9 (dwa oddziały czołowo) | 947 → 901, dowódca 420 → 455 | |
| D-split (wallend, mountain15, lakefar, mountainfar) | split 242 → 0; 654 → 774 (+18%) | **2 nowe porażki dowódcy**: `D-n60r8-lakefar`, `D-n60r8-mountainfar` |
| D-rock | split 121 → 76; 517 → 563 | naturalne mijanie małej skały częściowo ograniczone |

Porażki dowódcy w F6: cel 2 kafle za przeszkodą, połowa slotów na niej (`!exact`); cały ruch wchodzi w szyk z jednej
strony, limit korekt (201) wyczerpuje się, gdy dowódca jest zepchnięty, i rozkaz kończy się z dowódcą obok slotu.
Słabość istnieje już w F0 (`leaderDisplaced` 7, zdążył wrócić): koniec rozkazu nie sprawdza dowódcy.

## Koszt CPU

F6k0: węzły A* w całej macierzy 4,00M vs 3,96M (+1%), czas macierzy 3,9 s vs 3,9–4,4 s. Dodatkowo: jeden A* dowódcy
przy rozkazie, test przechodności pasa O(długość trasy) na każde planowanie, maska korytarza w×h bajtów na oddział (w produkcji: prostokąt wokół trasy).

## Werdykt

F6k0p40 (pasy równoległe do trasy dowódcy, z powrotem do korytarza dowódcy, gdy pas jest zablokowany) usuwa podział
we wszystkich 240 scenariuszach S i 4 rodzajach D, nie spowalnia szyku (S −1,5%, macierz −2,4%), ma mniej pchnięć i blokad. Wyjątek do naprawy przed adopcją: cel tuż za przeszkodą (+18%, 2 porażki dowódcy) — osobno
warto ochronić dowódcę przed końcem rozkazu po limicie korekt. F1 (dosłowne „za dowódcą”) i F2 (wspólny korytarz)
odpadają: kolejka. F3 (blokada strony) niepotrzebna — F6 nie zostawia podziału.

## Observable / Internal

- **Observable (odstępstwo):** w oryginale i Remake'u każdy członek idzie własnym A* do slotu i oddział rozpada się na
  strumienie po obu stronach przeszkody (logic.md §2.1, §4; Obs, zgodne). F6 zmienia widoczne trasy: oddział sunie
  pasami równoległymi do trasy dowódcy i obchodzi przeszkodę po jego stronie; dowódca szybciej dochodzi (780 → 680
  ticków w S). Adopcja = propozycja do `docs/design/deviations.md`, decyzja użytkownika.
- **Internal:** trasa dowódcy, offsety pasów, maska i kara w A*. W eksperymencie nie są zapisywane ani haszowane; trasa
  zależy od zajętości w chwili rozkazu, więc w produkcji musi trafić do zapisu (replay, save/load) albo być liczona
  bez kar za jednostki.
