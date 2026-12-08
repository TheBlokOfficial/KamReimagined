# Message log: horn without an entry (owner bug 11) - diagnosis

Read only; nothing was built or run. Remake tags: **O** Observable, **I** Internal. Remake paths are under
`D:\Projekty\kam_remake_ref\src` (r16397 behaviour; no later changelog entry was checked for these rows).

## 1. Cause

The horn and the log have two independent feeds. The sound director plays the horn for four event types. The
match screen adds a log entry for one of them only (`TroopHungry`). `HouseUnstaffed` ("house has no worker"),
`HouseExhausted` and `WareOrderCompleted` play the horn and are never turned into a log entry. The log type
cannot hold them anyway: a `NoticeLog::Entry` is `{group, tile, read}`, and the panel draws the hungry text
(id 180) on every row. The slice that built the log (B-039b) covered troops only; the three house events were
left with the horn from an earlier slice.

Sound (all four, local hand, not Lost) - `src/game/src/sound_director.cpp:511-521`:

```
} else if constexpr (std::is_same_v<Event, sim::HouseUnstaffed> ||
                     std::is_same_v<Event, sim::HouseExhausted> ||
                     std::is_same_v<Event, sim::WareOrderCompleted>) {
    // Remake drops a message of a hand that has lost (KM_Game.pas ShowMessage).
    if (e.owner == localHand && world.handOutcome(localHand) != sim::HandOutcome::Lost) {
        playMessageNotice();
    }
} else if constexpr (std::is_same_v<Event, sim::TroopHungry>) {
```

Entry (only `TroopHungry`) - `src/game/src/match_screen.cpp:546-556`:

```
// Hungry-group notices of the local hand, unless it has Lost (Remake's ShowMessage). The horn is the
// sound director's.
if (m_ui != nullptr && m_session.world().handOutcome(m_input.localHand()) != sim::HandOutcome::Lost) {
    for (const sim::WorldEvent& event : m_session.frameEvents()) {
        const auto* hungry = std::get_if<sim::TroopHungry>(&event);
        if (hungry != nullptr && hungry->hand == m_input.localHand()) {
            const auto leader = groupLeader(m_session.world(), hungry->group);
            m_notices.add(hungry->group, leader ? leader->second : sim::TilePos{});
```

Entry type - `src/game/src/notice_log.hpp:17-21`:

```
struct Entry {
    sim::EntityId<sim::Group> group;
    sim::TilePos tile; // where the group stood when the notice was posted
    bool read = false;
};
```

Panel text, one fixed string for every row - `src/game/src/panel_ui.cpp:401` and `:417-419`
(`kNoticeHungryText = 180`, `src/game/include/kr/game/panel_ui.hpp:300`):

```
const std::string& text = m_texts.text(kNoticeHungryText);
...
if (label.text != text) { label.text = text; }
```

Row icon is also fixed to sprite 588, the group icon (`panel_ui.hpp:294`, `kNoticeRowSprite = 588`); Remake uses
587 for every non-group row.

Not the cause (checked): no dedupe or filter between sound and entry for house events (there is no entry path);
the 100 ms horn limiter (`sound_director.cpp:354-358`, `src/audio/include/kr/audio/spatial.hpp:52`) matches
Remake's (`media/KM_Sound.pas:141`, `:411-418`). A Lost hand is gated the same way for both. A second,
separate feed exists: script `MissionMessage` goes to `World::messageLog` and the script-message icons
(`match_screen.cpp:541-545`, horn gain 4.0); it never enters the NoticeLog (see row 3 below).

Visible consequence: if the game has only house events so far, the log icon is hidden
(`panel_ui.cpp:396`, `icon.visible = !read.empty()`), so the horn plays with nothing to open. After a hungry
group the icon exists, but the house message still has no row.

## 2. Our events vs Remake, per kind

| # | Kind | Remake trigger, text, icon, repeat (tag) | Ours: horn | Ours: entry | Match |
|---|------|-------------------------------------------|-----------|-------------|-------|
| 1 | Troop hungry (mkGroup) | `units/KM_UnitGroup.pas:1993-2002`: hungry member (`Condition < UNIT_MIN_CONDITION`, no food requested), check every 10 ticks (`:253`, `:2267`), first at once, then every `TIME_BETWEEN_MESSAGES` = 2400 ticks (`common/KM_Defaults.pas:390`); text 180 `TX_MSG_TROOP_HUNGRY` (`KM_TextIDs.inc:195`); icon rxGui 588, goto group (`gui/KM_InterfaceGamePlay.pas:2178-2180`) (O) | yes, `sound_director.cpp:518-521` | yes, `match_screen.cpp:549-555` | yes |
| 2 | House unoccupied (mkHouse) | `houses/KM_Houses.pas:2372-2387`: no worker, not closed for worker, house type can have a worker, not barracks, not script-disabled; timer starts at 2400 when the finished house starts updating (`:552`, unbuilt houses exit at `:2361`), message when it reaches 0, then every 2400 ticks; text `TX_MSG_HOUSE_UNOCCUPIED__22` 966 + index of type (`res/KM_ResHouses.pas:735-743`, table `:566-580`); icon 587; goto house (O) | yes, event `HouseUnstaffed`, 2400 ticks, closed-for-worker suppressed (`src/sim/src/citizen_home.cpp:172-186`) | **no** | **no entry** |
| 3 | Resource depleted (mkHouse) | `houses/KM_Houses.pas:961-969`, called from `units/KM_Units.pas:736`; text by house type `KM_Houses.pas:979-997`: 174 stone, 175 coal, 176 iron, 177 gold, 178 woodcutter (felling) or 1022 (planting mode), 355 fisherman too far, 356 fisherman cannot catch (`KM_TextIDs.inc:188-192,408-409,1179`); once per exhaustion; icon 587 (O) | yes, event `HouseExhausted`, once per flag set (`src/sim/src/house_work.cpp:398-406`) | **no** | **no entry** |
| 4 | Order completed (mkHouse) | `houses/KM_Houses.pas:1636-1650`: all four ware orders reach 0 after a piece was made, once; text 829 `TX_MSG_ORDER_COMPLETED`; icon 587 (O) | yes, event `WareOrderCompleted` (`house_work.cpp:836`) | **no** | **no entry** |
| 5 | Script text (mkText) | `ai/KM_AI.pas:251` and `scripting/KM_ScriptingActions.pas:2435-2509` via `TKMGame.ShowMessage`, which writes the hand's MessageLog; horn gain 2 at `game/KM_Game.pas:1704-1706`, plus the message stack icon and horn gain 4 at `gui/KM_InterfaceGamePlay.pas:2047-2055`; log icon 587 (O) | horn gain 4.0 (`match_screen.cpp:543-545`) | in `World::messageLog` and the script icons, **not** in the NoticeLog panel | differs: not in the log panel (not the reported bug; Remake lists it there) |
| 6 | mkQuill (script load warnings) | `KM_Game.pas:697-699,1716-1719`, stack only, not the log (O) | none | none | n/a |

Common Remake rules (`game/KM_Game.pas:1696-1707`, O): no message once the hand has Lost; every kind goes through
the same `ShowMessage`, so a horn always has a log row; horn only for the local hand in a normal game (not
replay/spectator). Log shows the newest 8 rows (`gui/KM_InterfaceGamePlay.pas:24,2157,2174`); read rows grey.
Remake's horn limiter: one per 100 ms. The timer for rows 1 and 2 is Internal state in Remake (per group, per
house); ours is already in the sim (`House::unstaffedTicks`, `kHouseUnstaffedTicks = 2400`,
`src/sim/include/kr/sim/house.hpp:24,124`; `GroupRules::hungerRepeat`).

Unoccupied-text index per our house type, from Remake's `TKMHouseType` order (`res/KM_ResTypes.pas:49-57`) and
`HOUSE_TYPE_2_UNOCCUPIED_MSG_INDEX` (`KM_ResHouses.pas:566-580`): ArmorSmithy 0, ArmorWorkshop 1, Bakery 2,
Butchers 3, CoalMine 4, Farm 5, Fishermans 6, GoldMine 7, IronMine 8, IronSmithy 9, Metallurgists 10, Mill 11,
Quarry 12, Sawmill 13, SiegeWorkshop 14, Stables 15, Swine 16, Tannery 17, WatchTower 18, WeaponSmithy 19,
WeaponWorkshop 20, Vineyard 21, Woodcutters 22; Barracks, Inn, Market, School, Store, TownHall have none (-1). Text id =
966 + index. Our `house.type` is an index into our own house table, so the mapping must be keyed by our type keys.

## 3. Minimal fix

Make the log carry a text id and a target, and add an entry for each house event, next to the existing hungry
branch in `MatchScreen::phaseEvents` (sound stays in the sound director, no second horn).

1. `NoticeLog::Entry`: add `std::uint16_t text` (libx id) and `bool house` plus `EntityId<sim::House> house`
   (group stays for kind group); `add` overloads for group and house. Keep capacity 8.
2. `match_screen.cpp:546-556`: also match `HouseUnstaffed` (id 966 + index of its type, skip types without one),
   `HouseExhausted` (id by reason: Stone 174, Coal 175, Iron 176, Gold 177, NoTrees 178 or 1022 by the
   woodcutter's mode at that moment, FishTooFar 355, CannotCatch 356) and `WareOrderCompleted` (829), same
   local-hand and not-Lost gate, tile = house entrance/position. Goto: select the house if it is alive.
3. `PanelUi::showNoticeLog`: take per-row text id and icon kind (group 588, other 587) instead of the
   constant `kNoticeHungryText`; labels set from `m_texts.text(id)`. Check that the game text table holds ids
   966-988, 829, 174-178, 355, 356, 1022, 180 (not verified here: only `kNoticeHungryText = 180` is known to be
   loaded).
4. Save: `SavedNotice` (`save_file.hpp:49-55`, written `save_file.cpp:166-174`, read `:221-233`, size constant `:25`)
   gains the text id and kind/house id; bump `kSaveContainerVersion` 6 to 7 (`save_file.hpp:25`) and read version 6
   entries as hungry-group ones.

Alternative with less work and the same visible result: none that stays Remake-faithful; dropping the horn for
house events would remove the symptom but also a Remake behaviour (O), so it is not recommended.

## 4. State, save, hash

- Sim state, events, hash: **untouched.** The events already carry owner, type, house and reason; the list is
  view state "outside the world and its hash" (`notice_log.hpp:13-14`). No sim file changes, no determinism risk.
- Save format: **touched**, but only the session block (`SaveSession::notices`), not the world snapshot or hash.
  Container version bump 6 to 7 needed (versions field for the return).
- Tests: a save/load round trip of a mixed notice list (critical per CLAUDE.md: save and load). No pixel tests.

## 5. Files and size (read/write lines, estimate)

| File | Why | Read | Write |
|------|-----|------|-------|
| `src/game/src/notice_log.hpp` / `.cpp` | entry fields, add overloads | 90 | 30 |
| `src/game/src/match_screen.cpp` (546-560, 205-265, 340-365) | event to entry, goto house, pass rows to panel | 150 | 60 |
| `src/game/src/panel_ui.cpp` (393-421) and `include/kr/game/panel_ui.hpp` (285-300, 413) | per-row text and icon | 60 | 30 |
| `src/content/src/save_file.cpp` (166-174, 221-233), `include/kr/content/save_file.hpp` (25, 47-55, 70) | saved entry layout, version | 70 | 35 |
| `src/game/src/game_session.hpp` and loader of `notices()` / `setNotices` | map SavedNotice to Entry | 40 | 20 |
| a small table, house key to unoccupied index (our house keys; `src/data/include/kr/data/house_types.hpp`) | text ids | 80 | 30 |
| `tests/content/` save round trip test and its CMake line | critical test | 60 | 40 |

Total about 550 read / 245 write, one subsystem (game plus content save), fits one sonnet agent with the fixed
~40k build cost. Open point for the owner (Remake-consistent default, no question needed): script messages (row 5)
stay out of the log panel for now; adding them is a separate slice.
