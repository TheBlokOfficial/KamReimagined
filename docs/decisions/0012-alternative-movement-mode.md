# ADR-0012: Tryb ruchu alternatywnego

- **Status:** Superseded: tryb usunięty w sesji 52 (2026-10-29), kod w historii gita. Zachowane wtedy jako wyłączone reguły sekcji `group` w `movement.json` pasy (pkt 10), shieldLeader (pkt 8) i rowDepart (pkt 9) usunięto 2026-11-22: ruch (ścieżki, mijanie) jest wspólny dla wszystkich jednostek, bez gałęzi trybu oddziału.
- **Data:** 2026-10-24
- **Decyduje:** orkiestrator (projekt wewnętrzny), na podstawie decyzji użytkownika z sesji 30 (odstępstwo #25)

## Kontekst

Zwiad ruchu wojska z sesji 30 ([movement-recon](../archive/recon/movement-recon/README.md)) pokazał słabe punkty ruchu
oddziałów wiernego Remake'owi. Oddział rozłamuje się przy szerokiej przeszkodzie, przy formowaniu i obrocie stojący
są pchani, a kilku członków bez osiągalnego slotu staje na jednym kaflu. Zwiad wskazał też kandydatów do poprawy.
Użytkownik zdecydował, że lepszy ruch wchodzi jako tryb do wyboru, `standard` albo `alternatywny`, na start z argumentu
uruchomienia, i oceni go w grze (odstępstwo #25 w [deviations.md](../design/deviations.md)).

Projekt jest w [notatce](../design/alt-movement-mode.md) (E1–E10), a [design review](../archive/reviews/alt-movement-mode.md)
go poprawił. Ten ADR jest wiążący tam, gdzie różni się od notatki. Miejsca w kodzie:
[code-map.md](../archive/recon/movement-recon/code-map.md).

## Decyzja

1. **Ustawienie meczu.** `kr::sim::MovementMode { Standard, Alternative }` jest stanem `World`. Ustala go konstruktor
   (domyślnie `Standard`), a w trakcie meczu się nie zmienia. Ma wpis w `World::visitFields` po `m_seed` z walidacją
   zakresu, więc trafia do zapisu, hasha i fingerprintu. Nic nie jest wyliczane z trybu w konstruktorze, bo wczytanie
   nadpisuje tryb po konstrukcji. Wersja zapisu to 3, a starsze wersje są odrzucane (polityka „bez migracji”).
   Zrobione w `1df999b`.
2. **Niezmiennik `Standard`.** W trybie `Standard` trajektoria jest ta sama co przed zmianą: stan jednostek, wyniki
   testów i CSV poligonu `movement-recon/harness` identyczne co do bajtu. Wartości hasha i bajty zapisu zmieniają się
   raz, przez nowe pola. Wszystkie nowe pola stanu mają w `Standard` wartości neutralne (puste, zero).
3. **Argument:** `--movement-mode standard|alternative` (`ApplicationOptions` → `buildWorld`). Opcja hosta lub świata
   przyjdzie później. Tryb wejdzie do nagłówka replaya razem z seedem, gdy powstanie plik replaya.
4. **Parametry w danych.** Nowa sekcja `alternative` w `assets_src/units/movement.json`, z wszystkimi kluczami
   wymaganymi:
   - liczby: `orderDoneEvery` 3, `laneOffPenalty` 40, `laneWidth` 0, `leaderSwapAfter` 20, `rowDepartGap` 4 (do
     przestrojenia na poligonie, pkt 13), `leaderExtraCorrections` 10;
   - flagi elementów, wszystkie `true`: `swapStanding` (pkt 7), `shieldLeader` (8), `rowDepart` (9), `lanes` (10),
     `inexactTargets` (6), `leaderFinish` (11).

   Flagi służą do pomiaru „bez jednego elementu” i do wyłączenia elementu po regresji bez zmiany kodu. Kod czyta
   reguły grup przez jeden akcesor efektywnych reguł (np. `World::groupRules()`), który w `Standard` zwraca dzisiejsze
   wartości i wszystkie elementy wyłączone. Żadne miejsce nie czyta `group.orderDoneEvery` wprost.
5. **`orderDoneEvery` 3** w trybie alternatywnym, przez akcesor z pkt 4.
6. **Osobny kafel dla nieosiągalnego slotu (P2).**
   - Przy rozkazie marszu grupy każdy slot poza mapą, nieprzechodni albo w innym obszarze `WalkConnect` niż dowódca
     dostaje, w kolejności slotów, pierwszy kafel spirali `findPlace` (`walk.closestTileDepth`) spełniający warunki:
     przechodni, w obszarze dowódcy, nie zajęty przez jednostkę spoza grupy, niebędący slotem dokładnym
     i niezarezerwowany wcześniej.
   - Kryterium „obszar dowódcy” jest celowo inne niż `exact` w `orderMember`, które liczy się z obszaru członka.
   - Przydział liczy koszt do tego kafla. Członek dostaje go jako `orderTile` z `exact` = false, także przy korektach
     z `checkOrderDone`, bo `orderMember` czyta rezerwację slotu.
   - Rezerwacje są stanem `Group`, kluczowanym indeksem slotu (`ar.count` ≤ `kMaxMembers`, `ar.check` kafla na
     mapie). Czyści je nowy rozkaz oraz zmiana składu grupy (śmierć, podział, dołączenie).
7. **Zamiana zamiast pchania stojących swoich (W2).**
   - Członek idący przez kafel członka własnej grupy, który stoi na swoim slocie, zamienia się z nim miejscem.
     Stojący wykonuje chód 2 kroki tam i z powrotem z wymianą, bez korekty grupy.
   - Nie dotyczy sytuacji, gdy celem idącego jest ten kafel albo idący sam jest odpychany.
   - Stan zamiany żyje w akcji chodu, która jest zapisywana.
8. **Ochrona dowódcy (W1b), tylko przed własną grupą.**
   - Dowódca stojący na swoim slocie `exact` w czasie rozkazu marszu nie jest spychany przez członków własnej grupy
     i nie liczy się dla nich jako pchalny w `getOutOfTheWay`.
   - Po `leaderSwapAfter` tickach czekania członek robi z nim krótką zamianę.
   - Członek bez dokładnego slotu, którego `closestTile` wypadł na kafel dowódcy, kończy chód w miejscu.
   - Jednostki obcych grup pchają dowódcę jak w `Standard`, co usuwa ryzyko długiego czekania obcego oddziału.
   - Bez nowego stanu (licznik czekania z akcji chodu). Założenie przypina test zapisu w trakcie czekania.
9. **Wymarsz szeregami przy obrocie (R4).**
   - Dotyczy tylko obrotu przyciskiem (`orderGroupFormation`) o 90–270° grupy stojącej (`order == None` przed
     rozkazem). Obrót w marszu działa bez R4.
   - Szeregi nowego szyku ruszają po kolei od rzędu dowódcy co `rowDepartGap` ticków. Sloty i przydział się nie
     zmieniają.
   - Tick wymarszu jest polem `MemberOrderTask` (zapis, hash). `orderMember` przy korekcie zachowuje tick wymarszu
     poprzedniego zadania tego członka.
   - Członek z tickiem wymarszu w przyszłości liczy się w `checkOrderDone` jako niewykonany, ale nie dostaje korekty
     i nie zużywa budżetu korekt.
10. **Pasy równoległe do trasy dowódcy (F6).**
    - `issueGroupWalk` na początku, przed wczesnym `return`, czyści trasę grupy, a przy rozkazie marszu liczy jedną
      trasę A* dowódcy do jego slotu.
    - Pas członka to ta trasa przesunięta o offset członka względem dowódcy w chwili rozkazu. Offset zapisany per slot.
      Trasa i offsety są stanem `Group` (zapis, hash).
    - A* członka dolicza `laneOffPenalty` za wejście na kafel dalej niż `laneWidth` (Czebyszew) od pasa. Gdy pas członka
      przecina kafel nieprzechodni, bez kary jest też korytarz dowódcy (sama trasa).
    - Bez kary jest także strefa wokół `orderTile` (promień szyku + 1) oraz kafle rezerwacji z pkt 6.
    - Pusta trasa (obrót w miejscu) oznacza brak kary. Trasa jest ignorowana, gdy `order != WalkTo`.
    - Pas dostaje każde planowanie trasy członka w ramach rozkazu marszu grupy: start, korekty, przeplanowanie
      w węźle i omijanie (`avoid`).
    - Zmiana składu grupy (śmierć, podział, dołączenie) czyści trasę i offsety, tak jak rezerwacje z pkt 6.
    - Maski pasów są pamięcią podręczną poza stanem, budowaną ze stanu grupy raz na rozkaz; trasa członka nie zależy
      od tego, czy pamięć jest ciepła.
11. **Dowódca kończy rozkaz na celu.**
    - Gdy wyczerpie się budżet korekt, rozkaz nie kończy się, dopóki dowódca nie stoi na celu swojego zadania.
      Dotyczy to tylko sytuacji, gdy cel jest dokładny (`exact`) albo jest kaflem rezerwacji z pkt 6.
    - W tym czasie dowódca dostaje co `orderDoneEvery` korektę poza budżetem, najwyżej `leaderExtraCorrections`.
    - Licznik jest stanem `Group`, a zeruje go `issueGroupWalk` (jak `pushbackCount`).
12. **Determinizm.** Bez `getenv` i bez czasu ściennego. Remisy rozstrzyga stała kolejność slotów i indeks kafla.
    Wszystkie nowe pola mają wpisy `visit` i są zerowane przy ponownym użyciu slotu puli.
13. **Weryfikacja połączenia na poligonie** (pomiar, nie bramka merge):
    - `Standard`: CSV identyczne z buildem sprzed zmian.
    - `Alternative`: pełny tryb, przebiegi „bez jednego elementu” (flagi z pkt 4) i nowe scenariusze z przeglądu
      (dowódca A na slocie obcego B; obrót 180° n=60 z `rowDepartGap` ∈ {3, 4, 6, 8}; D-split dla pkt 11).
    - Element, który w połączeniu daje regresję, orkiestrator wyłącza flagą i opisuje w raporcie.

## Rozważone alternatywy

- Wczytywanie zapisu v2 jako `Standard`: łamie politykę „bez migracji”, a zapisów poza testami nie ma.
- Tryb jako osobny plik reguł (`movement-alternative.json`): drugi parser i duplikacja kluczy. Sekcja w jednym pliku
  jest prostsza.
- Ochrona dowódcy przed wszystkimi (W1b z notatki): obcy oddział z celem na kaflu dowódcy czekałby do końca rozkazu.
- Trasa dowódcy liczona ponownie po wczytaniu: zależy od zajętości w chwili rozkazu, więc musi być zapisana.
- P1 (koszt przydziału po trasie), P3 pivot (obrót wokół środka), W1, W2b, W4, F1, F2: odrzucone w zwiadzie albo przez
  użytkownika ([README](../archive/recon/movement-recon/README.md)).

## Konsekwencje

- Gracz może przełączyć ruch oddziałów bez naruszania trybu wiernego oryginałowi.
- Koszt: dwie ścieżki w `group_order`, `unit_interaction`, `unit_walk` i `pathfinder`, więcej stanu `Group`
  i `MemberOrderTask`, testy obu trybów.
- Dalej: wycinki implementacji według roadmapy, pomiar na poligonie (pkt 13), ocena użytkownika w grze. Do decyzji
  użytkownika: czy pkt 6 i 11 (poprawki błędów) wchodzą też do `Standard`.
