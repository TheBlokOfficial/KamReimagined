# C11b: mapa kodu (aktywności, „Owner”, pasek HP domu, zaznaczenie po śmierci)

Źródła: ADR-0011 pkt 15, combat.md E16 (:454-461), `combat-ui-hp-owner.md`, gui-unit-panel.md Q3 (:158), kod z `src/`. Stan: C11a wdrożone (`group_attack.cpp`, `acceptsStorm`, kursor Attack).

## Stan zastany (zweryfikowane)

- Jednostka nie ma paska HP (R4); pasek w panelu grupy to Condition (`army_panel.cpp:106,146`). **Panelu domu i zaznaczenia domu nie ma**: `GameInput` zna tylko `std::optional<GroupSelection>` (`game_input.hpp:106`), `PanelUi` tylko stronę grupy (`panel_ui.hpp:75-76`). Pasek HP domu wymaga więc strony domu i zaznaczenia domu: to najcięższy wycinek.
- `World::warriorActivity` z E16 **nie istnieje**; aktywność to dziś `Walk ? 196 : 197` (`group_panel.cpp:40-41`, stałe `group_panel.hpp:23-24`).
- `lastEvents()` (`world.hpp:308`) nie jest nigdzie czytane w `game`. Zdarzenia: `UnitDied{unit,type,owner,killerHand,tile}`, `GroupDied`, `HouseDamaged`, `HouseDestroyed{house,...}` (`world_event.hpp:19-85`).
- Śmierć członka: `leaveGroup` usuwa go z `group->members` w tym samym ticku co `UnitDied` (`unit_death.cpp:34-37,115-133`); pusta grupa → `GroupDied`. `validateSelection` kasuje zaznaczenie umarłej grupy (`game_input.cpp:53-57`). Zaznaczenie żywej grupy z martwym `member` pokazuje dziś lidera (`shownMember`, `group_panel.cpp:10-21`), a E16 chce „najbliższego żywego”.

## Mapa miejsc

- `src/game/src/group_panel.cpp:40-41` — `groupPanelModel` — aktywność — zastąpić funkcją `warriorActivityText(world, member, group)` (Firing/Fighting/Storm attack/Attacking house/Moving/Attacking/Idle; kolejność z Q3).
- `src/game/include/kr/game/group_panel.hpp:19-24` — stałe tekstów — dopisać ids pozostałych `TX_UNIT_TASK_*` (**nie zweryfikowane**: tylko 196 Moving, 197 Idle są w kodzie; reszta w zakresie TID 198-220, sprawdzić w `docs/research/kam-remake/gui-texts.md` i `text.*.libx`).
- Dane do aktywności: `Unit::action` (`FightAction` `unit.hpp:226`, `StormAction` :263, `WalkAction` :117), `MemberOrderTask::current == MemberOrder::AttackHouse` (:334), `attackingUnit` (:328) w `Unit::task` (`UnitTask` :407); „dystansowy” z `types.types[type]` / statystyk jednostki.
- `src/ui/include/kr/ui/army_panel.hpp:42-54` — `GroupPanelModel` — dodać `std::string ownerName` (UI nie zna `sim`).
- `src/ui/src/army_panel.cpp:99,132-134` — flaga `m_flag` — w `apply` ustawić `hint = Format(texts.text(1113), ownerName)` (podstawienie `%s`; wzór `hintWithKey` :33) i `interactive = true`; hit-test bierze kontrolkę z hintem (`widgets.cpp:221`).
- `src/game/src/hand_name.hpp/.cpp` (nowe, dopisać do `src/game/CMakeLists.txt`) — `handOwnerName(world, hand, localHand, texts)` — kolejność z research (3): człowiek → „Ty” (272), AI → „Classic AI %d” (1217), `%d = hand + 1`. Źródło kontrolera: `World::handController(hand)` (`world.hpp:85`, `Human`/`Ai`). Ręka lokalna: `GameInput::localHand()`.
- `src/game/src/game_input.cpp:81-90` — `showSelection` — wywołuje `groupPanelModel`; tu podać `ownerName` (potrzebne `PanelUi::texts()` `panel_ui.hpp:65`).
- `src/game/src/game_session.cpp:20-38` — `advance`/`simulateTick` — po `m_world.tick()` skopiować `lastEvents()` do `m_frameEvents` (czyszczone na początku `advance`; ticki nadrabiane też); akcesor w `game_session.hpp`.
- `src/game/src/application.cpp:661-664` — pętla — między `advance` a `validateSelection` wywołać `m_input.onEvents(world, events)`.
- `src/game/src/game_input.cpp` (nowa `onEvents`) + `game_input.hpp:46-48` — `UnitDied` zaznaczonego `member` przy żywej grupie → `member` = żywy członek najbliższy `UnitDied.tile` (pozycja `Unit::next`); `HouseDestroyed` zaznaczonego domu → kasuje zaznaczenie domu.
- `src/ui/include/kr/ui/house_panel.hpp`, `src/ui/src/house_panel.cpp` (nowe, `src/ui/CMakeLists.txt`) — `HousePanelModel{name, teamColor, ownerName, health 0..1, healthCaption}`, `HousePanel`: flaga `(0,17)` z hintem Owner, `addPercentBar` `(120,50)` 55×15 (research (2), `GH:209`).
- `src/ui/src/widgets.cpp:445-446` + `drawPercentBar` :80 — podpis paska — dziś `PercentBar` nie rysuje `text`; dodać wyśrodkowany `fntMini` biały z cieniem (+1,+1) (`PB:106-140`). Sprawdzić, czy `FontId` ma Mini.
- `src/game/src/panel_ui.cpp:23,43-52` + `panel_ui.hpp:41-83` — `PanelUi` — drugie `showHouse(model)`, strona domu w `relayout`; `PanelUpdate` bez zmian.
- `src/game/src/house_panel.cpp` + `include/kr/game/house_panel.hpp` (nowe) — `housePanelModel(world, house, localHand, texts)`: `cur = houseMaxHealth[type] − House::damage` (`house.hpp:21`, `world.unitDefinitions().houseMaxHealth` `unit.hpp:65`), podpis `cur/max`; nazwa domu: id tekstu **niezweryfikowany**.
- `src/game/src/game_input.cpp:111-130` — `updateSelection` — LPM na własny dom (`world.houseAt(tile)`, owner == localHand) → `m_houseSelection`; wykluczanie z `m_selection`; kliknięcie zakładki kasuje oba (:68-70).

## Przypisy

- `ui` nie zna `sim`: wszystko przez pola modeli liczone w `game`. Teksty rozwiązuje `ui` z `LocalizedTexts` po id; **nazwę ręki składa `game`** (ma `texts()`), do `ui` idzie gotowy `std::string`.
- Ryzyko: `setHandController` nie jest wołane w `game` (jedyne trafienie `world.cpp:437`), więc wszystkie ręce są `Human` i AI pokaże „Ty”. Wystarczy wołanie w ładowaniu mapy albo przyjąć „Ty” tylko dla `localHand`, a pozostałe `Human` jako „Classic AI”. Rozróżnienia Advanced/Classic i nazw misji (`libx` 100+) brak w `sim`: pominąć, zapisać w Attention.
- Zdarzenia nie są stanem (nie zapisywane, nie hashowane); czytać po każdym ticku, w tym nadrabianym.
- Pasek HP domu: wygląd stały zielony bez progów (research (2)). Wrogi dom nie jest zaznaczalny w grze zwykłej, więc zaznaczać tylko własne.
- Testy: `tests/game/group_panel_test.cpp` (aktywności, nazwa ręki), `tests/ui/army_panel_test.cpp` (hint flagi); `onEvents` testowalne na `GameInput` bez okna.

## Proponowane wycinki

| Wycinek | Cel | Pliki | Linie prod. |
|---|---|---|---|
| S1 aktywności | `warriorActivityText` | `group_panel.hpp/.cpp`, test | ~45 |
| S2 Owner | `ownerName`, hint flagi, `hand_name` | `army_panel.hpp/.cpp`, `hand_name.*`, `game/CMakeLists.txt`, `game_input.cpp:81-90`, test | ~60 |
| S3 zaznaczenie po śmierci | `m_frameEvents`, `onEvents` | `game_session.hpp/.cpp`, `game_input.hpp/.cpp`, `application.cpp:661-664`, test | ~50 |
| S4a strona domu (ui) | `HousePanel`, podpis paska | `house_panel.hpp/.cpp`, `widgets.cpp`, `ui/CMakeLists.txt`, test | ~90 |
| S4b zaznaczenie i model domu (game) | `housePanelModel`, `PanelUi::showHouse`, LPM na dom, `HouseDestroyed` | `house_panel.hpp/.cpp` (game), `panel_ui.hpp/.cpp`, `game_input.hpp/.cpp`, `game/CMakeLists.txt` | ~100 |

Równoległość: S1 ‖ S3 ‖ S4a (pliki rozłączne). S2 dotyka `game_input.cpp:81-90` (S3 i S4b też tam), więc S2 po S3 albo scalić ręcznie; S1 i S2 dotykają `group_panel.cpp`/`showSelection` w jednym wierszu (S1 pierwszy). S4b po S3 (wspólne `game_input.*`) i po S4a (używa `HousePanelModel`). Kolejność: {S1, S3, S4a} → S2 → S4b.
