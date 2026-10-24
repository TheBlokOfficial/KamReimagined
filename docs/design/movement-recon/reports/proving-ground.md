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
