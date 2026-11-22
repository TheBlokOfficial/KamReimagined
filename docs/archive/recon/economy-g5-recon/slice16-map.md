fca4997

# Slice 16 map: statistics page click

Pinned at fca4997 (HEAD of fix/sim-market-save; git was not runnable, hash read from the ref file). Excerpts are trimmed; line numbers refer to that commit.

## 1. Stats page: model, layout, hover, routing

`src/ui/include/kr/ui/stats_panel.hpp:20-33,43-46,58-61,69-94`

```cpp
struct StatsHouse { std::int32_t icon; std::string name; std::uint16_t quantity, wip, open; };
struct StatsUnit  { std::int32_t icon; std::string name; std::uint16_t quantity, training; };
struct StatsRow   { std::vector<StatsHouse> houses; std::vector<StatsUnit> units; bool checksShortage; };
struct StatsPanelModel { std::vector<StatsRow> rows; std::optional<data::Rgb8> teamColor; };
inline constexpr int kStatsHouseWidth = 30; kStatsUnitWidth = 26; kStatsBlockHeight = 30; ...
class StatsPanel {
    void place(UiTree& tree, int x, int y) const;
    void apply(UiTree& tree, const StatsPanelModel* model) const;
    [[nodiscard]] ControlId page() const noexcept { return m_page; }
private:
    struct Cell { ControlId icon, wip, quantity; };
    ControlId m_page; std::array<ControlId, kMaxBlocks> m_bevels{}; std::array<Cell, kMaxIcons> m_cells{};
};
```

`src/ui/src/stats_panel.cpp:61-75` (construction) and `91-114,128-132` (cell layout; icon rects computed here in `apply`):

```cpp
m_page = addPage(tree, {0, 0, kStatsPageWidth, kStatsPageHeight});
...
for (Cell& cell : m_cells) {
    cell.icon = addIcon(tree, {}, m_page);                       // Image, NOT interactive
    cell.wip = tree.addLabel({}, {}, FontId::Grey, m_page, TextAlign::Right);
    cell.quantity = tree.addLabel(...);
}
// apply():
std::size_t cellIndex = 0;
const auto putCell = [&](int x, int y, int width, std::int32_t sprite, const std::string& hint, int wip, ...) {
    const Cell& cell = m_cells[cellIndex++];
    Control& icon = tree.control(cell.icon);
    icon.box = {x, y, width, kStatsBlockHeight};
    icon.sprite = tree.gui(sprite);
    icon.hint = hint;           // a non-empty hint makes hitTest take the pointer (hover = hint only)
    icon.teamColor = tint;
    icon.visible = true;
    ...
};
for (const StatsHouse& house : row.houses) {
    putCell(x, y, kStatsHouseWidth, house.icon, house.name, house.wip, quantityText(house.quantity), kWhite, std::nullopt);
    x += kStatsHouseWidth;
}
```

Cells are filled in the order rows, then houses, then units, so cell index is derivable from the model. No hit-test or click mapping exists on StatsPanel: there is no `actionOf(click)` as ArmyPanel, BuildPanel and HousePanel have.

`src/ui/src/widgets.cpp:220-238,485-486` (what makes a control clickable and highlight):

```cpp
bool UiTree::clickable(ControlId id) const {
    ...return c.enabled && shown(id) && (c.kind == ControlKind::Button || (c.kind == ControlKind::Image && c.interactive));
}
// hitTest: takes = c.enabled && (Button || c.interactive || !c.hint.empty());  topmost (last drawn) wins
case ControlKind::Image: drawImage(list, c, abs, over && c.interactive); break;   // hover lift kHoverLift = 0.4F
```

Used already: `flag.interactive = true` in `src/ui/src/army_panel.cpp:113` and `house_panel.cpp:154`. `UiTree::hovered()` and `pressed()` are public (`widgets.hpp:202-203`); `UiClick{control, button, modifiers}` (`widgets.hpp:145-149`). A stats icon today has a hint (so it is hit and shows the hint) but is not `interactive`, so it neither highlights nor yields a click.

Routing, `src/game/include/kr/game/panel_ui.hpp:38-52` and `src/game/src/panel_ui.cpp:142-174`:

```cpp
struct PanelUpdate { bool captured, tabClicked, buildTabClicked, statsTabClicked, backClicked;
    std::vector<ui::BuildAction> build; std::vector<ui::ArmyAction> army; std::vector<HouseClick> house; };
PanelUpdate PanelUi::update(const platform::Input& input, bool armyKeys) {
    const ui::UiUpdate update = m_tree.update(input);
    for (const ui::UiClick& click : update.clicks) {
        ...
        if (const auto action = m_house.actionOf(click)) { result.house.push_back({.action=..., .shift=click.modifiers.shift, .slot=action->slot, .button=click.button, ...}); }
    }
```

There is no `m_stats.actionOf`. A new `std::vector<StatsClick> stats` (type, button, modifiers) in PanelUpdate is the natural slot.

`src/game/src/panel_ui.cpp:89-96` (`showStats` hides group and house pages, then `m_stats.apply`). `src/game/src/game_input.hpp:157,213-214`: `void showStats(PanelUi&, const GameSession&); bool m_statsOpen; ui::StatsPanelModel m_statsModel;`.

`src/game/src/game_input.cpp` fill, `402-455` (trimmed):

```cpp
void GameInput::showStats(PanelUi& panel, const GameSession& session) {
    if (!m_statsOpen) { panel.showStats(nullptr); return; }
    const sim::World& world = session.world();
    const sim::HandStats& stats = world.handStats(m_options.localHand);
    const auto& houseTypes = world.houseTypes().types;
    ... houseOf(key) -> index into houseTypes (the type id)
    for (std::size_t r = 0; r < kStatsPlan.size(); ++r) {
        ui::StatsRow& row = m_statsModel.rows.emplace_back();
        for (const std::string_view key : kStatsPlan[r].houses) {
            const auto type = key.empty() ? std::nullopt : houseOf(key);
            if (!type) { continue; }
            const sim::HouseStats counts = *type < stats.houses.size() ? stats.houses[*type] : sim::HouseStats{};
            row.houses.push_back({.icon = houseTypes[*type].guiIcon,
                                  .name = panel.texts().text(houseTypes[*type].scriptId),
                                  .quantity = counts.quantity, .wip = counts.wip, .open = counts.open});
        }
        ...units
    }
    panel.showStats(&m_statsModel);
}
```

`StatsHouse` carries no house type id. Add `std::uint8_t type` (or a click tag) to `StatsHouse` so the click can name the type.

Frame flow, `game_input.cpp:177-203` (`updateUi`, trimmed):

```cpp
if (m_statsOpen && (m_selection || !m_house.empty() || !m_unit.empty())) { m_statsOpen = false; }  // 184-186
showSelection(*panel, session, seconds); showBuild(*panel, session); showStats(*panel, session);
const PanelUpdate update = panel->update(input, !m_march.active());
if (update.tabClicked) { m_selection.reset(); m_house = {}; m_unit = {}; m_statsOpen = update.statsTabClicked; ... }
...
for (const HouseClick& click : update.house) { const sim::House* house = session.world().houses().get(m_house); ... }   // 204+
```

Caveat: lines 184-186 close the stats page when a house is selected. Selecting a house from the stats page would close the page; this is a design decision (ST8 says "selects" and centres, so probably acceptable, or keep the page open by skipping that rule for stats-originated selection). The house page replaces the stats page in the same area.

How market and school pages handle clicks: `HouseClick` (action, slot, shift, button, alt, ctrl) built in `PanelUi::update`, consumed in the `for (const HouseClick& click : update.house)` loop (`game_input.cpp:204-320`), which enqueues sim commands (`SetMarketWares`, `SchoolEnqueue`). A stats click needs no command: it is pure UI state (selection plus camera), handled in `GameInput`.

## 2. House selection, sites and plans

`src/game/src/game_input.hpp:88-102`:

```cpp
void selectUnit(sim::EntityId<sim::Unit> unit) noexcept { m_unit = unit; m_selection.reset(); m_house = {}; }
void selectHouse(sim::EntityId<sim::House> house) noexcept {
    m_house = house; m_unit = {}; m_selection.reset();
    m_confirmDemolish = false; m_schoolChoice.reset(); m_barracksChoice.reset();
}
```

Map click, `game_input.cpp:670-683`: `world.houseAt(tile)`; own house (`placed->owner == m_options.localHand`) then `selectHouse(house)` on left release. `validateSelection` (`:115`) drops `m_house` when `!world.houses().isAlive(m_house)`.

Sites are Houses: `src/sim/include/kr/sim/house.hpp:63-66,84-89,117-119`:

```cpp
enum class BuildState : std::uint8_t { Fenced, Wood, Stone, Done };
// A house or a construction site ... struct House { std::uint8_t type; std::uint8_t owner; std::int32_t x, y; ... 
BuildState buildState = BuildState::Done;   // 118
```

A site is a `House` in `Pool<House>` with `buildState != Done`. The house panel already has a site page (`src/game/src/house_panel.cpp:204`, `if (placed->buildState != sim::BuildState::Done)`), so a site can be selected by map click (houseAt covers it) and `selectHouse(siteId)` works.

Plans are separate and have no selection: `src/sim/include/kr/sim/plan.hpp:16-24`:

```cpp
struct HousePlan { std::uint8_t hand; std::uint8_t type; std::int32_t x, y; EntityId<Unit> builder{}; };
```

`houseAt` returns only `EntityId<House>` ("the living house whose plan covers tile", `world.hpp:219-220`). There is no way to select a HousePlan, no panel for it, and `m_house` is `EntityId<House>`. Centring on a plan therefore needs only its (x, y) and type, no selection. This is a spec gap: plans cannot be "selected", only centred on.

World accessors, `src/sim/include/kr/sim/world.hpp:218,227`:

```cpp
[[nodiscard]] const Pool<House>& houses() const noexcept { return m_houses; }
[[nodiscard]] const Pool<HousePlan>& housePlans() const noexcept { return m_housePlans; }
```

`src/sim/include/kr/sim/pool.hpp:99-104` and `:124-129`:

```cpp
// f(Id, T&) for Alive and Dying entities, by increasing slot index.
template <class F> void forEach(F&& f) const; template <class F> void forEachAlive(F&& f) const;  // Alive only
Id idAt(std::uint32_t slot) const noexcept;   // Alive or Dying; empty id for a free slot
std::uint32_t slotCount() const noexcept;
```

Order is by slot index, not creation order: freed slots are reused LIFO (`pool.hpp:20-24,40-48`), so a slot index is not the creation order after any death. The spec's "creation (id) order" is slot order in practice; if true creation order matters, the sim has no creation counter (not verified for House or HousePlan; I saw none in the excerpts).

Counters, which decide which icons are clickable: `HouseStats {quantity, wip, open}` per type (`src/sim/include/kr/sim/hand_stats.hpp:10-16`); `wip` is plans plus sites: `++wip` on plan placement (`src/sim/src/plan.cpp:198`), `--wip, ++quantity` on Done (`src/sim/src/world.cpp:666-667`), `--wip` on plan removal (`plan.cpp:280`) or site destroyed (`world.cpp:1626`). So a Done house is `quantity`, and a site or plan is `wip`; a site stays in `wip` from its plan until `Done`.

Cycle scan for a click on type T and hand H (all public, `World` const): three `forEachAlive` passes, with `houses()` filtered by `owner == H && type == T && buildState == Done`, then `houses()` with `buildState != Done`, then `housePlans()` with `hand == H && type == T`.

## 3. Camera and entrance

`src/game/include/kr/game/camera.hpp:27-42,61-63`:

```cpp
struct Camera { float centreX = 0.0F; /* map point in tile units at the view centre */ float centreY = 0.0F; float zoom = kDefaultZoom; ... };
void clampCamera(Camera& camera, const CameraMap& map, render::Viewport view) noexcept;
```

No jump-to or centre-on function exists. Only assignments to `centreX/centreY` (grep of `src/game/src`): the initial centre in `GameInput::GameInput` (`game_input.cpp:76-81`):

```cpp
m_camera.centreX = static_cast<float>(terrain.width) * 0.5F;
m_camera.centreY = static_cast<float>(terrain.height) * 0.5F;
clampCamera(m_camera, m_cameraMap, map.size);
```

and drag, pan and zoom inside `camera.cpp:57-71,115-116,151-152`. `GameInput` owns `m_camera` and `m_cameraMap`; `update(...)` receives `const MapRect& map` (`map.size` is the `render::Viewport` clampCamera needs). A jump is: set `centreX/centreY` to the target tile centre in tile units, then `clampCamera(m_camera, m_cameraMap, map.size)`. The click arrives inside `updateUi`, which has no `map` parameter today, so either add it or set a pending-target and apply it in `updateWorld` or `updateCameraStep` (which have `map`). Which tile-unit convention the camera uses (tile corner or tile centre) is not verified here: the initial centre is `width * 0.5`, which suggests a tile index `i` spans `[i, i+1)`, so the centre of a tile is `i + 0.5`. The terrain lift (height) is ignored by the camera centre, so a hill tile may sit slightly off centre.

Entrance tile, `src/data/include/kr/data/house_types.hpp:132-135` and `src/data/include/kr/data/house_footprint.hpp:43,49`:

```cpp
// Entrance tile = position + (entranceOffsetX(), 0); matches houses.dat's EntranceOffsetX.
[[nodiscard]] int entranceOffsetX() const noexcept
// house_footprint.hpp: return {x + type.entranceOffsetX(), y};  (entrance)   return {x + type.entranceOffsetX(), y + 1};  (tile below)
```

Used in game code as `sim::TilePos tile{house.x + type.entranceOffsetX(), house.y}` (`src/game/src/unit_sprites.cpp:210`) with `type = world.houseTypes().types[house.type]`. Works the same for a `HousePlan` (`plan.x`, `plan.y`, `plan.type`). Check `house_footprint.hpp:40-50` for a named helper before writing a new one.
