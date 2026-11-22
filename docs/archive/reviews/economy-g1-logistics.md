# Design review: gospodarka G1, logistyka

Przedmiot: [economy-g1-logistics.md](../../design/economy-g1-logistics.md) (L1–L27, R1–R7, §9–§11); styk: produkcja H1–H7, C2.
Research: E2, E7, E8, E9, E10, E11, E18, pathfinding.md Q3, odstępstwo #31, code-inventory. Kod: `world.cpp:432-474`.

Wynik: **31 keep** (część z poprawkami), **1 replace** (L12), **3 open** (L15, L17, R7).

## 1. Werdykty

| Element | Typ | Werdykt | Uzasadnienie / poprawka |
|---|---|---|---|
| L1–L3 | O/I | keep | Format danych zgodny z regułą „dane w plikach”; `wtAll` jako rodzaj popytu zamiast pseudo-towaru upraszcza `WareId` |
| L4 Oferta z liczników | O/I | keep | Równoważne w G1: `Count = 0` przy `BeingPerformed > 0` (`IsDeleted`, ożywanie z `Count := aCount`) powstaje tylko przez `RemOffer`/`RemAllOffers` (skrypt, `dmTakeOut`, zburzenie; E8 §1), a zburzenie i tak usuwa dom. Przycięcie 65535 bez nadmiarowej oferty to poprawa niewidoczna |
| L5 Popyt z `C = 0` | O | keep + poprawka | Wzór zgodny z E7 §1.2 (`D = In + open + inTransit`). Przy stałym `Z = 5` zachodzi `D ≤ Z`, więc `zmiana < 0` w G1 nie występuje: zrobić z tego `assert`, gałąź kasowania dopiero z L8. **Sprzeczność z H2** produkcji (`deliveryCount`, `demandsClosing`): ujednolicić H2 do `open`/`inTransit` bez `C` |
| L6–L8 | O/I | keep | — |
| L9 `ValidDelivery` | O | keep + poprawka | Odsyłacz „(L20)” przy trasie po drogach jest błędny: ma być R1/R7 |
| L10 | O/I | keep | Remis po slocie puli: Internal, widoczny tylko przy równym koszcie |
| L11 Odległość | O | keep + poprawka | Dopisać: próg `100·max + 41·min < 4000`; długość dokładna = geometria trasy (krok 100/141), **nie** koszt A* (kary R6 +15 i inne zawyżyłyby koszt); tryby: oferta→popyt po drogach, tragarz→oferta najpierw drogi, potem pieszo (E9 §1, E10); `×9/10` z obcięciem |
| L12 Dodatki i szum | O (wzór), I (źródło losu) | **replace** | Patrz §2.1 |
| L13 | I | keep | — |
| L14 Takt | O (#31), I | keep + poprawki | Patrz §2.2 |
| L15 Przebieg | O | **open** | Patrz §3, pyt. 1 |
| L16 | O | keep | — |
| L17 Zlecenie z miejsca | O | **open** | Patrz §3, pyt. 2 |
| L18 Fazy | O | keep | Ścieżka „faza 2, oferta znikła” (E11 §3) w G1 nie zachodzi: rezerwacja chroni sztukę, a zburzenie wyrzuca tragarza (§9). Dopisać jedno zdanie |
| L19 Lepszy cel | O | keep + poprawka | Dopisać przejścia liczników: stary popyt domu `inTransit −1, open +1`, nowy `open −1, inTransit +1`, magazyn bez liczników; rekord dostawy zmienia cel. Kandydaci: ważność ≥ najlepszej dotychczasowej (E9 §3) |
| L20 Porzucenie | O | keep + poprawki | (a) E11 §3: kontrola co tick marszu (`WT:660`), nie tylko na granicach akcji; u nas dopuszczalne „na środku kafla”, ale zapisać to wprost. (b) Koszt nowego celu = wariant `DeliveryFindBestDemand`: od pozycji tragarza, trasa pieszo dozwolona, bez kary magazynu po stronie oferty, **bez reguł 5–8** (więc bez `+20 × In`) (E9 §3) |
| L21 Zwolnienie | I | keep + poprawka | Lepsze niż podwójne `AbandonDelivery`. Nierozstrzygnięte, gdzie żyją rekordy: zalecam `Pool<Delivery>` w `World` (stabilne `EntityId`, iteracja po slotach przy `destroyHouse`, przejęcie L17 = zmiana pola tragarza), tragarz trzyma tylko id. `reservedOut`/`inTransit` są pochodną rekordów: trzymać jako cache z kontrolą debug jak `occupancyMatchesUnits` (`world.cpp:468`) |
| L22–L23 | O | keep | — |
| L24 | O | keep | — |
| L25 Misja | O/I | keep + uwaga | Slot puli = kolejność dodania tylko przy wczytaniu misji; po zburzeniu i ponownym użyciu slotu „pierwszy magazyn” może się różnić od Remake'a (kolejność listy). W G1 bez skutku, notatka G2 musi to rozstrzygnąć (3.6, 3.7 E18) |
| L26–L27 | O | keep | — |
| R1–R3, R5, R6 | O | keep | Zgodne z pathfinding.md Q3 (twarde `tpWalkRoad`, cel bez drogi = `tpWalk`, wypchnięcie = `tpWalk`). R6 (+15) nie weryfikowane w tym przeglądzie |
| R4 | O | keep + poprawka | „Najbliższy kafel sieci” = najniższe `f` A* w kierunku celu (`Route_ReturnToWalkable`), nie najmniejsza odległość euklidesowa |
| R7 Składowe | I | **open** | Patrz §3, pyt. 3 |
| §9 | O | keep | Zgodne z E10 §2, E11 §3 |

## 2. Główne ustalenia

### 2.1 L12: szum z licznika zamiast wspólnego strumienia RNG (replace)

Problem: losowania `Rnd(10)` ze wspólnego RNG symulacji sprzęgają ciąg losów walki, drzew i drwala z liczbą
ocenianych par. Ta liczba zależy od decyzji wewnętrznych (L13 cache, L14 bramka „tylko po zmianie”, dobór 5 najlepszych,
przyszłe indeksy po towarze). Każda optymalizacja logistyki zmienia wtedy przebieg innych systemów, a bramka L14 musi
trafić do zapisu (inaczej gra wczytana wykona dodatkowy przebieg, zużyje losy i rozjedzie się z grą ciągłą).

Propozycja: szum jako funkcja bezstanowa (counter-based RNG, np. SplitMix64)
`hash(seed, tick, slot oferty, slot popytu, sól wywołania) mod 10`; L19 używa innej soli, więc dostaje „nowy szum”.
Rozkład jak `Rnd(10)` (Observable bez zmian). Koszt: jedna funkcja; ryzyko: niskie. Zysk: przebieg logistyki bez
przydziału nie zmienia stanu, więc dodatkowy przebieg jest bezpieczny, flaga L14 nie musi być w zapisie, a cache
L13 można dodać później bez zmiany wyników.

### 2.2 L14: co jest „zmianą”

Upływ czasu sam nie zmienia wyniku: wolny tragarz stoi w `Stay(60)` w miejscu, popyt nie ma zegara (E7 §1.3), szum bez
kandydatów nic nie przydziela. Po przebiegu mogą jednak zostać wolni tragarze i ważne pary, gdy żaden wolny tragarz nie
dojdzie do oferty (E10: para liczy się tylko wtedy). To zmienia się bez zdarzeń z notatki. Pełna lista wyzwalaczy:

| Wyzwalacz | Brak w notatce |
|---|---|
| nowa oferta lub popyt; zwolnienie rezerwacji (L21: porzucenie, śmierć, przejęcie L17) | zwolnienie |
| tragarz staje się wolny (koniec zadania, utrata zadania przez przejęcie, nowy tragarz) | przejęcie, nowy |
| zburzenie domu | tak |
| każda zmiana przechodniości (`TerrainDirty`: ścięcie, wzrost drzewa, dom), nie tylko sieć dróg | tak |

Miejsce w ticku: dziś po jednostkach i pociskach idą komendy, sweep i `m_passability.update` (`world.cpp:441-463`).
Zalecam fazę logistyki **po** aktualizacji przechodniości i R7, przed snapshotem: widzi komendy i teren z tego ticku;
martwe jednostki są już usunięte. Notatka mówi „przed sweepem”, co wymaga pomijania martwych tragarzy i daje teren
sprzed zmian z tego ticku.

Test: ta sama rozgrywka z bramką i z przebiegiem w każdym ticku daje identyczny hash (przypina równoważność #31).

### 2.3 Wydajność 1024×1024

Faza szybka to `oferty × popyty` (tryb ≤ tragarzy) albo `tragarze × pary` (tryb >), a magazyn pasuje do każdej
oferty. Tanie ograniczenie bez zmiany wyniku: kubełki popytu po `WareId` plus popyt magazynu, filtr po składowej R7
przed liczeniem kosztu. Nieudane A* (brak trasy) przeszukuje całą składową; dlatego R7 musi objąć też `tpWalk` (§3).

## 3. Pytania open

| # | Element | Pytanie | Rekomendacja |
|---|---|---|---|
| 1 | L15 | Jak liczyć „możliwe dostawy”, które wybierają tryb przebiegu? E10 (HL:1366-1385): popyt jednorazowy 1 na parę do liczby sztuk oferty, popyt stały wszystkie sztuki; przełożenie na liczniki `open` niezdefiniowane, a tryb decyduje, który tragarz dostaje które zlecenie | Krótki research HL:1366-1385 i wzór na licznikach w notatce. Dopisać też: para liczy się tylko, gdy któryś wolny tragarz dojdzie do oferty; remis tragarzy = niższy slot |
| 2 | L17 | Którą dostawę z domu tragarz przejmuje, gdy jest kilka (kryterium HL:2090-2126), i co robi tragarz, który stracił zadanie (stoi w miejscu `Stay(60)`? myśl?) | Research tych linii; do tego czasu: najtańsza wg L10, tracący = bezczynny w miejscu i wyzwalacz L14 |
| 3 | R7 | Czy pathfinder ma składowe spójności (`WalkConnect`) dla `tpWalk`, czy tylko dla dróg ich brak? Potrzebne do O(1) „tragarz dojdzie do oferty” (L15) i „drwal/pracownik dojdzie” (W1) | Mapa kodu `pathfinder.hpp`/`passability.cpp`; jeśli brak, jedna struktura składowych dla obu trybów, przeliczana z `TerrainDirty` |

## 4. Poprawki do notatki

| Prio | Element | Zmiana |
|---|---|---|
| P1 | L12 | Szum z funkcji `hash(...) mod 10` (§2.1) |
| P1 | L14 | Lista wyzwalaczy z §2.2; faza po `m_passability.update`; zdanie, że przebieg bez przydziału nie zmienia stanu |
| P1 | L5 / H2 | Ujednolicić liczniki popytu w obu notatkach; `zmiana < 0` jako `assert` w G1 |
| P1 | L21 | `Pool<Delivery>` w `World`, liczniki jako cache z kontrolą debug |
| P1 | L15, L17 | Po odpowiedziach na pytania 1–2 |
| P2 | L11 | Próg 4000, długość z geometrii trasy, tryby tras, obcięcie |
| P2 | L19 | Przejścia liczników przy zmianie celu |
| P2 | L20 | Kontrola co tick marszu (na środku kafla); wariant kosztu bez reguł 5–8 |
| P2 | §11 | Testy: równoważność bramki L14 (hash), zmiana celu L19 na liczniki, ratunek do magazynu L20, niezmiennik rekordy = liczniki |
| P3 | L9, R4, L18, L25 | Odsyłacz R1/R7; definicja „najbliższego”; zdanie o fazie 2; uwaga o slotach dla G2 |

## 5. Luki w zakresie G1

Pętla drwal → tartak → magazyn nie potrzebuje niczego z kolumny „Poza G1”: drogi i magazyn z misji są
(`SET_STOCK`, `SET_STREET`), proporcje stałe, flagi i tryby dostawy niepotrzebne, głód cywili nie działa w `sim`.
Brakuje tylko obsługi `ADD_WARE` w `mission_terrain.cpp:151-205`, którą L25 już obejmuje.
