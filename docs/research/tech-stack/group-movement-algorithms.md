# Techniki ruchu oddziału na siatce kafli (research pod tryb v2)

Status: historyczne — research do trybu ruchu usuniętego w sesji 52 (ADR-0013).

Cel: jedna logika dla marszu, obrotu i przegrupowania; bez przepychania wewnątrz grupy; liczby całkowite (lockstep); 8 kierunków; n do ~100+; mapy do 1024×1024. Reguły: wymagania 1–5 ([sesja 33](../../archive/sessions/2026-10/2026-10-24-std-movement-fidelity.md), Decyzje użytkownika) i 6–9 ([sesja 34](../../archive/sessions/2026-10/2026-10-24-alt-movement-v2-design.md)): **(6)** członkowie mogą zamieniać się kaflami, **(7)** sloty dowolne, żołnierze wymienni, tylko dowódca ma stały slot, **(8)** obrót 180° „przelaniem" pożądany, **(9)** marsz swobodny i elastyczny, szyk tylko u celu (kotwica na trasie dowódcy nie jest wymogiem).

**Rzetelność.** Pełnych tekstów nie otwarto (WebFetch: błąd DNS); fakty ze streszczeń wyszukiwarki. **[F]** = fakt ze źródła, **[W]** = wniosek własny (do zmierzenia w poligonie). n = liczba jednostek, W = okno w tickach, D = dystans trasy.

## 1. Przydział celów: wymienni agenci (reguły 7, 8)

Przydział nie musi być jednorazowy: skoro żołnierze są wymienni, można zamieniać cele w trakcie ruchu.

| Technika | Koszt (n=100) | Int | Ryzyka | Źródła |
|---|---|---|---|---|
| Hungarian, min suma kosztów | O(n³) ≈ 10⁶ op ≈ 1–3 ms **[W]**, raz na rozkaz, bez D | tak (remis po id) | nie minimalizuje czasu ostatniego; 300+ jednostek drożej | [arXiv 2103.10287](https://arxiv.org/pdf/2103.10287), [1810.03562](https://arxiv.org/pdf/1810.03562) |
| Aukcja Bertsekasa, ε-skalowanie | O(n·m·log(nW)), całkowite koszty; w praktyce szybsza od Hungarian **[F]** | tak, gdy ε końcowe < 1/n (koszty ×(n+1)) **[F]** | zależność od rozpiętości kosztów | [couplr](https://cran.r-project.org/web/packages/couplr/vignettes/algorithms.html), [arXiv 2101.07155](https://ar5iv.labs.arxiv.org/html/2101.07155) |
| Zachłanny (najtańsza para) | O(n² log n) ≈ 0,1 ms **[W]** | tak | nieoptymalny | brak **[W]** |
| Przydział wąskiego gardła (min max koszt = makespan) | wielokrotny test skojarzenia, ≈ n^2,5·log **[W]** | tak | wolniejszy, ostatni szybciej, suma gorsza | **[W]** |
| Anonimowy MAPF jako przepływ w sieci rozwiniętej w czasie | optymalny **makespan** w czasie wielomianowym, O(nVE), makespan ≤ n+V−1 **[F]**; suma kosztów nie jest tak obsługiwana **[F]** | tak (przepływ całkowity) | sieć czasowa rośnie z V i D; dla 1024² nieużyteczne globalnie **[W]**, użyteczne w lokalnym oknie wokół celu | [Yu, LaValle (arXiv 1204.5717)](https://arxiv.org/pdf/1204.5717) |
| TAPF / CBM (przepływ min-koszt + CBS między zespołami) | optymalny makespan, setki agentów, dziesiątki zespołów **[F]** | tak | CBS między zespołami: wykładniczy; u nas jeden zespół, więc zbędny **[W]** | [Ma, Koenig AAMAS 2016 (arXiv 1612.05693)](https://ar5iv.labs.arxiv.org/html/1612.05693) |
| **TSWAP**: dowolny przydział startowy, potem plan 1-krokowy z zamianą celów między agentami | skala „o rzędy wielkości szybciej" niż optymalne, bliski optimum, zupełny, wykonanie niezależne od czasu **[F]**; złożoność w tekście niezweryfikowana | tak (kolejność agentów stała) | zamiana celów = zmiana przydziału w trakcie, to zgodne z regułą 7; dowódca wymaga wyłączenia z zamian **[W]** | [Okumura, Défago ICAPS 2022 (arXiv 2109.04264)](https://arxiv.org/pdf/2109.04264) |

**[W]** Reguła 8: przy anonimowych celach min-suma Hungarian/przepływ naturalnie „przelewa" szyk po 180° (ostatni rząd bierze pierwszy), bo nie ma ograniczenia kolejności. Sortowanie rzędami zachowuje kolejność i jest dla reguły 8 niepotrzebne. Koszt: odległość oktylowa w całkowitych jednostkach (bez sqrt). Makespan kontra suma kosztów: min makespan skraca czas ostatniego żołnierza, min suma skraca średni czas; polecam min sumę z remisem po makespan (do decyzji projektowej).

## 2. Planowanie wieloagentowe na siatce

| Technika | Koszt CPU | Int | Ryzyka | Źródła |
|---|---|---|---|---|
| Cooperative A* (A* w (x,y,t), tablica rezerwacji) | n × A* w przestrzeni-czasie, rośnie z D | tak | zakończeni agenci blokują kafle; niekompletny **[F]** | [Silver 2005](https://ojs.aaai.org/index.php/AIIDE/article/view/18726), [PDF](https://cdn.aaai.org/ojs/18726/18726-52-22369-1-10-20210928.pdf) |
| HCA* (heurystyka z abstrakcyjnego RRA*) | mniej ekspansji; abstrakcja rośnie z D | tak | 4,3% instancji: część agentów nie dociera **[F]** | [AAAI10-039](https://www.cs.huji.ac.il/~jeff/aaai10/02/AAAI10-039.pdf) |
| WHCA* (okno W, replan co ~W/2) | ≤ (2W+1)²·W stanów/agent **[W]**; bez D, gdy cel okna blisko | tak | niekompletny; deadlock poza oknem; miotanie przy zmianie priorytetów **[W]** | Silver 2005; [w9-pathfinding](https://w9-pathfinding.readthedocs.io/latest/mapf/WHCAStar.html) |
| Planowanie priorytetowe | n × plan pojedynczy | tak, gdy priorytet = f(slot, id) | inwersja priorytetów w gardle **[W]** | Silver 2005 |
| SIPP (bezpieczne przedziały) | „kilka" stanów na kafel zamiast W **[F]** | tak | złożoność | [RI CMU](https://www.ri.cmu.edu/publications/sipp-safe-interval-path-planning-for-dynamic-environments) |
| **PIBT** (dziedziczenie priorytetu z cofaniem) | 1 krok/agent/tick, „poniżej ms" dla tysięcy agentów **[F]**; bez D | tak (priorytet = wiek, remis po id) | gwarancja tylko gdy każda para sąsiednich węzłów leży na prostym cyklu **[F]**; korytarze 1 kafla jej nie spełniają **[W]**; pierwotny PIBT nie ma zamiany [winPIBT](https://arxiv.org/pdf/1905.10149) | [IJCAI 2019](https://www.ijcai.org/proceedings/2019/76), [arXiv 1901.11282](https://www.arxiv.org/pdf/1901.11282) |
| **PIBT z swap** (odwrócona kolejność kandydatów; agent „wciąga" sąsiada na swoje miejsce; wymaga wierzchołka stopnia ≥3) | jak PIBT | tak | zmniejsza livelocki w wąskich przejściach **[F]**; brak źródła mierzącego efekt na przepustowość | [Improving LaCAM (arXiv 2305.03632)](https://arxiv.org/pdf/2305.03632), [Engineering LaCAM* (2308.04292)](https://arxiv.org/pdf/2308.04292) |
| Okna + PIBT/LaCAM (lifelong) | 1000 agentów, 48×48 **[F]** | zależy | prace 2026, nie z gier | [alphaxiv 2605.16855](https://www.alphaxiv.org/abs/2605.16855) |
| CBS | wykładniczy w konfliktach | tak | wybuch kosztu | [Sharon 2015](https://people.engr.tamu.edu/guni/pistar/Papers/CBS-AIJ15.pdf) |
| Push and Swap/Rotate | wielomianowe, długie plany | tak | nienaturalne trasy **[F]** | [IJCAI 2011](https://www.ijcai.org/Abstract/11/059), [JAIR 2014](https://jair.org/index.php/jair/article/view/10913) |
| Local Repair A* | tani, nieprzewidywalny | tak | cykle, gardła, miotanie **[F]** | Silver 2005 |

### Konflikty, zamiany, deadlocki (przy regule 6)

| Konflikt | Rozwiązanie |
|---|---|
| Wierzchołkowy | (kafel, t) zarezerwowany albo wyznaczony przez priorytet PIBT |
| Zamiana A↔B (typy w literaturze: wierzchołkowy, krawędziowy, following, cykl, zamiana: [Stern 2019](https://ojs.aaai.org/index.php/SOCS/article/view/18510)) | reguła 6 **zezwala** na zamianę członków: nie rezerwować przeciw zamianie między swoimi; dwie drogi: fizyczna zamiana kafli albo zamiana celów (TSWAP), obie dają ten sam efekt dla gracza **[W]**; wobec obcych zamiana zabroniona |
| Przekątne przez róg (siatka 8-kier.) | zakaz skrzyżowania wobec obcych, wśród swoich dopuszczalne razem z zamianą **[W]** |
| Ruch wielotickowy na kafel | rezerwacja przedziału wejście+zejście **[W]** |
| Cykl w gęstym bloku bez wolnego kafla | „following" lub rotacja cyklu (reguła 6 to ułatwia) **[W]** |
| Czoło w czoło w korytarzu 1 kafla | swoi przechodzą przez zamianę; z obcym czekanie (sekcja 4) |

## 3. Marsz swobodny: wspólna trasa i pole do celu (reguła 9)

Formacja jest celem rozkazu, marsz nie wymaga kotwicy. Pytanie: jak utrzymać koszt niezależny od D.

| Technika | Koszt CPU | Int | Ryzyka | Źródła |
|---|---|---|---|---|
| Wspólna trasa grupy: 1 A* na rozkaz (od dowódcy/centroidu do obszaru celu), jednostki idą wzdłuż niej, cel lokalny = następny punkt ≤ K kafli od jednostki | A* raz (rośnie z D, 1 zapytanie, porcjowalne); per tick O(n) bez D **[W]** | tak | zwężenia: kolejka; rozciągnięcie grupy bez górnej granicy (opcja: spowolnienie czoła) **[W]** | wzorzec dwupoziomowy: [0 A.D. pathfinder.pdf](https://gitea.wildfiregames.com/Stan/0ad/raw/commit/63248bdc333141914c5d3f84b1fe2229429f4e4f/docs/pathfinder.pdf) (daleka trasa ignoruje jednostki) |
| Pole odległości do obszaru celu (flow field tiles, SupCom 2) | pole ~ obszar mapy na cel; odczyt O(1) na jednostkę; bez D per tick, ale budowa rośnie z D i mapą | całkowitoliczbowe pole naturalne **[W]** | pole dużej mapy kosztowne; potrzeba sektorów/ograniczenia do korytarza **[W]**; sterowanie lokalne autorów float | [Emerson, Game AI Pro 2 r.23](http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter23_Crowd_Pathfinding_and_Steering_Using_Flow_Field_Tiles.pdf) (adres z forum), [WFG o SupCom 2](https://wildfiregames.com/forum/topic/16018-supreme-commander-2-pathfinding/) |
| Pole/trasa jako heurystyka PIBT (preferencje kandydatów wg pola) + zamiany | O(n) na tick | tak | źródła łączące pole i swap nie znaleziono; dobór preferencji wpływa na wydajność [PIBT preferences](https://arxiv.org/html/2505.12623v1) | **[W]** |
| Faza dojścia: okno WHCA*/TSWAP/przepływ w promieniu R wokół szyku docelowego | jak w sekcjach 1–2, lokalnie, zależne od R i n, nie od D | tak | tłok przy slotach; zamiana celów kończy go | **[W]** |
| Kotwica/formation following (Reynolds) | O(n) | float w źródle | odrzucone regułą 9 | [Reynolds 1999](https://www.red3d.com/cwr/papers/1999/gdc99steer.pdf) |

Gry: brak wiarygodnych źródeł technicznych dla StarCraft II (fora: navmesh CDT + A* + funnel + steering, niepotwierdzone: [gamedev.net](https://www.gamedev.net/forums/topic/563819-whats-starcraft2s-pathfinding-tech/)), Total War (post dewelopera 0 A.D.: duże formacje przechodzą przez własne jednostki: [forum](https://wildfiregames.com/forum/profile/463-ykkrosh/content/page/12/)), Age of Empires (nieotwarte: [Pottinger](https://gamedeveloper.com/programming/coordinated-unit-movement), [GDC AoE IV](https://gdcvault.com/play/1027659/Pathing-in-Age-of-Empires), abstrakt: flow fields + hierarchiczne A* + steering).

## 4. Obcy i niespodzianki (wymaganie 4)

| Technika | Koszt CPU | Int | Ryzyka | Źródła |
|---|---|---|---|---|
| Obcy poza planem; kaskada: czekaj ≤k ticków → krok w bok → replan lokalny z kaflem tymczasowo zablokowanym → eskalacja | czekanie O(1); replan jeden lokalny plan **[W]** | tak (liczniki ticków, stała kolejność kierunków) | miotanie (zobowiązanie ≥ m ticków); stały obcy → eskalacja po k | **[W]** |
| ORCA/RVO (kontrast) | LP na agenta, tysiące agentów w kilka ms **[F]** | RVO2 float **[W]** | brak intencji grupowej; deadlock dla nie-okrągłych kształtów **[F]** | [van den Berg 2011](https://gamma.cs.unc.edu/ORCA/) |

## 5. Zbiorczo

| Technika | Rośnie z D? | Rośnie z n? | Ryzyko | Pasuje (1–9) |
|---|---|---|---|---|
| Hungarian/aukcja (raz) | nie | n³ jednorazowo | suma ≠ makespan | tak (3, 7, 8) |
| Przepływ w sieci czasowej | tak (globalnie) | wielomianowo | rozmiar sieci | tylko lokalnie |
| TSWAP / zamiana celów | nie | liniowo-kwadratowo **[W]** | dowódca poza zamianami | tak (6, 7, 8) |
| CA*/HCA* pełne | tak | n × A* | blokada | nie (5) |
| WHCA* | nie | liniowo | miotanie, deadlock poza oknem | tak, lokalnie |
| PIBT (+swap) | nie | liniowo | korytarze 1 kafla | tak (2, 5, 6, 9) |
| CBS | tak | wykładniczo | wybuch | nie |
| Wspólna trasa + pole | build tak, tick nie | liniowo | rozciągnięcie | tak (9) |
| Kaskada wobec obcych | nie | O(1) | miotanie | tak (4) |

## 6. Rekomendacja (wnioski własne)

1. **Rozkaz, jednorazowo:** szyk docelowy (sloty wokół punktu i kierunku); dowódca → stały slot; reszta: Hungarian/aukcja min sumy z kosztem oktylowym całkowitym (~10⁶ op, remis po id), bez ograniczenia kolejności rzędów, co daje „przelanie" przy 180° (reguła 8); 1 A* trasy wspólnej do obszaru celu.
2. **Marsz:** każdy idzie wspólną trasą (cel lokalny ≤ K kafli), ruch rozstrzyga PIBT ze swapem i zamianami wśród swoich; bez kotwicy i rezerwacji w czasie. Koszt per tick O(n), bez D.
3. **Dojście (promień R wokół szyku):** TSWAP-owa zamiana celów między sąsiadami zamiast ponownego przydziału (albo okno WHCA*, jeśli potrzebna deterministyczna rezerwacja); dowódca poza zamianami.
4. **Obcy:** poza planem; czekaj → krok w bok → replan lokalny z zobowiązaniem ≥ m ticków.

Koszt **[W]**: jednorazowo ~10⁶ op + jeden A*; per tick ~n × stała (PIBT 1 krok) ≈ 10³–10⁴ op przy n=100; nie zależy od D (D tylko w jednorazowym A* i w budowie trasy) ani rośnie szybciej niż liniowo z n. Do zmierzenia w poligonie: livelocki PIBT w korytarzach 1 kafla, gęsty blok bez wolnych kafli, miotanie na progach histerezy, rozciągnięcie grupy po zwężeniu (czy ograniczać).
