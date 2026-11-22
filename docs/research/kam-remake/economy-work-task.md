# Zadanie pracy obywatela (cykl: wyjście, praca, powrót, odłożenie, odpoczynek)

Źródło: `units\tasks\KM_UnitTaskMining.pas` (`TKMTaskMining`); przerwania: `units\KM_Units.pas`, `houses\KM_Houses.pas`.
Cytaty `path:line` dotyczą repo Remake'a (`c24539f`, wzorzec r16397; `Changelog.txt:17-23` nie dotyka tego obszaru).
Liczby planu pracy (`KM_UnitWorkPlan`) to wycinek E3, tu tylko odsyłacze. Tick = 100 ms.

## 0. Reguły czasu (Internal, determinują liczby)

- Faza ustawia akcję, na końcu `Inc(fPhase)`; `Exit` w środku pomija `Inc` = skok do fazy docelowej
  (`KM_UnitTaskMining.pas:255-263, 363-365, 428`).
- `SetActionLockedStay(N)` trwa `max(N,1)` ticków, następna faza biegnie w tym samym ticku co koniec akcji
  (`KM_UnitActionStay.pas:97-122`; `KM_Units.pas:2652-2676`). Zadanie startuje z `Stay(0)` (`KM_Units.pas:2765-2768`).

## 1. Automat stanów (pytanie 1)

Parametry z planu (E3). Drwal ścinający: `WorkCyc=15`, `AfterWorkDelay=20`, marsz tam `uaWalkBooty`, z powrotem
`uaWalkTool2` (`KM_UnitWorkPlan.pas:268`); `AfterWorkIdle = WorkerRest*10` (`:250`, `WorkerRest` z `houses.dat`).

| Faza | Co robi (Observable) | Czas do następnej | Przejście | Cytat |
|---|---|---|---|---|
| 0 | Dom `hstEmpty`, wyjście z domu (drwal zabiera siekierę z animacji domu) | akcja wyjścia | Plan bez marszu (tartak, piekarz, kopalnie): skok do 9 | `:247-263` |
| 1 | Marsz do `WorkPlan.Loc` (trasa liczona teraz) | długość trasy | patrz sekcja 3 | `:265-266` |
| 2 | Kontrola: stoi w `Loc`, zasób jest, `CanWorkAt` | 1 | brak: `FindAnotherWorkPlan` | `:268-273` |
| 3 | Rybak: rzut wędki. Inni: pauza | 13 / 1 | | `:275-281` |
| 4 | Obrót w `WorkDir` (jeśli brak animacji, pierwszy kierunek z animacją), praca | `WorkCyc * max(klatki animacji,1)`, drwal `15*klatki` | | `:283-298` |
| 5 | Drwal: stoi czekając, aż drzewo zacznie padać; rybak: wciąga linę | drwal 10, rybak 15, inni 1 | | `:299-304` |
| 6 | Operacja na terenie (niżej), stanie na ostatniej klatce | `AfterWorkDelay` (drwal 20; sadzenie 0, czyli 1) | wynik w `fDistantResAcquired` | `:305-330` |
| 7 | Marsz do punktu pod wejściem, myśl `thHome`; animacja `ActionWalkFrom` gdy zasób zdobyty, inaczej `ActionWalkTo` | trasa | | `:331-335, 240-243` |
| 8 | Wejście do domu | akcja wejścia | | `:336` |
| 9 | Myśl znika, dom `hstWork`, z wejść zabierane `Resource1xCount1`, `Resource2xCount2` (przed animacją), dym; zasób zdobyty i plan ma akcje domu: akcja 0 | `T0 - 1` (min 1) | brak zasobu lub akcji: skok do 35 (1 tick) | `:338-367` |
| 10..34 | Kolejne akcje domu | `Ti - 2` (min 1; gałąź `-1` w `:376` praktycznie martwa) | po ostatniej skok do 35 (1 tick) | `:368-387` |
| 35 | Wynik zdobyty: `WareAddToOut(Product1/2)`, statystyki, zdarzenie skryptu; dom `hstIdle` | odpoczynek `AfterWorkIdle - 1` (min 1) | | `:388-425` |
| 36 | `trTaskDone` | 0 | zwolnione w tym ticku | `:426` |

`ResAcquired` (faza 35, `:399-411`): drwal, farmer, winiarz, kamieniarz, rybak = wynik fazy 6; górnicy = `DecOreDeposit`
dopiero tu; hodowca = czy było zwierzę; reszta (tartak) = zawsze tak.

Faza 6, operacja terenu (`:305-330`): drwal ścinka `FallTree` na wierzchołku `Loc+WorkDir` (sukces gdy drzewo
ścinalne; klatka stała 5); drwal sadzenie `SetObject` tylko gdy `CanWorkAt` (nie na planie domu własnym/sojusznika,
`KM_Units.pas:678-693`); farmer `CutCorn`/`SowCorn`, winiarz `CutGrapes`, kamieniarz `DecStoneDeposit`, rybak `CatchFish`.
`FallTree` zamienia obiekt na pniak i uruchamia padanie w terenie od razu, passability aktualizowana natychmiast
(`KM_Terrain.pas:3233-3251`).

## 2. Odłożenie wyniku i odpoczynek (pytanie 2)

| Ustalenie | Obs./Int. | Cytat |
|---|---|---|
| Towar trafia do wyjścia dopiero w fazie 35: po powrocie, wejściu i animacji domu. Drwal: plan ścinki nie ma akcji domu, pień pojawia się 1 tick po zniknięciu w drzwiach (faza 9 w ticku ukrycia, faza 35 w następnym; zob. `docs/archive/recon/handoff-timing-recon/field-work.md`) | Obs. | `:339-425`; `KM_UnitWorkPlan.pas:254-283` |
| Ilość = `ResProductionX` z danych domu | Obs. | `KM_UnitWorkPlan.pas:124-129` |
| Wejścia (tartak: 1 pień) znikają na początku animacji domu (faza 9), nie na końcu. Przerwany cykl nie zwraca ich | Obs. | `:344-351` |
| Tartak: `haWork1 x1`, `haWork2 x25`, `haWork5 x1`, `Ti = Round(klatki animacji domu * krotność)`; od fazy 9 do 35 mija `T0+T1+T2-4` ticków (dla `T0>=2, T1>=3, T2>=3`) | Obs. | `KM_UnitWorkPlan.pas:376-382, 116-121`; `:359, 377-379` |
| Odpoczynek po cyklu: `max(WorkerRest*10-1, 1)` ticków wewnątrz domu (dom `hstIdle`, bez dymu) i od razu następny cykl: po zwolnieniu zadania w tym samym ticku głód, potem `TaskGetWork` | Obs. | `:423-424`; `KM_Units.pas:625-664` |
| Gdy `TaskGetWork` nie da zadania (brak wejścia, wyjście >=5, brak zasobu na terenie): stoi `max(WorkerRest,1)*10` ticków i próbuje znów | Obs. | `KM_Units.pas:666-667, 723-752` |
| Warsztat (tartak) nie szuka pracy, gdy suma towarów wyjściowych >= 5 (`MAX_WARES_OUT_WORKSHOP`) | Obs. | `KM_Units.pas:662-664` |
| Rybak, kamieniarz, winiarz: bez zadania, gdy wyjście >= `MAX_WARES_IN_HOUSE` (5). Drwal w trybie „ścinaj i sadź" przy 5 pniach sadzi; w trybie samej ścinki zadanie odpada | Obs. | `KM_Units.pas:726-728`; `KM_UnitTaskMining.pas:90-109` |
| Brak drzew w zasięgu: dom dostaje komunikat o wyczerpaniu, raz do czasu znalezienia zasobu | Obs. | `KM_Units.pas:733-741` |

Kolejność widoczna, drwal (ścinka): wychodzi z siekierą, dom pusty -> marsz -> zamach (`15*klatki` ticków) -> 10 ticków
-> drzewo pada (pniak w logice od razu) -> 20 ticków stoi -> wraca z myślą „dom” (z ładunkiem, jeśli ścięte) ->
wchodzi -> pień w wyjściu domu -> odpoczynek `WorkerRest*10-1` -> kolejny cykl.
Tartak: pień znika z wejść -> animacja domu (3 akcje) -> deska w wyjściu, dom bezczynny -> odpoczynek.

## 3. Przerwania (pytanie 3)

| Sytuacja | Co robi jednostka | Cytat |
|---|---|---|
| Cel zniknął w drodze (kafel zajęty, zasób zniknął, `CanWorkAt` fałsz; sprawdzane tylko w marszu fazy 1) | Marsz kończy się na bieżącym wierzchołku; faza 2 widzi złą pozycję i woła `FindAnotherWorkPlan` | `:77-85`; `KM_UnitActionWalkTo.pas:654-661` |
| Drzewo „dostępne" | `CanCutTreeAtVertex` (trasa + `TileIsGoodToCutTree` na 4 kaflach wokół) i pełny wiek `TreeAge >= TREE_AGE_FULL` | `:162-174, 203-206`; `KM_Terrain.pas:1744-1758` |
| Cel zniknął na miejscu (faza 2) | `FindAnotherWorkPlan` | `:268-271` |
| `FindAnotherWorkPlan` | Szuka innego zasobu tego samego skryptu od wejścia domu, z wykluczeniem starego. Jest: kolejny marsz od razu, bez powrotu do domu. Brak: zadanie kończy się, jednostka stoi na zewnątrz i wraca (`TaskGoHome`) | `:141-159`; `KM_Units.pas:654-657` |
| Kukurydza ścięta przez innego, pole świeże (`FieldAge=0`) | Plan zmienia się w siew (bez produktu) zamiast szukać nowego pola | `:184-199` |
| Drzewo ścięte przez innego po fazie 2 (w trakcie zamachu) | Brak ponownej kontroli. `FallTree` w fazie 6 zwraca fałsz: dokończy pauzę, wróci bez ładunku, nic nie odłoży, odpocznie jak zwykle. Cykl stracony | `:305-330, 240-243, 399-411` |
| Dom zniszczony | Co tick: marsz porzucony, zadanie zwolnione, wskaźnik domu wyczyszczony; wejścia i wynik przepadają. Jednostka bezdomna: myśl pytajnik, `Stay(20)`, szuka wolnego domu swojego typu. Wyjątek: „idź jeść” i „umieranie” trwają | `KM_Units.pas:610-621, 640-651`; `:233-238` |
| Jednostka w środku zniszczonego domu | Pojawia się obok wejścia; brak miejsca = ginie | `KM_Units.pas:2184-2207` |
| Dom zamknięty dla pracownika (przełącznik gracza) | (a) idzie po zewnątrz: marsz przerwany, zadanie zwolnione; (b) pracuje na zewnątrz: zadanie zwolnione; (c) właśnie wchodzi: dochodzi do środka i następuje (d); (d) w środku: wychodzi, dom `hstIdle` potem `hstEmpty`, zadanie zwolnione. Zawsze odpięty od domu, bezdomny; niedokończony cykl nie wydaje towaru. Je, jeśli już idzie do karczmy | `KM_Units.pas:529-599`; `KM_Houses.pas:1381-1389` |
| Głód w trakcie cyklu | Nie przerywa. Głód (`kondycja < 360`) sprawdzany dopiero, gdy zadania nie ma (`inherited UpdateState` wychodzi wcześniej przy `trTaskContinues`), czyli po cyklu i po jego odpoczynku | `KM_Units.pas:631-638, 2671-2678, 2050-2053`; `KM_Defaults.pas:372` |
| Głodny po cyklu | `FindInn`: jest karczma = `TaskGoEat`, praca dopiero po powrocie; brak karczmy i jednostka w domu = `TaskGoOutShowHungry` | `KM_Units.pas:421-431, 631-638` |
| Zwolnienie z pracy (dismiss) | Tylko bez zadania lub w fazach marszu na zewnątrz (`fPhase-1 in [1,7]`) | `:212-216`; `KM_Units.pas:2075-2078` |

## Attention

- Nie sprawdzone: czas akcji wejścia/wyjścia (fazy 0, 8), stan domu po porzuceniu pracy na zewnątrz (dom zostaje
  `hstEmpty`, destruktor zadania zwalnia tylko `hstWork`, `:62-73`), animacje `uaWalkBooty`/`uaWalkTool2` w `unit.dat`.
- „Dom zamknięty dla pracownika” to funkcja Remake'a; czy oryginał ją miał, decyzja projektu (odstępstwo?).
- `FindHome` i wolne etaty to wycinek E5, `WorkerRest` i `ResProductionX` z `houses.dat` do E3.
