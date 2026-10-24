# Remisy i szczegóły walki: chorąży, najbliższy członek, hit-test pocisku, szukanie wroga przez łucznika (KaM Remake)

Źródło: `D:\Projekty\kam_remake_ref\src` (checkout `c24539f`, tylko do odczytu). Wzorzec: wydanie **r16397**. Znaczniki: **Observable** = widoczne dla gracza, **Internal** = implementacja Remake'a (kontekst dla design review). Zamyka wiersze tabeli „Research lub pomiar przed wycinkiem” z [ADR-0011](../../decisions/0011-combat.md) (Konsekwencje). Zmiany po r16397 (`Changelog.txt`, sekcja `r_____`, 3 wpisy: pędzle terenu, powtórki bez AI, zwierzęta na ukosach) nie dotykają żadnej z omawianych funkcji.

Ścieżki skrócone: `U` = `units\KM_UnitGroup.pas`, `W` = `units\KM_UnitWarrior.pas`, `UN` = `units\KM_Units.pas`, `P` = `KM_Projectiles.pas`, `TR` = `terrain\KM_Terrain.pas`, `AF` = `units\actions\KM_UnitActionFight.pas`, `AW` = `units\actions\KM_UnitActionWalkTo.pas`, `TD` = `units\tasks\KM_UnitTaskDie.pas`, `KP` = `common\KM_Points.pas`.

## Werdykty względem ADR-0011

| Q | Domyślna decyzja ADR-u | Werdykt | Ustalenie |
|---|---|---|---|
| Q1 nowy chorąży | niższy indeks | **zgodna** | najbliższy żywy członek, ścisłe `<`, wygrywa najniższy indeks; metryka to kwadrat odległości **kafli** (całkowity), więc remisy są częste |
| Q2 `GetNearestMember` | niższy indeks | **zgodna** | obie wersje: ten sam kwadrat odległości kafli `Position`, ścisłe `<`, pierwszy w liście wygrywa |
| Q3 hit-test pocisku | pierwszy w skanie Y, X; umierający „nieistotne” | **zgodna co do remisu; umierający jest kandydatem i zużywa RNG** (patrz niżej) | okno 4×4, ścisłe `<` na `PositionF`; umierający zostaje w `IsUnit` do końca animacji |
| Q4 zasięg łucznika | kafel `next`; brak wyjątku `WalkTo` | **zgodna w skutku, inna w szczególe** | środek = `Position` (kafel zaokrąglony), nie `PositionNext`; łucznik w marszu nie szuka wroga (bramka w `CheckForEnemy`); gałąź `WalkTo` w `FindEnemy` jest w praktyce martwa |

## Q1. Wybór nowego chorążego po śmierci starego

**Internal + Observable** (kto niesie flagę i stoi na czele szyku jest widoczne).

| Fakt | Źródło |
|---|---|
| `SelectFlagBearer` to **nie** wybór chorążego: ustawia tylko `fSelectedInUI := fMembers[0]` (zaznaczenie w UI). Chorążym jest zawsze `fMembers[0]` (`GetFlagBearer`) | U:1282-1285, U:513-518 |
| Wybór następcy robi `Member_Died`: po `fMembers.Delete(I)`, jeśli `I = 0`, `newSel := GetNearestMember(aMember)`; gdy `<> -1`, `fMembers.Exchange(newSel, 0)` (zamiana miejscami, nie przesunięcie) | U:809-817 |
| Potem `SetUnitsPerRow` i, gdy grupa żyje, `HungarianReorderMembers` (przypisanie członków do miejsc szyku od nowa, więc kolejność listy poza indeksem 0 nie jest trwała) | U:821-825 |
| Kryterium: najbliższy żywy członek do **zmarłego**, liczony po `Position` (= `fPositionRound`, kafel), nie `PositionF` | U:552-569; UN:170 |
| Cytat: `if (fMembers[I] <> aUnit) and not fMembers[I].IsDeadOrDying then ... dist := KMLengthSqr(aUnit.Position, fMembers[I].Position); if dist < best then` (`best` startuje z `MaxSingle`) | U:560-565 |
| Remis: ścisłe `<` ⇒ **wygrywa najniższy indeks** w liście po `Delete`. Po `Delete(0)` wszyscy przesuwają się o 1 w dół, więc względna kolejność jest zachowana: wygrywa najniższy indeks sprzed śmierci | U:563 |
| Odległość to `Integer` (`Sqr(dX)+Sqr(dY)` na `TKMPoint`) rzutowana do `Single`: remisy przy kafelkach są częste (np. dwaj członkowie w tej samej odległości w sąsiednich kolumnach) | KP:1160-1163 |
| `Position` zmarłego jest w chwili `Member_Died` jeszcze ważna: `Kill` woła `OnWarriorDied` po `inherited`, a `CloseUnit` (zeruje pozycję) dopiero na końcu `TaskDie` | W:270-286; UN:1564-1575; TD:98-105; UN:1425-1430 |
| Dodatkowo `SelectNearestMember` (zaznaczenie w UI, gdy zmarły był zaznaczony) woła **przed** `Delete` ten sam `GetNearestMember(fSelectedInUI)` | U:779-788, U:806-807 |

## Q2. `GetNearestMember` (obie wersje)

**Internal** (wynik wpływa na Observable w Q1 i w wyborze celu pościgu, `combat-group.md` §1.2).

| Wersja | Pętla | Metryka | Remis | Wyklucza | Źródło |
|---|---|---|---|---|---|
| `GetNearestMember(aUnit): Integer` (indeks, -1 gdy brak) | `I := 0 .. Count-1` | `KMLengthSqr(aUnit.Position, member.Position)`, `Position` = kafel | ścisłe `<` ⇒ najniższy indeks | `aUnit` sam, `IsDeadOrDying` | U:552-569 |
| `GetNearestMember(aLoc: TKMPoint): TKMUnitWarrior` (nil gdy brak) | jak wyżej | `KMLengthSqr(aLoc, member.Position)`, kafel | ścisłe `<` ⇒ najniższy indeks | `IsDeadOrDying` (brak wykluczenia „sam”) | U:572-589 |

Uwaga: nie sprawdza `Visible` (członek w domu nie występuje, ale nie jest wykluczony). Obie wersje startują z `best = MaxSingle`, więc każdy żywy członek wygrywa z brakiem.

## Q3. Hit-test przy lądowaniu pocisku

**Observable** (kogo trafia strzała, kto dostaje kość trafienia) + **Internal** (kolejność skanu).

| Fakt | Źródło |
|---|---|
| Lądowanie: `fPosition >= fLength` ⇒ `U := gTerrain.UnitsHitTestF(fTarget)` (`fTarget` to `TKMPointF`) | P:302-304 |
| Skan: `I` (Y) od `Max(Trunc(Y)-1, 1)` do `Min(Trunc(Y)+2, MapY)` w pętli **zewnętrznej**, `K` (X) od `Max(Trunc(X)-1, 1)` do `Min(Trunc(X)+2, MapX)` **wewnętrznej** ⇒ okno 4×4, rośnie po Y, w wierszu po X | TR:1899-1900 |
| Kandydat: `U := Land^[I,K].IsUnit`, `T := KMLengthSqr(U.PositionF, aLoc)`, warunek `(T <= 1) and ((Result = nil) or (T < KMLengthSqr(Result.PositionF, aLoc)))` | TR:1902-1907 |
| Remis: ścisłe `<` ⇒ **pierwszy w skanie Y, potem X** zostaje (zgodne z ADR). Odległość 1 włącznie (`<= 1`) | TR:1906 |
| Brak filtra żywotności, sojuszu, widoczności i typu w `UnitsHitTestF`: zwraca także umierającego, niewidocznego (w domu nie ma wpisu `IsUnit`), sojusznika i zwierzę | TR:1892-1910 |
| **Umierająca jednostka jest kandydatem.** Wpis `IsUnit` zwalnia dopiero `CloseUnit` (koniec `TaskDie` po animacji `uaDie`); `Kill` tylko podmienia task i `fAction` | UN:1421-1423; UN:1569-1575; TD:80-105 |
| Skutek dla RNG: gdy `U <> nil` (także umierający), losowany jest rzut chybienia `(1 - Min(KMLength(U.PositionF, fTarget), 1)) > KaMRandom` **przed** sprawdzeniem `IsDeadOrDying`. Zatem strzała lecąca w umierającego zużywa 1 wywołanie RNG; przy trafieniu w rzut (nie-chybienie) dopiero warunek `not U.IsDeadOrDying and U.Visible and not zwierzę` blokuje obrażenia i drugi rzut `KaMRandom(101)` **nie** następuje | P:306, P:311, P:321 |
| Gdy rzut chybienia daje „chybione” (`U <> nil`, warunek fałszywy) nic się nie dzieje (brak obrażeń domu); gdy `U = nil` albo `U` dead/animal/niewidoczny/poza zasięgiem ⇒ gałąź `else`: test domu `HousesHitTest(Round(X), Round(Y))` | P:306-331 |
| Zasięg w chwili trafienia: `KMLengthSqr(fShotFrom, U.PositionF) <= Sqr(fMaxLength)` | P:313 |

Wniosek dla ADR (pkt #23 „umierający nieistotny dla hit-testu”): **nieprawda dla RNG**. Umierający wygrywa remis o najbliższego i zużywa rzut chybienia, więc `IsUnit` musi zawierać umierających do końca animacji, albo implementacja musi odtworzyć „1 rzut RNG na umierającego” (wpływa na synchronizację sekwencji `KaMRandom`, **Internal**; wynik widoczny tylko jako przesunięcie losowań). Ryzyko: umierający może też „zasłonić” żywego w oknie 4×4, jeśli jest bliżej punktu lądowania (strzała przepada; **Observable**, rzadkie).

## Q4. `FindEnemy` łucznika: środek zasięgu i ruch

**Observable** (łucznik w marszu nie strzela) + **Internal** (środek skanu).

| Fakt | Źródło |
|---|---|
| `FindEnemy` woła `gTerrain.UnitsHitTestWithinRad(Position, GetFightMinRange, range, Owner, atEnemy, testDir, FEAT_ARCHER_RANDOM_TARGETS)`: środek to `Position` (= `fPositionRound`, kafel) łucznika; nie `PositionF`, nie `PositionNext` | W:713; UN:170 |
| Wewnątrz: kafle skanu wokół środka (prostokąt z `Get90DegreeSectorRect`, sektor 90° wg `Direction` łucznika) to kafle `IsUnit` **celu**; dokładna odległość `InRange(KMLength(KMPointF(aLoc), U.PositionF), aMinRad, requiredMaxRad)`, czyli od kafla łucznika do `PositionF` celu | TR:1938-1950, 2018-2033, 2067 |
| Cel testowany też po `U.PositionNext` (diagonale, `CheckVertex`) | TR:2058-2066 |
| `range := GetFightMaxRange(True)`; dla łuczników = `RangeMax` (zależny od typu), `aTileBased` nie wpływa | W:710; W:413-418 |
| Bramka łucznika w `FindEnemy`: wyjście `nil`, gdy akcja zablokowana, gdy `fTask` to `TaskAttackHouse`, albo gdy `Action is TKMUnitActionWalkTo` **i** (brak celu rozkazu, cel martwy/umierający, lub cel poza `WithinFightRange`) | W:688-703 |
| `FindEnemy` woła tylko `CheckForEnemy` (W:669) i `TKMUnitActionFight` przy końcu walki (AF:207; wtedy akcja to `Fight`, nie `WalkTo`) | W:669; AF:205-207 |
| `CheckForEnemy` dla łucznika: `if IsRanged and ((not IsIdle) or ((FaceDir <> Direction) and (FaceDir <> dirNA))) then Exit` ⇒ **łucznik w marszu (`WalkTo`, `IsIdle` fałsz) nie szuka wroga**; szuka tylko stojąc, zwrócony w kierunku `Direction` | W:667 |
| `IsIdle`: `fTask = nil` i akcja `Stay` niezablokowana | UN:2428-2431 |
| Tick: `if (fTicker mod 6 = 0) and not InFight then CheckForEnemy` w `UpdateState` wojownika | W:1110-1112 |
| Marsz piechoty melee: `WalkTo` woła `CheckForEnemy` co tick wykonania akcji (dla wszystkich wojowników, ale ranged odpada na W:667) | AW:1214-1218 |
| `WithinFightRange` (używane przy walce/pościgu) mierzy od `PositionNext`: `InRange(KMLength(PositionNext, aValue), min, max)` | W:442-445 |

Wniosek: dla stojącego łucznika (jedyny przypadek, w którym szuka) `Position = PositionNext`, więc domyślna decyzja „kafel `next`” daje ten sam wynik; różnica jest tylko nominalna. Gałąź `WalkTo` w `FindEnemy` (W:699-703) jest nieosiągalna z dwóch wywołań (wniosek z przeglądu wywołań, nie z testu): nie trzeba jej odtwarzać. Zgodnie z ADR „brak wyjątku `WalkTo`”: łucznik w ruchu nie szuka wroga, bo odpada bramka `IsIdle`.

## Do README (indeks)

`| [combat-tiebreaks.md](combat-tiebreaks.md) | Remisy walki: następca chorążego i `GetNearestMember` (ścisłe `<`, kwadrat odległości kafli, najniższy indeks), hit-test lądowania pocisku (okno 4×4, umierający jest kandydatem i zużywa RNG), środek i bramki szukania wroga przez łucznika |`
