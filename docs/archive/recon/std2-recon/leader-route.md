# Trasa dowódcy w `Standard2`: co przenieść z `Alternative` i `Flow`

Zwiad kodu i dokumentów, bez zmian w kodzie. Tag: **Internal** (mechanizm), **Observable** (to, co widzi gracz).

## 1. Mechanizm w trybach usuwanych

### Alternative: pasy F6 (ADR-0012 pkt 10) - Internal

| Co | Gdzie |
|---|---|
| Wyzwalacz: `issueGroupWalk` czyści trasę (326, 383, 524) i po `assignGroupSlots` woła `planGroupLanes(group, slots.front())` pod `rules.alternative.lanes` | `group_order.cpp:512-546` |
| Trasa: jeden A* dowódcy z `leader->next` do jego slotu, z kosztem jednostek obecnych w chwili rozkazu (`planRoute`, `unit_walk.cpp:119`) | `group_lanes.cpp:68-88` |
| Stan `Group`: `laneStart`, `laneRoute` (kody kierunków), `laneOffsets[slot]` = `next` członka minus `next` dowódcy w chwili rozkazu (pozycja startowa, nie offset slotu); zapis, hash, walidacja `laneOnMap` | `group.hpp:87-94, 172-190`, `world.cpp:100-110` |
| Wiązanie członka: miękkie. Każde planowanie trasy członka (start, korekta, węzeł, ominięcie) dostaje `LaneMask` z `laneMaskFor(unit)`; A* dolicza `laneOffPenalty` (40) za wejście na kafel poza pasem | `unit_walk.cpp:136-137`, `pathfinder.cpp:183-186`, `pathfinder.hpp:94-104, 113-115` |
| Pas członka = trasa dowódcy przesunięta o jego offset (szerokość `laneWidth` 0, Czebyszew). Gdy pas przecina kafel poza mapą lub nieprzechodni dla członka, wolny jest też korytarz dowódcy (sama trasa) | `group_lanes.cpp:106-114` |
| Wyjście przy celu: kwadrat promienia (maks. offset slotu + 1) wokół `orderTile` i kafle rezerwacji są wolne od kary | `group_lanes.cpp:137-155` |
| Maski (`route`, `fixed`) to pamięć podręczna poza stanem, klucz = stan grupy, jeden wpis; trasa członka nie zależy od ciepłoty | `group_lanes.cpp:116-156`, `world.hpp:617-634` |
| Pas działa tylko, gdy `isMarchOrder`; pusta trasa (obrót w miejscu) = brak kary | `group_lanes.cpp:76, 96` |

Samodzielne: `planGroupLanes`, `laneMaskFor`, `TileMask`/`LaneMask`, hak w A* (3 linie), pola `Group` i ich zapis. Zależne od
trybu: tylko odczyt parametrów `groupRules().alternative.{lanes,laneWidth,laneOffPenalty}` (`group_lanes.cpp:107`,
`unit_walk.cpp:137`); w `Standard`/`Standard2` `groupRules().alternative` jest zerowe (`group_order.cpp:154-164`), więc
kara byłaby 0. Rezerwacje kafli (`group.reservations`, P2 z pkt 6) są wejściem maski `fixed`, ale mogą być puste.

### Flow: trasa grupy i korytarz (ADR-0013 pkt 6-7) - Internal

- Trasa: `planFlowRoute` po `orderMember`, jeden A* od `next` dowódcy do `orderTile` zadania dowódcy, po statycznej
  przechodności, bez kosztu jednostek (`costs.unit = costs.locked = 0`), więc nie zależy od zajętości (`group_order.cpp:594-625`,
  stan `flowRoute`, `group.hpp:98`).
- Korytarz: suma pasa Czebyszewa `corridorHalfWidth` 8 wokół trasy, prostokąta szyku docelowego + `formationMargin` 2
  (strefa dojścia) i prostokąta pozycji startowych (`flowStartMin/Max`) (`flow_field.cpp:321-332`,
  `movement.json:42-43`, `flow_field.hpp:37-60`).
- Wiązanie: twarde. Członek idzie krok po kroku po polu Dijkstry w korytarzu (w strefie dojścia po mapie swojego slotu);
  poza korytarzem dochodzi do niego ominięciem z limitem `detourNodeLimit` (ADR-0013 pkt 6, 8).
- Samodzielne: tylko `planFlowRoute`. Reszta (pole, mapy slotów, epoka przechodności, faza kroków w `flow_phase.cpp`)
  zakłada Flow: członek nie planuje A*, `takeMemberOrder` wyłączone (`group_order.cpp:853`). Nie do przeniesienia
  do `Standard2`, który planuje A* na członka.

## 2. Co zaobserwowano

- **Poligon (Observable po adopcji, pomiar 240 scenariuszy S, `exp-follow.md:34-47`):** F0 (A* na slot, jak `Standard`) rozłam 1440 wierszy;
  F6k0p40 rozłam 0, formed 991 vs 1006, dowódca do slotu 680 vs 780 ticków, pchnięć 2227 vs 4709. F1 (dosłownie za dowódcą)
  = kolejka gęsiego, 32 porażki szyku; F2 (wspólny pas k=1..3) wolniejszy (formed 1094-1097) i więcej pchnięć; F4 bez
  korytarza dowódcy nadal rozłamuje (263).
- **Regresje (`alt-mode.md:91-129`, `alt-movement-closure.md:36-43`):** pasy z zamianą W2 dawały zator w D-past n=60 (9, po poprawce 7 timeoutów; bez pasów 0);
  `lanes: false` (`movement.json:36`, commit `2bc663e`). Cena wyłączenia: rozłam wraca (D 76 -> 367, Dpast 1 -> 922).
  Do tego: 2 porażki dowódcy, gdy cel jest tuż za przeszkodą (`exp-follow.md:63`), naprawiane osobno przez E10.
- **Wężyk przy rozsianych górkach (uwaga użytkownika, `alt-movement-closure.md:60-65`):** korytarz dowódcy jest wolny, gdy
  pas przecina choć jeden kafel nieprzechodni (`group_lanes.cpp:109-114`), a kara jest za każdy kafel poza pasem, więc przy
  wielu małych przeszkodach członkowie zjeżdżają na trasę dowódcy i idą za nim sznurkiem mimo szerszego przejścia obok.
  Kandydaci z raportu: korytarz tylko przy zablokowanym dłuższym odcinku, kara rosnąca z odległością od pasa.
- **Gracz nie widział pasów w grze:** test w grze (`alt-movement-closure.md:71-74`) dotyczył trybu po `lanes: false`
  (kolejność commitów: wniosek, nie sprawdzone). Znane z gry tylko: rozłam przy górze w `standard2`
  (`flow-finish.md:178-180`). Flow w grze: twardy zastój na starcie `flow2` i tylne rzędy obchodzące blok bokami
  w kolumnach (`flow-finish.md:135-142`); nie wynika to z trasy grupy, tylko z fazy kroków.

Wniosek: sprawdzony skutek (zero rozłamu, brak spowolnienia) ma tylko F6; miękka kara w A* jest jedynym mechanizmem,
który da się złożyć z `Standard2` bez fazy kroków.

## 3. Najmniejszy port do `Standard2`

### Szkic

1. Zostawić F6 bez zmiany algorytmu: `planGroupLanes` w `issueGroupWalk`, `laneMaskFor` w `planRoute`.
2. Parametry: `laneOffPenalty` 40 i `laneWidth` 0 (dziś `AlternativeRules`) przenieść do małej sekcji `lanes` w `movement.json`
   (lub pola `group`); `groupRules()` nie jest już potrzebne w `group_lanes.cpp:107`/`unit_walk.cpp:137`.
3. Włączenie: `m_movementMode == Standard2` (po usunięciu trybów: zawsze). Bez nowego stanu `Group`; pola i zapis już są.
4. Opuszczenie trasy: bez zmian, strefa `fixed` wokół `orderTile`; rezerwacje można pominąć (puste w `Standard2`).

### Reużycie i koszt (szacunek linii produkcyjnych)

| Pozycja | Linie |
|---|---|
| zachowane z `Alternative` bez zmian: `group_lanes.cpp` 161, `TileMask`/`LaneMask` ~30, hak A* ~4, `Group` pola + zapis ~35, `LaneCache` ~20, `laneOnMap` ~12 | ~260 |
| zmiany: odczyt parametrów, warunek trybu, czyszczenie przy rozkazie i zmianie składu (cztery miejsca już są), sekcja JSON + parser | ~40-60 |
| warianty do pomiaru (np. kara rosnąca z odległością, korytarz dopiero przy dłuższej blokadzie) | +30-50 każdy |

Port to ~50 nowych linii (limit wycinka ~300 spełniony), pod warunkiem że kod pasów nie zniknie z usunięciem trybów:
usuwać `Alternative` dopiero po wydzieleniu pasów (inaczej ~300 linii od zera).

### Zapis

Pola `laneStart/laneRoute/laneOffsets` są już w formacie (`group.hpp:172-190`), więc zostawienie ich nie zmienia zapisu.
Usunięcie pól wraz z `Alternative` zmienia format; wtedy wersja zapisu +1 (polityka bez migracji, ADR-0012 pkt 1).
Trasa zależy od zajętości w chwili rozkazu, więc musi pozostać w zapisie (ADR-0012, "Rozważone alternatywy").

### Interakcje z pchaniem i zamianą slotów

- Pchnięcie i `ChangeStepTo` (`unit_interaction.cpp`) nie planują trasy, więc kara ich nie dotyka; po pchnięciu
  przeplanowanie startuje poza pasem i wraca do niego kosztem 40 za kafel.
- Zamiana slotu (`tradeTargetsWithStanding`, `unit_interaction.cpp:181-202`) zamienia wpisy `members` i `orderTile`;
  `laneOffsets` jest po indeksie slotu, a indeks zostaje slotem, więc idący dostaje pas slotu, na który idzie: spójne.
  Zamiana zachodzi przy celu (strefa `fixed`, bez kary), więc dotyka pasa tylko wyjątkowo.
- Dowódca (`members.front()`) nie handluje; jego trasa to trasa pasa.

### Ryzyka

1. Zator pasów z zamianami przy n=60 za przeszkodą (7 timeoutów w Alternative z W2). Mechanizm nie wyjaśniony
   (hipoteza: zamiana ze stojącym vs kara za zejście z toru, `alt-mode.md:126`). `Standard2` ma inną zamianę (cele, nie
   kafle), ale brak jej w poligonie ([`flow-finish.md:157`](../../sessions/2026-10/2026-10-24-flow-finish.md)): pomiar wymaga dodania `Standard2` do harnessu.
2. Wężyk przy rozsianych przeszkodach (wyżej) i cel tuż za przeszkodą (E10 do przeniesienia osobno).
3. Pas = sztywne przesunięcie startowego bloku: przy rozproszonej grupie lub obrocie 180° pas członka nie odpowiada jego slotowi.
4. Koszt CPU: `laneMaskFor` robi liniowe szukanie slotu i O(długość trasy) na planowanie; cache ma jeden wpis, dwie
   grupy przeplanowujące się naprzemian budują maski za każdym razem (`alt-movement-closure.md:70`).
5. Odstępstwo widoczne dla gracza (trasy): wpis w `deviations.md` i decyzja użytkownika (reguła kontraktu), choć `standard2`
   i tak już odbiega od Remake'a.

## 4. Ocena pomysłu użytkownika (kolumna przesunięta bocznie w stronę slotu)

- **`Alternative` już to robi, z jedną różnicą.** Pas członka to trasa dowódcy przesunięta o stały offset
  (`group_lanes.cpp:84-86, 111`). Offset jest pozycją startową względem dowódcy, nie offsetem slotu. Gdy oddział stoi
  w szyku skierowanym zgodnie z marszem, przydział wybiera najbliższy slot (`group_order.cpp:555-592`), więc oba offsety
  praktycznie się pokrywają. To dokładnie "kolumna przesunięta bocznie", i to ona dała zerowy rozłam (F4/F6).
- **Różnica ma znaczenie przy obrocie.** Przy 180° offset slotu jest lustrzany do startowego: pas tylnego rzędu
  wypadałby przed dowódcą, czyli przez oddział. Offset startowy tego unika; zostawić. Wariant "tylko składowa boczna
  względem kierunku trasy" wymaga lokalnego kierunku trasy dla każdego kafla (nowy kod ~50 linii) i nie ma pomiaru.
- **Sznurki:** nie wynikają z kolumn, tylko z korytarza dowódcy jako wyjścia awaryjnego i z `laneWidth` 0. W wąskim
  przejściu sznurek jest nieunikniony. Tam, gdzie obok jest miejsce, pomaga kara rosnąca z odległością od pasa albo
  zmniejszanie offsetu członka krok po kroku, aż pas stanie się przechodni (ściskanie szyku przez przesmyk). To rozszerzenie,
  nie pomiar; warto sprawdzić po porcie jako drugi krok. `laneWidth` 1 zmierzone: formed 1075 vs 991, pchnięć 4005 vs 2227
  (`exp-follow.md:45`), więc szerszy pas nie jest darmowy.

## Rekomendacja

1. Przed usunięciem `Alternative` wydzielić pasy F6 (kod z sekcji 1) i włączyć je w `Standard2` z `laneWidth` 0, kara 40.
2. Dodać `Standard2` do poligonu (harness usunięty 2026-10-30 w 09b13d8; ostatnia wersja w f9f3e7d) i zmierzyć scenariusze D-past n=60 oraz rozsiane górki,
   zanim pasy staną się domyślne. Warunek powrotu pasów z zamknięcia sesji 32: 0 timeoutów w D-past n=60 i rozłam ≈ 0.
3. Wariant z karą rosnącą z odległością od pasa jako druga iteracja przeciw wężykowi.
Runner-up: wąski korytarz w stylu Flow (pas Czebyszewa 8 wokół trasy jako jedna wspólna maska, bez offsetów): prostszy,
bez zapisu offsetów, ale zmierzone F2 (wspólny pas) było wolniejsze i z większą liczbą pchnięć niż F6.
