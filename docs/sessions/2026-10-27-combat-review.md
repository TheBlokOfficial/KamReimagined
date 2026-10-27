# 2026-10-27: sesja 45, przegląd kodu walki

## Zakres

- W zakresie: przegląd `b418680..main` (~3900 dodanych linii w `src`/`tests`, wycinki C0a–C8a, C12a–C12b):
  recenzenci w czterech obszarach (walka wręcz i śmierć; pociski i ich render; oddział, ruch i cel „dom”; świat,
  zapis, zdarzenia, determinizm), `test-writer` dla brakujących testów-kotwic ADR-0011 w trzech obszarach (wręcz,
  HP/śmierć/oddział, pociski), poprawki jednym implementerem na obszar, pełny `check`, przesunięcie znacznika
  „Ostatni przegląd kodu” w roadmapie.
- Poza zakresem: nowe wycinki walki (C6 i dalej), `standard2`, porządki worktree.

## Zrobione

- Przegląd `b418680..c45fb84` w czterech obszarach. Walka wręcz i śmierć: 1 usterka. Pociski: 1 usterka odrzucona
  po researchu, 1 drobna. Oddział, ruch i cel „dom”: bez usterek. Świat i zapis: 1 średnia, 2 drobne. Zapis i hash
  obejmują wszystkie nowe pola, kolejność ticku i strumienie RNG są zgodne z ADR-0011 pkt 2.
- R1-1 poprawione, `b9544e1`: jednostka dystansowa kończy `FightAction` (`endFight`), zamiast zadawać obrażenia
  wręcz z 4–11 kafli; do czasu C6. Poprawka prosto na `main` (5 linii, zielony pełny `check`).
- Testy-kotwice ADR-0011: wręcz `80da56e` (7 przypadków: C9, C11, C13, C16, C18, C19, C22–C26) i HP/śmierć/oddział
  `4fc1ee0` (7 przypadków: C44–C50, C52, C53, C57). Bez defektów.
- Testy pocisków (10 przypadków, C33–C43, #21, Q3): napisane, niezbudowane, zaparkowane na gałęzi
  `test/projectile-anchors`; na `main` plik jest zaślepką.
- Pełny `check` na `b9544e1`: szybki zestaw 819/819, `[slow]` 6/6, build bez ostrzeżeń.
- Znacznik przeglądu w roadmapie przesunięty na `c45fb84`.

## Log decyzji

- Recenzenci bez nadpisania modelu (opus): logika `sim` z determinizmem i zapisem.
- Testy `test-writer`a w trzech nowych plikach zarejestrowanych z góry przeze mnie, żeby równoległe agenty nie
  edytowały `tests/CMakeLists.txt`; pracują w głównym checkoucie, każdy we własnym katalogu builda, commit tylko
  swojego pliku na `main` (same testy).
- R2-1 (zwierzę na kaflu lądowania liczone jako sojusznik) odrzucone: Remake `CheckAlliance` zwraca sojusz dla ręki
  zwierząt („In KaM animals are always friendly”, `src/hands/KM_HandsCollection.pas:867-873`), nasz kod jest zgodny.
- R4-1 (odcisk schematu bez pocisku i elementu `offenders`): bez podbicia wersji, bo układ zapisu się nie zmienia;
  przeliczyć wiersz v12 w tabeli odcisków.
- Przy 10 % budżetu tokenów (polecenie użytkownika) bez nowych agentów: poprawki i dokończenie testów pocisków idą
  do następnej sesji jako briefy.

## Odłożone

- R2-2: ADR-0011 pkt 7 mówi „`fromRatio` half-even”, kod `Fixed::fromRatio` zaokrągla w dół; poprawić zapis ADR-u
  (różnica 1 jednostki surowej, niewidoczna).
- Render pocisku o tick później niż Remake w trybie domyślnym (bez interpolacji): Remake rysuje
  `(T − fireTick + 1)·speed` (`src/KM_Projectiles.pas:374-375`, `src/game/KM_Game.pas:1540-1547`, interpolacja
  domyślnie wyłączona); dopisać do research §11 i poprawić `elapsed` w snapshocie lub w `game`.
- R1 Attention: przy zmianie celu w `FightAction` (`combat_fight.cpp:160-171`) brak ustawienia `attackingUnit`
  i wezwania ofiary; sprawdzić w Remake'u przed C6. Brak bramki `¬inFight` przy kontroli co 6 ticków
  (`unit_walk.cpp:193`) zacznie mieć znaczenie w C6.
- R3 Attention: `destroyHouse` (C8b) musi przerwać marsze z `WalkAction::house` na zniszczony dom, inaczej zapis po
  zniszczeniu nie wczyta się (`world.cpp:538`).
- R4 Attention: niezmiennik `houseAttackPhase` i zdarzenie `RangedAttackNoRoute` przychodzą z C8b/C7b.


## Decyzje użytkownika

- Przy 10 % budżetu tokenów bez nowych agentów.

## Otwarte

- C16 (test-writer wręcz): cios przychodzi w +6/+7/+8 od ticku utworzenia `FightAction`, bo krok 0 biegnie tick
  później; test liczy od kroku 0. Jeśli specyfikacja liczy od ticku utworzenia, jest tu przesunięcie o 1 tick.
- Bez testów: C17, C20, C21 (cel odchodzi, rozkaz w trakcie walki), C45a, C51, C55 z `pruneGrace` (#22), C78.
- Testy-kotwice przekroczyły budżet ~200 linii (~300–380); większość to harness świata walki.
- Punkty otwarte z [raportu sesji 44](2026-10-27-combat-impl-6.md), sekcja „Otwarte”, bez zmian.

## Następne sesje

1. **Poprawki po przeglądzie** (brief niżej), z dokończeniem testów pocisków z gałęzi `test/projectile-anchors`.
2. **Walka, część 7**: według [raportu sesji 44](2026-10-27-combat-impl-6.md), „Następne briefy” (mapy C6 i C7a);
   do briefu mapy C6 dodać dwa punkty z sekcji „Odłożone” (zmiana celu w `FightAction`, bramka `¬inFight`).
3. **Gra: test walki i pocisków** przez użytkownika, jak w raporcie 44; łucznicy nie walczą do czasu C6.
4. **Porządki**: stare worktree w `.claude/worktrees/` i katalogi `build/tw-*`.

## Następne briefy

### Poprawki po przeglądzie

```
Agent: stack:implementer, model sonnet
Goal: poprawki z przeglądu sesji 45 i dokończenie testów pocisków.
Read: src/sim/src/world_save.cpp:63-79, tests/sim/world_save_test.cpp:115-128 (odcisk schematu);
  src/sim/src/world.cpp:166-175, src/sim/src/unit_death.cpp:95-110 (DieTask); src/sim/include/kr/sim/world.hpp
  `lastEvents` (Grep); gałąź `test/projectile-anchors`, plik tests/sim/projectile_anchor_test.cpp.
Size: 4 zmiany, reading ≈ 25k, expected peak ≈ 60k.
Zmiany:
1. `worldSchemaFingerprint`: odwiedzić też `Pool<Projectile>` z jednym `Projectile{}` i `Group` z jednym elementem
   `offenders`; bez podbicia `kWorldSaveVersion` (układ bez zmian), przeliczyć wiersz v12 tabeli odcisków.
2. Odczyt: odrzucić `DieTask.startTick > tick` (inaczej niedomiar w `m_tick - startTick`).
3. Komentarz przy `lastEvents()`: obejmuje zdarzenia z ticku; `hit`/`kill` wołane między tickami giną.
4. Testy pocisków: przenieść plik z gałęzi `test/projectile-anchors` na gałąź poprawek, dodać `<string>`,
   `<tuple>`, `<utility>`, zbudować, uruchomić `[projectile]`; niepasujące zgadywania API poprawić, czerwony
   przypadek zgodny ze specyfikacją zostaje z `[!mayfail]` i trafia do raportu.
Constraints: gałąź `fix/combat-review`; pełny szybki zestaw raz po buildzie; poza tym bez zmian zachowania.
Done when: build bez ostrzeżeń, szybki zestaw zielony, commity na gałęzi.
```

Do zrobienia samemu (dokumenty): ADR-0011 pkt 7 „`fromRatio` half-even” → „zaokrąglenie w dół”; research
`combat-projectiles.md` §11: render w trybie domyślnym o krok przed naszym (sekcja „Odłożone”).

## Stan

- gałąź: `main` = `b9544e1` + ten raport i roadmapa; niewypchnięte. Gałąź `test/projectile-anchors` (WIP) niescalona.
- testy: pełny `check` zielony na `b9544e1` (819/819 i 6/6 `[slow]`).
- bez przeglądu: `c45fb84..main` = tylko testy z tej sesji i poprawka R1-1.

- deviation: skill `end` niewczytany — 10 % budżetu; raport w formacie raportu 44.
