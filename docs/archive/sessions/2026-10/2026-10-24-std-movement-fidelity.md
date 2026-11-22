# 2026-10-24: sesja 33, ruch standardowy wierny Remake'owi

## Zakres

- W zakresie: poprawka kary A* za jednostkę (`unitPenalty`): wojownik z rozkazem w kolejce nie płaci +15 jak stojący.
  Do tego testy, code review i poligon `standard` przed i po.
- Poza zakresem: testy 1–3 użytkownika w grze (po merge); przegląd reszty mechanizmów ruchu, uzależniony od wyniku
  tych testów; walka.

## Zrobione

- Reguła Remake'a PathfindingShouldAvoid ([pathfinding.md](../../../research/kam-remake/pathfinding.md) wiersz 36). Członek
  grupy (dowódca też) z `MemberOrderTask::pending != None` liczy się w A* jako idący. Wyjątek: rząd jeszcze czeka na
  odejście (`departTick > tick`, tryb alternative, ADR-0012 pkt 9). Taki członek stoi, więc nadal płaci +15. Pliki:
  `src/sim/src/pathfinder.cpp` (`unitPenalty`), `PathView::tick` (`src/sim/include/kr/sim/pathfinder.hpp`,
  wypełniany w `src/sim/src/unit_walk.cpp`). Commity `317e3a2`, `f311b21`, `eba1cff`.
- Testy w `tests/sim/group_order_test.cpp`:
  - dowódca grupy 10×10 z rozkazem za oddział idzie prosto przez członków (10 kroków, przed poprawką 19); jednostka
    bez rozkazu nadal płaci karę;
  - w trybie alternative czekające rzędy kosztują +15 (`d743471`).
- Poligon `standard`, 1187 przebiegów, baza `17c8eec` → po poprawce. Tryb standard nie zależy od `departTick`.

  | miara | przed | po |
  |---|---|---|
  | suma `orderDoneTick` | 318 864 | 294 259 (−8%) |
  | suma `leaderArriveTick` | 240 589 | 230 263 |
  | przepchnięcia / odepchnięcia / uniki | 8486 / 6042 / 14 383 | 7387 / 5148 / 10 589 |
  | przebiegi szybsze / wolniejsze | — | 484 / 95 |
  | timeouty | 0 | 0 |

  Odpowiednik testu 1 użytkownika (`C-n60r8-back8-turn180`): dowódca dochodzi w 137 tickach zamiast 190, rozkaz
  kończy się w 217 zamiast 357. Największe pogorszenia: obrót 180° w miejscu (`B-n60r8-turn180-*` 406 → 595),
  `C-n60r8-fwd8-turn180` 469 → 679, `A-n60r8-d40-W-face` 868 → 1141.
- Ostrzeżenia GCC `-Wrange-loop-construct` w testach (`terrain_generator_test.cpp`, `interaction_test.cpp`,
  `terrain_gpu_test.cpp`) poprawione (`7231968`). Na Linuxie z `-Werror` buduje się teraz wszystko poza
  `kr_core_tests`.

- Test użytkownika w grze po poprawce (10×10, obok Remake'a r16397):
  - obrót o 90°: standard wpada w długi ciąg przepychania i kończy w niedokończonym szyku. Remake też to potrafi,
    ale standard wypada wyraźnie gorzej; alternative radzi sobie dobrze;
  - obrót o 180°: najzgrabniej Remake, standard się miota. W alternative dowódca tamuje całą linię, bo nie zamienia
    się miejscami.
- Poligon z oddziałem 100 = 10×10 (harness z dopisanym rozmiarem 100 w kopii w scratchpadzie, repo bez zmian; `orderDoneTick`):

  | scenariusz | standard przed | standard po | alternative po |
  |---|---|---|---|
  | `B-n100r10-turn90-formation` | 315 | 315 | 186 |
  | `B-n100r10-turn180-formation` | 672 | 868 | 351 |
  | `C-n100r10-back3-turn90` | 350 | 1183 | 195 |
  | `C-n100r10-back3-turn180` | 1078 | 266 | 330 |
  | `C-n100r10-back8-turn180` | 427 | 1148 | 120 |

  Standard jest chaotyczny: wierna poprawka zmienia wyniki kilkukrotnie w obie strony, odepchnięcia idą w setki
  (alternative: 0 przepchnięć).
- Ochrona dowódcy (ADR-0012 pkt 8, W1b) na 10×10: wyłączona daje −2% łącznego czasu B+C, dowódca nadal kończy na
  slocie. Obroty w miejscu dają liczby identyczne z ochroną i bez niej, więc tamowanie przy obrocie 180° w miejscu ma
  inne źródło (kandydaci: pkt 9 wymarsz szeregami, pkt 11 dowódca na celu; niesprawdzone).

## Decyzje

- Pełny `check` z kontraktu zastąpiony przez Linux Debug z `-Werror` i `ctest -E kr_core_tests` (667/667), bo kontener
  nie ma MinGW. `kr_core_tests` nie kompiluje się pod GCC/Linux.
- Push tylko na `claude/eager-euler-h76b8j` (reguły sesji w chmurze). Gałąź `feat/sim-pending-order-penalty`
  przeszła review i jest na niej w całości. Na `main` trafi przez fast-forward albo PR, robi to użytkownik.
- Zakres reguły: wszyscy członkowie z dowódcą, jak override wojownika w Remake'u (`KM_UnitWarrior.pas:641-645`
  według researchu).
- `departTick` trzyma karę: członek czekający na odejście rzędu stoi. Remake nie ma odpowiednika tej mechaniki, więc
  traktowanie stojącego jako stojącego jest wierniejsze (review, ustalenie minor 1).
- Test-writer dopisał tylko przypadek z review. Test głównej reguły napisał implementer, osobny wycinek by go powtórzył.
- Środowisko: proxy zwraca 403 na archiwa GitHuba pobierane przez FetchContent, `git clone` przechodzi. Zależności są
  sklonowane w scratchpadzie i podane przez `FETCHCONTENT_SOURCE_DIR_*`, nagłówki X11 dla GLFW doinstalowane z apt.

## Decyzje użytkownika

- Kierunek ruchu oddziałów: nie dopracowujemy trybu standard ani odwzorowania Remake'a. Powstaje **tryb
  alternatywny v2**, nowy model ruchu. Jeśli się sprawdzi, standard i alternative v1 znikają, a v2 zostaje nowym
  standardem. Do tego czasu standard i v1 są zamrożone jako punkty odniesienia na poligonie.
- Wymagania do v2 (od użytkownika):
  1. Jedna logika ruchu oddziału dla każdego rozkazu: marsz, obrót, zmiana pozycji czy szyku to ta sama logika,
     bez trybów.
  2. Jednostki się nie miotają.
  3. Oddział działa jak jeden organizm: przydział miejsc i przepuszczanie są zamierzone, nie wynikają z chaosu
     reguł lokalnych.
  4. Żołnierz zachowuje „własny rozum” na niespodzianki: obcy, przeszkoda.
  5. Koszt nie może rosnąć z dystansem ani wybuchać z wielkością oddziału.
  Użytkownik ma jeszcze kolejne reguły (czego nie chce); zebrać je na starcie sesji 34.
- Szkic zaakceptowanego kierunku (rozmowa, do notatki projektowej):
  - każdy rozkaz to przejście z obecnych pozycji do szyku docelowego (miejsce, kierunek, kształt);
  - przydział slotów raz przy rozkazie;
  - kotwica szyku jedzie po trasie dowódcy; przy obrocie w miejscu trasa ma długość 0;
  - rezerwacje kafli w przesuwnym oknie czasu (WHCA*) zamiast przepychania wewnątrz grupy;
  - reguła lokalna tylko wobec obcych i niespodzianek.

## Otwarte

- Testy 1–3 w grze obok Remake'a r16397 nie są powtórzone. To wyznacznik, czy standard nadal miota się bardziej.
- Odstępstwo „ruch oddziałów niewierny Remake'owi” (wierne zostają kafle, prędkości, kształt szyku, UI) nie jest
  jeszcze wpisane do [deviations.md](../../../design/deviations.md): wpis razem z notatką projektową v2.
- Pełny `check` na Windows/MinGW nieuruchomiony.

## Następne sesje

1. **Tryb alternatywny v2, projekt** (sesja 34): zebrać pozostałe reguły użytkownika. Równolegle research technik
   (brief niżej) oraz rozmiar 100 i miara miotania w poligonie. Potem notatka projektowa, design review i ADR-0013.
   Na koniec wpis odstępstwa do `deviations.md` i lista wycinków implementacji w roadmapie. Start: ten raport
   (Decyzje użytkownika), [ADR-0012](../../../decisions/0012-alternative-movement-mode.md) (co v1 już ma, np. zapis, pasy,
   tryb w `World`), [proving-ground.md](../../recon/movement-recon/reports/proving-ground.md).
2. **Tryb alternatywny v2, implementacja** (sesja 35): według ADR-0013.
3. **Walka, część 2**: po v2 albo równolegle, jeśli wycinki walki nie dotykają ruchu. Według [roadmapy](../../../roadmap.md).

## Następne briefy

### Research technik ruchu oddziału

```
Agent: stack:researcher, model sonnet
Goal: zebrać techniki do modelu ruchu oddziału v2 (jedna logika dla marszu, obrotu i przegrupowania, bez
  przepychania wewnątrz grupy, deterministyczna, siatka kafli 8-kierunkowa, oddziały do ~100+, mapy 1024×1024).
Read: docs/archive/sessions/2026-10/2026-10-24-std-movement-fidelity.md (Decyzje użytkownika); źródła w sieci.
Constraints: raport ≤ ~10 KB w docs/research/tech-stack/group-movement-algorithms.md, tabele. Tematy: przydział
  slotów (Hungarian, aukcja, zachłanny; koszt dla n=100), planowanie wieloagentowe na siatce (Cooperative A*, WHCA*,
  priorytety, rezerwacje kafli i krawędzi, zamiany miejsc, deadlocki), ruch szyku po trasie (kotwica, formation
  following), zachowanie wobec obcych jednostek. Dla każdej techniki: koszt CPU (ticki, n, dystans), determinizm na
  liczbach całkowitych, ryzyka, źródła. Bez kodu i bez rekomendowania struktur klas.
Done when: tabela technik z kosztem i ryzykiem oraz krótka rekomendacja kombinacji spełniającej wymagania 1–5.
```

### Poligon: rozmiar 100 i miara miotania

```
Agent: stack:implementer, model sonnet
Goal: poligon ma mierzyć to, co użytkownik widzi w grze: oddział 10×10 i miotanie się jednostek.
Read: docs/archive/recon/movement-recon/harness/harness.cpp:686-760 (rozmiary, rodzina B) i miejsce liczenia kolumn CSV
  (grep `pushbackCount`); docs/archive/recon/movement-recon/reports/proving-ground.md:1-40.
Constraints: tylko harness i jego raport; rozmiar 100 (rzędy 10) w `sizes`. Nowe kolumny: `reversals` (krok
  w kierunku przeciwnym do poprzedniego kroku tej jednostki), `backSteps` (krok zwiększający odległość od slotu),
  `idleTicks` w trakcie rozkazu. Kolumny dopisane na końcu CSV, `analyze.py` je podsumowuje. Opis w
  proving-ground.md.
Done when: harness się buduje, przebieg standard i alternative z liczbami nowych kolumn dla B/C n100 w odpowiedzi.
```

## Stan

- gałąź: `claude/eager-euler-h76b8j` = `feat/sim-pending-order-penalty` (wypchnięta), fast-forward nad `main`
  `46e9adf`; niezacommitowanych zmian brak.
- checks: Linux Debug z `-Werror` (poza `kr_core_tests`), `ctest -E kr_core_tests` 667/667, testy na danych gry
  pominięte; pełny `check` na Windows nieuruchomiony.
