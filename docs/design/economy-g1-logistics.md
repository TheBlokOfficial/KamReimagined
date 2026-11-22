# Notatka projektowa: gospodarka G1, logistyka

Status: wejście do ADR-0015 (przyjęty 2026-10-30); decyzje są w ADR-ze.

Sektor G1 fazy 3 ([roadmapa](../roadmap.md), „Bieżący etap”). Ta notatka: towary, oferty i popyt, koszt pary,
przydział tragarzy, zadanie dostawy, magazyn, trasy cywilów po drogach. Dom z wejściami i wyjściami, pracownik i cykl
pracy: [economy-g1-production.md](economy-g1-production.md) (odsyłacze `H1`, `C1` itd. dotyczą tamtej notatki).

Źródła: research [E2](../research/kam-remake/economy-wares.md), [E6](../research/kam-remake/economy-house-wares.md),
[E7](../research/kam-remake/economy-house-demand.md), [E8](../research/kam-remake/economy-logistics-offers.md),
[E9](../research/kam-remake/economy-logistics-cost.md), [E10](../research/kam-remake/economy-logistics-assign.md),
[E11](../research/kam-remake/economy-delivery-task.md), [E18](../research/kam-remake/economy-store.md),
[pathfinding.md](../research/kam-remake/pathfinding.md) Q3; [odstępstwo #31](deviations.md); stan kodu:
[code-inventory.md](../archive/recon/economy-recon/code-inventory.md). Tick = 100 ms.

## 1. Zakres

| W G1 | Poza G1 (sektor) |
|---|---|
| rejestr 28 towarów | ceny rynkowe i rynek (G3, E22) |
| oferty z wyjść domów i z magazynu; popyt wejść domów i stały popyt magazynu | popyt budowy i budowniczych (G2), jedzenie dla żołnierzy, karczma, szkoła, koszary |
| koszt pary, przydział, zadanie dostawy do ukończonego domu | dostawa na plac budowy i do jednostki (G2 i później) |
| magazyn: liczniki, towary startowe z misji, panel z licznikami | flagi magazynu „nie przyjmuj” i „nie wydawaj”, tryby dostawy domu |
| proporcje dystrybucji jako stała 5 | strona proporcji w UI (E24) |
| trasy cywilów po drogach z misji | budowa dróg przez gracza (G2) |

## 2. Towary

| # | Element | Projekt | Typ |
|---|---|---|---|
| L1 | Rejestr | Plik danych `assets_src/wares/wares.json`: 28 towarów w kolejności id 0–27 z E2 §1, indeks nazwy `30 + id`, ikona `351 + id`, grupy jedzenie i uzbrojenie. Pseudo-towary `wtAll`/`wtWarfare`/`wtFood` nie są towarami: popyt „dowolny towar” to osobny rodzaj popytu (L6) | Observable (kolejność, ikony, nazwy), Internal (format) |
| L2 | Typ w `sim` | `WareId` (u8, 0–27), bez wartości „brak” w tablicach; brak towaru tam, gdzie trzeba, przez `std::optional` | Internal |
| L3 | Ceny | Poza G1; wzory z E2 §2 wejdą razem z rynkiem | — |

## 3. Oferty i popyt

Remake trzyma listy ofert i popytu z licznikami rezerwacji i znacznikami „do usunięcia” (E8 §1). Projekt wylicza je
z liczników domu i rekordów dostaw; obserwowalnie to te same sztuki, bez drugiej księgowości do synchronizacji.

| # | Element | Projekt | Typ |
|---|---|---|---|
| L4 | Oferta | Dostępne sztuki slotu wyjścia = `wareOut[slot] − reservedOut[slot]`; magazyn: `stock[w] − reserved[w]`. Oferta powstaje w chwili dodania do wyjścia (E6 §1.3), znika, gdy dostępnych 0. Wejście zwykłego domu nie jest ofertą (E8 §1) | Observable (kiedy dostępna), Internal (wyliczenie) |
| L5 | Popyt domu | Per slot wejścia liczniki `open` (niepodjęte) i `inTransit` (przydzielone). Przeliczenie po każdej zmianie wejścia (E7 §1.3) wzorem E7 §1.2 z `C = 0`: `zmiana = min(5 − (open + inTransit), Z − (In + open + inTransit))`, `Z = 5`; `zmiana > 0` dodaje do `open`. `zmiana < 0` występuje już w G1 (towary z misji `ADD_WARE` na wejście domu z `open = 5`) i kasuje tylko niepodjęty popyt: `open −= min(open, −zmiana)`; `inTransit` się tu nie zmienia (sesja 60). Zużycie wejścia przy starcie cyklu (C2): popyt na 1 sztukę, gdy jest miejsce do `Z` | Observable |
| L6 | Popyt magazynu | Stały, „dowolny towar”, bez limitu sztuk i tragarzy naraz (E8 §3, E18 1.8) | Observable |
| L7 | Ważność | Wszystkie popyty G1 mają ważność `Norm`; pole ważności istnieje od G1 (budowa dostanie `High4` w G2) | Observable |
| L8 | `C` (zamknięcia) | Potrzebne dopiero przy obniżaniu proporcji (E24); G1 bez pola, dodane razem z UI proporcji | Internal |
| L9 | Ważność pary (`ValidDelivery`) | G1 sprawdza: równy towar lub popyt magazynu; trasa po drogach między kaflami pod wejściami (R1, R7); odbiorca ukończony i niezniszczony; nadawca ma dostępną sztukę; zakaz dom → ten sam dom; zakaz magazyn → magazyn (E8 §2, warunki 1–3, 6, 7) | Observable |

## 4. Koszt pary

| # | Element | Projekt | Typ |
|---|---|---|---|
| L10 | Wzór | `koszt = tragarz→oferta + oferta→popyt + dodatki` (E9 §1). Kolejność: wyższa ważność, potem niższy koszt; remis: niższy slot puli domu oferty, potem popytu | Observable (wzór), Internal (remis) |
| L11 | Odległość | Szybka: `max + 0,41 × min` dla wszystkich par; dokładna dla 5 najlepszych, gdy kandydatów > 1: przy `d < 40` długość trasy A* × 0,9, inaczej `d` (E9 §1). Liczby stałoprzecinkowe ×100: próg `100·max + 41·min < 4000`, `× 9 / 10` z obcięciem. Długość dokładna = geometria trasy (krok prosty 100, ukośny 141), nie koszt A* (kary jak R6 jej nie zawyżają). Tryby tras: oferta → popyt tylko po drogach; tragarz → oferta najpierw po drogach, przy braku pieszo (E9 §1, E10 §1) | Observable |
| L12 | Dodatki G1 | `+ Rnd(10)` dla ukończonego domu (szum przy proporcji 5 wynosi `Rnd(1) = 0`); `+1000` dla popytu magazynu i dla oferty z magazynu; `+ 20 × sztuki tego towaru w domu-odbiorcy` (E9 §2, reguły 1, 3, 4, 5); dokładna faza nie losuje ponownie. Szum z bezstanowego klucza RNG z ADR-0002 (`RngKey`): domena „logistyka”, `subject` = sloty domu oferty i domu popytu, `nonce` = tick, `salt` = rodzaj wywołania (przebieg L15, lepszy cel L19, nowy cel L20). Liczba ocenianych par nie zmienia więc losów innych systemów, a przebieg bez przydziału nie zmienia stanu | Observable (rozkład), Internal (źródło losu) |
| L13 | Pamięć podręczna | Bez cache kosztów dokładnych (Remake: 50 i 30 ticków); dodać, gdy pomiar pokaże koszt | Internal |

## 5. Przydział

| # | Element | Projekt | Typ |
|---|---|---|---|
| L14 | Takt | Logistyka każdego gracza w każdym ticku, przebieg tylko po zmianie ([odstępstwo #31](deviations.md)). Zmiana: nowa oferta lub popyt; zwolnienie rezerwacji (porzucenie, śmierć, przejęcie L17); tragarz staje się wolny (koniec zadania, utrata przez przejęcie, nowy tragarz); zniszczenie domu; każda zmiana przechodniości (`TerrainDirty`). Sam upływ czasu nie zmienia wyniku, a przebieg bez przydziału nie zmienia stanu (L12), więc flaga „do przeliczenia” nie trafia do zapisu. Faza ticku po aktualizacji przechodniości i składowych (`m_passability.update`, `world.cpp:458-463`), przed snapshotem | Observable (#31), Internal (miejsce w ticku) |
| L15 | Przebieg | Gdy możliwych dostaw więcej niż wolnych tragarzy: każdy wolny tragarz w kolejności slotów puli bierze najlepsze dla siebie zlecenie; w przeciwnym razie tyle iteracji, ile dostaw: najlepsza para, potem najtańszy tragarz do oferty (remis: niższy slot). Para liczy się tylko, gdy któryś wolny tragarz dojdzie do domu oferty (test składowych R7). Najwyżej `min(wolni, możliwe dostawy)` zleceń (E10 §1). Możliwe dostawy: zachłannie po ofertach (sloty domów, potem towar) i ważnych popytach w kolejności slotów: popyt domu bierze `min(pozostałe sztuki oferty, jego niewzięte open)`, popyt magazynu bierze wszystkie pozostałe sztuki oferty (`KM_HandLogistics.pas:1360-1387`) | Observable |
| L16 | Wolny tragarz | Bez zadania; bezczynny stoi `Stay(60)` i jest wolny przez cały postój (E10 §1). Tragarz w domu liczony od kafla pod wejściem | Observable |
| L17 | Zlecenie z miejsca | Po oddaniu towaru do domu tragarz bierze od razu zlecenie wychodzące z tego domu (start od postoju w środku); brak: może przejąć dostawę z tego domu, której tragarz jeszcze idzie po towar. Wybór spośród takich dostaw: najwyższa ważność popytu, potem najniższy koszt szybki z nowym tragarzem (`KM_HandLogistics.pas:2090-2125`). Tragarz, który stracił zadanie, jest wolny w miejscu, w którym stoi (L16, L23) i wyzwala przebieg L14 (E10 §1) | Observable |

## 6. Zadanie dostawy

Nowa alternatywa `UnitTask` z rekordem dostawy (źródło, towar, cel). Fazy dom → dom według E11 §1; czasy wejścia
i wyjścia przez drzwi z prędkości jednostki (dane `unit.dat`, przypięte testem jak D5 notatki produkcji).

| # | Element | Projekt | Typ |
|---|---|---|---|
| L18 | Fazy | marsz pod drzwi źródła → wejście → 5 ticków (na starcie: kontrola oferty, lepszy cel, zdjęcie towaru) → wyjście z towarem → marsz pod drzwi celu → wejście → 5 ticków → oddanie (`In += 1`, `inTransit −= 1`, przeliczenie L5) (E11 §1). Ścieżka „oferta znikła po wejściu” (E11 §3) w G1 nie zachodzi: rezerwacja chroni sztukę, a zniszczenie źródła kończy zadanie (§9) | Observable |
| L19 | Lepszy cel przy odbiorze | Ponowna ocena popytów tego towaru o ważności ≥ najlepszej dotychczasowej, stary popyt z nowym szumem, bez tragarza w koszcie (E9 §3, `CheckForBetterDemand`). Zmiana celu: stary popyt domu `inTransit −1, open +1`, nowy `open −1, inTransit +1` (magazyn bez liczników); rekord dostawy zmienia cel | Observable |
| L20 | Porzucenie | Kontrola co tick marszu na środku kafla i na granicach akcji, tylko gdy tragarz jest widoczny, do fazy oddania (E11 §3). Przed zabraniem: koniec zadania, towar zostaje. Z towarem: nowy cel (inny popyt → magazyn → dowolny niezniszczony magazyn), postój 5 ticków z myślą `?`, marsz z miejsca; brak celu: towar przepada. Koszt nowego celu (`DeliveryFindBestDemand`): od pozycji tragarza, trasa pieszo dozwolona, bez kary magazynu po stronie oferty, bez reguł 5–8, czyli bez `+20 × In` (E9 §3) | Observable |
| L21 | Rekordy dostaw | `Pool<Delivery>` w `World` (stabilne `EntityId`: źródło, towar, cel, tragarz); tragarz trzyma tylko id rekordu, przejęcie L17 zmienia pole tragarza. Rekord zwalnia rezerwacje dokładnie raz, w jednym miejscu: oddanie, porzucenie, śmierć, zniszczenie domu (zastępuje podwójne `AbandonDelivery` Remake'a, E11 §3). `reservedOut`, `reserved` i `inTransit` to pochodne rekordów trzymane jako cache, z kontrolą zgodności w buildzie debug (wzór: `occupancyMatchesUnits`, `world.cpp:468`) | Internal |
| L22 | Śmierć tragarza | Towar w rękach przepada; rezerwacje zwolnione (L21) | Observable |
| L23 | Bez zlecenia | Wyjście pod drzwi, `Stay(60)`, myśl `?` z szansą ok. 50% (E11 §1); nie wraca do domu | Observable |

## 7. Magazyn

| # | Element | Projekt | Typ |
|---|---|---|---|
| L24 | Stan | `stock[28]` (u16, dodawanie przycięte do 65535) w stanie domu typu magazyn; `reserved[28]` dla ofert (E18 §1) | Observable |
| L25 | Misja | `ADD_WARE` do pierwszego magazynu gracza, `ADD_WARE_TO_SECOND` do drugiego; ilość `−1` lub > 65535 = 65535 (E18 1.9). Pierwszy magazyn = najniższy slot puli wśród żyjących magazynów gracza; przy wczytaniu misji to kolejność dodania, po zniszczeniu i ponownym użyciu slotu może się różnić od Remake'a — rozstrzyga notatka G2 (E18 3.6, 3.7) | Observable (ilości), Internal (kolejność) |
| L26 | Zniszczenie | Cały zapas przepada; dostawy do magazynu w drodze szukają nowego celu (L20), z magazynu przed odbiorem kończą się (E18 §3) | Observable |
| L27 | Panel | 28 ikon towarów w rzędach po 5, licznik pod ikoną, `-` przy 0, od 10000 skrót `10k` (E18 1.5); bez przełączania flag w G1 | Observable |

## 8. Trasy cywilów

Reguły z [pathfinding.md](../research/kam-remake/pathfinding.md) Q3, Observable:

| # | Reguła | Projekt |
|---|---|---|
| R1 | Cywile poza budowniczym chodzą tylko po kaflach z drogą (twarde ograniczenie, nie koszt) | Tryb przechodniości „tylko droga” w pathfinderze (`RouteGoal`/maska) |
| R2 | Drwal w cyklu pracy (także powrót) chodzi po całym terenie | Zadanie pracy wybiera tryb „pieszo” |
| R3 | Cel bez drogi: cała trasa pieszo | Wybór trybu przy starcie marszu |
| R4 | Start poza siecią dróg celu: najpierw pieszo do najbliższego kafla tej sieci, potem po drogach | Dwuodcinkowa trasa; „najbliższy” = kafel sieci o najniższym `f` A* w kierunku celu (`Route_ReturnToWalkable`), nie najmniejsza odległość |
| R5 | Cywil wypchnięty lub omijający pracującą jednostkę może zejść z drogi | Tryb „pieszo” dla kroku omijania |
| R6 | Tragarz omija na drodze także idące jednostki (kara +15) | Kara kosztu kafla jak w `pathfinding.md` |
| R7 | Spójność sieci dróg | Nowa wartość `Passability::WalkRoad` w istniejącym `PassabilityCache` (`passability.hpp:17`, `walk_connect.hpp`): flaga kafla z nakładki drogi, składowe `WalkConnect` liczone tym samym kodem co dla `Walk`, przeliczane z `TerrainDirty`. Test łączności L9, L15, R4 i W1 w O(1), także przed nieudanym A* |

Kara `offRoad = 25` z `movement.json` dotyczy trybu omijania, nie tras cywilów (pathfinding.md).

## 9. Zniszczenie domu a logistyka

| Zdarzenie | Skutek |
|---|---|
| Dom-źródło zniszczony, tragarz idzie po towar | koniec zadania, rezerwacje zwolnione (E10 §2) |
| Dom-cel zniszczony, tragarz niesie towar | nowy cel (L20) |
| Dom zniszczony z towarami | wejścia, wyjścia i popyt znikają razem z domem; tragarz w środku pojawia się przed wejściem jak pracownik (P2 notatki produkcji) |

## 10. Rozstrzygnięte pytania z sesji 55

| Pytanie | Rozstrzygnięcie |
|---|---|
| Takt logistyki | Odstępstwo #31 (L14) |
| Podwójne `AbandonDelivery` przy braku magazynu | L21: jedno, idempotentne zwolnienie rekordu dostawy |
| `PickOrder` przed walidacją | Nie dotyczy G1 (notatka produkcji §8) |

## 11. Testy do przypięcia

| Test | Oczekiwanie (źródło) |
|---|---|
| Popyt tartaku | pusty tartak: 5 sztuk popytu; po zużyciu pnia popyt na 1 (E7 §1.3) |
| Magazyn ostatecznością | pień z drwala trafia do tartaku przed magazynem przy porównywalnej odległości (+1000, E9 §2) |
| Przydział | 1 zlecenie na tragarza w przebiegu; tragarz najbliższy ofercie (E10 §1) |
| Zlecenie z miejsca | tragarz po oddaniu pnia do tartaku zabiera deski bez wyjścia (E10 §1) |
| Fazy dostawy | postoje 5 ticków w źródle i celu; towar znika ze źródła na starcie postoju (E11 §1) |
| Utrata towaru | brak magazynu i celu: towar przepada; rezerwacje zwolnione raz (E11 §3, L21) |
| Drogi | tragarz nie schodzi z drogi; para bez połączenia drogą nieważna (pathfinding.md Q3, E8 §2) |
| Misja | `ADD_WARE` trafia do pierwszego magazynu, przycięcie do 65535 (E18 1.9) |
| Determinizm | ten sam seed i komendy → ten sam hash w pętli z kilkoma tragarzami |
| Bramka L14 | ta sama rozgrywka z przebiegiem tylko po zmianie i z przebiegiem w każdym ticku → identyczny hash |
| Zmiana celu | L19: liczniki starego i nowego popytu po przełożeniu rezerwacji |
| Ratunek | L20: zniszczony cel, tragarz z towarem idzie do magazynu |
| Niezmiennik | liczniki `reservedOut`/`reserved`/`inTransit` równe sumom z rekordów L21 |

## 12. Otwarte

- Flagi magazynu „nie przyjmuj”: poza G1; czy były w oryginale KaM — razem z pytaniem §1 notatki produkcji.
- Kolejność listy tragarzy przy niedoborze (E10): przyjęto kolejność slotów puli; Remake nie sprawdzony.
- Kolejność kandydatów przy równym koszcie w Remake'u nie sprawdzona (E9); przyjęto L10.
