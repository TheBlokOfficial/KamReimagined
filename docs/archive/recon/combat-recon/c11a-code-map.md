# C11a: mapa kodu (PPM na wrogu, kursor Attack, szturm)

Źródła: ADR-0011 pkt 15 i :242, ADR-0010 pkt 8, 10, 11, combat.md E16 (tabela wymagań `game`/`ui`), kod z `src/`.

## Stan zastany (zweryfikowane)

- Komendy `OrderGroupAttackUnit{group, target}`, `OrderGroupAttackHouse{group, house}`, `OrderGroupStorm{group}` są już w `Command` (`src/sim/include/kr/sim/command.hpp:60-80`), a `World::orderGroup*` w `world.hpp:226-235`. Brakuje tylko strony `game`/`ui`.
- Kursor `Attack` nie istnieje w `CursorKind` (`panel_layout.hpp:49-62`: Default, Scroll0..7, Drag, Info). Sprite to GUI.rxx 457, offset (20, 10) (`gui-widgets.md:147`, `kmcAttack`).
- Ładowanie kursorów: pętla po `kCursorKindCount` w `game_ui.cpp:134-139` bierze `assets.gui[numer-1]` wg `cursorSpec(kind).sprite`; `buildCursors`/`showCursor` (`game_ui.cpp:166-200`) tworzą uchwyty GLFW. Nowy wpis w enumie i w `kSpecs` wystarczy, bez zmian w ładowaniu.
- Szturm: przycisk `ArmyButton::Storm` i klawisz X już są (`army_panel.hpp:72`), ale wyłączone na sztywno: `army_panel.cpp:76-81` (`armyButtonEnabled` zwraca false), `group_panel.cpp:76-81` (`armyCommand` zwraca nullopt). `armyKeyAction` (`army_panel.cpp:86-93`) szanuje `armyButtonEnabled`, więc skrót zadziała sam.

## Mapa miejsc

- `src/ui/include/kr/ui/army_panel.hpp:42-52` — `GroupPanelModel` — model panelu — dodać `bool acceptsStorm = false`; zaktualizować komentarz :108.
- `src/ui/src/army_panel.cpp:67-84` — `armyButtonEnabled` — aktywność przycisków — `case Storm: return model.acceptsStorm;` (reszta bez zmian).
- `src/game/src/group_panel.cpp:23-54` — `groupPanelModel` — game wypełnia model ze `sim` — `acceptsStorm = acceptsOrders && sim::acceptsStorm(world.groupOrderContext(group))` (nagłówek bramki już włączony :2).
- `src/game/src/group_panel.cpp:56-84` — `armyCommand` — przycisk na komendę — `Storm` → `sim::OrderGroupStorm{group}`.
- `src/game/include/kr/game/` (nowy `group_attack.hpp`, `src/group_attack.cpp`, dopisać do `src/game/CMakeLists.txt`) — czysta funkcja `attackTargetAt(world, hand, selection, unit, tile)` → `std::variant`/optional z `Command` albo celem — wspólny predykat dla rozkazu i kursora: jednostka (`isPickableUnit` + `sim::isEnemy(world, hand, owner)`) ma pierwszeństwo, inaczej `world.houseAt(tile)` z `isEnemy` na `house.owner`; `fullyRevealed(world, hand, tile)` dla kursora.
- `src/game/src/game_input.cpp:109-124` — `updateSelection` — liczy `unit` pod kursorem i `m_overOwnUnit` — tu policzyć `m_overEnemy` (hover tile z `m_hover`, ustawiany wcześniej w :93).
- `src/game/src/game_input.cpp:126-141` — `updateMarch` — PPM → marsz — dodać: gdy `wasReleased(Right)`, marsz nie był aktywny na początku klatki, kursor w mapie i bez przechwycenia → `attackTargetAt` na jednostce z `session.unitAt` i tile z `m_hover` → `session.enqueue(localHand, komenda)`.
- `src/game/src/game_input.hpp:66,103` — `overOwnUnit`/`m_overOwnUnit` — dodać `overEnemy()` i `m_overEnemy`.
- `src/game/src/group_march.cpp:104-106` — `GroupMarch::start` — blokada wyboru kierunku na obcej jednostce — dziś `owner != hand`; zamienić na `isEnemy`, żeby sojusznik nie blokował (patrz przypisy). Dom blokuje już :109-112 (`TileLock::House`), bez zmian.
- `src/game/include/kr/game/panel_layout.hpp:49-62` oraz `src/game/src/panel_layout.cpp:6-18` — `CursorKind`, `cursorSpec` — dodać `Attack` przed `Count` i wpis `{457, 20, 10}`.
- `src/game/src/application.cpp:715-727` — `cursorKind` — wybór kursora — po przewijaniu krawędzią, przed `Info`: `m_input.overEnemy() ? CursorKind::Attack : ...`.

## Przypisy

- Granice: `ui` zależy tylko od core, platform, data, render (`src/ui/CMakeLists.txt:2`; `overview.md:45`), nie zna `sim`. Wrogość i `acceptsStorm` UI dostaje więc wyłącznie przez pole modelu (`GroupPanelModel`), tak jak dziś `acceptsOrders` (`group_panel.cpp:50-52`, odczyt `army_panel.cpp:72`). To zapytanie na `const World&` co klatkę (`showSelection`, `game_input.cpp:80-89`), nie snapshot. `game` zna `sim` (`DEPS ... sim render ui`).
- Analog Walk/Halt: przycisk → `ArmyAction` (`panel->update`, `game_input.cpp:66-75`) → `armyCommand` → `session.enqueue`. PPM → `GroupMarch::update` → `OrderGroupWalk` → `session.enqueue` (:137-139). Sim i tak odrzuca niedozwolone rozkazy (bramka), UI tylko nie zaczyna akcji.
- Reguły z badań (`gui-selection-orders.md:121-122,141,159`): rozkaz przy puszczeniu PPM; jednostka przed domem; grupa melee w walce — kursor nadal `Attack`, rozkaz po cichu odrzucony; kursor tylko dla własnej zaznaczonej grupy i odkrytego kafla.
- Ryzyko 1: dom wskazywany przez kafel terenu (`pickTerrain`), nie przez sprite; wierzch dużego domu może wypaść na kafel za nim. Zgodne z Remake (`gCursor.Cell`), ale sprawdzić w grze.
- Ryzyko 2: puszczenie PPM w tej samej klatce co koniec marszu (`m_march.update` zwraca rozkaz) nie może dać drugiego rozkazu; stąd odczyt `march.active()` przed `update`. Pierwotne wciśnięcie poza mapą (panel) a puszczenie nad wrogiem: rozważyć flagę „wciśnięty w mapie”.
- Ryzyko 3: `start()` dziś blokuje marsz na każdej cudzej jednostce, także sojuszniczej; po zmianie na `isEnemy` zmieni się zachowanie wobec sojuszników (nie sprawdzono, co robi Remake). Decyzja implementera: zostawić `owner != hand` i dopisać do Attention.
- Poza zakresem: głosy `spAttack`/`spStormAttack` (E16): `game` nie linkuje `audio` (`src/game/CMakeLists.txt:2`), więc pomijamy. Aktywności walki w panelu (`activityText` :40-41) i `warriorActivity` to osobny punkt (pkt 11 ADR-0010 końcówka).
- Testy do zmiany: `tests/ui/army_panel_test.cpp:94` i `tests/game/group_panel_test.cpp:55` oczekują wyłączonego Storm; `tests/game/panel_layout_test.cpp` (kursory); `tests/game/group_march_spec_test.cpp:151` (wróg-serf blokuje marsz; zostaje).

## Proponowane wycinki

| Wycinek | Cel | Pliki | Linie prod. |
|---|---|---|---|
| S1 szturm | przycisk i X aktywne przy `acceptsStorm`, komenda | `army_panel.hpp/.cpp`, `group_panel.cpp`, testy ui+game | ~25 |
| S2 atak PPM + kursor | `attackTargetAt`, rozkaz przy puszczeniu PPM, `CursorKind::Attack` | `group_attack.hpp/.cpp`, `CMakeLists.txt`, `game_input.hpp/.cpp`, `group_march.cpp`, `panel_layout.hpp/.cpp`, `application.cpp`, testy | ~110 |

S1 i S2 mają rozłączne pliki, mogą iść równolegle (S1 dotyka `group_panel.cpp`, S2 nie). Gdyby S2 był za duży: S2a predykat + rozkaz (~70), potem S2b kursor (~40, zależy od S2a przez `game_input` i predykat).
