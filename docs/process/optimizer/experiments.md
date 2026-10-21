# Eksperymenty procesu

Dziennik zmian procesu i ich zmierzonych efektów. Zasady prowadzenia: [process-optimizer.md](../../../.claude/agents/process-optimizer.md).
Bazą każdego wpisu jest wiersz sesji w [metrics.csv](metrics.csv).

## E1. Roadmapa po każdym merge zamiast progu 120k architekta
- **Commit:** `40e439d` (`docs/workflow.md` §4, „Kontekst architekta”).
- **Hipoteza:** zapis stanu po merge daje punkt wznowienia i skraca sesje architekta.
- **Metryka:** `mainPeakK`, `mainInputK / itemsDone`; ślad: commity `docs/roadmap.md` po każdym merge.
- **Baza:** sesja `b12843ee`: peak 262k, 15 494k wejścia, roadmapa zmieniona raz, po ostatnim merge.
- **Oczekiwany kierunek:** peak i wejście architekta w dół, ≥1 zmiana roadmapy na merge.
- **Status:** `reverted` (`537f16e`; miejsce zajmuje E6). Sesja `4dab608f`: 6 merge'ów rozłożonych 15:44–16:17, roadmapa raz na końcu (`db0758c`); peak 290k (+11% wobec bazy), 99 wywołań. Reguła nie zastosowana w 3 sesjach.
- **Wynik (sesje `6cb5011d`, `dc419968`):** reguła zastosowana tylko trywialnie. Sesja 7: 1 merge (`8c3dccc`),
  1 zmiana roadmapy (`4bead65`). Sesja 8: 6 merge'ów (`13066d3`…`f2bfa97`), 1 zmiana roadmapy na końcu (`bd92ef2`).
  Peak architekta 173k i 237k wobec 262k, ale kontekst na wywołanie bez zmian (3,1k; baza 3,0k), więc spadek wynika
  z mniejszej liczby wywołań (55, 76 wobec 87), nie z reguły. Decyzja po sesji, w której merge'e są rozłożone w czasie.

## E2. Brief `cpp-implementer` najwyżej ~1200 nowych linii
- **Commit:** `40e439d` (`docs/workflow.md` §4, „Budżet agenta”).
- **Hipoteza:** mniejsze briefy trzymają implementerów poniżej 150k peaku.
- **Metryka:** `agentsPeakOver150k`; peak implementerów.
- **Baza:** sesja `b12843ee`: 1 implementer powyżej 150k (174k przy ~1600 liniach).
- **Oczekiwany kierunek:** 0 implementerów powyżej 150k.
- **Status:** `reverted` (`51c1173`, próg zastąpiony przez E4).
- **Wynik:** sesja `6cb5011d`: 0 powyżej 150k (jeden implementer, ~810 linii, 139k). Sesja `dc419968`: 4 z 5
  implementerów powyżej 150k (158k, 169k, 182k, 218k) przy wycinkach 700–1250 linii, czyli w progu. Metryka gorsza
  o > 25% względem bazy (1 → 4), hipoteza obalona: próg 1200 jest za wysoki.

## E3. `cpp-implementer` od tury 50 z 60 niczego nowego nie zaczyna
- **Commit:** `40e439d` (`.claude/agents/cpp-implementer.md`, „Budget”).
- **Hipoteza:** agent oddaje raport `partial` zamiast ucięcia na limicie tur.
- **Metryka:** `agentsAtMaxTurns`.
- **Baza:** sesja `b12843ee`: 1 implementer na limicie (64/60, wznowiony).
- **Oczekiwany kierunek:** 0 agentów na limicie tur.
- **Status:** `reverted` (`7d684bb`). Sesja `4dab608f`: `a4ab311` zatrzymany na limicie 60 tur bez raportu (69 wywołań po wznowieniu).
- **Wynik:** sesja `6cb5011d`: 0 na limicie. Sesja `dc419968`: 2 implementerów na limicie 60 tur (`a5960c2`
  „Mission script roads and fields”, bez żadnego commita; `a2af9c6` „Render roads, wire mission”), obaj wznowieni.
  Metryka gorsza o > 25% (1 → 2). Przyczyna: agent nie widzi numeru swojej tury, więc warunek „from turn 50” jest
  niesprawdzalny (§8.2).

## E4. Brief `cpp-implementer` najwyżej ~600 nowych linii
- **Commit:** `1002a67` (`docs/workflow.md` §4, „Budżet agenta”).
- **Hipoteza:** peak i koszt implementera rosną z rozmiarem wycinka szybciej niż liniowo, więc wycinki ≤ ~600 linii
  trzymają implementera poniżej 150k i obniżają wejście na linię kodu.
- **Wynik pośredni (sesja `4dab608f`, 1 z 2):** 2 z 5 implementerów > 150k (191k, 159k); 25,3 mln / 5277 linii = 4,8k na linię (−32% wobec 7,05k w sesji 8). Najdroższy na linię był najmniejszy wycinek (`a4ab311`: 444 linie, 6 zadań w 4 modułach, 17k na linię).
- **Metryka:** `agentsPeakOver150k`; InputK implementerów / linie ich commitów.
- **Baza:** sesja `dc419968`: 4 z 5 implementerów powyżej 150k; wycinki ≥ ~950 linii kosztowały ~8,3k wejścia na linię
  (`a5960c2`, `a2af9c6`, `a87b5e5`), wycinki ≤ ~670 linii z sesji 6–8 ~3,4k na linię.
- **Oczekiwany kierunek:** 0–1 implementer powyżej 150k; wejście implementerów na linię w dół o ≥ 30%.
- **Status:** `kept` (próg zostaje; jednostkę doprecyzowuje E8).
- **Wynik (sesje `4dab608f`, `179deeb3`):** cel nie osiągnięty: 2 i 3 implementerów > 150k; 4,8k i 7,3k na linię
  (−32%, +4% wobec 7,05k). Reguła nie zadziałała tak, jak zakładała baza: baza liczyła linie commitów z testami, a briefy
  sesji 11 szacowały ~550 linii produkcyjnych, więc commity miały 951–1510 linii. W obrębie sesji 11 hipoteza się
  potwierdza: wycinki ≤ 1077 linii peak 56–138k (3,7k na linię), ≥ 1252 linii 187–244k (10,7k na linię).

## E5. Rozmiar wycinka implementera określa tylko §4, nie liczba modułów
- **Commit:** `034b843` (`docs/workflow.md` §5, wiersz `cpp-implementer`).
- **Hipoteza:** usunięcie „w jednym module” znosi sprzeczność z `cpp-implementer.md:3` („one or two engine modules”)
  i z praktyką (wycinki data+sim+game), bez wpływu na koszt: o koszcie decyduje liczba linii (E4).
- **Metryka:** brak sprzeczności w dokumentach; `agentsPeakOver150k` jak w E4 (wycinek `a1fcfed` w 3 modułach, 585 linii,
  peak 89k).
- **Baza:** sesja `dc419968`: 3 z 5 wycinków implementera w 3 modułach.
- **Oczekiwany kierunek:** bez zmian kosztu; brak sprzeczności.
- **Status:** `kept`.
- **Wynik (sesje `4dab608f`, `179deeb3`):** wycinki w 2–3 modułach (`a86217a`: data, sim, game) bez blokad z powodu
  liczby modułów; strażnicy bez związku z regułą. Zostaje `cpp-implementer.md:3` „one or two engine modules” (kolejka).

## E6. Wycinek z nowym ADR-em w dwóch sesjach: projekt, potem implementacja
- **Commit:** `3d31057` (`docs/workflow.md` §4, „Kontekst architekta”; zastępuje próg ~120k przywrócony przez cofnięcie E1).
- **Hipoteza:** sesja implementacji startująca od ADR-u i roadmapy ma kontekst architekta ~100k mniejszy niż ta sama
  praca na końcu sesji projektu, więc wejście architekta na pozycję spada o ~1/3.
- **Metryka:** `mainInputK / itemsDone` i `mainPeakK` (suma obu sesji wycinka); strażnicy: `wallMin` obu sesji,
  `reworkCommits`.
- **Baza:** sesja `4dab608f`: architekt 99 wywołań, peak 290k, 20 149k wejścia (38% sesji). Wywołania 54–99 (po commicie
  ADR-0007 `5b0816f`) kosztowały 11 963k przy kontekście 225–290k; w świeżej sesji (~66k na starcie) ~4,8 mln.
- **Oczekiwany kierunek:** `mainInputK / itemsDone` w dół o ≥ 25%; `wallMin` obu sesji razem najwyżej +15%.
- **Status:** `kept` (2026-10-21, 2 z 2 par).
- **Wynik (para 2: `0206765f` projekt + `a74a6657` implementacja):** peak architekta 199k i 172k (baza 290k, −31% i −41%);
  wejście 7,8 + 9,0 = 16,8 mln na 4940 linii = 3,4k na linię (baza 3,5k, −3%; para 1: −27%); 136k i 127k na wywołanie
  (baza 204k, −33% i −38%). Cel −25% osiągnięty w 1 z 2 par, peak i koszt wywołania spadają w obu. Wall 41 + 98 min
  na 4940 linii (28 min na 1k linii wobec 8,8 w bazie) przekracza strażnika, ale przerwa między sesjami to 3 min
  (09:06→09:09); resztę daje sekwencyjny łańcuch W1→W2→W3 z przeglądem po każdym wycinku, nie podział sesji.
  `reworkCommits` pary: 4 (zaplanowane długi z przeglądów sesji 11), 0.
- **Wynik pośredni (1 z 2: sesje `ac1d5c5a` projekt + `179deeb3` implementacja):** peak architekta 196k i 249k (baza 290k);
  wejście 7,7 + 17,7 = 25,4 mln na 2 pozycje = 12,7 mln na pozycję (+26%), ale 2,6k na linię wobec 3,5k (−27%) i 165k
  na wywołanie wobec 204k (−19%). Pozycja „jednostki” ma 1,7× linii obu pozycji bazy, więc miara na pozycję myli;
  bez cofnięcia. Wall 25 + 105 min: wzrost głównie z przyczyn zewnętrznych (limit API ~9 min, FetchContent 26 min).

## E7. `kam-researcher` z narzędziem Edit, raport zakładany pierwszym wywołaniem
- **Commit:** `d270e4b` (`.claude/agents/kam-researcher.md`: `tools`, punkt o zapisie częściowym).
- **Hipoteza:** badacz, który może edytować istniejący raport i wypełnia go sekcjami, nie zostawia pracy architektowi
  i nie traci wyników na limicie tur.
- **Metryka:** wywołania architekta poprawiające pliki badaczy (Edit/Remove-Item na `docs/research/`); badacze na limicie
  tur bez pliku raportu.
- **Baza:** sesja `4dab608f`: 2 wywołania architekta (usunięcie `house-placement.md.tmp` po obejściu badacza
  `a3773fd`, wywołanie 25; Edit `house-placement.md` za badacza `ae3aca0`, wywołanie 52) przy kontekście 153k i 223k.
  Sesja `dc419968`: `a27f458` na limicie 35 tur bez pliku; sesja `bbf4ab31`: `af20afe` 2 zapisy w 42 wywołaniach.
- **Oczekiwany kierunek:** 0 poprawek architekta w plikach badaczy; 0 badaczy na limicie bez pliku.
- **Status:** `kept` (2026-10-21, sesje `ac1d5c5a`, `0206765f`).
- **Wynik (sesja `0206765f`):** 5 badaczy, wszyscy z `SubagentHandback` i plikiem (Write/Edit 2–11 na badacza); dwóch
  przekroczyło 35 wywołań (`a6b9181`: 40, `a7fa7b4`: 43) po wznowieniu, ale oddało raport. Luki raportów zamknął badacz
  `a260d70` (Edit ×9), a lukę L9 w sesji 13 `docs-writer` (`6c9b8f3`), nie architekt. W `ac1d5c5a` `afe12cd` stanął
  na limicie (obecność pliku niesprawdzona), więc cel spełniony w 1 z 2 sesji; trend bez pogorszenia.
- **Wynik pośredni (1 z 2, sesja `ac1d5c5a`; w `179deeb3` brak badaczy):** 0 poprawek za badacza (Edit architekta
  w `sprites-units.md` dopisuje pomiar czytnika, `fbf899a`); `afe12cd` zatrzymany na limicie 35 tur bez raportu,
  `aeed449` 38 wywołań; obecność pliku w chwili limitu niesprawdzona.

## E8. Budżet ~600 linii briefu `cpp-implementer` liczy testy
- **Commit:** `2df97a9` (`docs/workflow.md` §4, „Budżet agenta”).
- **Hipoteza:** briefy szacowały ~550 linii produkcyjnych, a commity miały 1,4–2,9× tyle, bo testy dodają ~0,85× kodu.
  Szacunek z testami daje wycinki o rozmiarze, przy którym E4 mierzyła peak 64–138k.
- **Metryka:** `agentsPeakOver150k`; wejście implementerów na linię commitów (insertions + deletions).
- **Baza:** sesja `179deeb3`: 3 z 7 implementerów > 150k; wycinki ≥ 1252 dodanych linii (`a86217a`, `a1dd0ab`, `af04319`)
  peak 187–244k i 10,7k wejścia na linię, wycinki ≤ 1077 linii peak 56–138k i 3,7k na linię; łącznie 52,6 mln / 7197 linii
  = 7,3k na linię.
- **Oczekiwany kierunek:** 0–1 implementer > 150k; wejście na linię w dół o ≥ 30%; `reworkCommits` bez wzrostu.
- **Status:** `open`.
- **Wynik pośredni (1 z 2, sesja `a74a6657`):** 1 implementer > 150k (`a1e5efc`, W3, 163k); 18,8 mln / 3055 linii
  = 6,2k na linię (−15%); rework 0. Wycinki znów większe od briefu „~600 z testami”: W1 631, W2 924, W3 1014, W5 486
  linii. W obrębie sesji hipoteza się potwierdza: ≤ 631 linii 1,7–3,6k na linię, ≥ 924 linii 5,3k i 10,7k na linię.

## E9. Nowy krok lub poprawki po > ~100k idą do nowego agenta, nie przez `SendMessage`
- **Commit:** `07e2d89` (`docs/workflow.md` §4, „Kontynuacja pracy agenta”).
- **Hipoteza:** wznowiony agent wysyła przy każdym wywołaniu cały dotychczasowy kontekst (150–245k); nowy agent z briefem
  startuje od ~15k i czyta tylko potrzebne pliki, więc ta sama praca kosztuje ~2× mniej wejścia i nie przebija 150k.
- **Metryka:** wejście agentów w fazach po `SendMessage` z nowym krokiem lub poprawkami; `agentsPeakOver150k`;
  strażnik: `reworkCommits`.
- **Baza:** sesja `179deeb3`: 3 takie fazy. `af04319` (krok „merge main + rysowanie”, wywołania 52–114, kontekst
  154–244k, ~12,9 mln, ponowny limit tur), `a86217a` (poprawki z przeglądu, wywołania 50–93, 122–187k, ~6,6 mln),
  `a1dd0ab` (trzy decyzje po przeglądzie, wywołania 69–87, 215–241k, ~4,3 mln). Razem ~23,8 mln (32% sesji).
- **Oczekiwany kierunek:** 0 faz po `SendMessage` z nowym krokiem przy kontekście > 100k; wejście takich prac w dół o ≥ 40%.
- **Status:** `open`.
- **Wynik pośredni (1 z 2, sesja `a74a6657`):** poprawki z przeglądu W3 poszły do nowego agenta `a158d79` (50 wywołań,
  peak 128k, 4,05 mln; `b443df7`, 368 linii) wobec średnio 7,9 mln na fazę w bazie (−49%). `a1e5efc` przekroczył limit
  (63/60) i doszedł do 163k; czy po wznowieniu, nie sprawdzono. Rework 0.

## Kolejka (zgłoszone, niewdrożone)
- `cpp-implementer.md:3`: usunąć „in one or two engine modules” (X/P: przeglądy sesji 8, 9, 11, 13; W3 w `sim` i `game`).
  Przebieg 2026-10-21: edycja `.claude/agents/` zablokowana przez uprawnienia harnessu, zmiana do wykonania przez architekta.
- `metrics.csv`: uzupełnić puste komórki sesji `bbf4ab31` i `b12843ee` oraz wiersze starszych sesji z [reviews/](reviews/).
