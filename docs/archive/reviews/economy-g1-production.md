# Design review: gospodarka G1, produkcja

Przedmiot: [economy-g1-production.md](../../design/economy-g1-production.md) (wersja nieskomitowana, 2026-10-30). Kryteria:
kontrakt → Rules → Design review. Źródła: E1, E3–E7, E17, terrain-pace §1/§5, code-inventory, ADR-0002 (krok 2,
RNG), ADR-0004 pkt 14. Kod Remake'a nieczytany; nasz kod punktowo.

Wynik: **37 keep, 5 replace, 4 open.**

## 1. Werdykty

| Element | Klas. | Werdykt | Uzasadnienie / propozycja |
|---|---|---|---|
| §1 funkcje spoza oryginału | Obs. | **open** | Kontrakt: wzorcem zachowania jest r16397. Pominięcie zamknięcia domu, punktu ścinki, trybów drwala i „zabierz” to widoczna różnica względem wzorca; research nie potwierdza, że oryginał ich nie miał (E4 Attention zostawia to projektowi). Pytanie do użytkownika (D3) |
| D1, D2, D4–D6 | Obs./Int. | keep | Zgodne z E1 „Źródła kolumn”; receptury i łatki w plikach danych |
| D3 test zgodności | Int. | **replace** | Remake nie czyta towarów z dat (E1:9), więc różnica dat↔JSON w slotach towarów nie jest błędem. Test: twardo tylko `workerType` (Remake czyta go z dat, E1:13); sloty towarów wypisywać jako raport |
| H1–H4 | Obs. | keep | Zgodne z E6 §1.1, E7 §1.2, E5 §2.1 |
| H5 licznik | Obs. | keep + poprawka | „Obecność pracownika” = `House::worker` niepusty, czyli już od rezerwacji W3 (`HasWorker = fWorker <> nil`, E5 §1.2, §2.1–2.2), nie od wejścia |
| H6 „wyczerpany” | Obs. | **replace** | Warunek wg E17 §1.2/§1.4 i E3 §2: zdarzenie, gdy wybrano ścinkę i `CanFindTree` (drzewa **wszystkich** stadiów w zasięgu) jest fałszem; młode drzewa blokują komunikat. W trybie mieszanym przy n=0 i p>0 drwal sadzi, więc komunikat padnie praktycznie tylko przy braku drzew i miejsc |
| H7 zapis | Int. | keep + poprawka | Dopisać pola `Unit` (dom, `insideHouse`, nowa alternatywa `UnitTask`) do listy zmian zapisu/hasha |
| W1, W3–W5, W7–W8 | Obs./Int. | keep | Zgodne z E5 §1, §2.7, §3. W1 i W5: „trasa istnieje” przez `walk_connect.hpp` (O(1)), nie A* |
| W2 remis | Int. (wyciek) | keep + poprawka | `Pool` zwalnia sloty LIFO (`pool.hpp:23`), więc niższy slot ≠ kolejność dodania już po pierwszym zniszczeniu domu. Wyciek tylko przy równym kwadracie odległości; akceptowalny, ale zapisać to wprost i wrócić w G2 (budowa gracza). Tańsza alternatywa przy potrzebie: licznik kolejności utworzenia w `House` (+4 B, zapis). Doprecyzować zaokrąglenie pozycji idącej jednostki (E5 §1.4) |
| W6 jednostka w domu | Int./Obs. | **open** | Brakuje: (a) wyjście, gdy kafel pod wejściem zajęty; (b) zniszczenie domu w trakcie akcji wejścia/wyjścia; (c) pole „dom jednostki” (P1 go używa, notatka go nie definiuje) i inwariant `house.worker == u ⇔ u.home == house` |
| W9 cywile a walka | Obs. | keep | Potwierdzone: `combat_detect.cpp:147-158` (pula cywili, gdy brak wojowników), `unit_walk.cpp:292` (bez grupy brak szukania). Dodać: `insideHouse` wykluczony z detekcji |
| C1 bramka | Obs. | **replace** | Kolejność wg E3 §2: najpierw plan (dla drwala T3: przy ≥ 5 pniach sadzenie, plan bez produktu), potem bramka na **produktach planu**. Obecne brzmienie „wyjście każdego produktu < 5” zatrzymuje drwala przy 5 pniach, wbrew T3 i §10 |
| C2 tartak | Obs. | keep | Wzór zgodny z E4 §1 (faza 9 `T0−1`, 10–11 `Ti−2`, skok 1 = `T0+T1+T2−4`); dopisać warunek ważności `T0≥2, T1≥3, T2≥3` |
| C3 drwal ścinka | Obs. | keep + poprawka | Dopisać fazę 2 (1 tick) i fazę 3 (pauza 1 tick) przed pracą (E4 §1) |
| C4 sadzenie | Obs. | keep + pytanie | „Jak C3” sugeruje 10 ticków przed efektem; E3 §1.2 mówi „brak”, E4 faza 5 „drwal 10”. Rozstrzygnąć i zapisać |
| C5, C6 | Obs. | keep | Zgodne z E4 §3 |
| C7 losowość | Int. | **replace** | ADR-0002 wymaga `RngKey{seed, domain, salt, subject, nonce}` per losowanie. Określić: domena „praca”, `subject` = id jednostki, `nonce` = tick, `salt` = cel (T3 wybór, T4 pozycja, T5 gatunek, ponowny wybór C5). Bez tego ryzyko duplikatu klucza w jednym ticku |
| T1 metryka | Obs. | keep | `100·max + 41·min ≤ 100·r` równoważne: równość możliwa tylko przy `min = 0` (min < 100), gdzie float jest dokładny |
| T2, T5, T6 | Obs. | keep | Zgodne z E17 §1.2, §1.5, §2.2, §2.4. T2: dojście przez `walk_connect` |
| T3 | Obs. | keep + poprawka | `rand(15n+p) < 15n` ≡ `n/(n+p/15)`, poprawne (n=0 → sadzi). Dopisać: p = pnie + puste (obie warstwy, E17 §1.4); co przy ≥ 5 pniach i braku miejsc (postój C1 bez komunikatu?) |
| T4 | Obs. (rozkład) | keep + poprawka | Odległość liczona od punktu stania drwala, nie od drzewa (E17 §1.4). Nazwać technikę: `isqrt` z `distSq` w stałym przecinku |
| T7 wzrost | Int. | **replace** | Kierunek zgodny z ADR-0002 (harmonogram O(aktywne)), ale kolejka `(tick, idx)` jest zbędna: faza `idx mod 200` jest stała, więc wystarczy **koło 200 kubełków** (timing wheel), kubełek `t mod 200` z indeksami rosnąco. O(1), bez kopca i nieaktualnych wpisów, odtwarzalne z `TreeAge` przy wczytaniu, wspólne z polami G3. Zmiana stadium przez `TerrainDirty`, gdy zmienia się przejezdność |
| T8 drzewa z mapy | Obs. | **open** | Już TODO. Dodać: Age3 i Full bywają tym samym obiektem (E17 §2.3); reguła wczytania musi rozstrzygać ten przypadek |
| T9 | Int. | keep + poprawka | Zapis: rzadka mapa `idx → TreeAge` posortowana; koło T7 pochodne (nie zapisywać) |
| P1–P4 | Obs./Int. | keep | Zgodne z E4 §3, E5 §3.8–3.9 |
| P5 śmierć pracownika | Obs. | **open** | „Dom `Empty`” bez źródła w researchu. Brak przypadków: śmierć w drodze do domu po rezerwacji (W3), jednostka w akcji wejścia/wyjścia |
| §9, §10 | — | keep + poprawka | §10: liczby z E1 §2 jako oczekiwania (tartak 306 ticków od pnia do desek, odpoczynek 49, 2 deski) i test pełnego okresu cyklu (z `Stay(0)` startu zadania, E4 §0) |

## 2. Ukryte sprzężenia

| Sprzężenie | Skutek | Zachowanie efektu |
|---|---|---|
| Slot puli ↔ remis W2/W3 | inny wybór domu przy równej odległości po zniszczeniu | licznik utworzenia, jeśli G2 to pokaże |
| Model push w `destroyHouse` (P3) vs pull Remake'a (co tick w `UpdateState`) | różnica ≤ 1 tick, niewidoczna | keep |
| Zdarzenie upadku → render | po wczytaniu w trakcie upadku animacja ginie (kosmetyka) | render liczy klatkę z ticku startu, jeśli to przeszkadza |

## 3. Poprawki do notatki

| Prio | Element | Zmiana |
|---|---|---|
| wysoki | C1 | kolejność plan → bramka na produktach planu (drwal przy 5 pniach sadzi) |
| wysoki | C7 | schemat `RngKey` per losowanie |
| wysoki | H6 | warunek `CanFindTree` (wszystkie stadia) i tylko przy wybranej ścince |
| średni | D3 | twardo tylko `workerType`; sloty towarów jako raport |
| średni | T7, T9 | koło 200 kubełków; zapis tylko `TreeAge` rzadko; `TerrainDirty` przy zmianie stadium |
| średni | W6, P5 | pole domu jednostki z inwariantem; przypadki wejścia/wyjścia |
| niski | C3, C4, T3, T4, H5, H7, W2, §10 | jak w tabeli 1 |

## 4. Pytania open

1. §1: czy pominięcie funkcji Remake'a (r16397 = wzorzec) wymaga decyzji użytkownika jako odstępstwo? Rekomendacja: zapytać; research nie dowodzi, że oryginał ich nie miał.
2. W6: co robi wychodzący, gdy kafel pod wejściem jest zajęty; co przy zniszczeniu domu w trakcie wejścia (research E4/E5 nie sprawdził czasu ani zachowania akcji).
3. C4: czy sadzenie ma 10 ticków czekania przed efektem (E3 vs E4).
4. T8: `TreeAge` drzew z mapy, w tym obiekty wspólne Age3/Full.
5. P5: stan domu po śmierci pracownika (źródło).
6. E1:94 („drwal przestaje przy pełnym wyjściu”) przeczy E3/E4/E17 („sadzi”); poprawić E1 albo potwierdzić.
