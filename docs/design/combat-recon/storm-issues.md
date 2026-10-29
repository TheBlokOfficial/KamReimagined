# Szturm: diagnoza z gry (C10 sim, C11a UI) wobec KaM Remake r16397

Skróty: `S` = `D:\Projekty\kam_remake_ref\src\units\actions\KM_UnitActionStormAttack.pas`, `G` = `src\units\KM_UnitGroup.pas`, `W` = `src\units\KM_UnitWarrior.pas`, `GU` = `src\gui\pages_game\KM_GUIGameUnit.pas`. Ścieżki naszego kodu względem repo. Zweryfikowane = przeczytane w obu kodach; wnioskowane = oznaczone.

## 1. Brak animacji szturmu (Observable, wysoka waga)

| | Remake | Nasz kod |
|---|---|---|
| Animacja biegu | `fType := uaSpec` (pętla `special`) dla kafli `0..stamina-2` (`S:143-147`); ostatni kafel `uaWalk` (`S:138-142`) | `animationOf(const StormAction&)` zwraca zawsze `data::UnitAction::Walk` (`src/sim/include/kr/sim/unit.hpp:425-427`) |
| Opóźnienie rzędu | stoi, `AnimStep := UNIT_STILL_FRAMES[dir]` (`S:127-132`) | bez kroku `animStep` stoi na klatce z `stand()` (OK) |
| Początek/koniec | start: pierwszy kafel już biegiem (`S:47`, `S:137`); koniec: `arActDone` -> jednostka stoi | `stand(unit)` przy końcu (`storm.cpp:35-38`) (OK) |

Przyczyna: jedyne miejsce wyboru pętli to `animationOf` -> `UnitSnapshot::write` (`src/sim/src/snapshot.cpp:51`) -> `poseOf` (`src/game/src/unit_sprites.cpp:73`) -> `record->anim(pose.action, ...)` (`unit_sprites.cpp:146`). Render już zna `data::UnitAction::Special` (`unit_dat.hpp:45`, użyte dla pocisków `unit_sprites.cpp:297`). Typy meele (militia, axe_fighter, sword_fighter, barbarian, warrior) mają pętlę `special` (`sprites-units.md:224`).

Miejsce poprawki: tylko `animationOf(const StormAction&)` w `unit.hpp:425` (sim, `constexpr`, bez zmiany renderera). Reguła: `delayLeft > 0` -> `Walk`; inaczej `tilesRun < stamina` -> `Special` (w trakcie kroku `tilesRun` jest już zwiększone, ostatni kafel to `tilesRun == stamina` -> `Walk`, zgodnie z `storm.cpp:31`); poza tym `Walk`. `animStep` rośnie już co tick kroku (`unit_walk.cpp:275-279`), więc samo przełączenie pętli wystarczy. Nie zmienia stanu sim poza hashem snapshotu animacji (nie jest w zapisie). Test: `animationOf` dla StormAction w trzech fazach.

## 2. Przycisk szturmu i powtórzony rozkaz

| Pytanie | Remake | Nasz kod |
|---|---|---|
| Reguła aktywacji | `Button_Army_Storm.Enabled := acceptOrders and (GroupType = gtMelee)`, `acceptOrders = CanTakePlayerOrders and ...` (`GU:523-532`); `CanTakePlayerOrders = (IsRanged or not InFight) and not fBlockPlayerOrders` (`G:715-718`) | `acceptsStorm = stormGroup && !inFight` (`group_order_gate.cpp:19-21`), `model.acceptsStorm = acceptsOrders && acceptsStorm` (`src/game/src/group_panel.cpp:71-72`), `armyButtonEnabled` (`src/ui/src/army_panel.cpp:77-78`) |
| Skrót X | tylko gdy `Button_Army_Storm.Enabled` (`GU:591-593`) | klawisz X w tabeli przycisku (`army_panel.hpp:76`); ścieżki skrótu w `game_input.cpp` nie znalazłem po `acceptsStorm`/`ArmyButton` (niezweryfikowane, gdzie sprawdzany `armyButtonEnabled`) |
| Czy biegnący szturm wyłącza przycisk | **Nie.** `InFight` jest prawdą tylko dla członka w walce; bieg szturmu (`StormAction`) nie jest walką. Przycisk pozostaje aktywny w trakcie biegu | tak samo: `groupInFight` nie obejmuje `StormAction` (wnioskowane z `acceptsStorm`), więc przycisk aktywny |
| Powtórzony rozkaz | Grupa: `ClearOffenders`, `SetGroupOrder(goStorm)`, cele wyczyszczone (`G:1885-1891`); członek w `TKMUnitActionStormAttack` ignoruje (`W:311-312`), komentarz `G:1884`: "nie pozwalaj na drugi szturm, gdy trwa" | `orderGroupStorm` robi to samo (`group_order.cpp:366-418`), członek w `StormAction` zeruje `pending` (`group_order.cpp:789-793`). Brak różnicy w symulacji |

Wniosek: spam przycisku jest zachowaniem Remake'a, nie błędem portu. Efekt powtórzenia: biegnący ignorują, ale członkowie, którzy już skończyli bieg (stoją), ruszają od nowa (kolejne 12-13 kafli) tak samo w obu. Wyłączenie przycisku na czas biegu byłoby odstępstwem widocznym dla gracza (D3, `deviations.md`): wymaga akceptacji. Propozycja, jeśli użytkownik chce: `acceptsStorm &&= !any member in StormAction` w `groupOrderContext` (`group_order.cpp:447-465`, nowe pole `stormRunning`), zarówno gate sim, jak UI. Uwaga: nie odtwarza oryginału (patrz wyżej).

## 3. Inne defekty łańcucha

Zgodne z Remakiem (zweryfikowane): wytrzymałość `12 + below(2)` (`group_order.cpp:802-803`, `combat.json:56`, `S:43-49`), opóźnienie `rząd*5` (`group_order.cpp:396`, `S:48`), szybkość 150% i ostatni kafel chodem (`storm.cpp:31-34`, `S:134-147`), koniec po `stamina` kaflach lub przy zajętym kaflu (`storm.cpp:35`, `S:174`), nieprzerywalność (`isBusy`, `unit.hpp:503`; `S:219`), rozkaz w trakcie biegu czeka w `pending` (`group_order.cpp:797`, `W:971`), grupa nigdy nie kończy `Storm` (`orderRepeat` `group_order.cpp:938`), zapis `StormAction` (3 pola, `unit.hpp:263-274`) i `stormDelay` (`unit.hpp:386`) kompletny.

| # | Defekt | Waga | Gdzie |
|---|---|---|---|
| 3.1 | Brak sprawdzenia wroga na kaflu 0: Remake wywołuje `CheckForEnemy` przy pierwszym wejściu na "kafel startowy" po opóźnieniu (`S:123-166`, `fTileSteps` -1 -> 0), nasz kod pomija je, gdy `tilesRun == 0` (`storm.cpp:22`). Wróg w zasięgu przy starcie: Remake walczy od razu, my biegniemy 1 kafel dalej. Intencja komentarza (`storm.cpp:20`) dotyczy blokady, nie pierwszego kafla | niska | `storm.cpp:22` |
| 3.2 | Szturm wygląda jak szybszy chód, dopóki `animationOf` zwraca `Walk` (pkt 1) | wysoka | pkt 1 |
| 3.3 | Opóźnienie `stormDelay` jako `uint8` obcięte do 255 (`group_order.cpp:415`); realnie rząd max ~51 | pomijalna | `group_order.cpp:415` |

Nie znaleziono różnic w prędkości (`stormPercent 150`, `movement.json:2`) ani w liczbie kafli.

## 4. Zatrzymywanie szturmującego na innej jednostce (pytanie gracza)

Co robi szturmujący przy zajętym kaflu: **nie przechodzi przez logikę walk/blocked/push/wait**. `updateStorm` ma własną ścieżkę (`unit_walk.cpp:260-261`): `canStepTo(unit, unit.direction)` (`storm.cpp:35`; `animal_steer.cpp:54-62`: kafel w mapie, `m_occupancy.isFree`, przechodni, a po przekątnej `canStepDiagonal` i `m_vertexOccupancy.canCross`). Zajęty kafel (kolega z przodu, z boku po przekątnej, obcy, jednostka stojąca po własnym biegu) = `StayAction` + `stand` w tym samym ticku: bieg kończy się natychmiast, bez czekania, obejścia, wymiany ani pchnięcia. Remake robi to samo: `CanStepTo` odrzuca kafel z `IsUnit <> nil` (`KM_Units.pas:2144-2151`) i `Exit(arActDone)` (`S:174`). Czyli **zachowanie jest zgodne**, a "sam się zatrzymuje" wynika z reguł oryginału. Zajęcie kafla: `startStep` zwalnia kafel źródłowy i rezerwuje docelowy od razu (`unit_walk.cpp:393-394`), jak `UnitWalk` w Remake (`KM_Terrain.pas:4266-4274`), więc jednostka z tyłu nigdy nie jest blokowana przez poprzedniczkę biegnącą w tym samym tempie.

Opóźnienie rzędu liczone wzdłuż kierunku szturmu: `i / unitsPerRow` (`group_order.cpp:396`) = indeks rzędu formacji (lider w środku frontu, `placement.cpp:92-95`, nie zmienia rzędu), zgodnie z `G:1895`. Rząd 0 to front względem `group.direction`, a biegnie się w `unit.direction` każdego członka (`storm.cpp:32,40`), jak w Remake. Dla formacji przekątnych `diagonal(m)` (`placement.cpp:44-48`) traci ~0,3%, rzędy leżą wzdłuż osi marszu, kolumny równolegle (wnioskowane z `placement.cpp:61,65,69`).

Prawdopodobne przyczyny, od najbardziej do najmniej prawdopodobnych:

1. **Rząd z tyłu dogania stojącego przodka** (`storm.cpp:31-35`, `group_order.cpp:803`): wytrzymałość 12 albo 13 losowana na członka, a ostatni kafel idzie chodem (wolniej niż bieg, 10 vs ~7 ticków prosto). Przód zatrzymuje się 1 kafel wcześniej lub zwalnia, tył (opóźniony o 5 ticków/rząd, czyli ułamek kafla) biegnie dalej i trafia na zajęty kafel, więc kończy bieg 1-2 kafle wcześniej niż oczekiwana wytrzymałość. Zgodne z Remake'iem. Zachodzi przy kilku rzędach niemal zawsze.
2. **Początek członków nie jest zsynchronizowany** (`group_order.cpp:905-908`, `789-807`; `combat_policy.cpp:73-77`): licznik opóźnienia startuje, gdy członek *przyjmie* rozkaz. Idący członek musi dokończyć krok (`AbandonWalkAction` czeka na węzeł, `abandon_walk.cpp:10-24`), więc przodownik bywa opóźniony o do kilku ticków i dalej stoi na kaflu przed kolegą z tyłu, który właśnie wystartował: tył trafia na zajęty kafel przy próbie pierwszego kroku (`tilesRun == 0`) i kończy bieg bez ruchu. Widoczne zwłaszcza zaraz po rozkazie marszu lub zmianie formacji. W Remake identyczna struktura (`W:966-977`), więc nie jest to błąd portu, ale może być częstsze u nas, bo grupa po marszu ma więcej członków w kroku.
3. **Różne kierunki członków** (`storm.cpp:32,40`): każdy biegnie w swoim `unit.direction`; po walce, obrocie lub z ustawienia misji kierunki mogą się różnić od `group.direction`, więc biegnący zderza się z sąsiadem z boku, który nie startuje w tym samym ticku. Zgodne z Remake.
4. **Obcy lub niebiorący udziału** (ten sam kod, `storm.cpp:35`): sojusznik, cywil, zwierzę, jednostka z innego oddziału na torze zatrzymują bieg, bez obejścia. Zgodne z Remake.

Nie znalazłem błędu specyficznego dla naszego portu w ścieżce blokowania. Jeśli gracz uważa, że opóźnienie rzędów "nie działa", to w ramach zgodności z oryginałem nic do poprawy; łagodzenie (np. czekanie do N ticków, gdy blokuje jednostka sama w `StormAction` albo stojąca w ruchu, albo synchronizacja startu rzędów od ostatniego przyjętego rozkazu) byłoby odstępstwem widocznym dla gracza (D3, `deviations.md`).

## Kolejność poprawek

1. Animacja `Special` (pkt 1): zgodność z oryginałem, jedno miejsce, niskie ryzyko.
2. Decyzja użytkownika o przycisku i blokowaniu (pkt 2, pkt 4): zachowanie oryginalne to brak wyłączenia i natychmiastowe zakończenie przy zajętym kaflu.
3. `CheckForEnemy` na kaflu 0 (pkt 3.1): drobne.
