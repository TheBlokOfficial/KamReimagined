# 2026-10-24: sesja 31, tryb ruchu alternatywnego

## Zakres

- W zakresie: tryb ruchu alternatywnego (odstępstwo #25): mapa kodu, notatka projektowa, design review, ADR;
  przełącznik `standard` / `alternatywny` (ustawienie meczu z argumentu uruchomienia, zapis, replay, hash);
  implementacja kandydatów z [movement-recon](../../recon/movement-recon/README.md) (F6, W2, W1b, R4, P2,
  `orderDoneEvery` 3) za przełącznikiem; testy.
- Poza zakresem: opcja hosta lub świata w UI, walka część 2, zmiany trybu standardowego.

## Zrobione

- Mapa kodu trybu: [movement-recon/code-map.md](../../recon/movement-recon/code-map.md).
- Notatka projektowa [alt-movement-mode.md](../../../design/alt-movement-mode.md), design review
  [reviews/alt-movement-mode.md](../../reviews/alt-movement-mode.md), ADR
  [0012](../../../decisions/0012-alternative-movement-mode.md) (Accepted).
- Przełącznik (ADR pkt 1–3): `kr::sim::MovementMode`, `World::movementMode()`, `--movement-mode
  standard|alternative`, wersja zapisu 3; `1df999b`.
- I1 (pkt 4, 5, 6, 11): sekcja `alternative` w `assets_src/units/movement.json` (liczby i flagi elementów),
  `data::AlternativeRules`, `World::groupRules()` (`EffectiveGroupRules`), rezerwacje P2 (`Group::reservations`),
  dowódca kończy na celu (`Group::leaderCorrections`); `78c3d3f`. Code review: bez błędów w `src`, dwie luki w testach
  (Otwarte).
- I2 (pkt 7, 8, 9): W2, W1b (tylko własna grupa), R4 (`MemberOrderTask::departTick`) w `unit_interaction.cpp`
  i `group_order.cpp`; `2b87d09`.
- I4 (pkt 10): pasy F6 w `src/sim/src/group_lanes.cpp`, `LaneMask` w pathfinderze, `Group::laneStart/laneRoute/
  laneOffsets`; `4ada89f`, scalone `1fcc589`.
- Poligon: opcja `--movement-mode`, budowanie przeciw dowolnemu worktree
  ([proving-ground.md](../../recon/movement-recon/reports/proving-ground.md)); tryb `standard` po przełączniku daje CSV
  identyczne z bazą co do bajtu (1187 przebiegów).

## Decyzje

- deviation: build na Linuksie (`build/linux`, GCC 13, `KR_WARNINGS_AS_ERRORS=OFF`, GLFW bez X11/Wayland, zależności
  z klonów git w scratchpadzie) zamiast `check` z kontraktu — sesja w chmurze; pełny `check` u użytkownika.
- deviation: commit na gałąź sesji `claude/ecstatic-ramanujan-bxk364` zamiast na `main` i gałęzi funkcji — chmura
  pozwala pushować tylko na gałąź sesji; gałąź sesji 30 (`claude/cool-newton-gs4i9a`) scalona do niej.
- Rozmiar wycinków (użytkownik, sesja 31): każdy wycinek agenta do ~120k tokenów kontekstu; większe dzielić.
- ADR-0012 Accepted po design review; przyjęte wszystkie poprawki przeglądu (E1 niezmiennik jako trajektoria, bez
  wczytywania v2; E3 akcesor i flagi elementów; E5 rezerwacje w korektach; E7 ochrona tylko przed własną grupą; E8
  tick wymarszu odporny na korekty, tylko grupa stojąca; E9 offsety w stanie; E10 definicje, start 10) — wszystkie
  rankowalne obiektywnie (poprawność, determinizm), bez zmiany zakresu.
- deviation: Pipeline „wycinek z nowym ADR-em to dwie sesje” — ADR i implementacja w jednej rozmowie; kontekst
  orkiestratora mały, użytkownik chce testu w grze; implementacja po commicie ADR-u.
- Odstępstwa implementacji od łat (przyjęte): rezerwację P2 dostaje też slot 0 dowódcy; tick wymarszu R4
  `m_tick + 1 + gap·rang`; R4 obejmuje też obroty po przekątnej; pasy F6 bez ponownego A* bez kary; v3 jedna wersja
  zapisu dla całej gałęzi (nie ma jej na `main`).

## Decyzje użytkownika

- Wycinki agentów do ~120k tokenów kontekstu.
- Sesja kończy się po implementacji; review, testy i pomiar w następnej sesji.

## Otwarte

- Code review I2 i I4 (`2b87d09`, `4ada89f`, merge `1fcc589`) nie zrobione — bramka przed merge do `main`.
- Testy `test-writer` dla całego trybu nie napisane; luki z review I1: pkt 11 z obcym, który nigdy nie schodzi
  z kafla rezerwacji; odrzucenie rezerwacji przy wczytaniu (slot nierosnący/zdublowany, ≥ liczba członków, kafel poza
  mapą).
- Połączenie elementów niezmierzone na poligonie (ADR pkt 13): pełny tryb, przebiegi „bez jednego elementu”,
  `rowDepartGap` ∈ {3, 4, 6, 8} przy `orderDoneEvery` 3, scenariusz dowódcy A na slocie obcego B, D-split.
- Do obejrzenia na poligonie: członek `!exact` stojący na kaflu rezerwacji dowódcy zużywa wspólny budżet korekt
  (`suits`, `group_order.cpp`).
- Kod składu grupy (śmierć, podział) jeszcze nie istnieje; czyszczenie rezerwacji i pasów przy zmianie składu
  wymagane komentarzem przy polach — do zrobienia z walką.
- Pełny `check` (Windows, MinGW, ostrzeżenia jako błędy) nie uruchamiany; Linux z `KR_WARNINGS_AS_ERRORS=OFF`.
- Linux: `tests/core/state_hasher_test.cpp:25` i `archive_test.cpp:50` nie kompilują się pod GCC/Linux
  (`static_assert` z `long`, a `int64_t` = `long`); `-Wrange-loop-construct` w `tests/sim/interaction_test.cpp:205`,
  `tests/render/terrain_gpu_test.cpp:477`, `tests/sim/terrain_generator_test.cpp:82,123`. MinGW nie zgłasza.
- Do decyzji użytkownika: czy P2 (pkt 6) i dowódca na celu (pkt 11) wchodzą też do trybu `standard`.

## Następne sesje

1. **Tryb ruchu alternatywnego, domknięcie** (sesja 32): code review I2 i I4, `test-writer` dla trybu (ADR-0012,
   przegląd „Testy do przypięcia”), poprawki, pomiar na poligonie (ADR pkt 13), wyłączenie flagą elementu
   z regresją; potem merge do `main` i ocena w grze przez użytkownika. Start: ten raport, ADR-0012.
2. **Walka, część 2** (C1a, C2a od nowa): według [roadmapy](../../../roadmap.md).

## Następne briefy

### Code review I2 i I4

```
Agent: stack:reviewer, model opus
Goal: code review wycinków I2 (W2, W1b, R4) i I4 (pasy F6) trybu ruchu alternatywnego względem ADR-0012 i Definition
  of done, przed merge do main.
Read: git diff 78c3d3f 1fcc589 -- src (≈ 430 linii produkcyjnych; testy tylko pod tezy); docs/decisions/
  0012-alternative-movement-mode.md pkt 2, 7–10, 12; docs/archive/reviews/alt-movement-mode.md wiersze E6–E9;
  kontekst kodu zakresami wokół hunków.
Constraints: tylko odczyt; budżet ≤ ~100k tokenów. Szczególnie: niezmiennik Standard (żadna gałąź bez flagi),
  stan w visit i zerowanie przy ponownym użyciu slotu puli, remisy, zakleszczenia W2/W1b (zamiany w kółko przy
  zerowych progach interakcji — zgłoszone przez implementera), koszt CPU pasów na planowanie, R4 `departTick`
  przy korektach. „Brak ustaleń” dopuszczalne.
Done when: ustalenia z path:line, ważnością, scenariuszem awarii i poprawką.
```

### Pomiar trybu na poligonie

```
Agent: stack:implementer, model sonnet
Goal: zmierzyć połączenie elementów trybu alternatywnego (ADR-0012 pkt 13) i wskazać elementy z regresją.
Read: docs/archive/recon/movement-recon/reports/proving-ground.md (budowanie przeciw worktree, opcje); docs/design/
  movement-recon/README.md tabela „Wyniki” (oczekiwane efekty); docs/decisions/0012-alternative-movement-mode.md
  pkt 4, 13; assets_src/units/movement.json sekcja `alternative`.
Constraints: worktree w scratchpadzie od HEAD gałęzi; build Release bibliotek jak w proving-ground.md (zależności
  z klonów git, bez pobierania archiwów); przebiegi: baza (c2ceea1), standard (HEAD; cmp z bazą), alternative pełny,
  6× bez jednej flagi (warianty movement.json przez `--movement`), `rowDepartGap` 3/4/6/8; nowe scenariusze z ADR
  pkt 13 dopisane do harness.cpp. Raport ≤ 8 KB: docs/archive/recon/movement-recon/reports/alt-mode.md (tabele per rodzina:
  done, LD, P/E/S, TO, fail, splitMembers, sharedTargets). Bez zmian src/.
Done when: raport z werdyktem per element (zostaje / wyłączyć flagą) i commit harness + raportu.
```

## Stan

- branch: `claude/ecstatic-ramanujan-bxk364` (wypchnięta, zawiera gałąź sesji 30); niezacommitowane zmiany: nie;
  checks: build Linux Debug (bez `-Werror`), `ctest -LE slow -E kr_core_tests` 653/653; pełny `check` nie
  uruchamiany.
