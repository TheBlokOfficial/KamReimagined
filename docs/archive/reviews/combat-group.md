# Przegląd: walka, część oddziałowa (E12–E15, §4, Q4/Q6/Q9–Q11)

Źródła: [combat.md](../../design/combat.md) §1–2, E1, E12–E15, §4, §7–8; research G ([combat-group.md](../../research/kam-remake/combat-group.md)),
H ([combat-house-attack.md](../../research/kam-remake/combat-house-attack.md)); ADR-0009 pkt 1, 6, 7; ADR-0007 pkt 1–2;
`src/sim/include/kr/sim/unit.hpp:71-81`.

## 1. Werdykty

| Element | Klasa | Werdykt | Ustalenie / propozycja (koszt, ryzyko) | Co przypiąć testem |
|---|---|---|---|---|
| E12 oddział w walce | O (+I: predykaty) | keep, 1 poprawka | `memberInFight`: „przeciwnik żywy wojownik” → „wojownik bez `DieTask`/`VanishTask`” (G §4.1 „nie umiera”); zwłoki zostają w puli (§6 ADR-0002 pkt 6), więc „żywy” jest dwuznaczny. Koszt: jedno słowo. | C52–C57 bez zmian. C56 „wygrywa ostatni” nie wynika z G §4.5 (raport mówi tylko „`OrderFight(napastnik)` dla każdego w zasięgu”): oznaczyć jako wniosek do potwierdzenia albo usunąć z testu |
| E13 rozkaz ataku jednostki | O | **replace** (uzupełnienie) | (a) brak `Halt` w trakcie `AttackUnit`/`AttackHouse`/`Storm`: Remake robi `OrderWalk(dowódca.next)`, nie postój na `orderTile` (G §1.2 ost. punkt, §2.3 `Halt`, U:1502-1508) → dopisać wiersz „`Halt` przy `orderTileSet` fałsz lub `order ∈ {AttackUnit, AttackHouse}` → marsz na `next` dowódcy”. (b) Ranged: brak Hungarian przed `GetMemberLocExact` i reguły „w zasięgu → stanowisko = kafel dowódcy” (G §1.3 w. 1, 3) → dopisać. (c) `clearOffenders gdy bramka przepuszcza`: przy E16 (komenda odrzucana w całości) warunek jest martwy; właściwy podział to „komenda → czyści, ponowienie ze śledzenia/`OrderRepeat` → nie czyści” (G §1.2, `aClearOffenders = False`). (d) Pozycja w `octile(dowódca, cel)`: nazwać pole (`tile` czy `logicalTile()`). Koszt: 4 wiersze tabeli; ryzyko niskie. | Nowy: `Halt` w trakcie ataku → szyk wokół kafla `next` dowódcy. C58 kruchy: cel idący 10 t/kafel nie zmienia `next` między każdą kontrolą co 7, więc „okres 7/14/21” nie wychodzi; testować liczbę kontrol z ruchem celu między ponowieniami (1/2/3) przy przesuwanym celu w harnessie |
| E14 atak domu i zniszczenie | O | **replace** | (a) **`Stay(0)` = postój bez końca**: `StayAction::ticksLeft = 0` znaczy „no time limit” (`unit.hpp:72`), a projekt używa `Stay(0, Work)` (faza 1 melee), `Stay(firingStep)` z `firingStep 0` (łucznik, kusznik), `Stay(delay)` z `D = 0` (procarz) i „`Stay(0)` + koniec zadania”. Remake: `Stay(N)` trwa `max(N,1)` (H §2). Bez mapowania łucznik zastyga w fazie 2 na zawsze, a C63/C64 nie przejdą. Poprawka: w E14 „każdy `Stay(N)` zadania = `ticksLeft = max(N,1)`”, jedna funkcja pomocnicza. (b) **`LockedStay`**: H §2.1–2.2 używa postojów zablokowanych; projekt pisze `Stay(…, Work)` bez `locked`. Przy `locked = false` przechodzący pchają bijących dom (`unit.hpp:73-75`), co jest widoczne. Poprawka: fazy 1–4 `locked = true`; przerywalność dla rozkazów zostaje przez `canInterruptAction` (H §1, W:761-768). (c) **Rynek**: `maxHealth` „z `houses.dat`”, a rynek nie ma rekordu (ADR-0007 pkt 1); Remake wstawia 5+6 syntetycznie (H §3). Przy 0 rynek padnie od pierwszego ciosu (jak `NoGlyph`). Poprawka: koszty rynku w `houses.json` (dane, nie kod), walidacja `maxHealth > 0`. (d) Heurystyka A* „do najbliższej komórki” przy `r = 10,99` przeszacowuje o ~10·r → nieoptymalne trasy; użyć `max(0, octile − ⌈10,8·r⌉)` (dopuszczalna, bo `10·max + 4·min ≤ 10,77·euklides`). Koszt: jedna linia. | C63 z rynkiem dopiero po (c); C64 po (a); nowy: przechodzień czeka, nie pcha bijącego dom; nowy: dom o `M = 550` pada w ciosie 275 |
| E14 cel trasy „dom” | I | **open** | Gdzie staje strzelec za daleko: H §2.2 mówi „pierwszy kafel trasy w zasięgu, nie optymalny”, a `Route_Make` z `fDistance`/`fTargetHouse` (AW:483-491) nie był czytany (H §Niezweryfikowane). Pytanie do researchu: czy Remake liczy trasę do komórki domu i ucina ją na pierwszym kaflu w zasięgu (wtedy A* do regionu da inny kafel końcowy), czy szuka regionu? Ta sama odpowiedź rozstrzyga `distance100` z E13 ranged. | po researchu: kafel końcowy strzelca za przeszkodą |
| E14 zniszczenie a zakres odłożony | O | **open** | Przecieka do widoku: (1) ruina `AddHouseRemainder` (H §4 #6): dom znika do czystego terenu; (2) ogień 1..8 od `damage` (H §3): uszkodzony dom wygląda na nietknięty aż do zniknięcia. Pytanie do użytkownika: przyjąć jako tymczasową lukę (wpis do `deviations.md` i Konsekwencje ADR-0011, jak luki w ADR-0007), czy ruina i ogień wchodzą z walką (sprite'y z oryginału)? Nie przecieka: budowa, `NoGlyph`, naprawa, mieszkańcy — dziś ich nie ma. Niepewne: czy ruina blokuje ruch (H tego nie mówi). | — |
| E15 szturm | O | keep, 2 poprawki | (a) Remake sprawdza walkę w samym `OrderStorm` (U:1884-1885) dla każdego źródła, a bramka ADR-0009 pkt 7 przepuszcza `Mission` zawsze: dla `Storm` reguła walki niezależna od źródła. (b) „`locked` przez cały bieg”: dopisać „łącznie z opóźnieniem rzędu” (G §3.2). | C69–C74 zgodne z G (87 = 11·7 + 10, 94 = 12·7 + 10 przy `Ns = 7`, `N = 10`). C70 „50 % ± 2 %”: podać liczbę prób (≥ ~2400 dla ±2 % przy 95 %) albo przypiąć tylko zbiór {12, 13} |
| S7, S12, S13, S21 | O | keep | Zgodne z G §4.1, §4.4–4.5, §6. | — |
| S15, S16, S20 | O | keep | Zgodne z G §1.3, §2.3; K1/K2 słusznie w §7. | — |
| S17 | O | keep | Pokryte C67. | — |
| S18, S19 | O | keep | S19 zależy od poprawki E15 (a). | C74 |
| Q4 faza ataku domu w `MemberOrderTask` | I | keep | Osobne zadanie zastąpiłoby `MemberOrderTask` (jedno zadanie na jednostkę, ADR-0002 pkt 7) i zgubiło `pending`, `forced`, `attackingUnit`, `lastShotTick`; Remake trzyma te pola w wojowniku, nie w zadaniu. Rozszerzenie jest prostsze. Warunek: niezmiennik `houseAttackPhase ≠ 0xFF ⇔ current == AttackHouse ∧ targetHouse ważny`, sprawdzany przy odczycie zapisu. | zapis–odczyt–hash w trakcie fazy 2 |
| Q6 remis „najbliższego” (część grupy) | O | **open** | Remis jest częsty: w szyku sąsiedzi z lewej i prawej są równo od martwego chorążego (G §6) i od dowódcy (E13 nowy cel). Pytanie do researchu: `Member_Died`/`GetNearestMember` (U:552-569, 2184-2199) porównują `<` (pierwszy na liście) czy `<=` (ostatni)? Tymczasowo niższy indeks członka. | wybór chorążego przy dwóch równych kandydatach |
| Q9 faza 1 melee: 1 tick | O | keep | H §2 wyprowadza `max(N,1)` z AS:117-121; G otwarte 1 tego nie czytał. Warunek: poprawka E14 (a). | C63 |
| Q10 rozkaz w trakcie szturmu | O | keep (warunkowo) | Wynika z ogólnego `pending` + `canInterruptAction`, bez kodu specjalnego. C72 jako test tymczasowy; potwierdzenie w r16397 przez użytkownika (`Halt` w biegu). K5 osobno. | C72 |
| Q11 `isVisible` przed domami z załogą | O | keep | Dziś nikt nie wchodzi do domu, więc G §1.2 „cel zniknął w budynku” i H §4 „mieszkańcy” nie mają skutku. | — |

## 2. Braki pokrycia researchu (moje elementy)

| Zachowanie (O) | Źródło | Stan w projekcie |
|---|---|---|
| `Halt` w trakcie ataku jednostki/domu → marsz na `next` dowódcy | G §1.2, §2.3 | brak (E13 a) |
| Ranged: Hungarian przed szykiem wokół stanowiska; stanowisko = kafel dowódcy w zasięgu | G §1.3 | brak (E13 b) |
| Postoje zadania ataku domu zablokowane (nie do pchnięcia) | H §2.1–2.2 | brak (E14 b) |
| Czas `Stay(N)` = `max(N,1)` | H §2 | sprzeczne z `StayAction` (E14 a) |
| Zdrowie rynku 550 | H §3 | brak źródła danych (E14 c) |
| Ruina po zniszczeniu, ogień od obrażeń | H §3, §4 | poza zakresem bez wpisu luki (E14 open) |
| Kafel postoju strzelca idącego do domu | H §2.2 | zależy od niezbadanego `Route_Make` (open) |
| Melee: obrót pomijany, gdy stoi na komórce domu | H §2.1 | brak; niski wpływ, dopisać w fazie 1 |
| Rozkaz ataku domu już zniszczonego | H §1 (W:893-895) | pokryte walidacją uchwytu w E16; bez uwag |
