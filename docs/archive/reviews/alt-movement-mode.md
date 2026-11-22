# Design review: tryb ruchu alternatywny (przed ADR-0012, Superseded: tryb usunięty w sesji 52, 2026-10-29)

Przedmiot: [alt-movement-mode.md](../../design/alt-movement-mode.md) E1–E10. Źródła: mapa kodu, README zwiadu, `exp-walk`,
`exp-turn`, `exp-follow`, `exp-assign` (P2), raport sesji 30; kod tylko w zakresach mapy. Sens odstępstwa #25 poza
przeglądem.

## Werdykty

| # | Werdykt | Uzasadnienie i propozycja |
|---|---|---|
| E1 | **replace** (opis), mechanizm keep | Wpis po `m_seed` w `visitFields` (world.cpp:406) z `ar.check` to dobre miejsce: jeden wpis daje zapis, load, hash i schemat; `World loaded(...)` (448) bierze tryb z zapisu. Ale (a) „ten sam hash i zapis” jest nieosiągalne: bajt trybu i nowe pola E5/E8/E9/E10 w `Group::visit`/`MemberOrderTask::visit` zmieniają strumień także w `Standard`. Niezmiennik przeformułować: `Standard` ma tę samą trajektorię (CSV poligonu, testy), wartości hasha i bajty zapisu zmieniają się raz (v3). Testów ze stałym hashem nie ma. (b) „Zapis v2 wczytuje się jako Standard” łamie politykę world_save.hpp:25 (bez migracji przed wydaniem, `loadWorld` odrzuca inną wersję, world_save.cpp:27-30): usunąć, v2 → `UnsupportedVersion`. (c) Nic nie może być wyliczane z trybu w ctorze (load nadpisuje tryb po konstrukcji). |
| E2 | keep | Wzór `--hand`; misje (`populateWorld`) też przechodzą przez `issueGroupWalk`. |
| E3 | **replace** (uzupełnienie) | Sekcja `alternative` w movement.json zgodna z regułą „dane w plikach danych”, lepsza niż drugi plik (jeden parser, wymagane klucze). Dodać: (1) jeden akcesor efektywnych reguł (np. `World::groupRules()`), bo `updateGroups` czyta `group.orderDoneEvery` wprost (group_order.cpp:319) i łatwo pominąć miejsce użycia; (2) flagi włączenia elementów w tej sekcji (`swapStanding`, `shieldLeader`, `rowDepart`, `lanes`, `inexactTargets`, `leaderFinish`): pomiar leave-one-out i wyłączenie elementu po regresji (Weryfikacja) bez builda; koszt ~6 kluczy; (3) wartość startowa `leaderExtraCorrections` (klucz wymagany). |
| E4 | keep | Sama wartość. Sprzężenia w E8 i E10 (częstsze kontrole = szybsze zużycie budżetu korekt; szczyt 0,92 limitu już przy 7, exp-walk.md:58). |
| E5 | **replace** (uzupełnienie) | Rezerwacja musi działać także w korektach: `checkOrderDone` woła `orderMember` (group_order.cpp:370), który liczy cel ze `slotOf` (270) — notatka mówi tylko „przy rozkazie”. Kluczować po indeksie slotu, `ar.count` ≤ `kMaxMembers` i `ar.check` kafla na mapie. Kryterium „obszar dowódcy” różni się od `exact` liczonego z obszaru członka (274-275): zapisać to jawnie. Pytanie: co z rezerwacjami, gdy zmieni się skład grupy (śmierć, podział) i indeksy slotów się przesuną? Propozycja: czyścić. |
| E6 | keep | Wymiana z `kDoExchange` już blokuje przejęcie rozkazu (290). Stan zamiany ma żyć w `WalkAction`; przypiąć testem zapisu w trakcie zamiany. |
| E7 | **replace** | Ochrona dowódcy także przed obcymi: obcy idący na kafel dowódcy ma tylko dodge/avoid/sideStep (movement.json `interaction`), a zamiana po `leaderSwapAfter` jest tylko dla swoich. Gdy cel `exact` obcego leży na kaflu dowódcy (dwa oddziały, H9, nakładające się szyki), obcy czeka do końca rozkazu dowódcy, a E10 ten koniec wydłuża. Propozycja: chronić tylko przed członkami własnej grupy (jeden warunek w `tryPush` 302 i wadze `pushable` 669-671); obcy pchają jak w `Standard`. „Bez nowego stanu” wiarygodne, ale niesprawdzone (`context.highest`, mapa §4) — test zapisu w trakcie czekania i zamiany. |
| E8 | **replace** | (1) `orderMember` buduje nowy `MemberOrderTask` (276), więc tick wymarszu w zadaniu ginie przy korekcie. (2) Czekający na wymarsz stoją, nie są na slocie, więc `checkOrderDone` ich koryguje i nabija `pushbackCount` (368-373) przy każdej kontroli; przy co 3 to ~2× więcej kontroli niż w pomiarze, dla n=60 i 8 szeregów rzędu limitu (~200) przed końcem obrotu. Propozycja: członek z `departTick > m_tick` liczy się jako niewykonany, bez korekty i bez budżetu; `orderMember` zachowuje `departTick`. (3) Tylko grupa stojąca (`order == None`, 175-176); obrót w marszu bez R4. (4) Gap 4 był strojony przy 7 (rezonans, exp-turn.md:49): przemiatanie gap przy 3. |
| E9 | **replace** (uzupełnienie) | Brakuje stanu: offset pasa członka „w chwili rozkazu” nie wynika ze stanu po wczytaniu, więc też do zapisu (pole zadania lub tablica w `Group`). „Ważność z rozkazem” bez identyfikatora rozkazu: trasę czyścić na początku `issueGroupWalk` (przed wczesnym `return`, 232-233, które zostawia `order` bez zmian) i ignorować przy `order != WalkTo`. Dopisać: pusta trasa (obrót w miejscu) = brak kary; strefa bez kary obejmuje kafle P2 (spirala sięga dalej niż promień szyku + 1); które wywołania `planRoute` dostają pas (start, korekty, przeplanowanie w węźle, avoid unit_interaction.cpp:434,534). |
| E10 | **open** | Ograniczone (`leaderExtraCorrections`), więc bez trwałej blokady. Pytania: czy „osiągalny” = `exact` zadania dowódcy (on map, przechodni, ten sam obszar; 272-275), a „na celu” dla celu P2/`!exact` = stoi na kaflu rezerwacji? Propozycja: tak, bez nowego liczenia. Ile wynosi start (np. 10 przy co 3 = 30 ticków)? Licznik zerowany w `issueGroupWalk` jak `pushbackCount` (236). |

## Zmiany do notatki i ADR-u (według wpływu)

1. E8: tick wymarszu odporny na `orderMember`, czekający bez korekt i budżetu, tylko grupa stojąca.
2. E1: niezmiennik `Standard` jako „ta sama trajektoria”; usunąć wczytywanie v2.
3. E9: offset pasa w stanie; czyszczenie trasy w `issueGroupWalk`; pusta trasa; strefa z P2; lista wywołań `planRoute`.
4. E7: ochrona dowódcy tylko przed własną grupą.
5. E5: rezerwacje w korektach, klucz po slocie, zachowanie przy zmianie składu.
6. E3: akcesor efektywnych reguł, flagi elementów, start `leaderExtraCorrections`.
7. E10: definicje „osiągalny” i „na celu”.
8. Stan (sekcja Determinizm): dopisać offsety pasów; `schemaWorld` testu wersji z grupą `Alternative` o niepustej trasie,
   rezerwacjach, ticku wymarszu i liczniku E10 — inaczej schemat nie widzi typu elementów pustych wektorów.

## Weryfikacja połączenia na poligonie

- `Standard`: CSV 1187/1187 identyczne z `baseline.csv` (przez `cmp`).
- `Alternative`: pełny tryb + leave-one-out (6 przebiegów z flagami E3) + pojedyncze z raportów; per rodzina `done`, LD,
  P/E/S, TO, `fail`, `exactOffSlotEnd`, max `pushbackCount`/limit, `sharedTargets`, `splitMembers`.
- Nowe scenariusze: dwa oddziały, slot B na kaflu stojącego dowódcy A (E7/E10, oba końce rozkazów ≤ limit); obrót
  180° n=60 przy co 3 z gap {3,4,6,8}; rodzina D-split (lakefar, mountainfar) dla E10.

## Testy do przypięcia

1. Wersja 3: nowy wiersz `kSaveVersions`, v2 odrzucony.
2. Tryb w zapisie: zapis `Alternative`, load do świata zbudowanego jako `Standard` → `Alternative`.
3. Determinizm: zapis w trakcie czekania na wymarsz, zamiany W2/W1b i marszu po pasach → load → N ticków → ten sam
   hash co bez zapisu.
4. E8 + E4: obrót 180° n=60: brak dziur `exact`, `pushbackCount` < limit, `formedTick` < 144 (exp-turn.md:19).
5. E7: dowódca na slocie nie jest spychany przez swoich; obcy z celem na jego kaflu kończy rozkaz.
6. E5: sloty na wodzie → różne cele, korekta wraca na kafel rezerwacji.
7. E9: góra na trasie → `splitMembers` 0 (exp-follow.md:44); obrót w miejscu bez zmian wobec braku pasów.
8. E10: cel 2 kafle za przeszkodą → dowódca kończy na slocie, rozkaz kończy się w ≤ limit + cap·`orderDoneEvery`.
