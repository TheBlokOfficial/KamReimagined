# ADR-0015: Gospodarka G1: dom z towarami, cykl pracy, drzewa i logistyka tragarzy

- **Status:** Accepted
- **Data:** 2026-10-30
- **Decyduje:** orkiestrator (zob. [kontrakt](../../.claude/heliotrop/contract.md), sekcja User decisions)

## Kontekst
Sektor G1 fazy 3 to pierwsza pętla gospodarki: drwal → tartak → magazyn z tragarzem, domy gotowe z misji, bez budowy.
Zachowanie widoczne dla gracza (liczby, czasy, kolejność zdarzeń) opisują notatki projektowe
[economy-g1-production.md](../design/economy-g1-production.md) i
[economy-g1-logistics.md](../design/economy-g1-logistics.md), po poprawkach z przeglądów
[reviews/economy-g1-production.md](../archive/reviews/economy-g1-production.md) i
[reviews/economy-g1-logistics.md](../archive/reviews/economy-g1-logistics.md). Notatki są specyfikacją zachowania; ten
ADR wiąże wybory wewnętrzne, które rozchodzą się po modułach i zapisie. Odsyłacze `D1`, `L5` itd. wskazują elementy
notatek.

## Decyzja

1. **Zakres G1:** domy drwala, tartaku i magazynu; pracownik zajmuje dom; cykl ścinania, sadzenia i tartaku; wzrost
   posadzonych drzew; tragarze dom → dom i dom ↔ magazyn; trasy cywilów po drogach z misji; panel domu z towarami
   i panel magazynu. Bez budowy, głodu, zamówień, proporcji w UI, trybów dostawy, flag magazynu i funkcji Remake'a
   wymienionych w §1 notatki produkcji.
2. **Dane** (D1–D6, L1): towary w `assets_src/wares/wares.json` (28 pozycji w kolejności oryginału); wejścia, wyjścia
   i typ pracownika domu w `assets_src/houses/houses.json`; koszty, `ResProductionX`, `WorkerRest` i klatki animacji
   domu z `houses.dat` przez istniejący importer, łatki Remake'a jako nadpisania w JSON; receptury cyklu w osobnym
   pliku danych. Test na prawdziwych danych porównuje `workerType` z dat z JSON.
3. **Stan domu** (H1–H7, L24): `House` dostaje sloty `wareIn[4]`/`wareOut[4]`, liczniki popytu `open`/`inTransit`
   per slot wejścia, `worker`, stan pracy `Empty/Idle/Work`, licznik „nieobsadzony” i flagę „wyczerpany”; magazyn
   ma `stock[28]` (u16, przycięcie do 65535). `WareId` to u8 0–27; „dowolny towar” jest rodzajem popytu, nie towarem.
4. **Jednostka i dom** (W6): `Unit::home` z inwariantem `house.worker == u ⇔ u.home == house` oraz
   `Unit::insideHouse`; jednostka w domu nie zajmuje kafla i nie podlega wykrywaniu walki. Cywile nigdy nie należą do
   grup (W9).
5. **Zadania jednostek:** nowe alternatywy `UnitTask` dopisane na końcu wariantu: dojście do domu, praca, dostawa.
   Cykl pracy i dostawy to jawny automat stanów z licznikiem ticków do końca kroku; czasy według notatek (C2–C4,
   L18), nie numeracja faz Remake'a.
6. **Losowość:** każde losowanie gospodarki używa bezstanowego klucza `RngKey` z
   [ADR-0002](0002-simulation-core.md): domena „praca” (`subject` = jednostka) i „logistyka” (`subject` = sloty domów
   pary), `nonce` = tick, `salt` = cel losowania (C7, L12). Liczba ocenianych par ani dodatkowy przebieg logistyki nie
   zmieniają losów innych systemów.
7. **Drzewa** (T6–T9): `TreeAge` w rzadkiej, posortowanej mapie `idx kafla → wiek` (zapis i hash); wzrost przez koło
   200 kubełków po fazie `idx mod 200`, odtwarzane przy wczytaniu, nie zapisywane. Ścięcie zamienia obiekt na pień
   od razu i emituje zdarzenie; animacja upadku jest tylko w render.
8. **Model logistyki** (L4–L9, L21): oferty i popyt są wyliczane z liczników domów i z rekordów dostaw, bez list
   ofert i popytu. Rekordy w `Pool<Delivery>` w `World`; tragarz trzyma id rekordu; rezerwacje zwalniane dokładnie
   raz. Liczniki rezerwacji to cache rekordów z kontrolą zgodności w buildzie debug.
9. **Koszt i przydział** (L10–L17): koszt stałoprzecinkowy ×100, faza szybka dla wszystkich par i dokładna (A*) dla
   5 najlepszych, bez cache kosztów. Remisy po slotach puli. Logistyka każdego gracza w każdym ticku, przebieg tylko
   po zmianie z listy L14 ([odstępstwo #31](../design/deviations.md)); flaga zmiany nie trafia do zapisu.
10. **Kolejność w ticku:** wzrost drzew w fazie terenu ([ADR-0002](0002-simulation-core.md) krok 2); zadania
    pracowników i tragarzy w fazie jednostek; liczniki domów w fazie budynków po jednostkach (krok 4). Logistyka nie
    w kroku 4, lecz po komendach, sweepie i `m_passability.update` z przeliczeniem składowych, przed snapshotem: widzi
    teren i komendy z tego ticku i nie musi pomijać usuniętych jednostek. Rozstrzyga to Q-T4 ADR-0002 (kadencja:
    odstępstwo #31).
11. **Drogi** (R1–R7): nowa wartość `Passability::WalkRoad` w istniejącym `PassabilityCache`, składowe `WalkConnect`
    tym samym kodem co dla `Walk`, przeliczane z `TerrainDirty`. Testy łączności (dom pracy, para dostawy, tragarz →
    oferta) w O(1) przed A*. Tryb trasy cywila wybiera zadanie (droga albo pieszo, R1–R5).
12. **Zapis:** nowe pola `House`, `Unit`, `Terrain` i pula dostaw w `visit` i `hashState`; bump `kWorldSaveVersion`
    bez migracji.

## Rozważone alternatywy

| Opcja | Dlaczego nie |
|---|---|
| Listy ofert i popytu jak w Remake'u (`Count`, `BeingPerformed`, `IsDeleted`) | Druga księgowość obok liczników domu, którą trzeba synchronizować; w G1 obserwowalnie równoważne wyliczaniu (przegląd logistyki, L4–L5) |
| Szum kosztu ze wspólnego strumienia RNG | Liczba ocenianych par (cache, bramka zmian, dobór 5 najlepszych) przestawiałaby losy walki i drzew; bramka musiałaby trafić do zapisu |
| Takt logistyki `tick mod liczba_rąk` | Reakcja gospodarki zależy od liczby graczy; odrzucone przez użytkownika (odstępstwo #31) |
| Skan terenu co 200. kafel albo kolejka priorytetowa `(tick, kafel)` | Skan kosztuje O(kafli mapy) na tick; faza kafla jest stała, więc koło kubełków daje O(1) bez kopca |
| Osobna struktura spójności sieci dróg | `PassabilityCache` i `WalkConnect` już liczą składowe per przechodniość |
| Numery faz zadań Remake'a ze skokami | Czasy zależą od skoków o 1 tick; jawny stan z licznikiem jest czytelniejszy, a liczby przypinają testy |

## Konsekwencje

- **Zyskujemy:** pętla G1 z liczbami oryginału, deterministyczna i niezależna od kolejności optymalizacji logistyki;
  koszt wzrostu i łączności proporcjonalny do aktywnych obiektów.
- **Tracimy:** stare zapisy przestają się wczytywać (bump wersji). Remisy rozstrzygane slotem puli mogą się różnić od
  Remake'a po zniszczeniu i ponownym użyciu slotu (W2, L25); do rozstrzygnięcia w G2.
- **Dalej:** mapa kodu G1 i lista wycinków implementacji w roadmapie. Testy z §10 notatki produkcji i §11 notatki
  logistyki są częścią definicji ukończenia wycinków.
- **Otwarte (TODO):**
  - funkcje Remake'a spoza oryginału KaM (dom zamknięty dla pracownika, punkt ścinki i tryby drwala, tryb „zabierz”,
    flagi magazynu): decyzja użytkownika, czy wchodzą później i czy są odstępstwem;
  - kolejność listy tragarzy i remisy kosztu w Remake'u niesprawdzone (przyjęto sloty puli);
  - statystyki obrony i HP cywili w `units.json` (mapa kodu).
