# Poligon ruchu oddziałów: baseline

Bezgłowy harness na publicznych nagłówkach `kr/sim/*.hpp` i `kr/data/*.hpp`; repo bez zmian.
Kod: `../harness/harness.cpp` (scenariusze, przebieg, CSV, klatki), `../harness/analyze.py` (podsumowanie),
`../harness/build.sh`.

## Budowanie i uruchomienie

```sh
# W = katalog checkoutu lub worktree (źródła + build), S = dowolny katalog roboczy; nic nie jest związane z sesją
W=/home/user/KamReimagined          # np. worktree: git worktree add --detach $S/wt-x <commit>
H=$W/docs/design/movement-recon/harness
cmake --build $W/build/linux-rel --target kr_sim kr_data kr_core -j 4   # po zmianie src/; worktree: patrz niżej
KR_ROOT=$W KR_BUILD=$W/build/linux-rel KR_OUT=$S/harness-bin $H/build.sh
mkdir -p $S/results && $S/harness-bin --repo $W --out $S/results   # cała macierz (1302 przebiegi, ~3 s) + klatki
python3 -I $H/analyze.py $S/results/baseline.csv > $S/results/summary.txt
```

Nowy worktree bez pobierania zależności (źródła `deps` z głównego checkoutu lub scratchpadu):

```sh
git worktree add --detach $S/wt-x <commit>
cmake -S $S/wt-x -B $S/wt-x/build/rel -G Ninja -DCMAKE_BUILD_TYPE=Release -DKR_BUILD_TESTS=OFF \
  -DKR_WARNINGS_AS_ERRORS=OFF -DGLFW_BUILD_X11=OFF -DGLFW_BUILD_WAYLAND=OFF \
  -DFETCHCONTENT_SOURCE_DIR_{ZLIB,YYJSON,GLFW,CATCH2,STB}=<katalog źródeł zależności>/<nazwa>-src   # każda zmienna osobno
cmake --build $S/wt-x/build/rel --target kr_sim kr_data kr_core -j 4
KR_ROOT=$S/wt-x KR_BUILD=$S/wt-x/build/rel KR_OUT=$S/harness-bin $H/build.sh   # harness.cpp z dowolnego checkoutu
```

Opcje: `--movement <movement.json>` (wariant reguł), `--rules-name <nazwa>` (kolumna `rules`), `--speed <S>`
(Speed z unit.dat dla wszystkich typów, domyślnie 24), `--filter <podciąg id>`, `--frames <id>` (powtarzalne),
`--no-auto-frames`, `--repo <dir>` (źródło danych `assets_src/units`), `--movement-mode standard|alternative`
(tryb ruchu świata, domyślnie `standard`; dla `alternative` kolumna `rules` dostaje sufiks `+alternative`, `standard` daje
CSV jak przed przełącznikiem (poza kolumnami drżenia); drzewo bez `kr/sim/movement_mode.hpp` przyjmuje tylko `standard`), `--alt-scenarios` (pomiar trybu alternative, ADR-0012
pkt 13: dodatkowe rodziny F = dowódca A na slocie obcego B, R = obrót n=60 z rzędami 6/8/10, D-past = cel 1/2/3/5 kafli za
jeziorem lub górą dla n 16/36/60; do CSV dochodzą kolumny `splitMembers`, `splitSided`, `pushbackFrac`, `groupDone` (przed kolumnami drżenia, patrz niżej); bez opcji macierz i CSV
bez tych czterech kolumn; 1383 przebiegi; tabele: `alt_tables.py`, wyniki: `alt-mode.md`).
Build Release: `build/linux-rel` (preset `release`, bez pobierania zależności).

## Dane

- `movement.json`, `units.json`, `terrain_kinds.json` z repo (wartości dostarczane).
- **unit.dat nie ma w repo** (jest w instalacji gry): harness podaje wszystkim typom `Speed 24` → 10 ticków krok
  prosty, 14 ukośny (jak w testach); rycerz (`knight`, typ 22) dostaje `Speed 40` (6/8 ticków) tylko w H12. Oddział
  to `militia` (typ 14). Seed 1, jeden gracz, `OrderSource::Player`, rozkazy przez `World::orderGroupWalk`,
  `orderGroupFormation`, `orderGroupHalt` (bez bramki UI `canGroupWalkTo`).
- Mapa 128×128, płaska trawa. Domyślna liczba w rzędzie = `ceil(sqrt(n))` (Remake dla nowo wyszkolonych).
  Oddział startuje w szyku `groupOffset` wokół `origin`, twarzą na N (oś y rośnie na S).

## Model przeszkód (`ObstacleKind`)

| Rodzaj | Jak | Co blokuje |
|---|---|---|
| Rock | nadpisanie bazy kafla (`setTileBase`, nie warstwowy, bez flag) — jak skała/kamień z importu mapy | dokładnie prostokąt; pozwala na przesmyk 1 kafla |
| Water | rodzaj wierzchołka `Water` | prostokąt + pierścień 1 kafla (woda jest niższą warstwą) |
| Mountain | wierzchołki `Stone` + kopuła wysokości | dokładnie prostokąt (kafle brzegowe z 2 rogami Stone mają bazę trawy) |
| Cliff | tylko wysokości: płaskowyż 255 | kafle krawędzi (za strome, `heightAllowsWalking`); szczyt przechodni, ale w innym obszarze WalkConnect |

„Góra” w symulacji to nieprzechodni rodzaj terenu (Stone/GoldMount/IronMount…) albo stromizna: kafel jest
nieprzechodni, gdy różnica wysokości rogów ≥ 25 (≥ 50 dla dwóch szerokich krawędzi) w jednostkach Remake'a.
Obiekty mapy (drzewa, kamienie) wymagają `mapelem.dat` z gry, więc nie są użyte. Ściana „pełnej szerokości” idzie
przez całą mapę, więc przesmyk jest jedyną drogą.

## Macierz

| Rodzina | Zakres |
|---|---|
| A | marsz po otwartym: n ∈ {1,4,9,10,16,20,25,36,60,100}, 8 kierunków × {5,15,40} × {bez kierunku (zostaje N), twarzą w kierunku marszu}; warianty rzędów 3,4,5,6,8,10 dla n ∈ {16,25,36,60} tylko dla 15 kafli bez kierunku |
| B | n ∈ {1,4,9,10,16,20,25,36,60,100}; obrót w miejscu 45..180: `orderGroupFormation(turnSteps)` i marsz na własny `orderTile` z nowym kierunkiem |
| C | n jak w B; przestawienie z obrotem: przód/tył/bok (E) × {3,8,20} × obrót 0..180 |
| D | start (64,100) → (64,64), n ∈ {1,9,16,25,36,60,100}: skała 1×1 i 3×3, ściana z przesmykiem 1/2/3/5, ściana 31 bez przesmyku, góra 15×15, korytarz 1 i 2 × 15, cel z połową slotów na skale, cel za jeziorem, cel za górą, cel z połową slotów na klifie; warianty rzędów dla korytarzy i przesmyku 1 |
| E | Symulacja **nie rozróżnia** „podążaj za dowódcą” i „idź na miejsce”: każdy członek idzie własną trasą do własnego slotu (`orderMember`). E to tylko przykład łańcucha punktów pośrednich (korytarz 1 przez punkt przed wejściem) |
| H | hipotezy z `notes/logic.md` §7 (kolumna `hyp`): H1–H12; H13, H14 pominięte. H1/H3/H4 to wiersze B-n20r5 |

Rozmiar 100 to oddział 10×10 (`defaultRow(100)` = 10, jak oddział widziany w grze); w A rodziny wariantów rzędów nie obejmują 100
(10 to już rząd domyślny), w D korytarze i przesmyk 1 dla n=100 mają tylko rząd 10. Dodanie 100 dało 115 nowych przebiegów
(1187 → 1302; przy `--alt-scenarios` 1383); wiersze dotychczasowych scenariuszy są bez zmian co do bajtu w starych kolumnach.

Przycięcie: brak testu 100+ jednostek na dużej mapie (H13; 100 jednostek jest tylko na mapie 128×128), brak zwierząt/pracowników na slotach (H14), warianty
rzędów tylko dla części rozmiarów i odległości.

## Kolumny `baseline.csv`

Ticki liczone od wydania pierwszego rozkazu (tick 0); 0 = nie wystąpiło.

| Kolumna | Znaczenie |
|---|---|
| id, family, hyp, params | identyfikator `<rodzina>-n<liczba>r<w rzędzie>-...`, rodzina, hipoteza, opis |
| size, unitsPerRow, dist, bearing, turnDeg, explicitDir | parametry (bearing względem twarzy N; turnDeg = różnica końcowego kierunku) |
| accepted | któryś rozkaz przyjęty |
| leaderArriveTick | pierwszy tick, gdy dowódca stoi (nie w kroku) na `orderTile` ostatniego rozkazu (max po oddziałach) |
| formedTick | tick, od którego do końca wszyscy stoją (Stay) na swoich slotach z końcowym kierunkiem |
| orderDoneTick | tick, gdy `group.order` wraca do None (sprawdzane co 7 ticków), max po oddziałach |
| endTick, timeout | koniec przebiegu (done + do 60 ticków na obrót, albo limit 3000); timeout = rozkaz niezakończony |
| neverReached | członkowie, którzy po ostatnim rozkazie ani razu nie stanęli na swoim slocie |
| notInSlotEnd, exactOffSlotEnd, idleNotInSlotEnd | poza slotem na końcu: wszyscy / z osiągalnym slotem (`exact`) / stojący |
| inexactSlots | sloty poza mapą, nieprzechodnie lub w innym obszarze → `closestTile` (`MemberOrderTask.exact == false`) |
| sharedTargets | członkowie bez slotu na końcu, których pierwszy cel marszu jest celem także innego członka (H7, „stos”) |
| meanOverhead, maxOverhead, sumOverhead | przebyta droga (1 / 1,41 za krok) ÷ odległość oktylna start → kafel końcowy; średnia i max po członkach z odległością ≥ 1, oraz Σdrogi/Σodległości |
| meanWalked, maxExtraTiles, worstMember | średnia droga; max (droga − odległość); najgorszy członek „g<oddział>slot<i> droga/odległość” |
| spreadPeak, formRadius | max odległość Czebyszewa członka od dowódcy w trakcie; promień docelowego szyku |
| stalledTicks, waitingTicks | członko-ticki z WalkAction bez kroku (blokada/czekanie); ze statusem Waiting |
| pushes, exchanges, sideSteps | zbocza: status Pushed, `Unit::exchanging`, zmiana `WalkAction::lastSideStep` |
| pushbackCount | `group.pushbackCount` (korekty szyku, suma po oddziałach) |
| maxJam | max JamMeter na kaflu członka |
| facingOk, groupDirOk | wszyscy / oddział z oczekiwanym kierunkiem na końcu |
| leaderFinalOnSlot | **niezmiennik użytkownika**: dowódca każdego oddziału stoi na `orderTile` na końcu |
| leaderTicksToSlot | ticki od ostatniego rozkazu do pierwszego dojścia dowódcy |
| leaderDisplaced | ile razy dowódca zszedł ze slotu po dojściu (zepchnięty) |
| leaderKept | `members[0]` to wciąż ten sam żołnierz (rola dowódcy się nie zmienia) |
| endOrderTile, endLeaderTile | `orderTile` i kafel dowódcy oddziału 0 na końcu, `x;y` |
| fail | `leader;` (niezmiennik), `timeout;`, `offslot;` (członek z osiągalnym slotem poza nim), `facing;`; puste = OK |
| rules | nazwa zestawu reguł (`--rules-name`) |
| splitMembers, splitSided, pushbackFrac, groupDone | tylko z `--alt-scenarios`, zaraz po `rules` |
| reversals, backSteps, idleTicks | miary drżenia (niżej); **zawsze trzy ostatnie kolumny**, po `rules`, kolumnach `--alt-scenarios` i `strategy` |

### Miary drżenia (`reversals`, `backSteps`, `idleTicks`)

Liczone co tick tylko z publicznego stanu (`Unit::tile`, `Unit::isStepping()`, `Group::order`, slot z `groupOffset`);
suma po wszystkich członkach wszystkich oddziałów, przez cały przebieg (także rozkazy pośrednie). „Krok” = tick,
w którym `Unit::tile` różni się od kafla z poprzedniego ticka (kafel zmienia się przy ukończeniu kroku); wektor kroku to
różnica kafli. Slot to `orderTile` + `groupOffset(direction, i, unitsPerRow)` oddziału w tym ticku.

| Kolumna | Definicja |
|---|---|
| reversals | kroki, których wektor jest równy minus wektorowi poprzedniego kroku tej samej jednostki (np. E po W, SE po NW). Postój między krokami nie zeruje pamięci poprzedniego kroku; pierwszy krok jednostki nie jest nawrotem. To miotanie się w tę i z powrotem |
| backSteps | kroki, po których odległość Czebyszewa jednostki od jej bieżącego slotu jest większa niż przed krokiem (oddalanie się od celu). Slot liczony w tym samym ticku, więc zmiana rozkazu zmienia punkt odniesienia |
| idleTicks | członko-ticki, w których jednostka: nie stoi na slocie (`tile != slot`), nie jest w kroku (`!isStepping()`), nie zmieniła kafla w tym ticku, a `group.order != None` na końcu ticka. Liczone więc od pierwszego ticka rozkazu do ticka przed `orderDoneTick` (w ticku `orderDoneTick` rozkaz jest już None i nie wchodzi do sumy; dla rozkazów pośrednich liczy się cały czas ich trwania). Oddział stojący w dużym szyku czekający na swoją kolej daje tu tysiące, bo każdy tick każdego czekającego członka się liczy |

Nie wlicza się ticków po zakończeniu rozkazu, wahania w trakcie kroku ani jednostek stojących na slocie. `analyze.py`
drukuje sekcję „jitter sums” z sumami na tryb (kolumna `rules`) i rodzinę oraz osobno dla B i C przy n=100 oraz dopisuje
`rev= back= idle=` do wierszy rankingów. Wiersze standard przed i po zmianie różnią się tylko nowymi kolumnami i wierszami n=100.

`failures.txt`: liczby niepowodzeń, osobno niezmiennik dowódcy. `summary.txt`: rankingi (najdłuższe dojście
szyku po dowódcy, narzut drogi, blokady, pchnięcia, zepchnięcia dowódcy, hipotezy, B, D).

## Klatki `frames/<id>.txt`

Nagłówek: wiersz CSV przebiegu. Klatki w tickach 0, 10, 30, 60, 100, 160, 250, 400, 700, 1000, … i na końcu,
wycinek mapy wokół startu i celu. Legenda: `@` dowódca (`&` drugiego oddziału), `U`/`V` członek stojący na slocie,
`u`/`v` w ruchu, `w` w marszu bez kroku (zablokowany), `p` odpychany, `s` stoi poza slotem, `o` wolny slot, `X` slot
na kaflu nieprzechodnim, `#` nieprzechodni, `.` przechodni. Wybór: nazwane (przesmyk 1, góra, 180° w tył,
korytarz 1, sloty na skale, jezioro, H2, H7, H9, H11) + najgorszy narzut. Klatki to drugi przebieg; harness
porównuje jego wiersz z pierwszym i wypisuje `NONDETERMINISTIC` przy różnicy (w baseline brak).

## Rozszerzanie

- **Scenariusz:** dopisać `Scenario` w `buildMatrix()` (`orders` — lista `Order`: Walk/Formation/Halt/
  DisplaceLeader; kolejny rozkaz po zakończeniu poprzedniego i `minWait`, albo po `maxWait`), `obstacles`,
  `extraGroups` (kolejne oddziały), `mixedSpeed`, `exactAssignmentMax`.
- **Wariant reguł:** kopia `movement.json` + `--movement <plik> --rules-name <nazwa> --out <katalog>`;
  porównać CSV po `id`.
- **Strategia rozkazu** (punkty pośrednie, podział na kilka oddziałów, obrót wokół środka szyku): jako lista
  `Order`/`extraGroups` w scenariuszu albo nowy `Order::Kind` w `issue()` w `runScenario`. Niezmiennik: dowódca
  (`members[0]`, ta sama jednostka) sam dochodzi na środek przodu nowego szyku; `leaderFinalOnSlot`/`leaderKept`
  i `fail` to sprawdzają. Bez zamiany roli dowódcy.

## Flow (F1–F7, sesja 37)

Pomiar ADR-0013 pkt 14 (pomiar, nie bramka merge): tryb `Flow` względem v1 (`alternative`, ADR-0012) na gałęzi
`feat/sim-flow-stranger` (HEAD `1007e2a`: F1–F7, w tym obcy F6; harness z F8). Dwa przebiegi po 1307 wierszy
(macierz 1302 + 5 scenariuszy `X`), seed 1, ten sam `id` w obu CSV, 3,5 s i 1,8 s:

```powershell
build.ps1 -Out <S>\harness.exe
<S>\harness.exe --repo <W> --out <S>\flow --movement-mode flow --flow-scenarios          # + test zapisu na stderr
<S>\harness.exe --repo <W> --out <S>\alt  --movement-mode alternative --flow-scenarios   # te same kolumny (stalls)
```

### Kryteria pkt 14 (B+C, n = 100: 8 przebiegów B + 45 przebiegów C)

| Miara | Flow | alternative | Zmiana | Cel pkt 14 | Werdykt |
|---|---:|---:|---:|---|:--:|
| suma `orderDoneTick` | 14403 | 14349 | +0,4% (+54) | nie większa | **nie** (o włos) |
| `reversals` | 1297 | 2113 | −38,6% | co najmniej −50% | **nie** |
| `backSteps` | 3565 | 1415 | +152% | co najmniej −50% | **nie** (2,5× gorzej) |
| timeouty | 0 | 0 | | zero | tak |
| zatrzymania rozkazu (pkt 12, `stalls`) | 0 | 0 | | zero | tak |
| `idleTicks` (bez kryterium) | 63591 | 188443 | −66% | | |

Rozbicie (flow / alternative):

| Rodzina, n = 100 | `orderDoneTick` | `reversals` | `backSteps` | `idleTicks` |
|---|---:|---:|---:|---:|
| B (8) | 1506 / 1833 (−18%) | 86 / 242 (−64%) | 282 / 167 (+69%) | 5542 / 27994 |
| C (45) | 12897 / 12516 (+3,0%) | 1211 / 1871 (−35%) | 3283 / 1248 (+163%) | 58049 / 160449 |
| B+C, wszystkie n (530) | 84252 / 81663 (+3,2%) | 2232 / 3632 (−38,5%) | 5935 / 2453 (+142%) | 119240 / 337785 |

- `backSteps` we flow rosną z n (C: n = 25 194/108, n = 60 1375/463, n = 100 3283/1248); `reversals` flow są niższe
  we wszystkich n. Flow jest szybszy w B (każde n > 1) i w obrotach w miejscu (X-rot), wolniejszy w C dla n ≥ 4
  (przestawienie z marszem 8–20 kafli).
- B i C: 0 timeoutów, 0 zatrzymań, 0 naruszeń niezmiennika dowódcy, 0 `offslot`, 0 `facing` w obu trybach.
- Zatrzymania poza B/C: 24 w obu trybach, wszystkie to sloty nieosiągalne (D `slotsblocked`, `cliffslots`, `lakefar`,
  `mountainfar`, H `lakeslots`, `goalonrock`), więc nie dowód zablokowania ruchu; jedyny własny zator flow to X-headon.
- Poza kryteriami, ale regresja: w D i H flow kończy rozkaz z członkiem o osiągalnym slocie poza slotem w 14 przebiegach (D 11, H 3; alternative: 0)
  i ze złym kierunkiem w 2 (D `mountainfar` n100, H `twogroups-gap1`).

### Scenariusze dodatkowe (flow / alternative)

| Scenariusz | Flow | alternative | Wynik |
|---|---|---|:--:|
| X-lone10: 1 członek, 10 kafli prosto | dowódca na slocie w ticku 101, rozkaz skończony 102 | identycznie | tak (100 ticków kroków) |
| zapis w marszu, dom w korytarzu, wczytanie (16 członków, dom w ticku 100, zapis 150, koniec 700) | hash równy przebiegowi bez zapisu | (test tylko dla flow) | tak |
| X-headon: 2 oddziały po 4 czołem w korytarzu 1 kafla | **zator**: stop rozkazu w ticku 453, 8/8 nie doszło, dowódcy poza slotem, `stalls` 2, `idleTicks` 1528 | przejście, gotowe w 540, `idleTicks` 132 | **nie** |
| X-narrow: 36 przez przerwę 2 kafle | gotowe 834, rev 11, back 50 | 765, rev 36, back 20 | tak (wolniej o 9%) |
| X-rot90-n100 | gotowe 153, rev 8, back 24 | 186, rev 15, back 10 | tak (szybciej o 18%) |
| X-rot180-n100 | gotowe 288, rev 28, back 94 | 351, rev 46, back 33 | tak (szybciej o 18%) |

Nie ma osobnego progu liczbowego dla narrow i rot w ADR-ie; „tak” = rozkaz kończy się na slotach, z poprawnym
kierunkiem, bez timeoutu i zatrzymania.

### Najgorsze przypadki flow

| # | Id | Flow vs alternative | Opis |
|---|---|---|---|
| 1 | X-headon | stop w 453 vs gotowe w 540 | dwa oddziały `Flow` zablokowały się w korytarzu 1 kafla; `stalls` 2, żaden członek nie doszedł |
| 2 | H-n30r10-twogroups-gap1 | timeout (3000) vs 1296 | dwa oddziały (30+) przez jedną przerwę 1 kafla: 15 poza slotem, dowódca poza slotem, back 2108, rev 129, idle 25506; regresja poza pkt 14 |
| 3 | C-n100r10-fwd20-turn90 | gotowe 765 vs 495; back 390 vs 40; rev 123 vs 60 | przestawienie do przodu o 20 z obrotem E: członkowie cofają się z oddzielonych slotów |
| 4 | C-n100r10-side20-turn0 | gotowe 576 vs 213; rev 91 vs 0; back 167 vs 0 | przesunięcie w bok o 20 bez obrotu: alternative jedzie prosto, flow tasuje blok |
| 5 | D-n100r10-mountainfar | `facing` + 25 poza slotem vs 0 | cel 2 kafle za górą 21×15: kończy rozkaz z 25 osiągalnymi slotami nieobsadzonymi i złym kierunkiem |

Następne w kolejności `backSteps`: C-n100r10-side20-turn180 (388 vs 105), C-n100r10-fwd20-turn180 (245 vs 45).

### Ocena (pkt 14: gra obok Remake'a r16397)

Flow spełnia 2 z 5 liczbowych kryteriów (timeouty, zatrzymania na B/C). Nie spełnia sumy `orderDoneTick` (+0,4%, w B
−18%, w C +3%), `reversals` (−38,6% zamiast −50%) ani `backSteps` (+152% zamiast −50%), a dwa scenariusze dodatkowe
z obcymi (X-headon, H-twogroups-gap1) kończą się zatorem lub timeoutem, gdzie v1 przechodzi. Za to `idleTicks` −66%,
szybsze B i obroty w miejscu. Wniosek: Flow nie jest gotowy do gry obok Remake'a; priorytety poprawek to `backSteps`
w C przy n ≥ 25 (cofanie się członków przy przestawieniu z marszem) i zator czołowy w korytarzu 1 kafla.

## flow2 (TSWAP, sesja 37)

Pomiar ADR-0013 pkt 14 dla trybu `flow2` (pkt 15) względem `flow` i `alternative` (v1) na gałęzi `feat/sim-flow2-mode`
(HEAD `8756018`; zawiera poprawkę prowadzenia polem wspólną dla `flow` i `flow2`). Przebiegi po 1307 wierszy (macierz
1302 + 5 scenariuszy `X`), seed 1, te same kolumny CSV, 3,3 s (flow) i 3,7 s (flow2):

```powershell
build.ps1 -Out <S>\harness.exe
<S>\harness.exe --repo <W> --out <S>\flow2 --movement-mode flow2 --flow-scenarios   # zapis: hash równy
<S>\harness.exe --repo <W> --out <S>\flow  --movement-mode flow  --flow-scenarios   # zapis: hash równy
```

`alternative` i `flow` sprzed gałęzi (po F6, `1007e2a`) pochodzą z wcześniejszych CSV (te same kolumny; sumy zgodne
z sekcją „Flow”).

### Kryteria pkt 14 (B+C, n = 100: 8 przebiegów B + 45 przebiegów C)

| Miara | flow2 | flow | flow sprzed gałęzi | alternative |
|---|---:|---:|---:|---:|
| suma `orderDoneTick` | 12543 | 11946 | 14403 | 14349 |
| `reversals` | 62 | 810 | 1297 | 2113 |
| `backSteps` | 138 | 2025 | 3565 | 1415 |
| `idleTicks` (bez kryterium) | 85147 | 44684 | 63591 | 188443 |
| timeouty | 0 | 0 | 0 | 0 |
| zatrzymania rozkazu (`stalls`) | **2** | 0 | 0 | 0 |

| Kryterium pkt 14 (flow2 względem v1) | Wynik | Werdykt |
|---|---|:--:|
| suma `orderDoneTick` nie większa | 12543 vs 14349 (−12,6%) | tak |
| `reversals` co najmniej −50% | 62 vs 2113 (−97,1%) | tak |
| `backSteps` co najmniej −50% | 138 vs 1415 (−90,2%) | tak |
| zero timeoutów | 0 | tak |
| zero zatrzymań z pkt 12 | 2 (`C-n100r10-fwd3-turn180`, `C-n100r10-side8-turn180`) | **nie** |

- Poprawka wspólna sama zmieniła `flow`: suma `orderDoneTick` −17% (spełnia kryterium), `reversals` −62% względem v1
  (spełnia), `backSteps` +43% względem v1 (dalej nie spełnia).
- flow2 względem `flow` (ta sama gałąź): `backSteps` −93%, `reversals` −92%, `orderDoneTick` +5,0%, `idleTicks` ×1,9.
  `backSteps` flow2 rosną z n wolno (n = 25: 57, n = 60: 111, n = 100: 138; flow: 120, 990, 2025).
- Cała macierz B+C (530): flow2 82872 / rev 245 / back 514 / idle 154773 / 6 zatrzymań; flow 76554 / 1584 / 3585 /
  87362 / 0; alternative 81663 / 3632 / 2453 / 337785 / 0. 0 timeoutów w 1307 przebiegach flow2.
- Zatrzymania w całej macierzy: flow2 31 (flow 24, v1 24). Wspólne 24 to sloty nieosiągalne (D 21, H 3). Nowe 7 u flow2:
  A 1 (`A-n36r6-d5-E-face`) i C 6 (`back3` z obrotem 90/180° dla n = 20–36, oraz dwa przypadki n = 100); w każdym
  1–6 członków z osiągalnym slotem zostaje poza nim. Rozkaz kończy się w ~210–250 ticku, gdy v1 kończy w 36–60.
- Poza kryteriami: `facing` flow2 0 błędów (flow 1: `D-n100r10-mountainfar`); `D-n100r10-mountainfar` flow2 kończy z 33
  członkami poza slotem (flow 15), `H-n30r10-twogroups-gap1` bez timeoutu (1668, v1 1296; flow tyle samo).

### Scenariusze dodatkowe (flow2 / flow / alternative)

| Scenariusz | flow2 | flow | alternative | Wynik flow2 |
|---|---|---|---|:--:|
| X-lone10 | gotowe 102 | 102 | 102 | tak |
| zapis w marszu, dom w korytarzu | hash równy | hash równy | | tak |
| X-headon | gotowe 540, idle 36 | 540, idle 132 | 540, idle 132 | tak (zator z poprzedniego pomiaru usunięty) |
| X-narrow | 678, rev 0, back 0 | 732, rev 19, back 87 | 765, rev 36, back 20 | tak (najszybszy) |
| X-rot90-n100 | 132, rev 2, back 2 | 153, 8, 24 | 186, 15, 10 | tak |
| X-rot180-n100 | 171, rev 1, back 1 | 240, 17, 45 | 351, 46, 33 | tak |

### Najgorsze przypadki flow2

| # | Id | flow2 vs flow vs alternative | Opis |
|---|---|---|---|
| 1 | C-n100r10-side8-turn180 | stop 384 (6 poza slotem, dowódca poza slotem), idle 2076 vs gotowe 189 vs 303 | przesunięcie w bok o 8 z obrotem 180° |
| 2 | C-n100r10-fwd3-turn180 | stop 438 (1 poza slotem), idle 2033 vs 279 vs 432 | przesunięcie do przodu o 3 z obrotem 180° |
| 3 | C-n25r5-back3-turn90 | stop 243 (3 poza slotem) vs 45 vs 51 | cofnięcie o 3 z obrotem 90°; podobnie `C-n20r5-back3-turn180` (213 vs 108 vs 36) |
| 4 | A-n36r6-d5-E-face | stop 246 (3 poza slotem) vs 69 vs 141 | marsz 5 kafli na E z kierunkiem szyku |
| 5 | C-n100r10-side20-turn180 | gotowe 723, idle 15051 vs 3938 (flow), 12275 (v1; gotowe 636) | bez zatrzymania, ale najwięcej `idleTicks` w B/C |

### Ocena

flow2 spełnia 4 z 5 liczbowych kryteriów pkt 14 z dużym zapasem (`reversals` −97%, `backSteps` −90%, czas −12,6%) i usuwa
zator X-headon; `flow` spełnia dziś 4 (czas, `reversals`, timeouty, zatrzymania), `backSteps` nie. Wada flow2:
7 zatrzymań rozkazu (2 w B+C n = 100), wszystkie w przestawieniach z obrotem 90/180° lub w marszu z kierunkiem, gdzie
część członków zostaje na osiągalnych slotach poza celem (cykl czekania lub zamiana z dowódcą nie rozwiązuje ostatnich
członków). Priorytet poprawki flow2: te zatrzymania, a w drugiej kolejności `idleTicks` (×1,9 względem `flow`).