# Magazyn (Storehouse): pojemność, flagi, zniszczenie (E18, faza 3 Gospodarka)

Źródło: `D:\Projekty\kam_remake_ref` (checkout `c24539f`), cytaty `path:line` względem `src/`. Wzorzec: r16397. Sekcja
changelogu po r16397 (`Changelog.txt:17-23`) nie wspomina magazynu; wpisy o magazynie (`Changelog.txt:167,168,377,1481-1482`)
leżą w r16397 lub starszych. Znacznik: **O** = Observable, **I** = Internal.

## 1. Pojemność, przyjmowane towary, start z towarami

| # | Ustalenie | Zn. | Źródło |
|---|---|---|---|
| 1.1 | Magazyn przechowuje licznik na każdy z 28 towarów `wtTrunk..wtFish` (pień, kamień, deska, rudy, węgiel, żelazo, złoto, wino, kukurydza, chleb, mąka, skóra, kiełbasa, świnia, skóra surowa, tarcze, zbroje, broń, kusza, koń, ryba). Towary specjalne (`wtAll`, `wtWarfare`, `wtFood`) nie są przechowywane. | O | `res/KM_ResTypes.pas:14-19,29-30`; `houses/KM_HouseStore.pas:13` |
| 1.2 | Przyjmuje każdy z tych 28 towarów; inny typ rzuca wyjątek przy `WareAddToIn`. | O | `KM_HouseStore.pas:115-118,110` |
| 1.3 | Limit na towar: 65535 (typ `Word`). Dodanie przycina sumę do 0..65535 (bez wyjątku, nadwyżka znika). Dom bez magazynu ma limit 5 (`MAX_WARES_IN_HOUSE`); magazyn, koszary, targ, ratusz mają `High(Word)`. | O | `KM_HouseStore.pas:102,107`; `houses/KM_Houses.pas:1666-1673`; `common/KM_Defaults.pas:299`; `Changelog.txt:168` |
| 1.4 | Limitu łącznego (suma towarów) w pliku brak: tylko limit na towar. Brak też limitu zależnego od liczby magazynów lub poziomu. | O | `KM_HouseStore.pas` (cały plik, brak takiego kodu) |
| 1.5 | UI: 28 przycisków (układ 5 w rzędzie, kolejność jak w 1.1), podpis licznika; `-` gdy 0, od 10000 skrót `10k`. | O | `gui/KM_InterfaceGame.pas:123-130`; `gui/pages_game/KM_GUIGameHouse.pas:1679-1681`; `Changelog.txt:418` |
| 1.6 | Każde dodanie towaru (dostawa tragarza lub skrypt) zmienia licznik i od razu dodaje do logistyki **ofertę** na dodaną ilość. Wydanie tylko zmniejsza licznik (oferta jest zdejmowana przy rezerwacji wydania; patrz E10/E11). Wydanie ponad stan to błąd (Assert). | I | `KM_HouseStore.pas:96-109,148-162` |
| 1.7 | Oferta magazynu jest ważna, dopóki `licznik >= 1` (domyślne `ShouldAbandonDeliveryFrom`): zlecenie z pustego magazynu jest porzucane. | I | `KM_Houses.pas:1015-1018`; `KM_HouseStore.pas:121-125` |
| 1.8 | Magazyn ma **jeden popyt `wtAll`** (ilość 1, `dtAlways`, ważność `diNorm`), zakładany przy aktywacji domu (domu ukończonego lub z misji). Nie zużywa się: magazyn zawsze „chce" każdy towar, który nie ma lepszego odbiorcy. | I | `KM_Houses.pas:649-665` (`wtAll` w wierszu 660); `hands/KM_HandLogistics.pas:1179-1185` (`dWT = wtAll` pasuje do każdego towaru) |
| 1.9 | Start z misji: komenda `SetStock` stawia magazyn (`AddHouse(htStore,...,False)`) i 3 kafle drogi w rzędzie pod nim; `AddWare` dodaje towar do **pierwszego** magazynu gracza (`FindHouse(htStore,1)`), `AddWareToSecond` do drugiego. Ilość `-1` lub >65535 daje 65535. Początkowa ilość trafia do statystyk jako `WareInitial` (nie jako „wyprodukowana"). | O | `mission/KM_MissionScript_Standard.pas:471-477,479-489,505-516` |
| 1.10 | Jednostki startowe: `SetUnitByStock` stawia jednostkę na kafelku bezpośrednio pod wejściem **pierwszego** magazynu. | O | `KM_MissionScript_Standard.pas:423-429` |
| 1.11 | Start bez misji (mapa losowa/MP): gracz stawia pierwszy magazyn; powstaje od razu ukończony (`AddHouse(...,True)`), dostaje towary i jednostki z konfiguracji startu, 3 kafle drogi pod wejściem (X-1, X, X+1 w wierszu Y+1). Komputer pomija wybór (`Placed := True`). | O | `hands/KM_Hand.pas:2150-2160,2183-2219` |

Uwaga do 1.9: drogi stoją w wierszu `P[1]+2` na `P[0]+1`, `P[0]`, `P[0]-1` (`KM_MissionScript_Standard.pas:474-476`,
współrzędne skryptu; dom na `P[0]+1, P[1]+1`). Przesunięcie względem wejścia sprawdzić przy imporcie map. Ostatni
argument `AddHouse` (`False` dla misji, `True` dla pierwszego magazynu MP, `KM_Hand.pas:2204`) to prawdopodobnie
`aWasBuilt`; ścieżki aktywacji domu z misji nie czytałem.

## 2. Flagi „nie przyjmuj" i „nie wydawaj"

| # | Ustalenie | Zn. | Źródło |
|---|---|---|---|
| 2.1 | Dwie tablice flag po jednej na towar (28), domyślnie wyłączone: `NotAcceptFlag` (czerwony trójkąt) i `NotAllowTakeOutFlag` (pomarańczowy trójkąt). Oba trafiają do zapisu gry. | O | `KM_HouseStore.pas:18-19,91-92,255-256`; `KM_GUIGameHouse.pas:350-358` |
| 2.2 | UI: lewy klik w przycisk towaru = przełącz „nie przyjmuj"; prawy klik = przełącz „nie wydawaj". **Shift** + klik = ustaw wszystkie 28 towarów na odwrotność stanu klikniętego. Flagi są komendami (synchronizowane w MP). Podpowiedzi z `TX_HOUSE_DELIVERY_PROHIBITED_HINT` / `TX_HOUSE_TAKEOUT_PROHIBITED_HINT`. | O | `KM_GUIGameHouse.pas:1550-1569,354,358`; `KM_HouseStore.pas:165-248` (`ToggleNotAcceptAllFlag` bierze stan klikniętego towaru: `accepted := not Flag[ware]`, wpisuje go we wszystkie) |
| 2.3 | **Nie przyjmuj**: dostawa **do** magazynu danego towaru jest nieważna. Para oferta-popyt `wtAll` odpada w `ValidDelivery`, gdy `NotAcceptFlag[towar]`; dotyczy tylko ukończonego magazynu. Wpływa wyłącznie na przyszłe przydziały; towar już leżący w magazynie zostaje. | O | `KM_HouseStore.pas:260-263`; `KM_HandLogistics.pas:1228-1231` |
| 2.4 | To samo dotyczy tragarza już niosącego towar bez celu: przy szukaniu magazynu „awaryjnego" pomijane są magazyny z flagą na ten towar, zamknięte (`dmClosed`/`dmTakeOut`) i zniszczone. | I | `hands/KM_HandLogistics.pas:1859-1870` |
| 2.5 | Magazyn w trybie dostawy `dmClosed` lub `dmTakeOut` również nie przyjmuje niczego (baza: `DeliveryMode <> dmDelivery`). Zmiana trybu wchodzi z opóźnieniem 10 ticków. | O | `KM_Houses.pas:1001-1004,377,904-932` |
| 2.6 | **Nie wydawaj** nie blokuje normalnego wydawania do domów, koszar ani targu. Działa **tylko na przesunięcia magazyn → magazyn** (ewakuacja w trybie `dmTakeOut`): przesunięcie jest dozwolone, gdy magazyn-źródło jest w `dmTakeOut` **i** `NotAllowTakeOutFlag[towar]` jest wyłączona. Flaga nie zdejmuje oferty z kolejki. | O | `KM_HouseStore.pas:266-277`; `KM_HandLogistics.pas:1264-1270`; `Changelog.txt:1481-1482` |
| 2.7 | Magazyn → magazyn poza `dmTakeOut` jest zabroniony (wyjątek: odbiorca magazyn **nieukończony**, żeby dowieźć mu materiały budowy). Dostawa do samego siebie jest zabroniona. | O | `KM_HandLogistics.pas:1261-1270` |
| 2.8 | Rozstrzygnięcie preferencji: oferta z magazynu dostaje +1000 do kosztu (domy wygrywają przed magazynem), popyt `wtAll` też +1000 (dostawa do magazynu to ostateczność); wyjątek: broń magazyn → koszary. To kara kosztowa, nie zakaz: magazyn wygrywa, gdy żaden dom nie ma ważnej pary. | O | `KM_HandLogistics.pas:1587-1590` |
| 2.9 | Broń/uzbrojenie (`wtWoodenShield..wtHorse`) trafia do magazynu tylko wtedy, gdy gracz nie ma koszar w `dmDelivery`, które ją przyjmują (inaczej magazyn jest wykluczony). Poza zakresem pierwszej pętli. | O | `KM_HandLogistics.pas:1238-1259` |
| 2.10 | Popyt `wtAll` magazynu nie znika po ustawieniu flag; flagi są filtrem w walidacji, nie usuwają popytu ani ofert. | I | `KM_HandLogistics.pas:1217-1236`; brak wywołań `RemDemand` w `KM_HouseStore.pas` |

## 3. Zniszczenie magazynu i zdarzenia widoczne dla gracza

| # | Ustalenie | Zn. | Źródło |
|---|---|---|---|
| 3.1 | Zniszczenie (spalenie, wyburzenie, skrypt): **cały zapas przepada**. Każdy licznik trafia do statystyk jako `WareConsumed`; nic nie wypada na ziemię ani nie przechodzi do innego magazynu. | O | `KM_HouseStore.pas:137-145` |
| 3.2 | Oferty i popyt magazynu są usuwane zaraz po zniszczeniu (dla stanów budowy `hbsWood..hbsDone`, czyli także w budowie). Poprawka krytycznego błędu „niezwolnionych popytów" po zniszczeniu magazynu/koszar/karczmy jest w r16397 lub starszym. | I | `hands/KM_Hand.pas:1562-1569`; `Changelog.txt:377` |
| 3.3 | Zniszczony dom: flaga `IsDestroyed`, dźwięk `sfxHouseDestroy` (gdy nie cicho i kafel odkryty), gruz na terenie (gdy nie cicho), znika jego wpis w terenie; wskaźniki trzymane przez inne obiekty muszą sprawdzać `IsDestroyed`. | O/I | `KM_Houses.pas:730-786` |
| 3.4 | Jednostki w środku (tragarz) same zajmują się sobą po zniszczeniu; zachowanie tragarza z towarem w drodze do zniszczonego magazynu to E11 (nie czytane tutaj). | I | `KM_Houses.pas:782` |
| 3.5 | Brak w tym kodzie komunikatu wiadomościowego o zniszczeniu magazynu. Czy jest ogólny komunikat „dom zniszczony", to poza plikami wycinka. | O | nie zweryfikowano |
| 3.6 | **Pierwszy magazyn** = `FindHouse(htStore, 1)`: do niego trafiają towary startowe, jednostki startowe i wzorzec flag. Gdy pierwszy zostanie zniszczony, „pierwszym" jest kolejny w kolejności listy (kolejność listy domów nie zbadana). | O/I | `KM_HouseStore.pas:60`; `KM_MissionScript_Standard.pas:426,483` |
| 3.7 | **Nowy magazyn dziedziczy obie tablice flag** od pierwszego żyjącego magazynu gracza (żeby nie zalewały go niechciane towary). Dziedziczenie następuje tylko raz, przy aktywacji; późniejsze zmiany flag w pierwszym magazynie nie propagują się. | O | `KM_HouseStore.pas:52-67` |
| 3.8 | **Wiele magazynów**: każdy ma własne liczniki, flagi, oferty i popyt `wtAll`. Dostawy trafiają tam, gdzie wynik oferta-popyt jest najlepszy (koszt, patrz E9); `ValidDelivery` wymaga trasy po drodze od wejścia oferty do wejścia popytu. Zapasy nie przechodzą między magazynami bez `dmTakeOut` (2.6-2.7). | O | `KM_HandLogistics.pas:1217-1226,1587-1590` |
| 3.9 | Skrypty dostają zdarzenie `ProcHouseWareCountChanged` po każdej zmianie licznika. Poza zakresem. | I | `KM_HouseStore.pas:80-81` |
| 3.10 | Kod „cheat pattern" w `ToggleNotAcceptFlag` (specjalny układ flag w SP dodaje 10 sztuk wszystkiego, wymusza wygraną lub porażkę) jest funkcją debug; **nie przenosić**. | I | `KM_HouseStore.pas:166-212` |

## Do przeniesienia do notatki projektowej (pierwsza pętla)

- Magazyn = tablica 28 liczników `uint16` z przycięciem; oferta przy dodaniu, jeden popyt `wtAll` bez zużycia.
- Flaga „nie przyjmuj" = filtr w walidacji pary na popycie; flaga „nie wydawaj" ma sens dopiero od trybu `dmTakeOut`
  i wielu magazynów (pętla 1: może zostać nieużyta, ale pole w stanie i zapisie warto zarezerwować).
- Zniszczenie: zapas przepada, oferty i popyt zdjęte natychmiast; testowalne liczbami (statystyka `WareConsumed`).
- Dziedziczenie flag przy aktywacji nowego magazynu od pierwszego żyjącego.

## Nie zweryfikowano

- Koszt pary oferta-popyt i wybór najbliższego magazynu (E9), faza dostawy do/ze zniszczonego domu (E10/E11).
- Skrypty `AddWareToLast`, układ siatki `SetStock` względem wejścia, kolejność listy domów w `FindHouse`.
- Komunikaty gracza o zniszczeniu domu.
