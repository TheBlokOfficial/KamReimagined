# Dane domów dla gospodarki (E1 fazy 3)

Wycinek E1: semantyka i wartości danych domów pod pętlę drwal → tartak → magazyn. Układ binarny: [data-formats.md §6](data-formats.md). Skróty: `RH` = `src/res/KM_ResHouses.pas`, `WP` = `src/units/KM_UnitWorkPlan.pas`. Znaczniki: **O** = Observable, **I** = Internal. Tick = 100 ms (10/s; `WorkerRest*10` jako sekundy×10 w `WP:250`).

## Źródła kolumn (ważne dla importera)

| Pole | Skąd bierze Remake | Nasz importer |
|---|---|---|
| wejścia/wyjścia towarów (kolejność slotów) | **tabela w kodzie** `HOUSE_DAT_X` (`RH:234-554`); akcesory `RH:711-720` czytają tabelę, nie `houses.dat` (**I**) | `wareInput/wareOutput` z dat istnieją, ale Remake ich nie używa; pola dat mogą się różnić, nie sprawdzono |
| `NeedsPlayerOrder`, drzewo odblokowań (`UnlockedByHouse`), plan 4x4 | tabela w kodzie `HOUSE_DAT_X` | brak w dat; trzeba własnego pliku danych |
| `WoodCost`, `StoneCost`, `ResProductionX`, `WorkerRest`, liczniki animacji `Anim[].count` | `houses.dat` (`RH:748`) | `woodCost`, `stoneCost`, `resProductionX`, `workerRest`, `anims[].count` |
| `WorkerWork` | `houses.dat`, **Remake go nie czyta** (grep po `src`: brak użyć) | `workerWork`, do pominięcia |
| `WorkerType` | `houses.dat` (indeks `UNIT_ID_TO_TYPE`, poza zakresem = brak, `RH:658-665`) | `workerType`, nieprzeliczone; kolumna "Pracownik" niżej pochodzi z planów pracy (`WP:253-607`), nie z binarki |
| `MaxHealth` | liczone `(WoodCost+StoneCost)*50` (`RH:629-633`), pole dat ignorowane | `maxHealth` |
| łatki po wczytaniu | rybak: `ResProductionX:=1`, `WorkerRest:=5` (`RH:801-802`); targ w całości w kodzie: drewno 5, kamień 6, bez pracownika (`RH:806-834`) | importer: neutralna kopia, bez łatek (`house_dat.hpp:24`) |

Wartości liczbowe (koszty, `ResProductionX`, `WorkerRest`) pochodzą z `D:\Gry\KaM Remake Beta r16397\Export\houses.dat.csv` (tekstowy eksport `TKMResHouses.ExportCSV`, nagłówek zgodny z `RH:945`, kolejność = enum domów). Nie parsowano binarki. Plik zawiera łatki Remake'a (targ 5/6/0/0 z `RH:822-823`; rybak 1/5), więc jest eksportem po wczytaniu, a nie surowym dat. **Wartości `WorkerType` i `WorkerWork` są tylko w binarce**: odczyta je nasz importer (`readHouseDat`), przed ADR-em trzeba je wypisać z niego (np. test na prawdziwych danych).

## 1. Domy: towary, pracownik, koszty (**O**)

Sloty towarów w kolejności tabeli `HOUSE_DAT_X`; puste sloty pominięte. `Z` = dom wymaga zlecenia gracza (`NeedsPlayerOrder`, `RH:605-608`).

| Dom (enum) | Wejście (sloty 1..) | Wyjście (sloty 1..) | Pracownik | Drewno | Kamień | Z |
|---|---|---|---|---|---|---|
| Woodcutters | - | Trunk | Woodcutter | 3 | 2 | |
| Sawmill | Trunk | Timber | Carpenter | 4 | 3 | |
| Store | All | All | brak? [?] | 6 | 5 | |
| School | Gold | - | brak? [?] | 6 | 5 | |
| Quarry | - | Stone | Stonemason | 3 | 2 | |
| Farm | - | Corn | Farmer | 4 | 3 | |
| Vineyard | - | Wine | Farmer | 4 | 3 | |
| Fisher | - | Fish | Fisher | 4 | 3 | |
| Mill | Corn | Flour | Baker | 4 | 3 | |
| Bakery | Flour | Bread | Baker | 4 | 3 | |
| Swine | Corn | Pig, Skin | AnimalBreeder | 4 | 3 | |
| Butchers | Pig | Sausage | Butcher | 4 | 3 | |
| Tannery | Skin | Leather | Butcher | 4 | 3 | |
| Stables | Corn | Horse | AnimalBreeder | 6 | 5 | |
| Inn | Bread, Sausage, Wine, Fish | - | brak? [?] | 6 | 5 | |
| Coal mine | - | Coal | Miner | 3 | 2 | |
| Iron mine | - | IronOre | Miner | 3 | 2 | |
| Gold mine | - | GoldOre | Miner | 3 | 2 | |
| Iron smithy | IronOre, Coal | Iron | Metallurgist | 4 | 3 | |
| Metallurgists | GoldOre, Coal | Gold | Metallurgist | 4 | 3 | |
| Weapon smithy | Coal, Iron | Sword, Pike, Crossbow | Smith | 4 | 3 | Z |
| Armor smithy | Coal, Iron | IronArmor, IronShield | Smith | 4 | 3 | Z |
| Weapon workshop | Timber | Axe, Lance, Bow | Carpenter | 4 | 3 | Z |
| Armor workshop | Leather, Timber | WoodenShield, LeatherArmor | Carpenter | 4 | 3 | Z |
| Siege workshop | Timber, Iron | - (brak w tabeli) | nie ustalono [?] | 4 | 2 | Z |
| Barracks | Warfare | - | Recruit [wnioskowane z `KM_HouseCollection.pas:255-268`] | 6 | 6 | |
| Watch tower | Stone | - | Recruit [wnioskowane, jw.] | 3 | 2 | |
| Town hall | Gold | - | brak? [?] | 6 | 5 | |
| Marketplace | - | - | brak (`RH:807`) | 5 | 6 | |

Uwagi:
- "Pracownik" dla domów produkcyjnych wynika z planów pracy; `[?]` = brak planu pracy w kodzie, a `HOUSE_TYPE_2_UNOCCUPIED_MSG_INDEX` ma `-1` (Barracks, Inn, Market, School, Store, TownHall; `RH:566-580`). Siege workshop ma komunikat nr 14, więc pracownik istnieje, typ do odczytu z `workerType`.
- Wejście `All`/`Warfare` to towary zbiorcze: `ProducesWares` wyklucza `None/All/Warfare` (`RH:693-696`), `AcceptsWares` = pierwszy slot wejścia różny od `None` lub targ (`RH:592-596`). Magazyn przyjmuje wszystko; brak limitu 5 dla Store, Barracks, Market, TownHall (`KM_Houses.pas:1669-1672`: inne domy do `MAX_WARES_IN_HOUSE=5`, `KM_Defaults.pas:299`).
- Koszt budowy to pełna liczba sztuk (np. tartak 4 drewna + 3 kamienie); `MaxHealth = (drewno+kamień)*50` (tartak 350, drwal 250, magazyn 550).

## 2. Parametry pracy z danych domu (**O**)

| Parametr | Znaczenie dla gracza | Źródło |
|---|---|---|
| `WorkerRest` | pauza pracownika po cyklu: `WorkerRest*10` ticków (5 = 5 s); `0` (spichrz, wieża, rynek) = brak pracy produkcyjnej. Gdy dom nie ma co robić, pracownik czeka `max(WorkerRest,1)*10` ticków przed ponownym sprawdzeniem | `WP:250`, `KM_Units.pas:667` |
| `ResProductionX` | ile sztuk towaru wyjściowego daje jeden cykl (dla każdego z maks. 2 produktów planu) i ile pokazuje panel domu ("dostarcza x N") | `WP:128-130`, `KM_GUIGameHouse.pas:721` |
| `Anim[].count` (Work1..5) | długość pracy domu: faza trwa `Round(count * powtórzenia)` ticków, pracownik stoi w środku (`SetActionLockedStay(TimeToWork-1)`) | `WP:116-121`, `KM_UnitTaskMining.pas:359-379` |
| `WorkerWork` | Remake nie używa | brak użyć w `src` |

Wartości (z eksportu CSV, **O**):

| Dom | drewno/kamień | `ResProductionX` | `WorkerRest` |
|---|---|---|---|
| Sawmill, Metallurgists, Bakery, Tannery | 4/3 | **2** | 5 |
| Butchers | 4/3 | **3** | 5 |
| Quarry | 3/2 | **3** (kamień) | 5 |
| Stables | 6/5 | 1 | **10** |
| School, Town hall | 6/5 | 1 | **1** |
| Store | 6/5 | 1 | **0** |
| Watch tower | 3/2 | 1 | **0** |
| Marketplace | 5/6 | 0 | 0 |
| pozostałe (w tym Woodcutters, Fisher) | patrz tabela 1 | 1 | 5 |

Przepisy cyklu (Observable, plany pracy `WP`; ticki liczone z `count` z CSV):

| Dom | Wejście na cykl | Wyjście na cykl | Faza w domu |
|---|---|---|---|
| Sawmill | 1 Trunk | 2 Timber (`ResProductionX`) | Work1 x1 + Work2 x25 + Work5 x1 = 30 + 250 + 30 = 310 ticków (31 s), potem rest 50 (`WP:376-382`; count z CSV: Work1 30, Work2 10, Work5 30) |
| Woodcutters | - | 1 Trunk | brak animacji pracy domu; praca poza domem: wycinka 15 cykli animacji drwala + 20 ticków po pracy, sadzenie 12 cykli (`WP:267-271`); rest 50 |
| Quarry | - | 3 Stone | walk + 8 cykli pracy w kamieniołomie, w domu Work1+Work2x9+Work5 (`WP:505-509`) |
| Mill | 1 Corn | 1 Flour | Work2 x47 (`WP:454-456`) |
| Bakery | 1 Flour | 2 Bread | 7 x (Work2+Work3) (`WP:461-466`) |
| Smithy/Workshop | 1 lub 2 surowce na sztukę (Axe/Lance/Bow: 2 Timber; reszta po 1 + 1 Coal) | 1 sztuka | zlecenie: `PickOrder`, `KM_Units.pas:717-721` |

Warunek startu cyklu (**O**): są wszystkie wejścia z planu i w składzie wyjściowym jest miejsce (`CheckWareOut < 5` dla każdego produktu); rybak, kamieniołom, winnica dodatkowo nie startują przy pełnym wyjściu (`KM_Units.pas:723-750`). Drwal przy `wmChopAndPlant` przy pełnym wyjściu sadzi zamiast ścinać (`KM_UnitTaskMining.pas:98`).

## 3. Drzewo odblokowań i ustawienia domyślne

Reguła (**O**): dom jest budowalny, gdy gracz ukończył dom z `UnlockedByHouse` (`KM_HandLocks.pas:69-76`). Magazyn odblokowany od początku (`KM_HandLocks.pas:61-62`), mimo że `UnlockedByHouse=None` w tabeli (`RH:462`). Skrypt misji i ustawienia mapy mogą zmienić blokady (`hlDefault`, `KM_HandLocks.pas:64-65`; moment wywołania `UpdateReqDone`: nie sprawdzono).

| Odblokowuje | Domy |
|---|---|
| Store | School, Inn |
| School | Woodcutters, Quarry |
| Woodcutters | Sawmill |
| Sawmill | Barracks, Coal mine, Farm, Fisher, Gold mine, Iron mine, Marketplace, Weapon workshop, Vineyard |
| Quarry | Watch tower |
| Farm | Mill, Stables, Swine |
| Mill | Bakery |
| Swine | Butchers, Tannery |
| Tannery | Armor workshop |
| Iron mine | Iron smithy |
| Iron smithy | Weapon smithy, Armor smithy, Siege workshop |
| Gold mine | Metallurgists |
| Metallurgists | Town hall |

Pierwsza pętla: Store (od startu) → School → Woodcutters → Sawmill.

Ustawienia domyślne nowego domu (**O**): tryb dostawy `dmDelivery` (stan bieżący i żądany, `KM_Houses.pas:534-535`); zmiana trybu działa z opóźnieniem `UPDATE_DELIVERY_MODE_DELAY` (`:924-929`, wartość stałej nie sprawdzona); dom nieobsadzony po czasie wyświetla komunikat (`KM_Houses.pas:2372-2383`) i może być "zamknięty dla pracownika" (`fIsClosedForWorker`, domyślnie wyłączone). Wybór pracownika: najbliższy wolny dom, do którego trasa istnieje; kosztem x1000 dystansu koszary ustępują wieżom (`KM_HouseCollection.pas:240-268`).

## Luki do domknięcia

- `workerType` dla Store, School, Inn, Town hall, Siege workshop: odczytać z `houses.dat` przez importer (testem na prawdziwych danych).
- Czy `wareInput/wareOutput` z dat zgadzają się z `HOUSE_DAT_X` (sprawdzić w teście importera).
- Czas ticka 100 ms przyjęty z innych notatek (`simulation.md`), tu nie weryfikowany.
- Zachowanie rzeczywistego cyklu drwala (długość animacji drwala) wymaga `unit.dat`, poza zakresem.
