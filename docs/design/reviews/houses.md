# Design review: domy (przed ADR-0007, przyjętym 2026-10-20)

Źródła: [ADR-0007](../../decisions/0007-houses.md), [house-placement.md](../../research/kam-remake/house-placement.md),
[house-render.md](../../research/kam-remake/house-render.md), [sprites-houses.md](../../research/kam-remake/sprites-houses.md) §1–2,
ADR-0002 pkt 6–9, ADR-0004, `terrain.hpp`, `sprite_renderer.hpp`, `map_object_layer.*`, `mission_terrain.*`.

Ogólnie: ADR jest dobry. Podział „import odtwarza Remake'a, `sim` dostanie własne reguły” izoluje błąd Remake'a
(nieaktualny `tpElevate`) w jednorazowym kodzie importu, a wzór premultiplied jest poprawny. Są jednak trzy braki
obserwowalne (`SET_STOCK`, piksele bazowe maski, `EnsureWalkable`) i jedna sprzeczność: wejście ma być „liczone z planu”,
ale `sim` nie zna planu.

## 1. Werdykty per punkt decyzji

| # | Element | Klasa | Werdykt | Uzasadnienie |
|---|---|---|---|---|
| 1.1 | `houses.json`: plan 4×4, id skryptu, kopalnia | I (dane), O (liczby) | **replace** (drobne) | Dane w pliku są słuszne. Indeks = pozycja w tablicy wiąże zapisy i replaye z kolejnością pliku. Lepiej dać jawne pole `id` (stałe, np. id skryptu KaM). |
| 1.2 | `readHouseDat`, rynek odrzucany | I | keep | Kampanie oryginału nie mają rynku. To ograniczenie, nie odstępstwo. |
| 1.3 | Kontrola: kolumna `2` = `EntranceOffsetX` | I | keep | Zamyka otwarte pytanie 1 researchu. |
| 2.1 | `House {type, owner, position}` | I | **replace** | „Wejście i obrys z planu” wymaga, żeby `sim` znał plan. Dziś plan zna tylko import (por. P1). |
| 2.2 | `Pool<House>`, iteracja po slocie | I | keep | Spełnia ADR-0002 pkt 6 i 9. Wytrzyma budowę (pola etapu dojdą do rekordu) i robotników (`EntityId<House>`). |
| 2.3 | `TileLock` per kafel (u8 SoA, w hashu) | I | keep | Pasuje do ADR-0004 pkt 3 (wejście do `computeTileFlags`). 1 MB przy 1024². Enum musi być rozszerzalny (Remake może mieć więcej stanów, np. dla prac polowych i drogowych; do sprawdzenia przy budowie). |
| 2.4 | `tpElevate` jako pochodna locków | I | keep | W `sim` to czysta funkcja. Nieaktualna pamięć zostaje tylko w imporcie. |
| 2.5 | Brak wskaźnika domu per kafel | I | keep | Indeks `houseAt` doda się później jako cache pochodny (bez zapisu i hasha, odbudowywany z puli). Model się nie zmienia. |
| 3 | Wstawienie z misji w imporcie | O (wynik) / I (miejsce) | keep + uzupełnienia | Słuszne: algorytm skryptu różni się od budowy (brak `CheckHeightPass`, usuwa wszystkie obiekty, nieaktualny `tpElevate`) i liczy na 0..100. Braki: P2, P4, P5. |
| 3b | Reguły gracza później w `sim` | I | keep | Zgodne z ADR-0004 Q7. |
| 4.1 | Jeden renderer, globalny numer sprite'a | I | keep | Wymusza to obserwowalny przeplot drzew i domów. |
| 4.2 | Klucz domu bez wysokości | O | keep | Obiekty u nas (`footY`) i w Remake'u też nie mają wysokości w kluczu. Ryzyko opisuje §3. |
| 4.3 | Jedna próbka: lewy dolny wierzchołek kafla `position` | O | keep | Zgodne z `LandExt[Y+1,X]`. Test T9. |
| 4.4 | Flagpole i Flag1–3, globalny tick | O | keep | Kolejność dodania Flagpole, Flag1, Flag2, Flag3. `Count = 0` pomijane. |
| 4.5 | Kolor drużyny: maska R8 i premultiplied | I (wynik O) | keep + P3 | Rachunek w §2. Brakuje podmiany pikseli bazowych. |
| 4.6 | Cienie `_a`, brak światła | O | keep | — |
| — | Przycinanie domów | I | **replace** (P7) | Zamiast stałego marginesu 3 kafli Remake'a: zasięg z wysokości i sprite'a, jak `mapObjectClip`. |
| — | `EnsureWalkable` przy spłaszczaniu (poza ADR) | O | **open** (P4) | Patrz P4. |

Liczby: **keep 14, replace 3, open 1**.

## 2. Kolor drużyny: weryfikacja wzoru

Remake: `d1 = b·a + d0(1−a)`, potem `d2 = t·m + d1(1−m)`. Po rozwinięciu
`d2 = [b·a(1−m) + t·m] + d0·(1−a)(1−m)`. Z `src.a = 1−(1−a)(1−m)` jest `1−src.a = (1−a)(1−m)`,
więc `ONE, ONE_MINUS_SRC_ALPHA` daje dokładnie `d2`. Wzór jest poprawny. Zastrzeżenia:

- Remake zaokrągla `d1` do 8 bitów, my nie. Różnica wynosi najwyżej 1 LSB i test ma tolerancję ±1.
- `m = mask·team.a`. Wystarczy założyć `team.a = 255`.
- Shader mnoży `rgb·a` dla wszystkich sprite'ów. Przy próbkowaniu nearest drzewa wyglądają bez zmian.
- Przy rysowaniu do FBO z alfą trzeba ustalić `glBlendFuncSeparate`.
- **Brak w ADR:** Remake przy wczytaniu podmienia RGB pikseli maski: indeksy 24..26 na `#101010`, 27..30 na `#FFFFFF`.
  Na brzegach flagi (m = 38%) baza daje 62% koloru. Importer musi to odtworzyć albo test musi potwierdzić, że eksport już
  to zawiera (P3).
- Indeks koloru w instancji: zmieścić go w górnych 8 bitach `sprite` i zachować 16 B `ivec4`.

## 3. Ukryte sprzężenia

| Sprzężenie wnętrza z obserwowalnym | Ochrona |
|---|---|
| Nieaktualny `tpElevate` w `SetHouse` decyduje o wysokościach | Odtworzyć tylko w imporcie, przypięte testem złotym (T6). `sim` tego nie dziedziczy. |
| Remake liczy klucze sortowania we `float`, a `k/40` nie jest dokładne, więc remisy mogą wyjść inaczej niż u nas (klucze całkowite) | Klucze w pikselach sprite'a są całkowite (`−1.5` kafla = `−60`). Akceptujemy remisy całkowite. Test T10 na regułę „obiekty przed domami”. |
| Remis dwóch domów: Remake rysuje gracz po graczu i w kolejności utworzenia, u nas slot (po LIFO slot ≠ kolejność utworzenia) | Klucz wtórny `(owner, slot)`. Wpływ znikomy (luka ≥ 1 kafla), koszt zerowy. |
| `fLastHouse` po odrzuceniu `SET_HOUSE`: późniejsze `SET_HOUSE_DAMAGE` trafia w poprzedni dom | Zapisać w Konsekwencjach. Import musi to odtworzyć, gdy wejdą uszkodzenia. |
| Render iteruje `Pool<House>`, a mgła dynamiczna (deviation 12) ukrywa lub zapamiętuje domy | Listę rysowania buduje `game` z widoku `World` i z widoku widoczności. `render` dostaje `span` elementów, bez flag w `House` (P7). |

## 4. Proponowane zmiany w ADR (wg wpływu)

| # | Zmiana | Koszt | Ryzyko bez zmiany |
|---|---|---|---|
| P1 | `sim` dostaje jawnie wstrzyknięte `HouseDefs` (plan, wejście). Jedna operacja `World::insertBuiltHouse(type, owner, pos)` bez walidacji ustawia `TileLock::House` i wpis w puli **atomowo**. Import waliduje, usuwa obiekty, kładzie drogę, spłaszcza na 0..100 i woła tę operację. Niezmiennik „kafel House ⇔ dom w puli” żyje w `sim`, a ukończenie budowy użyje tej samej operacji. | mały | Niezmiennik rozbity między `game` i `sim`. Wejście nieobliczalne w `sim`. |
| P2 | `SET_STOCK`: Store bez `CanPlaceHouseFromScript` plus 3 drogi. **Open:** czy `SET_STOCK` woła `AddHouse` z `RelativeEntrance=True`? Komentarz w `mission_terrain.cpp` zakłada wejście w (x,y), a house-placement.md tego nie rozstrzyga. Bez walidacji domy mogą się stykać, więc test z dwoma domami. | mały | Brak magazynów lub magazyn przesunięty o kafel na mapach kampanii. |
| P3 | Importer podmienia RGB pikseli maski (24..26 na `#101010`, 27..30 na `#FFFFFF`) albo test potwierdza eksport. | mały | Kolor brzegów flag inny niż w Remake'u. |
| P4 | **Open:** `EnsureWalkable` (rekurencja 16/32) zmienia wysokości wokół domów i dróg. Pytanie: na ilu mapach kampanii po spłaszczeniu jakiś kafel z `tpWalk` nie spełnia `CheckHeightPass(hpWalking)`? Liczy to test na danych. Jeśli > 0, implementacja w imporcie (dotyczy też dróg). | średni | Inne wysokości na stromych mapach. |
| P5 | `TileOwner` per kafel [O] (minimapa): albo stan w `Terrain` (u8, ustawiany też przez drogi), albo jawne „później z minimapą”. Słowo „właściciel” w pkt 3 jest dziś niejednoznaczne. | mały | Brak właściciela kafli przy minimapie. |
| P6 | Jawne `id` typu w `houses.json`, niezależne od kolejności tablicy. | zerowy | Zmiana kolejności łamie zapisy i replaye. |
| P7 | Render dostaje listę domów od `game` (miejsce na filtr mgły). Przycinanie z zasięgu jak `mapObjectClip`. Klucz wtórny `(owner, slot)`. | mały | Przebudowa przy mgle. |
| P8 | Konsekwencje: śnieg (`fSnowStep = 1`: dom ze skryptu na śniegu jest od razu ośnieżony) to widoczna luka do roadmapy. Do tego `fLastHouse`. Dom jest źródłem widzenia (`Sight`), liczonym przez system widoczności z puli. | zerowy | Zgubione zachowania [O]. |

## 5. Testy przypinające liczby oryginału

| # | Test |
|---|---|
| T1 | Plan 4×4 wszystkich 29 typów = tabela house-placement.md §2. Kolumna `2` − 3 = `EntranceOffsetX` z `houses.dat` dla 28 typów. |
| T2 | Mapowanie id skryptu na typ (0 Sawmill … 28 Vineyard). Id 26 to błąd, 29 ostrzeżenie, spoza 0..29 ignorowane. Gracz wyłączony i punkt poza mapą: cichy skip. |
| T3 | `SET_HOUSE 11 x y` (Store): lock na kaflach x−2..x, y−2..y. Droga tylko na (x−1, y). |
| T4 | Walidacja: margines 1, sąsiedztwo 3×3 z innym domem odrzuca, drzewo i stromizna nie odrzucają, pole odrzuca, kopalnie wymagają złoża. Po odrzuceniu misja ładuje się dalej z ostrzeżeniem. |
| T5 | Spod planu znikają wszystkie obiekty, także drzewa. Rodzaj terenu bez zmian. |
| T6 | Spłaszczanie: ręcznie policzony przykład 0..100 z kolejnością wierszy i nieaktualnym `tpElevate` (banker's `Round`). Docelowo test złoty z zapisu gry Remake'a (**open:** czy `.sav` daje wysokości po `AfterMissionInit`). |
| T7 | Drogi skryptu po domach nie zmieniają wierzchołków domu. |
| T8 | Pozycja korpusu `StonePic+1`: `x = pos.x·40 + pivotX`, `y = pos.y·40 + pivotY − lift`. Przykład na liczbach z RXX. |
| T9 | Dla każdego `h_R` 0..150: `lift(round(h_R·17/10))` = `Round(h_R·40/33.333)`. Z rachunku wynika zgodność, test ją przypina. |
| T10 | Klucz = `pos.y·40 + max(spód wood, spód stone) − 60`. Przy remisie obiekt mapy przed domem. |
| T11 | Flagi: klatka `Step[tick mod Count]+1`, kolejność Flagpole, Flag1, Flag2, Flag3. Tannery bez Flag3. |
| T12 | Maska: 24/30 na `0x60`, 25/29 na `0x90`, 26/28 na `0xC0`, 27 na `0xFF`, tylko `id > 400`. Jeden przebieg ±1 LSB względem dwóch quadów na losowym tle. |
