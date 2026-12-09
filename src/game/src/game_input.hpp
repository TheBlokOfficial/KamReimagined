#pragma once

#include "game_session.hpp"
#include "map_view.hpp"
#include "minimap.hpp"

#include <kr/data/ware_types.hpp>
#include <kr/game/camera.hpp>
#include <kr/game/group_march.hpp>
#include <kr/game/group_panel.hpp>
#include <kr/game/terrain_editor.hpp>
#include <kr/game/unit_pick.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/ui/build_panel.hpp>
#include <kr/ui/ratios_panel.hpp>
#include <kr/ui/stats_panel.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace kr::game {

    class PanelUi;
    struct PanelUpdate;

    // The player's input for one frame, in a fixed order (ADR-0010 point 5): the UI first, so it can take the
    // mouse; then the world (hover, and later selection and orders), which only sees the mouse when the UI
    // did not take it; then the camera. Window-free: the caller passes the polled Input.
    class GameInput {
    public:
        // One house button of the build page (the build menu's order): what the model needs besides the name
        // text, which is the type's scriptId, and whether the sim lets the hand build it.
        struct BuildHouse {
            std::uint8_t type = 0;
            std::uint8_t scriptId = 0;
            std::int32_t icon = 0;
            std::uint8_t woodCost = 0;
            std::uint8_t stoneCost = 0;
        };

        struct Options {
            // The hand whose units the player commands (ADR-0010 point 5); ordering needs it from U6a on.
            std::uint8_t localHand = 0;
            // --terrain-editor: the only way the TerrainEditor reacts to input.
            bool terrainEditor = false;
            // Camera speed from the options (kScrollSpeedPerPosition x the slider position); read once per
            // match.
            float scrollSpeed = kScrollSpeed;
            // Names and icons of the wares the house page shows.
            data::WareTable wares;
            // The houses of the build page, in grid order.
            std::vector<BuildHouse> buildMenu;
            // Where the view starts (centre and zoom) in a loaded match; empty: the map's centre.
            std::optional<Camera> startCamera;
        };

        GameInput(const sim::TerrainView& terrain, const MapRect& map, const Options& options);

        // Once per frame, after input polling. `seconds` is the real frame time; `session` is the match,
        // whose last drawn frame the world step hit-tests. `panel` is the side panel; null without UI.
        // `screen` is the OS pointer polled this frame, for edge panning; without it the edge does not pan.
        // `worldInput` false (a pause that blocks input) skips clicks, drags, orders and hotkeys, releases
        // the drags in progress and the edge panning, and keeps the camera keys.
        void update(const platform::Input& input, float seconds, const sim::TerrainView& terrain,
                    const MapRect& map, GameSession& session, PanelUi* panel = nullptr,
                    const std::optional<ScreenPointer>& screen = std::nullopt, bool worldInput = true);

        // The camera speed changed in the settings form while the match runs.
        void setScrollSpeed(float speed) noexcept { m_options.scrollSpeed = speed; }

        // A raised or lowered vertex near the top edge changes how far the view may go above it.
        void onTerrainHeightChanged(const sim::TerrainView& terrain) noexcept;

        // Drops the selection when its group or house is gone. Called after the ticks of a frame, so a group
        // that died in one is not selected while that frame is drawn; update() checks again before it
        // hit-tests.
        void validateSelection(const sim::World& world);

        // Reads the events of the frame's ticks (GameSession::frameEvents()), before validateSelection().
        // When the selected warrior of a living group dies, the selection moves to the living member nearest
        // to where it died (docs/design/combat.md E16), the first of them on a tie.
        void onEvents(const sim::World& world, std::span<const sim::WorldEvent> events);

        // The local player's GroupSplit of the selected group: a single split moves the selection to the new
        // group, a normal one keeps it and moves the shown member to the nearest one that stayed.
        void followSplit(const sim::World& world, const sim::GroupSplit& split);

        // After the frame's ticks: a placed house plan exists now, so the build mode goes from House to Road
        // (M5) and the panel shows it in the same frame.
        void afterTicks(const GameSession& session, PanelUi* panel);

        // Selects `selection` as a click would; for a selection that does not come from the map.
        void select(const GroupSelection& selection) noexcept {
            m_selection = selection; // the join mode, if on, stays: it ends where the selection is lost
            m_house = {};
            m_unit = {};
        }
        // Selects one citizen; exactly one of group, house and unit is selected at a time.
        void selectUnit(sim::EntityId<sim::Unit> unit) noexcept {
            m_unit = unit;
            m_joining = false;
            m_selection.reset();
            m_house = {};
        }
        // Selects a house.
        void selectHouse(sim::EntityId<sim::House> house) noexcept {
            m_house = house;
            m_unit = {};
            m_joining = false;
            m_selection.reset();
            m_confirmDemolish = false;
        }

        // Once per simulated tick, before World::tick(): the command the world's input yields, if any.
        [[nodiscard]] std::optional<sim::Command> commandForTick() noexcept {
            return m_options.terrainEditor ? m_editor.commandForTick() : std::nullopt;
        }

        [[nodiscard]] std::uint8_t localHand() const noexcept { return m_options.localHand; }
        [[nodiscard]] bool terrainEditorEnabled() const noexcept { return m_options.terrainEditor; }
        [[nodiscard]] const Camera& camera() const noexcept { return m_camera; }
        // Centres the camera on a point in tile units, clamped as everywhere else.
        void centreCamera(float tileX, float tileY, const MapRect& map) noexcept;
        // The minimap's fit, as of its last rebuild, for turning a press on the image into a tile; it must
        // outlive the input. Null: the image does not act.
        void setMinimapFit(const MinimapFit* fit) noexcept { m_minimapFit = fit; }
        // The camera area's margin.
        void setMinimapFrameSettings(const data::MinimapSettings& settings) { m_frameSettings = settings; }
        // Classic minimap: the camera area and the frame are the whole map. A change starts the area anew at
        // the next update.
        void setMinimapClassic(bool classic) noexcept { m_minimapClassic = classic; }
        // The frame the minimap shows, as of the last update(): the camera area widened to the map's aspect
        // (minimapFrameOfArea), the whole map in classic mode, for a spectator and before the first update.
        // Display state, not saved: after a load the first update derives it from the fog.
        [[nodiscard]] MinimapFrame minimapFrame() const noexcept {
            return m_frame.value_or(MinimapFrame{0, 0, m_cameraMap.width, m_cameraMap.height});
        }
        [[nodiscard]] const TerrainEditor& editor() const noexcept { return m_editor; }
        [[nodiscard]] const std::optional<render::TerrainPick>& hover() const noexcept { return m_hover; }
        // The group the player selected (a left click on one of its warriors) and the warrior clicked; empty
        // when none, and again once the group dies. Presentation state outside World, read by the panel and
        // the march orders (ADR-0010 pkt 2).
        [[nodiscard]] const std::optional<GroupSelection>& selection() const noexcept { return m_selection; }
        // The citizen shown on the unit page; empty when none.
        [[nodiscard]] sim::EntityId<sim::Unit> unitSelection() const noexcept { return m_unit; }
        // The house the player selected (a left click on one of the local hand's houses with no unit under
        // the pointer), shown on the house page; empty when none, and again once the house is destroyed.
        [[nodiscard]] sim::EntityId<sim::House> houseSelection() const noexcept { return m_house; }
        // The pointer is over a unit of the local hand in the map and nothing holds the mouse: the Info
        // cursor.
        [[nodiscard]] bool overOwnUnit() const noexcept { return m_overOwnUnit; }
        // The same for a house of the local hand with no unit over it (also one under construction).
        [[nodiscard]] bool overOwnHouse() const noexcept { return m_overOwnHouse; }
        // The pointer is over an enemy the selected group can attack and nothing holds the mouse: the Attack
        // cursor.
        [[nodiscard]] bool overEnemy() const noexcept { return m_overEnemy; }
        // The join mode is on (the Join button or L); it ends with a link without Shift, Cancel or a lost
        // selection.
        [[nodiscard]] bool joining() const noexcept { return m_joining; }
        // In the join mode with the pointer on the map: whether a click there would link (JoinYes) or not
        // (JoinNo); empty otherwise.
        [[nodiscard]] std::optional<bool> joinCursor() const noexcept { return m_joinCursor; }
        // The build tab is open (economy-g2-build-ui.md B9) and what it has selected. While it is open the
        // left click in the map is swallowed; placing plans with it is G2-16's.
        [[nodiscard]] bool buildOpen() const noexcept { return m_buildOpen; }
        [[nodiscard]] ui::BuildMode buildMode() const noexcept { return m_buildMode; }
        [[nodiscard]] std::uint8_t buildHouse() const noexcept { return m_buildHouse; }
        [[nodiscard]] bool dragErase() const noexcept { return m_dragErase; }
        [[nodiscard]] GroupMarch& march() noexcept { return m_march; }
        [[nodiscard]] const GroupMarch& march() const noexcept { return m_march; }

        // UI sounds raised by this frame's input (Remake ordinals of TKMSoundEffectOriginal and their gain);
        // the caller drains them once per frame.
        struct UiSound {
            std::size_t ordinal;
            float gain;
        };
        [[nodiscard]] std::vector<UiSound> takeUiSounds() { return std::exchange(m_uiSounds, {}); }

    private:
        void raiseSound(std::size_t ordinal, float gain = 1.0F) { m_uiSounds.push_back({ordinal, gain}); }
        std::vector<UiSound> m_uiSounds;

        // The UI step; true when the UI holds the mouse this frame. The group page shows the selection, and
        // its buttons and shortcuts (not while a direction is being chosen) enqueue orders. A click on a tab
        // deselects the group (Remake's SwitchPage).
        [[nodiscard]] bool updateUi(const platform::Input& input, float seconds, const MapRect& map,
                                    PanelUi* panel, GameSession& session);
        // A click on a statistics house icon (ST8): selects the next house or site of `type` of the local
        // hand, then its plans, wrapping, and centres the view on its entrance. A plan only centres.
        void cycleHouse(std::uint8_t type, const MapRect& map, const GameSession& session);
        // Shows the selection, if it still holds, on the group page; `seconds` turns the flag.
        void showSelection(PanelUi& panel, const GameSession& session, float seconds);
        // Fills the build page's model for this frame (locked houses re-evaluated) and shows it, or hides the
        // page while the tab is closed.
        void showBuild(PanelUi& panel, const GameSession& session);
        // Fills the statistics page's model from the local hand's counters and shows it, or hides the page
        // while the tab is closed.
        void showStats(PanelUi& panel, const GameSession& session);
        void showRatios(PanelUi& panel, const GameSession& session);
        // Opens the tab with `mode` selected; the selection pages give way to it.
        void openBuild(ui::BuildMode mode) noexcept;
        void leaveBuild() noexcept;
        // Hotkeys, the Back button, Esc, right click and page clicks; true when the state changed.
        [[nodiscard]] bool updateBuild(const platform::Input& input, const PanelUpdate& update);
        // Forgets the drag in progress and its sent tiles (M4, M6).
        void resetBuildDrag() noexcept;
        // The left button in the map while the build tab is open: house click, road, field and wine drags,
        // the eraser (M5-M10).
        void updateBuildClick(const platform::Input& input, bool mouseCaptured, GameSession& session);
        // One tile of a drag: sends its command once per drag (M6).
        void visitDragTile(sim::TilePos tile, bool first, GameSession& session);
        void updateWorld(const platform::Input& input, const sim::TerrainView& terrain, const MapRect& map,
                         bool mouseCaptured, GameSession& session);
        void syncCameraFrame(const sim::World& world, render::Viewport view);
        void updateCameraStep(const platform::Input& input, float seconds, const MapRect& map,
                              bool mouseCaptured, const std::optional<ScreenPointer>& screen,
                              bool wheelAtCentre = false);
        // update() without the world: the UI still runs, so its press state stays in step, but its results
        // are dropped; the drags end; the camera keys work.
        void updateFrozen(const platform::Input& input, float seconds, const MapRect& map, PanelUi* panel);

        // Clicking: select the group of a hit warrior of the local hand, else the local hand's house on the
        // tile under the pointer; the hover cursor follows the hit.
        // In the join mode the click links the selected group instead (joinTargetFor).
        void updateSelection(const platform::Input& input, const MapRect& map, GameSession& session);
        // Right button: the march of the selected group with the choice of its direction; the order it ends
        // with is enqueued at once (ADR-0010 pkt 2). Released over an enemy unit or house instead, the group
        // attacks it (ADR-0011 pkt 15).
        void updateMarch(const platform::Input& input, const MapRect& map, bool mouseCaptured,
                         GameSession& session);
        // The selected house is a complete barracks of the local hand: its right click sets the rally point.
        [[nodiscard]] bool selectedOwnBarracks(const sim::World& world) const noexcept;

        // The centre of the pixel under the pointer, in map-rect coordinates; nothing outside the map rect.
        [[nodiscard]] static std::optional<render::ScreenPoint> mapPoint(platform::PointerPosition pointer,
                                                                         const MapRect& map);
        [[nodiscard]] std::optional<render::TerrainPick> pickUnderPointer(platform::PointerPosition pointer,
                                                                          const sim::TerrainView& terrain,
                                                                          const MapRect& map) const;

        Options m_options;
        Camera m_camera;
        CameraMap m_cameraMap;
        data::MinimapSettings m_frameSettings;
        bool m_minimapClassic = false;
        bool m_frameWhole = false; // the rule m_area grew under
        // The camera area (cameraArea): grows with the explored tiles and the window; the minimap frame and
        // the camera's bounds both come from it.
        std::optional<CameraFrame> m_area;
        std::optional<MinimapFrame> m_frame; // minimapFrameOfArea of m_area, joined with itself
        TerrainEditor m_editor;
        std::optional<render::TerrainPick> m_hover;
        std::optional<GroupSelection> m_selection;
        sim::EntityId<sim::House> m_house;
        sim::EntityId<sim::Unit> m_unit; // the selected citizen, shown on the unit page
        bool m_confirmDemolish = false;  // the house page asks before demolishing m_house (H4)
        bool m_buildOpen = false;
        ui::BuildMode m_buildMode = ui::BuildMode::None;
        std::uint8_t m_buildHouse = 0;
        // A house plan was queued at this world tick; the switch to Road waits until the tick has run.
        bool m_roadSwitchPending = false;
        ui::BuildPanelModel m_buildModel;
        bool m_statsOpen = false; // the statistics tab is open; closes like the build tab does
        ui::StatsPanelModel m_statsModel;
        bool m_ratiosOpen = false;   // the ratios tab is open; closes like the statistics tab
        std::size_t m_ratiosTab = 0; // the ware tab shown last, kept while the page is closed
        ui::RatiosPanelModel m_ratiosModel;
        // The house a statistics click selected: it keeps the page open, unlike a selection made in the map.
        sim::EntityId<sim::House> m_statsHouse;
        std::vector<std::int32_t> m_statsCycle; // by house type: position of the last one shown, -1 before
        // The left button went down in the map with the tab open; its tile, whether the drag erases, whether
        // it removed anything, and the tiles it already handled.
        bool m_buildDown = false;
        bool m_dragErase = false;
        bool m_dragRemoved = false;
        sim::TilePos m_pressTile;
        std::vector<sim::TilePos> m_dragSent;
        bool m_overOwnUnit = false;
        bool m_overOwnHouse = false;
        bool m_overEnemy = false;
        // The panel saw the pointer over the minimap this frame: the wheel zooms the map from its centre.
        bool m_wheelOnMinimap = false;
        const MinimapFit* m_minimapFit = nullptr;
        // The right button went down in the map with nothing holding the mouse, so its release may order an
        // attack; one that went down on the panel and comes up over an enemy may not.
        bool m_rightDownInMap = false;
        GroupMarch m_march;
        // The join mode: the next left click on a warrior of another group of the same type links the
        // selected group to it. Set only while a group is selected.
        bool m_joining = false;
        std::optional<bool> m_joinCursor;
        // The groups whose storm button waits out the run of their last storm order (deviation #27).
        StormCooldowns m_stormCooldowns;
    };

}
