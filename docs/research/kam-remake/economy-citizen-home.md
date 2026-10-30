# Obywatel zajmuje dom pracy (wycinek E5, faza 3 Gospodarka)

Źródło: repo Remake'a (checkout `c24539f`); ścieżki względem `src/`. Nic z cytowanego nie dotyczy wpisów changelogu
po r16397 (`Changelog.txt:17-22`). Tempo 10 ticków/s (`common/KM_Defaults.pas:390`: 4*600 = „4 minuty”).
Odsyłacze: głód, karczma, kondycja = E21; plan pracy i `TKMTaskMining` = E3/E4.

## 1. `FindHome`: jak obywatel bez domu wybiera dom

| # | Ustalenie | Typ | Źródło |
|---|---|---|---|
| 1 | Obywatel bez domu (`fHome = nil`) i bez zadania wywołuje `FindHome` w `UpdateState`. Znaleziony dom: obywatel dostaje zadanie `TaskGoHome` (idzie do domu i wchodzi). | Observable | `units/KM_Units.pas:640-643` |
| 2 | Po znalezieniu dom od razu zapamiętuje pracownika (`SetWorker`) w tym samym ticku, więc dwóch obywateli nie weźmie jednego domu. Wyjątek: koszary (rekruci) nie robią z rekruta pracownika. | Observable | `units/KM_Units.pas:467-473` |
| 3 | Kryteria kandydata (wszystkie naraz): `WorkerType` domu == typ obywatela; dom nie ma pracownika; nie jest zniszczony; jest w pełni zbudowany; nie jest zamknięty dla pracownika; istnieje trasa piesza z pozycji obywatela do pola pod wejściem domu (`RouteCanBeMade`, `tpWalk`). | Observable | `houses/KM_HouseCollection.pas:249-260` |
| 4 | Odległość: kwadrat odległości euklidesowej od zaokrąglonej pozycji obywatela do `Position` domu (nie do wejścia). Wygrywa najmniejsza. Remis: pierwszy w kolejności kolekcji domu gracza (`<`, nie `<=`; kolejność kolekcji = kolejność dodania, wnioskowanie). | Observable | `houses/KM_HouseCollection.pas:263-274` |
| 5 | Tylko domy własnego gracza. Koszary (poza pętlą drwal→tartak): odległość ×1000, pomijane przy wyłączonej dostawie. Pełny przegląd listy przy każdej próbie (Internal). | Observable | `units/KM_Units.pas:467`; `houses/KM_HouseCollection.pas:255-268` |
| 7 | Częstotliwość: gdy nic nie znajdzie, obywatel stoi `SetActionStay(20, uaWalk)` = 20 ticków (2 s); po zakończeniu akcji, w tym samym ticku, szuka ponownie. Efektywnie próba co ~20 ticków. Komentarz: „there will hopefully be one soon so don't sleep too long”. | Observable | `units/KM_Units.pas:651`, `:2652-2674` (akcja trwa = `UpdateState` bazowy kończy się wcześniej) |
| 8 | Bez domu obywatel stoi w miejscu (nie spaceruje), z myślą `thQuest` („?”). Gdy jest głodny, zachowuje poprzednią myśl (głód ma pierwszeństwo, E21). Myśl jest zerowana na początku każdego `UpdateState` i ustawiana od nowa. | Observable | `units/KM_Units.pas:628-651` |
| 10 | `TaskGoHome`: myśl `thHome`; dojście pod wejście, wejście do domu, dopiero w środku myśl znika, dom -> `hstIdle`, postój 5 ticków. Zniszczony dom w trakcie: zadanie kończy się od razu. | Observable | `units/tasks/KM_UnitTaskGoHome.pas:39-65` |
| 11 | Obywatel ma dom, ale jest na zewnątrz (widoczny): jeśli `CanAccessHome` (trasa do pola pod wejściem istnieje), idzie do domu zadaniem `TaskGoHome`; jeśli nie, stoi 60 ticków i próbuje znowu. Dom nie jest wtedy zwalniany. | Observable | `units/KM_Units.pas:654-659`, `:1615-1618` |

## 2. Etaty, komunikaty, misja kontra szkoła, jedna osoba na dom

| # | Ustalenie | Typ | Źródło |
|---|---|---|---|
| 1 | Etat: jeden pracownik na dom (`fWorker` jeden wskaźnik); `HasWorker = fWorker <> nil`. Dom z `WorkerType = utNone` (`CanHasWorker` fałsz) nie ma etatu. | Observable | `houses/KM_Houses.pas:109`, `:1167-1169`; `res/KM_ResHouses.pas:687-690` |
| 2 | Komunikat „dom nieobsadzony”: licznik `fTimeSinceUnoccupiedReminder` startuje od 2400 ticków (4 min) przy utworzeniu domu, maleje o 1 w każdym ticku, w którym dom (zbudowany) nie ma pracownika, nie jest zamknięty dla pracownika, ma etat i nie jest koszarami; po 0 pojawia się komunikat i licznik wraca na 2400 (powtórka co 4 min). Gdy warunek przestaje być prawdziwy (pracownik, zamknięcie, wyłączenie), licznik wraca na 2400. | Observable | `houses/KM_Houses.pas:2372-2387`, `:552`; `common/KM_Defaults.pas:390` |
| 3 | Dom niedokończony nie liczy czasu (`Exit` przed licznikiem), więc 4 min liczą się od ukończenia. | Observable | `houses/KM_Houses.pas:2361` |
| 4 | Komunikat jest zapisywany w dzienniku wiadomości gracza z lokalizacją = wejście domu, typ `mkHouse`, powiązany z UID domu; dźwięk `sfxMessageNotice` gra tylko właścicielowi oglądającemu, w grze normalnej (nie w powtórce). Gracz, który przegrał, nie dostaje komunikatów. Kod nie sprawdza „człowiek/AI” (komentarz mówi o graczu ludzkim). | Observable | `game/KM_Game.pas:1696-1707`; `houses/KM_Houses.pas:1007-1011`, `:2370-2371` |
| 5 | Tekst per typ domu: id = 966 + indeks z tabeli (`TX_MSG_HOUSE_UNOCCUPIED__22` = 966). Tartak: 979 „This sawmill is not occupied”; drwal: 988 „This woodcutter's is not occupied”; ogólny 179 „This house is not occupied.” nieużywany w tej ścieżce. Brak komunikatu (indeks -1): koszary, karczma, rynek, szkoła, magazyn, ratusz. Teksty w pliku językowym; angielskie z komentarzy `KM_TextIDs.inc:1181-1203`. Numeracja z oryginalnego KaM niezweryfikowana. | Observable | `res/KM_ResHouses.pas:566-580`, `:735-743`; `KM_TextIDs.inc:193`, `:1181-1203` |
| 7 | Obywatel z misji vs ze szkoły: ta sama ścieżka. Z misji: `AddUnit` na mapie (`ctSetUnit`), bez domu. Ze szkoły: `TrainUnit` tworzy jednostkę w szkole (`InHouse`), po zakończeniu treningu wychodzi na ulicę, bez domu. W obu przypadkach `fHome = nil` i dalej `FindHome`. W kodzie nie znalazłem przypisywania obywatela do domu przy wczytaniu misji (tylko rekruci do koszar: `ctUnitAddToLast`). | Observable | `mission/KM_MissionScript_Standard.pas:408-421`, `:431-443`; `hands/KM_Hand.pas:538-550`; `units/tasks/KM_UnitTaskSelfTrain.pas:107-109` |

## 3. Pętla obywatela z domem; zamknięcie i zniszczenie

Rdzeń `UpdateState` obywatela osiedlonego (`units/KM_Units.pas:602-674`), kolejność w jednym ticku:
(a) reakcja na zniszczony dom, (b) reakcja na zamknięcie dla pracownika, (c) bazowy `UpdateState` (akcja w toku -> koniec),
(d) głód (E21), (e) wybór zadania gdy brak zadania i akcji.

| # | Stan obywatela | Zachowanie | Typ | Źródło |
|---|---|---|---|---|
| 1 | Ma dom, jest w środku (niewidoczny), brak zadania | Wywołuje `TaskGetWork` (plan pracy i `TKMTaskMining`: E3/E4). Pomija je tylko w warsztatach, gdy suma towarów wyjściowych domu >= 5 (`MAX_WARES_OUT_WORKSHOP`). | Observable | `units/KM_Units.pas:660-664`; `common/KM_Defaults.pas:300` |
| 2 | `TaskGetWork` nie dał zadania | Odpoczywa w domu `Max(WorkerRest,1)*10` ticków (`WorkerRest` z danych domu; „by default it's 0”, więc min. 10 ticków), potem pyta znowu. | Observable | `units/KM_Units.pas:666-667` |
| 3 | `TaskGetWork`: odrzucenie | Pomija zadanie, gdy: dom ma zamówienia, a `PickOrder` = 0; rybak/kamieniołom/winnica mają już `MAX_WARES_IN_HOUSE` towaru wyjściowego; plan niewydany, brak surowców wejściowych w domu lub pełne wyjście. Zasób wyczerpany: raz komunikat `IssueResourceDepletedMsg`. | Observable | `units/KM_Units.pas:714-752`, `:733-741`; `houses/KM_Houses.pas:961-970` |
| 4 | Ma dom, jest na zewnątrz bez zadania (po pracy, po zadaniu) | `TaskGoHome`, a gdy trasy brak: stój 60 ticków. | Observable | `units/KM_Units.pas:654-659` |
| 5 | Wejście do domu po pracy | Ten sam `TaskGoHome`: myśl `thHome`, wejście, `hstIdle`, postój 5 ticków, potem znów pkt 1. Obywatel nie stoi przed domem; czeka wewnątrz (niewidoczny). | Observable | `units/tasks/KM_UnitTaskGoHome.pas:51-61` |
| 6 | Dom zamknięty dla pracownika (przycisk w domu; komenda `gicHouseClosedForWorkerTgl`) | Przycisk działa dla wszystkich domów poza koszarami. Obywatel traci dom: w środku wychodzi, dom -> `hstIdle` potem `hstEmpty`, zadanie zwolnione. W drodze: przerywa marsz. W pracy na zewnątrz lub bez zadania: zwalnia dom i zadanie od razu. Wchodzi do domu: dokończy wejście, potem wyjdzie. Je w karczmie: nie przerywa, zwalnia tylko wskaźnik domu. Umierający i zwalniany (`Dismiss`): bez zmian. | Observable | `units/KM_Units.pas:530-599`; `gui/pages_game/KM_GUIGameHouse.pas:1037-1049`; `game/gip/KM_GameInputProcess.pas:1029` |
| 7 | Skutek zamknięcia | Zwolniony obywatel ma `fHome = nil`, więc wraca do `FindHome`: szuka innego wolnego domu swojego typu (zamknięty jest pomijany), inaczej stoi z `thQuest`. Dom zamknięty nie liczy się do komunikatu „nieobsadzony”. Po otwarciu zajmie go najbliższy wolny obywatel tego typu (niekoniecznie dawny). | Observable | `houses/KM_HouseCollection.pas:253`; `houses/KM_Houses.pas:2372`; `units/KM_Units.pas:640-651` |
| 8 | Dom zniszczony, obywatel nie umiera i nie je | Przerywa marsz (jeśli nie w wymianie miejsc), zwalnia zadanie i wskaźnik domu (`fHome` -> brak, wnioskowanie z nazwy `CleanUpHousePointer`), potem `FindHome` jak w sekcji 1. Je w karczmie: dokończy jedzenie, wskaźnik zwolni później. | Observable | `units/KM_Units.pas:610-621` |
| 9 | Obywatel w środku zniszczonego domu | Pojawia się na najbliższym wolnym polu spiralnie od wejścia domu; jeśli brak miejsca, jednostka ginie bez animacji (zdarzenie `OnUnitDied`). Dom nie zabija obywateli sam: „Leave disposing of units inside the house to themselves”. | Observable | `units/KM_Units.pas:2184-2208`; `houses/KM_Houses.pas:780-782` |

Kierunek przypisania: szuka wolny obywatel (obywatel -> najbliższy dom), nie dom obywatela. O „jeden dom, wielu
chętnych” rozstrzyga kolejność aktualizacji jednostek w ticku (kto pierwszy wywoła `FindHome`); nie sprawdzono jej tutaj.
Z danych domu potrzebne: `WorkerType`, `WorkerRest`; `UnoccupiedMsgId` to osobna tabela (23 wpisy).
Skrypt misji może wyłączyć komunikat per dom (`scripting/KM_ScriptingActions.pas:3204-3213`).

## Czego nie zweryfikowałem

- Mapowanie typ domu -> `WorkerType` (dane `houses.dat`/`KM_ResHouses`); założenie: tartak = stolarz, drwal = drwal, magazyn bez etatu.
- Zwalnianie `fHome` w `CleanUpHousePointer` (`hands/KM_HandsCollection`): wnioskowane z nazwy i użycia.
- Czy numeracja tekstów 966-988 i brzmienie w oryginalnym KaM są takie same jak w Remake'u.
