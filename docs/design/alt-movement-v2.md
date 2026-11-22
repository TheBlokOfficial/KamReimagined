# Ruch oddziałów v2: notatka projektowa

Historyczne: tryb usunięty w sesji 52 (2026-10-29), kod w historii gita.

Nowy model ruchu oddziału, trzeci tryb obok `standard` i `alternative` (v1, [ADR-0012](../decisions/0012-alternative-movement-mode.md)).
Gdy v2 się sprawdzi na poligonie i w grze, zastąpi oba tryby. Do tego czasu `standard` i v1 są zamrożone jako punkty
odniesienia. Wejścia: wymagania w [raporcie sesji 33](../archive/sessions/2026-10/2026-10-24-std-movement-fidelity.md) (Decyzje
użytkownika, 1–5) i [raporcie sesji 34](../archive/sessions/2026-10/2026-10-24-alt-movement-v2-design.md) (6–9), research
[group-movement-algorithms.md](../research/tech-stack/group-movement-algorithms.md), model ruchu dziś
[logic.md](../archive/recon/movement-recon/reports/logic.md) §1–2.

## Wymagania (skrót)

| # | Wymaganie | Gdzie spełnione |
|---|---|---|
| 1 | Jedna logika dla każdego rozkazu (marsz, obrót, zmiana pozycji i szyku) | V1 |
| 2 | Brak miotania | V5, V6, miary w V12 |
| 3 | Oddział jako organizm: przydział i przepuszczanie zamierzone | V3, V5, V6 |
| 4 | Własny rozum wobec obcych i przeszkód | V7 |
| 5 | Koszt nie rośnie z dystansem ani nie wybucha z n | V4, tabela kosztów |
| 6 | Członkowie zamieniają się kaflami | V5 |
| 7 | Sloty dowolne, stały tylko slot dowódcy | V3, V6 |
| 8 | Obrót 180° przez przelanie | V3 (bez kolejności rzędów) |
| 9 | Marsz swobodny, szyk dopiero na miejscu | V4 |

## Elementy

Znacznik: **Obs** = widoczne dla gracza, **Int** = wnętrze.

### V1. Rozkaz = przejście do szyku docelowego (Obs)

- Walk, Halt, Formation (obrót, zmiana liczby w rzędzie), rozkazy misji (`GroupMarch`, `populateWorld`) wchodzą w jedną
  procedurę: szyk docelowy (punkt = `orderTile`, kierunek, `unitsPerRow`) → przydział (V3) → pole marszu (V4) → ruch
  (V5–V7) → zakończenie (V8). Brak gałęzi „obrót w miejscu” i „marsz”: obrót to szyk docelowy w tym samym punkcie.
- Geometria slotów bez zmian: `groupOffset`, rotacje i przekątne jak dziś ([logic.md](../archive/recon/movement-recon/reports/logic.md)
  §2.2). Kształt szyku na miejscu jest wierny oryginałowi.
- Nieosiągalny slot dostaje kafel zastępczy jak w ADR-0012 pkt 6 (ta sama reguła, wspólny kod).

### V2. Tryb meczu (Int)

- `MovementMode` dostaje trzecią wartość (robocza nazwa `Flow`). Ustawienie jak ADR-0012 pkt 1–3: stan `World`,
  zapis i hash, argument `--movement-mode flow`, podbita wersja zapisu.
- Niezmiennik: w `Standard` i `Alternative` trajektorie i CSV poligonu bez zmian co do bajtu.
- Parametry v2 w nowej sekcji `movement.json` (wszystkie klucze wymagane), bez flag elementów: v2 jest jedną logiką,
  pomiar „bez elementu” nie dotyczy.

### V3. Przydział slotów raz na rozkaz, potem dynamiczny (Obs: kto gdzie staje)

- Dowódca: zawsze slot 0, poza przydziałem i poza zamianą celów.
- Reszta: dokładny solver węgierski dla każdego n (dziś > 25 członków dostaje zachłanny `TSimpleSolver`), koszt
  `(10·octile)²` w liczbach całkowitych jak dziś, remis po indeksie slotu. Bez ograniczenia kolejności rzędów, więc
  obrót o 180° przelewa szyk: tylny rząd zajmuje przód.
- Przydział jest punktem startowym. W trakcie ruchu członkowie wymieniają się celami (V6), więc slot członka jest
  dynamiczny.
- Koszt: O(n³) raz na rozkaz; n = 100 → ~10⁶ operacji. Grupy ponad ~250 członków: TODO pomiar; w razie potrzeby aukcja
  Bertsekasa z ε-skalowaniem (ta sama odpowiedź w liczbach całkowitych).

### V4. Pole marszu zamiast tras członków (Int; Obs: marsz swobodny)

- Jedna trasa A* grupy od dowódcy do `orderTile` (statyczna przechodność, jednostki pomijane), jak trasa w ADR-0012
  pkt 10. Zapisana w `Group`.
- Pole odległości: Dijkstra w liczbach całkowitych (koszty 10/14) od kafli szyku docelowego (wielu źródeł, wartość 0
  na każdym slocie), ograniczona do korytarza: pas o szerokości `corridorHalfWidth` wokół trasy grupy plus prostokąt
  obejmujący szyk docelowy z marginesem. Członek poza korytarzem dochodzi do niego własnym A* (jednorazowo).
- Członek w marszu wybiera sąsiedni kafel o najmniejszej wartości pola; blisko celu (V6) przełącza się na odległość do
  własnego celu. Brak kotwicy, brak synchronizacji prędkości: oddział rozciąga się na zwężeniach i składa na miejscu.
- Pole jest pamięcią podręczną poza stanem, budowaną deterministycznie z zapisanej trasy, szyku i terenu. Po wczytaniu
  zapisu budowana od nowa daje to samo pole. Zmiana terenu w korytarzu (dom, pole) unieważnia pole.
- Koszt: budowa O(D · szerokość korytarza) raz na rozkaz; marsz O(1) na członka na węzeł, niezależnie od D.

### V5. Krok członka: rozstrzyganie w grupie, bez pchania swoich (Int; Obs: brak miotania)

- Decyzje zapadają jak dziś tylko na węźle (`isStepping()` = brak decyzji); kroki trwają 10/14 ticków przy Speed 24.
- Nowa faza w `updateGroups`: dla członków stojących na węźle, w kolejności priorytetu, wybór następnego kafla
  w stylu PIBT z zamianą:
  - priorytet: ticki bez postępu (rośnie, gdy członek czeka), potem odległość do celu (dalszy wcześniej), remis po
    indeksie slotu;
  - kandydaci: sąsiedzi posortowani po polu (V4) albo po odległości do celu (V6), plus „zostań”;
  - kafel wolny → rezerwacja i krok;
  - kafel członka stojącego na węźle → ten członek dziedziczy priorytet i ustępuje na swój najlepszy wolny kafel albo
    obaj zamieniają się kaflami w jednym ruchu (zamiana jak dzisiejsza wymiana, `kDoExchange`);
  - kafel członka w kroku → czekanie (zwolni się).
- Członkowie tej samej grupy nigdy się nie pchają (`getOutOfTheWay`, odpychanie i `pushbackCount` nie dotyczą par
  swoich). Dowódca zamienia się kaflami jak każdy, więc nie tamuje linii (problem v1 przy 180°).
- Przekątna między swoimi: dozwolona także przy krzyżujących się przekątnych, gdy to zamiana; wobec obcych reguły
  wierzchołka przekątnej jak dziś (`VertexOccupancy`).
- Histereza przeciw miotaniu: członek, który zrobił krok, nie wraca na poprzedni kafel przez `noReturnTicks`, chyba że
  to zamiana lub ustąpienie wymuszone przez wyższy priorytet.

### V6. Dojście i dynamiczne cele (Obs: szyk składa się płynnie)

- Strefa dojścia: Czebyszew ≤ `arrivalRadius` od własnego celu. W strefie członek kieruje się odległością oktylną do
  celu zamiast polem.
- Zamiana celów (TSWAP): członek A, którego najlepszy kafel to cel członka B stojącego już na tym celu, przejmuje cel B
  (staje tam, gdzie chciał wejść), a B dostaje cel A i rusza dalej. Dowódca nie wymienia celu. Skutek: pierwsi
  przybyli zajmują najbliższe sloty, a następni przechodzą przez nich bez przepychania.
- Zamiana celów jest rejestrowana w stanie `MemberOrderTask` (zapis, hash).

### V7. Obcy i niespodzianki (Obs)

- Jednostka spoza grupy (inny oddział, cywil, zwierzę) jest poza planem grupy. Wobec niej działają dzisiejsze reguły
  interakcji trybu `standard` (pchnięcie bezczynnego, wymiana, czekanie), wierne Remake'owi.
- Gdy obcy blokuje kafel dłużej niż `strangerWaitTicks`, członek traktuje ten kafel jako zablokowany i omija go lokalnym
  A* do najbliższego kafla korytarza o mniejszej wartości pola. Ominięcie obowiązuje przez `detourCommitTicks`.
- Zmiana terenu (nowy dom lub pole na trasie) przebudowuje trasę i pole grupy przy najbliższej kontroli rozkazu.

### V8. Zakończenie rozkazu (Obs)

- Rozkaz jest wykonany, gdy każdy członek stoi na swoim aktualnym celu z kierunkiem szyku.
- Kontrola co `orderDoneEvery` ticków (jak ADR-0012 pkt 5). Brak postępu żadnego członka przez `stallTicks` → rozkaz
  kończy się z członkami tam, gdzie stoją (zabezpieczenie przed nieskończonym czekaniem; poligon liczy takie przypadki).
- Korekty przez ponowny rozkaz członka (`checkOrderDone` w standardzie) nie są potrzebne: cel jest stale aktualny.

### V9. Zmiana składu grupy w trakcie rozkazu (Int)

- Śmierć, podział, dołączenie: przydział V3 od nowa dla bieżących pozycji, trasa i pole zostają, jeśli `orderTile`
  się nie zmienia.

### V10. Determinizm (Int)

- Tylko liczby całkowite; kolejność: priorytet, potem indeks slotu; kontenery bez haszowania w kolejności iteracji.
- Stan w zapisie: trasa grupy, cele członków (po zamianach), liczniki priorytetu i histerezy, liczniki ominięć. Pole
  i maski poza stanem, odtwarzalne.

### V11. Odstępstwo (Obs)

- Ruch oddziału przestaje odwzorowywać Remake'a. Wierne zostają kafle, prędkości, czasy kroków, kształt szyku na
  miejscu i UI. Wpis do [deviations.md](deviations.md) razem z ADR-em.

### V12. Weryfikacja na poligonie (pomiar)

- Harness: `--movement-mode flow`, cała macierz z n = 100 i miary `reversals`, `backSteps`, `idleTicks`
  ([proving-ground.md](../archive/recon/movement-recon/reports/proving-ground.md)).
- Cel względem v1 na rodzinach B i C z n = 100: suma `orderDoneTick` nie większa, `reversals` i `backSteps` co najmniej
  o połowę mniejsze, zero timeoutów. Do tego scenariusze ryzyk z researchu: korytarz 1 kafla czołem w czoło, gęsty blok
  10×10 obracany o 90° i 180°, zwężenie na trasie.
- Ocena końcowa: gra obok Remake'a r16397 (testy obrotu 90° i 180°, oddział 10×10).

## Koszt

| Etap | Kiedy | Koszt | Zależy od D | Zależy od n |
|---|---|---|---|---|
| Przydział (V3) | raz na rozkaz | O(n³), ~10⁶ przy n = 100 | nie | sześciennie, jednorazowo |
| Trasa grupy (V4) | raz na rozkaz | jeden A* | tak, jednorazowo | nie |
| Pole (V4) | raz na rozkaz | O(D · szerokość) | tak, jednorazowo | nie |
| Krok (V5) | na węzeł członka | O(8) kandydatów + łańcuch ustępowania | nie | liniowo |
| Zamiana celów (V6) | na węzeł w strefie dojścia | O(1) | nie | liniowo |

## Parametry (`movement.json`, sekcja v2; wartości startowe do strojenia na poligonie)

| Klucz | Start | Rola |
|---|---|---|
| `corridorHalfWidth` | 8 | połowa szerokości korytarza pola |
| `arrivalRadius` | 3 | strefa dojścia w V6 |
| `noReturnTicks` | 20 | histereza w V5 |
| `strangerWaitTicks` | 20 | czekanie na obcego w V7 |
| `detourCommitTicks` | 30 | trwałość ominięcia w V7 |
| `stallTicks` | 200 | koniec rozkazu bez postępu w V8 |
| `orderDoneEvery` | 3 | okres kontroli w V8 |

## Otwarte

1. Asynchroniczne kroki a PIBT: PIBT zakłada krok synchroniczny. Tutaj członkowie są na węzłach w różnych tickach.
   Czy łańcuch ustępowania ograniczony do członków stojących na węzłach w tym samym ticku wystarcza, czy potrzebna
   rezerwacja kafla na czas kroku sąsiada?
2. Suma kontra makespan w V3: suma kwadratów (jak dziś) czy wąskie gardło? Propozycja: suma kwadratów, pomiar
   `orderDoneTick` ostatniego członka.
3. Korytarz 1 kafla czołem w czoło dwóch oddziałów (obcy): V7 daje czekanie i ominięcie; brak ominięcia → czy potrzebna
   reguła ustąpienia całego oddziału?
4. Grupa rozproszona szerzej niż korytarz (np. po walce): czy własny A* każdego członka do korytarza mieści się w koszcie
   (n × A* jednorazowo)?
