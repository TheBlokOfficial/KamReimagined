# ADR-0013: Tryb ruchu oddziałów `Flow` (v2)

- **Status:** Superseded: tryb usunięty w sesji 52 (2026-10-29), kod w historii gita.
- **Data:** 2026-10-24
- **Decyduje:** orkiestrator (projekt wewnętrzny), na podstawie decyzji użytkownika z sesji 33 i 34 (kierunek v2,
  wymagania 1–9, odstępstwo #26)

## Kontekst

Tryb `standard` (wierny Remake'owi) i `alternative` (v1, [ADR-0012](0012-alternative-movement-mode.md)) składają ruch
oddziału z reguł lokalnych: każdy członek ma własną trasę A* do stałego slotu, a konflikty rozstrzyga przepychanie.
Na poligonie z oddziałem 10×10 daje to miotanie się jednostek i czasy rozkazów zmieniające się kilkukrotnie przy
drobnych zmianach reguł ([raport sesji 33](../archive/sessions/2026-10/2026-10-24-std-movement-fidelity.md)). Kierunek, wymagania
1–5 i szkic są w raporcie sesji 33 (Decyzje użytkownika), a wymagania 6–9 (zamiany kafli, sloty dowolne poza
dowódcą, przelanie przy 180°, marsz swobodny) w [raporcie sesji 34](../archive/sessions/2026-10/2026-10-24-alt-movement-v2-design.md).

Projekt jest w [notatce](../design/alt-movement-v2.md) (V1–V12). [Design review](../archive/reviews/alt-movement-v2.md)
poprawił V4–V8, V10 i V12 (ustalenia R1–R10). Ten ADR jest wiążący tam, gdzie różni się od notatki. Techniki:
[group-movement-algorithms.md](../research/tech-stack/group-movement-algorithms.md).

## Decyzja

1. **Tryb meczu.** `MovementMode` dostaje wartość `Flow`, argument `--movement-mode flow`. Ustawienie, zapis i hash
   działają jak w ADR-0012 pkt 1–3. Wersja zapisu rośnie o 1, a starsze wersje są odrzucane.
2. **Niezmiennik trybów zamrożonych.** W `Standard` i `Alternative` trajektorie, testy i CSV poligonu zostają
   identyczne co do bajtu. Nowe pola stanu mają w tych trybach wartości neutralne.
3. **Parametry.** W `assets_src/units/movement.json` powstaje nowa sekcja `flow` i wszystkie jej klucze są wymagane:
   `orderDoneEvery` 3, `corridorHalfWidth` 8, `formationMargin` 2, `noReturnTicks` 20, `strangerWaitTicks` 20,
   `detourCommitTicks` 30, `detourNodeLimit` 4096, `stallTicks` 200. W trybie `Flow` `World::groupRules()` zwraca
   wszystkie elementy `alternative` wyłączone, a `orderDoneEvery` bierze z sekcji `flow`. Flag elementów nie ma.
4. **Jedna procedura rozkazu.** Do jednej procedury trafiają `orderGroupWalk`, Halt, `orderGroupFormation` (obrót
   i liczba w rzędzie), `GroupMarch` i rozkazy z `populateWorld`. Procedura składa się z kroków: szyk docelowy → przydział
   (pkt 5) → trasa i korytarz (pkt 6) → faza kroków (pkt 8–10) → zakończenie (pkt 12). Obrót w miejscu to szyk docelowy
   w tym samym punkcie. Geometria slotów (`groupOffset`) jest bez zmian. Nieosiągalny slot dostaje kafel zastępczy
   według reguły ADR-0012 pkt 6, a rezerwacje są stanem `Group`.
5. **Przydział.** Dowódca stoi zawsze na slocie 0, poza przydziałem i poza zamianą celów. Pozostali członkowie
   przechodzą przez dokładny solver węgierski dla każdego n (`exactAssignmentMax = kMaxMembers` w `Flow`).
   - Koszt i remis są jak dziś: `(10·octile)²`, przy remisie członek zostaje na własnym indeksie.
   - Kolejność rzędów nie jest wymuszana, więc przy obrocie o 180° tylny rząd zajmuje przód.
   - Pozycją członka jest `next` (węzeł docelowy), nie `logicalTile`.
   - Indeks w `group.members` dalej oznacza slot. Na tym niezmienniku opierają się `slotOf`, `orderMember`,
     `reservedTile` i `checkOrderDone`.
6. **Trasa grupy i korytarz.** Każdy rozkaz liczy jedną trasę A* od `next` dowódcy do jego celu, po statycznej
   przechodności i bez jednostek. Trasa jest stanem `Group`.
   - Korytarz to suma trzech obszarów: pasa Czebyszewa `corridorHalfWidth` wokół trasy, prostokąta szyku docelowego
     powiększonego o `formationMargin` (strefa dojścia) i prostokąta pozycji (`next`) członków z chwili przydziału.
     Prostokąt jest stały do następnego przydziału: przy pozycjach bieżących każdy członek byłby zawsze w korytarzu,
     a pole przebudowywałoby się po każdym kroku (sesja 35, review F3).
   - Członek poza korytarzem dochodzi do jego najbliższego kafla trasą z limitem `detourNodeLimit` węzłów, liczoną
     wielocelową Dijkstrą jak ominięcie z pkt 10 (A* nie celuje w najbliższy z wielu celów). Kroki po tej trasie też
     przechodzą przez fazę (pkt 8), a kandydat z trasy jest w niej pierwszy.
7. **Pole i mapy slotów.** Obie struktury liczy Dijkstra w liczbach całkowitych, z kosztem 10 za krok prosty i 14 za
   ukośny. Sąsiedzi i przekątne są te same co w pathfinderze (`canStepDiagonal`). Kafle zastępcze z pkt 4 są celami
   na równi ze slotami.
   - Pole marszu jest wieloźródłowe: wartość 0 mają wszystkie cele szyku. Obejmuje korytarz.
   - Mapa slotu to odległość do jednego celu, liczona tylko w strefie dojścia. W strefie członek idzie po mapie swojego
     celu, poza nią po polu. Granica strefy jest jedna dla całej grupy i nie zależy od celu, więc zejście po mapie
     slotu nie wychodzi ze strefy. Wyjątek: część strefy odcięta w niej od kafli, do których sięga pole (np. ściana
     w szyku z przejściem za marginesem), ma jedną mapę dojścia na cały korytarz, w blokach 8×8 jak pole. Poza swoją
     częścią członek jej celu idzie po mapie dojścia podniesionej ponad całą mapę slotu, także poza strefą. Mapa,
     która nie sięga żadnego odciętego kafla strefy (rzeka bez brodu w korytarzu), nie powstaje (F7).
   - Pole i mapy są pamięcią podręczną poza stanem i czystą funkcją: trasy, celów, rezerwacji, parametrów i bieżącej
     przechodności. Globalna epoka przechodności, też poza stanem, rośnie przy każdej zmianie przechodności. Odczyt przy
     innej epoce przebudowuje strukturę. Po wczytaniu zapisu pamięć jest pusta i daje te same wartości.
   - Zapis pola trzyma tylko bloki 8×8 korytarza: tablicę indeksów bloków i same bloki. Odczyt kosztuje O(1).
8. **Faza kroków.** Faza działa w `updateGroups` dla grup `Flow`, przed `updateUnits`. `takeMemberOrder` nie działa
   w `Flow`.
   - Na początku faza domyka przybyłe kroki: członek z `stepTotal > 0 && step == stepTotal` dostaje `completeStep`.
     Dzięki temu krok trwa dokładnie 10/14 ticków przy Speed 24, jak w innych trybach.
   - Zbiór N to członkowie stojący na węźle. Należą do niego tylko członkowie bez innej akcji: akcja bez flagi `kFlow`
     albo z `kDoExchange` (np. po pchnięciu przez obcego) wyklucza członka z N, a dla fazy jest on wtedy przeszkodą. Po
     końcu takiej akcji faza adoptuje go z powrotem.
   - Kolejność w N ustalają po kolei: liczba ticków bez postępu malejąco (0, gdy członek stoi na celu), wartość
     odległości malejąco, indeks slotu rosnąco.
   - Kandydatami są sąsiedzi posortowani po wartości (mapa slotu albo pole) oraz „zostań”. Kandydat jest zablokowany,
     gdy stoi na nim obcy, członek w kroku albo już zaplanowany cel innego członka. Zablokowany jest też kafel, który
     członek opuścił ostatnim krokiem, jeśli ten krok skończył się w ostatnich `noReturnTicks` tickach, chyba że
     ruch to zamiana z pkt 9.
   - Kandydat zajęty przez niezaplanowanego członka z N rozwiązuje zamiana (pkt 9) albo rekurencja PIBT
     z dziedziczeniem priorytetu. Dziecko nie wchodzi na kafel rodzica. Zbiór odwiedzonych przerywa cykle. Cykle
     dłuższe niż 2 rozkłada ciąg zamian.
   - Członek, którego mapa slotu nie sięga jego kafla (cel odcięty, np. wodą w strefie dojścia), porównuje kandydatów
     po polu i może opuścić strefę. Planuje ostatni i jako korzeń bierze tylko wolne kafle, żeby nie zajmować celów
     członków, którzy do nich dochodzą (sesja 35, review F4).
   - Wykonanie idzie post-order, od liścia: `tile` liścia zwalnia się, zanim wejdzie na niego rodzic.
   - Start kroku rezerwuje `next` i zwalnia `tile`, ale nie wchodzi na wierzchołek przekątnej. Wierzchołek zajmuje
     dotychczasowa gałąź `updateUnit` dla `step == 0`, więc na wierzchołek wchodzi się raz.
   - Członek w `Flow` ma `WalkAction` z flagą `kFlow` i trasą jednego kroku, która wyraża zamiar. Dzięki temu
     `tryExchange` obcego widzi go „czołem”.
9. **Zamiany.** Swoi nigdy się nie pchają: `getOutOfTheWay`, odepchnięcie i `pushbackCount` nie dotyczą par członków tej
   samej grupy. Dowódca zamienia się kaflami jak każdy członek.
   - Zamiana kafli zachodzi tylko wtedy, gdy partner na kaflu członka ma wartość nie gorszą niż na swoim. Wykonanie jest
     takie jak `begin` w `updateExchange`: `exchanging = true`, obaj wchodzą, przedtem `canCross`.
   - Zamiana celów: członek A, którego najlepszy kafel jest celem członka B stojącego na tym celu, przejmuje cel B, a B
     dostaje cel A. Wykonanie zamienia wpisy `group.members[i]` ↔ `[j]` (i, j > 0) i przepisuje `orderTile` obu zadań.
     Rezerwacje kluczowane slotem zostają na miejscu. Reguła działa w strefie dojścia i poza nią.
   - Krzyżujące się przekątne są zabronione także między swoimi. Zamiana po przekątnej przechodzi przez tę samą
     przekątną, więc `VertexOccupancy` jej nie blokuje.
10. **Obcy i niespodzianki.** Obcy to jednostka spoza grupy, np. inny oddział, cywil albo zwierzę.
    - Na węźle `updateWalk` z `kFlow` woła `interact` tylko wtedy, gdy blokuje obcy. Pomija przy tym
      `smoothDiagSideStep` i `checkForObstacle`. Wobec obcego obowiązują reguły trybu `standard`: wymiana czołem w czoło
      (`interaction.exchange` 0), pchnięcie bezczynnego i czekanie.
    - Członek, któremu kafel blokuje obcy bez wymiany przez `strangerWaitTicks`, uznaje ten kafel za zablokowany. Omija
      go trasą z wielocelowej Dijkstry z limitem `detourNodeLimit` do najbliższego kafla o mniejszej wartości w skali
      `value()` członka (członek odcięty z pkt 8: w skali pola). Ominięcie obowiązuje przez `detourCommitTicks`, a kroki
      po nim przechodzą przez fazę. Nieudane wyszukiwanie też czeka `detourCommitTicks` przed następnym. Po tym czasie
      ominięcie gaśnie, gdy trasa nie prowadzi dalej albo jej następny kafel trzyma obcy.
    - Zegar czekania liczy od najpóźniejszego z ticków: ostatniego postępu, wejścia członka na kafel i wejścia obcego
      na blokowany kafel, gdy obcy jest członkiem innej grupy `Flow`. To przyjęte uproszczenie bez nowego stanu: mierzy
      czas od ostatniego postępu, nie od początku blokady przez obcego. Tick obcego chroni wymianę czołem w kolumnie,
      której tył długo czekał na swoich i bez niego od razu omijałby obcego.
    - Czeka na obcego i omija go także członek planowany jako popychany (pkt 8): tył kolumny planuje przód jako
      popychanego, a przód, który nie stanąłby twarzą do obcego, nie wymieniłby się z nim.
11. **Zmiana składu grupy.** Przy śmierci, podziale lub dołączeniu przydział z pkt 5 liczy się od nowa dla bieżących
    `next`. Trasa zostaje, jeśli cel dowódcy się nie zmienił. Rezerwacje czyści się jak w ADR-0012 pkt 6.
12. **Zakończenie.** Kontrola odbywa się co `orderDoneEvery` ticków.
    - Rozkaz jest wykonany, gdy każdy członek stoi na swoim aktualnym celu. Kierunek szyku członek przyjmuje obrotem
      na celu (`turnStay`, jak dziś).
    - Postęp mierzy potencjał grupy, czyli suma wartości członków. Grupa pamięta najlepszy potencjał i tick, w którym
      go osiągnęła. Brak poprawy przez `stallTicks` kończy rozkaz i członkowie zostają tam, gdzie stoją. Poligon liczy
      takie przypadki.
13. **Stan w zapisie i hashu.**
    - `Group`: trasa grupy, prostokąt pozycji członków z chwili przydziału (pkt 6), najlepszy potencjał i jego tick.
    - Członek: tick ostatniego postępu, kafel opuszczony ostatnim krokiem i tick końca tego kroku (pkt 8), stan ominięcia (kafel blokady, trasa,
      tick końca).
    - Cele po zamianach są zapisane przez kolejność `members` i `orderTile` zadań.
    - Wszystkie nowe pola mają wpisy `visit` i są zerowane przy ponownym użyciu slotu puli. Remisy rozstrzyga indeks
      slotu, a potem indeks kafla. Bez kontenerów haszujących w ścieżce decyzji.
14. **Weryfikacja na poligonie** (pomiar, nie bramka merge).
    - Harness: `--movement-mode flow`, cała macierz z n = 100 i miarami `reversals`, `backSteps`, `idleTicks`.
    - Cel względem v1 na rodzinach B i C dla n = 100: suma `orderDoneTick` nie większa, `reversals` i `backSteps`
      co najmniej o połowę mniejsze, zero timeoutów i zero zatrzymań z pkt 12.
    - Dodatkowe scenariusze:
      - samotny członek idzie 10 kafli prosto w 100 ticków;
      - zapis w marszu, dom postawiony w korytarzu, wczytanie: hash równy przebiegowi bez zapisu;
      - dwa oddziały `Flow` czołem w czoło w korytarzu szerokim na 1 kafel;
      - zwężenie na trasie;
      - blok 10×10 obracany o 90° i 180°.
    - Ocena końcowa: gra obok Remake'a r16397.
15. **Tryb `flow2`.** Wariant do porównania z `flow` w grze; obcy, ominięcia i zakończenie bez zmian. Między członkami
    tej samej grupy krok idzie według TSWAP ([propozycja](../archive/recon/movement-recon/group-movement-proposal.md) §3.2),
    bez pchnięć PIBT:
    - wolny lepszy kafel → krok; kafel, który swój opuszcza w tej fazie, jest zajęty do następnego ticku, więc rząd
      nie przesuwa się naraz;
    - na najlepszym kaflu swój stojący na swoim celu → zamiana celów jak w pkt 9 (bez dowódcy); idący czeka, tamten
      idzie dalej do nowego celu;
    - swój nie na celu → czekanie albo inny lepszy wolny kafel; gdy łańcuch „chce kafla następnego” (≤ 32 ogniwa, bez
      dowódcy, tylko czekający) wraca do członka, cele obracają się po cyklu i cały cykl czeka fazę;
    - dowódca zablokowany przez swojego, który stoi na celu albo sam nie ruszy, wymienia się z nim kaflami (swój
      zachowuje cel); swój zablokowany przez dowódcę stojącego na celu wymienia się z nim, gdy kafel za dowódcą jest
      wolny, więc para nie wraca.

## Rozważone alternatywy

- Dopracowanie `standard` albo v1: każda zmiana reguł lokalnych zmieniała wyniki kilkukrotnie w obie strony (sesja 33).
- Kotwica szyku na trasie dowódcy (formation following): marsz w szyku nie jest wymagany (wymaganie 9).
- Pełny Cooperative A* lub WHCA* z tablicą rezerwacji w czasie: koszt rośnie z dystansem lub z oknem, a przy
  krokach 10/14 ticków rezerwacja `next` już spełnia tę rolę.
- Cele zapisane tylko w `MemberOrderTask`: łamie niezmiennik „indeks = slot” (review, R4).
- Odległość oktylna w strefie dojścia: ma minima lokalne za przeszkodą (review, R3).
- Odroczona przebudowa pola: rozjazd przebiegu ciągłego i wczytanego (review, R6).

## Konsekwencje

- Ruch oddziału w `Flow` nie odwzorowuje Remake'a ([deviations.md #26](../design/deviations.md)). Wierne zostają
  kafle, prędkości, czasy kroków, kształt szyku na miejscu i UI.
- Widoczne: po zamianie celów stojący na slocie członek przesuwa się w głąb szyku, a przybyły zajmuje jego miejsce.
  Ruch idzie zawsze naprzód.
- Koszt CPU: przydział O(n³) oraz jedna trasa, pole i mapy slotów raz na rozkaz. Faza kosztuje O(n) na tick
  i nie zależy od dystansu.
- Kod: nowa ścieżka w `group_order` i nowy moduł pola w `sim`. `unit_walk` i `unit_interaction` dostają tylko gałęzie
  `kFlow`.
- Wycinki implementacji: [roadmapa](../roadmap.md). Gdy `Flow` się sprawdzi, osobna decyzja usunie `Standard`
  i `Alternative`.
