#include "game_input.hpp"

#include "build_cursor.hpp"

#include <kr/data/stats_slot.hpp>
#include <kr/game/group_attack.hpp>
#include <kr/game/group_panel.hpp>
#include <kr/game/hand_name.hpp>
#include <kr/game/house_panel.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/game/pending_view.hpp>
#include <kr/sim/group_combat.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace kr::game {

    namespace {

        // Longest frame the camera integrates, so a stall (window drag, breakpoint) does not fling the view
        // away.
        constexpr float kMaxCameraStepSeconds = 0.1F;
        // Remake's TKMSoundEffectOriginal ordinals for the build actions; cantPlace plays at gain 4.
        constexpr std::size_t kSoundPlaceMarker = 8;
        constexpr std::size_t kSoundClick = 9;
        constexpr std::size_t kSoundCantPlace = 30;
        constexpr float kSoundCantPlaceGain = 4.0F;

        // The statistics page's first eleven rows check for a shortage of workers (ST7); the rows themselves
        // come from the types' statsSlot.
        constexpr std::size_t kStatsShortageRows = 11;
        // The statistics page's blocks in page order, as indexes of the types' statsSlot rows (Remake's plan
        // order): materials, food, iron and weapons, army and services, after the serf and builder summary.
        struct StatsPageBlock {
            std::size_t row;
            bool sectionStart;
        };
        constexpr std::size_t kStatsTownHallRow = 100; // not a statsSlot row: the town hall split off row 11
        constexpr std::array<StatsPageBlock, 15> kStatsPageOrder{{{13, false},
                                                                  {0, true},
                                                                  {1, false},
                                                                  {10, false},
                                                                  {2, true},
                                                                  {3, false},
                                                                  {4, false},
                                                                  {5, false},
                                                                  {6, false},
                                                                  {9, true},
                                                                  {7, false},
                                                                  {8, false},
                                                                  {11, true},
                                                                  {kStatsTownHallRow, false},
                                                                  {12, false}}};
        constexpr std::int32_t kStatsUnitIconBase = 141; // GUI.rxx: a citizen's button icon is 141 + type id
        constexpr std::uint32_t kStatsLockedHintText = 156; // TX_HOUSE_NOT_AVAILABLE

        // The right button or Alt: the school page's jump to the list's end, and its train button's 10.
        bool fillsQueue(const HouseClick& click) {
            return click.button == platform::MouseButton::Right || click.alt;
        }

        // The barracks' equip amount: the left button 1, the right button or Alt 10, Shift times 100; the sim
        // caps it at 100.
        std::uint8_t equipCount(const HouseClick& click) {
            const int step = (fillsQueue(click) ? 10 : 1) * (click.shift ? 100 : 1);
            return static_cast<std::uint8_t>(std::min(step, 100));
        }

        // economy-g3-production.md O8: 1, right button or Alt 10, Shift times 100; the minus button negates.
        std::int16_t orderDelta(const HouseClick& click) {
            std::int16_t step = click.button == platform::MouseButton::Right || click.alt ? 10 : 1;
            if (click.shift) {
                step = static_cast<std::int16_t>(step * 100);
            }
            const bool minus =
                click.action == ui::HouseAction::OrderMinus || click.action == ui::HouseAction::MarketMinus;
            return minus ? static_cast<std::int16_t>(-step) : step;
        }

    }

    GameInput::GameInput(const sim::TerrainView& terrain, const MapRect& map, const Options& options)
        : m_options(options), m_cameraMap(cameraMap(terrain)) {
        m_camera.centreX = static_cast<float>(terrain.width) * 0.5F;
        m_camera.centreY = static_cast<float>(terrain.height) * 0.5F;
        if (options.startCamera) {
            m_camera.centreX = options.startCamera->centreX;
            m_camera.centreY = options.startCamera->centreY;
            m_camera.zoom = options.startCamera->zoom;
        }
        // A start or loaded camera outside the area stays where it is; only the zoom range applies.
        clampCamera(m_camera, m_camera, m_cameraMap, map.size);
    }

    void GameInput::update(const platform::Input& input, float seconds, const sim::TerrainView& terrain,
                           const MapRect& map, GameSession& session, PanelUi* panel,
                           const std::optional<ScreenPointer>& screen, bool worldInput) {
        syncCameraFrame(session.world(), map.size);
        if (!worldInput) {
            updateFrozen(input, seconds, map, panel);
            return;
        }
        const std::optional<GroupSelection> before = m_selection;
        const sim::EntityId<sim::House> houseBefore = m_house;
        const sim::EntityId<sim::Unit> unitBefore = m_unit;
        const bool mouseCaptured = updateUi(input, seconds, map, panel, session);
        updateWorld(input, terrain, map, mouseCaptured, session);
        // A tab click or a click in the map changed the selection after the page was shown: the page drawn
        // this frame shows the new one.
        if (panel != nullptr && (m_selection != before || m_house != houseBefore || m_unit != unitBefore)) {
            showSelection(*panel, session, 0.0F);
            showStats(*panel, session); // a selection from the statistics page leaves that page shown
            showRatios(*panel, session);
        }
        const platform::Input noKeys =
            panel != nullptr && panel->listFocus() ? input.withoutKeys() : platform::Input{};
        updateCameraStep(panel != nullptr && panel->listFocus() ? noKeys : input, seconds, map, mouseCaptured,
                         screen, m_wheelOnMinimap);
        // The world step picked with the camera of the previous frame, which is what the player clicked on;
        // the highlight is drawn with the camera as it is now, so it needs the pick under that one.
        if (!mouseCaptured) {
            m_hover = pickUnderPointer(input.pointer(), terrain, map);
        }
        if (m_march.active()) {
            m_hover = m_march.pick(); // the target stays where the button went down
        }
    }

    void GameInput::updateFrozen(const platform::Input& input, float seconds, const MapRect& map,
                                 PanelUi* panel) {
        if (panel != nullptr) {
            static_cast<void>(panel->update(input, false)); // its buttons and shortcuts order nothing
        }
        m_march.cancel();
        resetBuildDrag();
        m_rightDownInMap = false;
        m_camera.dragging = false;
        m_hover.reset();
        m_overOwnUnit = false;
        m_overOwnHouse = false;
        m_overEnemy = false;
        m_joinCursor.reset();
        // The pointer is over the pause overlay, and the overlay is not the map's edge: no edge panning.
        const platform::Input noKeys =
            panel != nullptr && panel->listFocus() ? input.withoutKeys() : platform::Input{};
        updateCameraStep(panel != nullptr && panel->listFocus() ? noKeys : input, seconds, map, true,
                         std::nullopt);
    }

    void GameInput::onTerrainHeightChanged(const sim::TerrainView& terrain) noexcept {
        const CameraFrame area = m_cameraMap.area;
        m_cameraMap = cameraMap(terrain);
        m_cameraMap.area = area;
    }

    void GameInput::syncCameraFrame(const sim::World& world, render::Viewport view) {
        // From the fog of this update, before the camera moves, so the bounds are never a frame late and
        // need no minimap image.
        const std::uint8_t hand = m_options.localHand;
        const bool whole = m_minimapClassic || hand >= sim::kMaxPlayers;
        if (whole != m_frameWhole) {
            m_area.reset(); // a whole-map area or frame would otherwise never shrink back
            m_frame.reset();
            m_frameWhole = whole;
        }
        const std::int32_t width = m_cameraMap.width;
        const std::int32_t height = m_cameraMap.height;
        const ExploredBox box =
            whole ? ExploredBox{} : exploredBox(world.fog().exploredBits(hand), width, height);
        if (whole) {
            m_area = CameraFrame{0, 0, width, height};
        } else {
            // The box's x1 and y1 are the last explored tiles, inclusive.
            const CameraFrame explored =
                box.empty ? CameraFrame{}
                          : CameraFrame{box.x0, box.y0, box.x1 - box.x0 + 1, box.y1 - box.y0 + 1};
            m_area = cameraArea(m_area, explored, m_frameSettings.margin, m_cameraMap, view);
        }
        m_frame =
            minimapFrameOfArea({m_area->x, m_area->y, m_area->width, m_area->height}, m_frame, width, height);
        // The camera works in the frame the minimap draws, not in the bare area: the area's minimum is the
        // view at default zoom, so bounding by it would leave no zoom-out at the start, and the frame's
        // widening to the map's aspect would be drawn but never reachable.
        m_cameraMap.area = {m_frame->x, m_frame->y, m_frame->width, m_frame->height};
    }

    void GameInput::validateSelection(const sim::World& world) {
        if (m_selection && !selectionHolds(world, *m_selection)) {
            m_selection.reset();
        }
        if (!m_selection) {
            m_joining = false; // the join page needs a group
        }
        if (!m_house.empty() && !world.houses().isAlive(m_house)) {
            m_house = {};
        }
        if (!m_unit.empty() && !isPickableUnit(world, m_unit)) {
            m_unit = {};
        }
    }

    void GameInput::followSplit(const sim::World& world, const sim::GroupSplit& split) {
        if (!m_selection || m_selection->group != split.source || split.owner != m_options.localHand) {
            return;
        }
        const sim::Group* created = world.groups().get(split.created);
        const sim::Group* source = world.groups().get(split.source);
        const sim::Unit* shown = world.units().get(m_selection->member);
        if (created == nullptr || source == nullptr || shown == nullptr || created->members.empty()) {
            return;
        }
        if (split.single) {
            // A single split: the selection moves to the new group (Remake r16397).
            m_selection = GroupSelection{split.created, created->members.front()};
            return;
        }
        if (shown->group == split.created) {
            // The shown member left: the nearest one that stayed (as when it dies).
            std::int32_t nearest = 0;
            sim::EntityId<sim::Unit> best;
            for (const sim::EntityId<sim::Unit> id : source->members) {
                const sim::Unit* member = world.units().get(id);
                if (member == nullptr) {
                    continue;
                }
                const std::int32_t dx = member->next.x - shown->next.x;
                const std::int32_t dy = member->next.y - shown->next.y;
                if (best.empty() || dx * dx + dy * dy < nearest) {
                    best = id;
                    nearest = dx * dx + dy * dy;
                }
            }
            if (!best.empty()) {
                m_selection->member = best;
            }
        }
    }

    void GameInput::onEvents(const sim::World& world, std::span<const sim::WorldEvent> events) {
        for (const sim::WorldEvent& event : events) {
            if (const auto* split = std::get_if<sim::GroupSplit>(&event)) {
                followSplit(world, *split);
                continue;
            }
            if (const auto* destroyed = std::get_if<sim::HouseDestroyed>(&event)) {
                if (destroyed->house == m_house) {
                    m_house = {};
                }
                continue;
            }
            const auto* died = std::get_if<sim::UnitDied>(&event);
            if (died != nullptr && died->unit == m_unit) {
                m_unit = {};
                continue;
            }
            if (died == nullptr || !m_selection || died->unit != m_selection->member ||
                !world.groups().isAlive(m_selection->group)) {
                continue;
            }
            const sim::Group* group = world.groups().get(m_selection->group);
            std::int32_t nearest = 0;
            sim::EntityId<sim::Unit> best;
            for (const sim::EntityId<sim::Unit> id : group->members) {
                const sim::Unit* member = world.units().get(id);
                if (id == died->unit || member == nullptr || !world.units().isAlive(id)) {
                    continue;
                }
                const std::int32_t dx = member->next.x - died->tile.x;
                const std::int32_t dy = member->next.y - died->tile.y;
                if (best.empty() || dx * dx + dy * dy < nearest) {
                    best = id;
                    nearest = dx * dx + dy * dy;
                }
            }
            if (!best.empty()) {
                m_selection->member = best;
            }
        }
    }

    void GameInput::afterTicks(const GameSession& session, PanelUi* panel) {
        // Runs before the draw, also when paused: the cursor leaves the house at the frame of the click, as
        // in Remake, so it never sees its own queued plan (pending view) as a blocker.
        if (!m_buildOpen || !m_roadSwitchPending) {
            return;
        }
        m_roadSwitchPending = false;
        m_buildMode = ui::BuildMode::Road; // M5
        if (panel != nullptr) {
            showBuild(*panel, session);
        }
    }

    void GameInput::cycleHouse(std::uint8_t type, const MapRect& map, const GameSession& session) {
        const sim::World& world = session.world();
        const std::uint8_t hand = m_options.localHand;
        // Completed houses, then sites, then plans; each in pool slot order.
        struct Entry {
            sim::EntityId<sim::House> house;
            sim::TilePos pos;
        };
        std::vector<Entry> entries;
        const auto collect = [&](bool done) {
            world.houses().forEachAlive([&](sim::EntityId<sim::House> id, const sim::House& house) {
                if (house.owner == hand && house.type == type &&
                    (house.buildState == sim::BuildState::Done) == done) {
                    entries.push_back({id, {house.x, house.y}});
                }
            });
        };
        collect(true);
        collect(false);
        // Plans queued in pause count too (pending view).
        const PendingPlans pending(world);
        const auto addPlan = [&](const sim::HousePlan& plan) {
            if (plan.hand == hand && plan.type == type) {
                entries.push_back({{}, {plan.x, plan.y}});
            }
        };
        world.housePlans().forEachAlive([&](auto, const sim::HousePlan& plan) {
            if (std::ranges::find(pending.removedHouses(), plan) == pending.removedHouses().end()) {
                addPlan(plan);
            }
        });
        std::ranges::for_each(pending.addedHouses(), addPlan);
        if (entries.empty()) {
            return;
        }
        if (m_statsCycle.size() <= type) {
            m_statsCycle.resize(type + 1U, -1);
        }
        std::int32_t& last = m_statsCycle[type];
        last = (last + 1) % static_cast<std::int32_t>(entries.size());
        const Entry& entry = entries[static_cast<std::size_t>(last)];
        if (!entry.house.empty()) {
            selectHouse(entry.house);
            m_statsHouse = entry.house;
        }
        // A tile i spans [i, i + 1), so its centre is i + 0.5.
        const int entranceX = entry.pos.x + world.houseTypes().types[type].entranceOffsetX();
        centreCamera(static_cast<float>(entranceX) + 0.5F, static_cast<float>(entry.pos.y) + 0.5F, map);
    }

    void GameInput::centreCamera(float tileX, float tileY, const MapRect& map) noexcept {
        const Camera before = m_camera;
        m_camera.centreX = tileX;
        m_camera.centreY = tileY;
        clampCamera(m_camera, before, m_cameraMap, map.size);
    }

    bool GameInput::updateUi(const platform::Input& input, float seconds, const MapRect& map, PanelUi* panel,
                             GameSession& session) {
        m_wheelOnMinimap = false;
        if (panel == nullptr) {
            return false;
        }
        // The page shows the selection as it is this frame, and its buttons are enabled before the mouse is
        // tested against them. With the editor there is no selection.
        if (m_statsOpen &&
            (m_selection || !m_unit.empty() || (!m_house.empty() && m_house != m_statsHouse))) {
            m_statsOpen = false; // selecting something in the map gives the page to the selection
        }
        if (m_ratiosOpen && (m_selection || !m_unit.empty() || !m_house.empty())) {
            m_ratiosOpen = false;
        }
        showSelection(*panel, session, seconds);
        showBuild(*panel, session);
        showStats(*panel, session);
        showRatios(*panel, session);
        const PanelUpdate update = panel->update(input, !m_march.active() && !m_joining);
        m_wheelOnMinimap = update.overMinimap;
        const bool minimapReady = m_minimapFit != nullptr && m_minimapFit->imageSize > 0;
        // Logical pixels of the 176 px image to its own pixels, then through the minimap's one mapping; the
        // tile is in 1/65536.
        const auto minimapTile = [&](platform::PointerPosition logical) {
            const float toImage =
                static_cast<float>(m_minimapFit->imageSize) / static_cast<float>(kMinimapSize);
            return minimapAimTile(*m_minimapFit,
                                  {toMinimapFixed(logical.x * toImage), toMinimapFixed(logical.y * toImage)},
                                  m_cameraMap.width, m_cameraMap.height);
        };
        constexpr float kOne = static_cast<float>(1 << kMinimapFractionBits);
        if (update.minimapAim && minimapReady) {
            const MinimapPoint tile = minimapTile(*update.minimapAim);
            centreCamera(static_cast<float>(tile.x) / kOne, static_cast<float>(tile.y) / kOne, map);
        }
        if (update.minimapOrder && minimapReady && m_options.localHand < sim::kMaxPlayers) {
            const MinimapPoint point = minimapTile(*update.minimapOrder);
            const sim::TilePos tile{static_cast<std::int32_t>(std::clamp<std::int64_t>(
                                        point.x >> kMinimapFractionBits, 0, m_cameraMap.width - 1)),
                                    static_cast<std::int32_t>(std::clamp<std::int64_t>(
                                        point.y >> kMinimapFractionBits, 0, m_cameraMap.height - 1))};
            // The main view's right click: a selected own barracks sets its rally point, else the selected
            // group walks without a direction. (Remake's Town Hall has no rally point here either.)
            if (selectedOwnBarracks(session.world())) {
                if (session.world().canSetRallyPoint(m_house, tile)) {
                    session.enqueue(m_options.localHand, sim::SetRallyPoint{m_house, tile});
                } else {
                    raiseSound(kSoundCantPlace, kSoundCantPlaceGain);
                }
            } else if (const auto order =
                           GroupMarch::walkOrder(session.world(), m_options.localHand, m_selection, tile)) {
                session.enqueue(m_options.localHand, *order);
            }
        }
        if (!update.ratioTabs.empty()) {
            m_ratiosTab = update.ratioTabs.back();
        }
        for (const ui::RatioChange& change : update.ratioChanges) {
            // The sim drops a value outside 0..5 and a slot outside the table; replay and spectate enqueue
            // nothing, as for every other command.
            session.enqueue(m_options.localHand,
                            sim::SetWareDistribution{static_cast<std::uint8_t>(change.row),
                                                     static_cast<std::uint8_t>(change.slot),
                                                     static_cast<std::uint8_t>(change.value)});
        }
        if (update.joinCancelClicked) {
            m_joining = false;
            showSelection(*panel, session, 0.0F);
        }
        if ((m_statsOpen || m_ratiosOpen) && input.wasPressed(platform::Key::Escape)) {
            m_statsOpen = false; // Esc steps back from a tab's page like the menu's
            m_ratiosOpen = false;
            showStats(*panel, session);
            showRatios(*panel, session);
        }
        if (update.tabClicked) {
            m_selection.reset();
            m_joining = false;
            m_house = {};
            m_unit = {};
            m_statsHouse = {};
            m_statsOpen = update.statsTabClicked;
            m_ratiosOpen = update.ratiosTabClicked;
            showSelection(*panel, session, 0.0F);
            showStats(*panel, session);
            showRatios(*panel, session);
        }
        if (updateBuild(input, update)) {
            showSelection(*panel, session, 0.0F);
            showBuild(*panel, session); // the page drawn this frame shows the new state
            showStats(*panel, session);
            showRatios(*panel, session);
        }
        for (const std::uint8_t type : update.stats) {
            cycleHouse(type, map, session);
        }
        for (const HouseClick& click : update.house) {
            // A second click in the same tick computes from the first one's queued value, not the stale
            // state.
            const std::optional<sim::House> pending = pendingHouse(session.world(), m_house);
            const sim::House* house = pending ? &*pending : nullptr;
            if (house != nullptr && click.action == ui::HouseAction::CentreHouse &&
                click.button == platform::MouseButton::Left) {
                // The entrance tile's centre, of any hand's house.
                const sim::World& world = session.world();
                const int entranceX = house->x + world.houseTypes().types[house->type].entranceOffsetX();
                centreCamera(static_cast<float>(entranceX) + 0.5F, static_cast<float>(house->y) + 0.5F, map);
                continue;
            }
            if (house == nullptr || house->owner != m_options.localHand) {
                continue;
            }
            if (click.action == ui::HouseAction::ToggleRepair) {
                session.enqueue(m_options.localHand, sim::SetRepair{m_house, !house->repair});
                continue;
            }
            if (click.action == ui::HouseAction::ToggleClosed) {
                session.enqueue(m_options.localHand, sim::SetClosedForWorker{m_house});
                continue;
            }
            if (click.action == ui::HouseAction::CycleDelivery) {
                // Delivery, Closed, TakeOut for the left button, the reverse for the right
                // (HP 1.1, 1.2, 1.4).
                const int mode = static_cast<int>(house->pendingMode);
                const int step = click.button == platform::MouseButton::Right ? 2 : 1;
                const auto next = static_cast<sim::DeliveryMode>((mode + step) % 3);
                session.enqueue(m_options.localHand, sim::SetDeliveryMode{m_house, next});
                continue;
            }
            if (click.action == ui::HouseAction::CycleWoodcutter) {
                // Plant and fell, Fell only, Plant only for the left button, the reverse for the right.
                const int mode = static_cast<int>(house->woodcutterMode);
                const int step = click.button == platform::MouseButton::Right ? 2 : 1;
                const auto next = static_cast<sim::WoodcutterMode>((mode + step) % 3);
                session.enqueue(m_options.localHand, sim::SetWoodcutterMode{m_house, next});
                continue;
            }
            if (click.action == ui::HouseAction::WoodcutterMode) {
                if (click.slot <= static_cast<std::uint8_t>(sim::WoodcutterMode::PlantOnly)) {
                    session.enqueue(
                        m_options.localHand,
                        sim::SetWoodcutterMode{m_house, static_cast<sim::WoodcutterMode>(click.slot)});
                }
                continue;
            }
            if (click.action == ui::HouseAction::OrderMinus || click.action == ui::HouseAction::OrderPlus) {
                session.enqueue(m_options.localHand,
                                sim::SetWareOrder{m_house, click.slot, orderDelta(click)});
                continue;
            }
            if (click.action == ui::HouseAction::MarketMinus || click.action == ui::HouseAction::MarketPlus) {
                session.enqueue(m_options.localHand, sim::SetMarketAmount{m_house, orderDelta(click)});
                continue;
            }
            if (click.action == ui::HouseAction::MarketWare) {
                const bool to = click.button == platform::MouseButton::Right;
                session.enqueue(m_options.localHand,
                                sim::SetMarketWares{m_house, to ? sim::MarketSide::To : sim::MarketSide::From,
                                                    click.slot});
                continue;
            }
            if (click.action == ui::HouseAction::WareCell) {
                // D8 (GH:1550-1569): left flips the ware, Shift + left gives every ware the flipped state;
                // right flips the take-out flag the same way (Shift: all wares; the barracks writes the arms
                // wares only, the sim decides).
                if (click.button == platform::MouseButton::Left && click.slot < sim::kWareCount) {
                    session.enqueue(m_options.localHand,
                                    sim::SetHouseAccept{.house = m_house,
                                                        .ware = click.slot,
                                                        .accept = house->notAccept[click.slot],
                                                        .all = click.shift});
                } else if (click.button == platform::MouseButton::Right && click.slot < sim::kWareCount) {
                    session.enqueue(m_options.localHand,
                                    sim::SetHouseTakeOut{.house = m_house,
                                                         .ware = click.slot,
                                                         .allow = house->notTakeOut[click.slot],
                                                         .all = click.shift});
                }
                continue;
            }
            if (click.action == ui::HouseAction::InputWare) {
                // D8: the armor workshop's input row; the sim ignores `all` there.
                if (click.button == platform::MouseButton::Left && click.slot < sim::kWareCount) {
                    session.enqueue(m_options.localHand,
                                    sim::SetHouseAccept{.house = m_house,
                                                        .ware = click.slot,
                                                        .accept = house->notAccept[click.slot],
                                                        .all = false});
                }
                continue;
            }
            if (click.action == ui::HouseAction::BarracksRecruit) {
                // D7: left flips the recruit flag; Shift adds nothing.
                if (click.button == platform::MouseButton::Left) {
                    session.enqueue(
                        m_options.localHand,
                        sim::SetBarracksRecruitAccept{.house = m_house, .accept = house->notAcceptRecruit});
                }
                continue;
            }
            if (click.action == ui::HouseAction::SchoolSlot) {
                const std::uint8_t slot = click.slot;
                if (slot >= sim::kSchoolQueueSlots || house->schoolQueue[slot] == sim::kNoTrainee) {
                    continue; // an empty slot
                }
                // GH:1457-1465: RMB/Alt removes the rest too; else Shift moves to the front, Ctrl to slot 1.
                if (fillsQueue(click)) {
                    session.enqueue(m_options.localHand, sim::SchoolRemove{m_house, slot, true});
                } else if (click.shift || click.ctrl) {
                    const std::uint8_t to = click.shift ? 0 : 1;
                    if (to < slot) { // slot 0 and a Ctrl click on slot 1 have nowhere to go
                        session.enqueue(m_options.localHand, sim::SchoolMove{m_house, slot, to});
                    }
                } else {
                    session.enqueue(m_options.localHand, sim::SchoolRemove{m_house, slot, false});
                }
                continue;
            }
            const bool chooser = click.action == ui::HouseAction::ChooserPrevious ||
                                 click.action == ui::HouseAction::ChooserNext ||
                                 click.action == ui::HouseAction::ChooserAct;
            if (chooser && click.slot == 0) {
                const sim::World& world = session.world();
                const std::vector<sim::UnitType> units = schoolUnits(world, house->type);
                if (units.empty()) {
                    continue;
                }
                const sim::UnitType shown =
                    pendingUnitChoice(world, m_options.localHand, sim::UnitChooser::School);
                if (click.action == ui::HouseAction::ChooserAct) {
                    // GH:1391-1403: RMB/Alt fills; else Shift puts the unit first, Ctrl second.
                    const bool fills = fillsQueue(click);
                    const std::uint8_t moveTo = fills ? 0 : click.shift ? 1 : click.ctrl ? 2 : 0;
                    session.enqueue(m_options.localHand,
                                    sim::SchoolEnqueue{m_house, static_cast<std::uint8_t>(shown),
                                                       static_cast<std::uint8_t>(fills ? 10 : 1), moveTo});
                    continue;
                }
                const auto at = std::ranges::find(units, shown);
                const std::size_t index =
                    at == units.end() ? 0 : static_cast<std::size_t>(at - units.begin());
                const bool previous = click.action == ui::HouseAction::ChooserPrevious;
                std::size_t target =
                    previous ? (index > 0 ? index - 1 : 0) : std::min(index + 1, units.size() - 1);
                if (fillsQueue(click)) {
                    target = previous ? 0 : units.size() - 1; // GH:1378-1386: the end of the list, no step
                }
                if (units[target] != shown) {
                    session.enqueue(m_options.localHand,
                                    sim::SetUnitChoice{sim::UnitChooser::School, units[target]});
                }
                continue;
            }
            if (chooser && click.slot == 1) {
                const sim::World& world = session.world();
                const std::vector<sim::UnitType> units = barracksUnits(world, house->type);
                if (units.empty()) {
                    continue;
                }
                const sim::UnitType shown =
                    pendingUnitChoice(world, m_options.localHand, sim::UnitChooser::Barracks);
                if (click.action == ui::HouseAction::ChooserAct) {
                    session.enqueue(
                        m_options.localHand,
                        sim::EquipWarriors{m_house, static_cast<std::uint8_t>(shown), equipCount(click)});
                    continue;
                }
                const auto at = std::ranges::find(units, shown);
                const std::size_t index =
                    at == units.end() ? 0 : static_cast<std::size_t>(at - units.begin());
                const bool previous = click.action == ui::HouseAction::ChooserPrevious;
                std::size_t target =
                    previous ? (index > 0 ? index - 1 : 0) : std::min(index + 1, units.size() - 1);
                if (fillsQueue(click)) {
                    target = previous ? 0 : units.size() - 1;
                }
                if (units[target] != shown) {
                    session.enqueue(m_options.localHand,
                                    sim::SetUnitChoice{sim::UnitChooser::Barracks, units[target]});
                }
                continue;
            }
            if (click.action == ui::HouseAction::ConfirmDemolish) {
                session.enqueue(m_options.localHand, sim::DemolishHouse{m_house});
            }
            // Both buttons return to the Build tab; Shift keeps the eraser.
            m_confirmDemolish = false;
            openBuild(click.shift ? ui::BuildMode::Erase : ui::BuildMode::Road);
            showSelection(*panel, session, 0.0F);
            showBuild(*panel, session);
        }
        if (update.scrollClicked) {
            // A view action, not a command: a hard jump to the shown unit, zoom kept, for any owner.
            const sim::EntityId<sim::Unit> shown =
                m_selection ? shownMember(session.world(), *m_selection) : m_unit;
            if (const auto point = session.unitMapPoint(shown)) {
                centreCamera(point->first, point->second, map);
            }
        }
        if (m_selection) {
            for (const ui::ArmyAction& action : update.army) {
                if (action.kind == ui::ArmyButton::Join) {
                    m_joining = true;                     // the click only enters the mode
                    showSelection(*panel, session, 0.0F); // the join page shows this frame
                    continue;
                }
                if (const auto command = armyCommand(m_selection->group, action)) {
                    session.enqueue(m_options.localHand, *command);
                    const sim::World& world = session.world();
                    const sim::Group* group = world.groups().get(m_selection->group);
                    if (action.kind == ui::ArmyButton::Storm && group != nullptr) {
                        m_stormCooldowns.start(m_selection->group, world.tickCount(),
                                               stormRunTicks(world, *group));
                    }
                }
            }
        }
        return update.captured;
    }

    void GameInput::showSelection(PanelUi& panel, const GameSession& session, float seconds) {
        validateSelection(session.world());
        std::optional<ui::GroupPanelModel> model;
        if (m_selection) {
            const std::uint8_t owner = session.world().groups().get(m_selection->group)->owner;
            model = groupPanelModel(session.world(), *m_selection, m_options.localHand,
                                    session.playerColor(owner),
                                    m_stormCooldowns.active(m_selection->group, session.world().tickCount()));
            if (model) {
                model->ownerName = handOwnerName(owner, m_options.localHand, panel.texts());
                model->joining = m_joining && model->acceptsOrders;
            }
        } else if (const sim::Unit* unit = session.world().units().get(m_unit)) {
            model = unitPanelModel(session.world(), m_unit, session.playerColor(unit->owner));
            if (model) {
                model->ownerName = handOwnerName(unit->owner, m_options.localHand, panel.texts());
            }
        }
        panel.showGroup(model, seconds);
        std::optional<ui::HousePanelModel> houseModel;
        if (const sim::House* house = session.world().houses().get(m_house)) {
            houseModel = housePanelModel(session.world(), m_house, m_options.localHand, panel.texts(),
                                         session.playerColor(house->owner), m_options.wares);
        }
        if (houseModel) {
            houseModel->confirmDemolish = m_confirmDemolish;
        } else {
            m_confirmDemolish = false;
        }
        panel.showHouse(houseModel ? &*houseModel : nullptr);
    }

    void GameInput::showBuild(PanelUi& panel, const GameSession& session) {
        if (!m_buildOpen) {
            panel.showBuild(nullptr);
            return;
        }
        const sim::World& world = session.world();
        m_buildModel.mode = m_buildMode;
        m_buildModel.house = m_buildHouse;
        m_buildModel.entries.clear();
        for (const BuildHouse& house : m_options.buildMenu) {
            m_buildModel.entries.push_back({.type = house.type,
                                            .name = panel.texts().text(house.scriptId),
                                            .icon = house.icon,
                                            .available = world.houseUnlocked(m_options.localHand, house.type),
                                            .woodCost = house.woodCost,
                                            .stoneCost = house.stoneCost});
        }
        panel.showBuild(&m_buildModel);
    }

    void GameInput::showStats(PanelUi& panel, const GameSession& session) {
        if (!m_statsOpen) {
            panel.showStats(nullptr);
            return;
        }
        const sim::World& world = session.world();
        const sim::HandStats& stats = world.handStats(m_options.localHand);
        const auto& houseTypes = world.houseTypes().types;
        const auto& unitTypes = world.unitDefinitions().types.types;
        const auto houseRows = data::groupByStatsRow(houseTypes);
        const auto unitRows = data::groupByStatsRow(unitTypes);
        m_statsModel.rows.clear();
        m_statsModel.teamColor = session.playerColor(m_options.localHand);
        std::vector<ui::StatsRow> built;
        ui::StatsRow townHall; // the town hall is a block of its own beside the barracks' (deviation 62)
        for (std::size_t r = 0; r < std::max(houseRows.size(), unitRows.size()); ++r) {
            ui::StatsRow& row = built.emplace_back();
            row.checksShortage = r < kStatsShortageRows;
            for (const std::size_t type : r < houseRows.size() ? houseRows[r] : std::vector<std::size_t>{}) {
                const sim::HouseStats counts =
                    type < stats.houses.size() ? stats.houses[type] : sim::HouseStats{};
                // Remake's rule (ST5): a type the hand can neither build nor owns stays in its row, locked.
                const bool locked =
                    counts.quantity == 0 &&
                    !world.houseUnlocked(m_options.localHand, static_cast<std::uint8_t>(type));
                (houseTypes[type].key == "town_hall" ? townHall : row)
                    .houses.push_back({.icon = houseTypes[type].guiIcon,
                                       .name = panel.texts().text(locked ? kStatsLockedHintText
                                                                         : houseTypes[type].scriptId),
                                       .quantity = counts.quantity,
                                       .wip = counts.wip,
                                       .open = counts.open,
                                       .type = static_cast<std::uint8_t>(type),
                                       .locked = locked});
            }
            for (const std::size_t type : r < unitRows.size() ? unitRows[r] : std::vector<std::size_t>{}) {
                // Slice 14b fills the unit counters; until then they read zero.
                const sim::UnitStats counts =
                    type < stats.units.size() ? stats.units[type] : sim::UnitStats{};
                row.units.push_back(
                    {.icon = kStatsUnitIconBase + static_cast<std::int32_t>(type),
                     .name = panel.texts().text(kUnitNameFirstText + unitTypes[type].datRecord),
                     .quantity = counts.quantity,
                     .training = counts.training,
                     .idle = unitTypes[type].key == "serf" || unitTypes[type].key == "builder"
                                 ? std::optional<std::uint32_t>(world.idleWorkers(
                                       m_options.localHand, static_cast<sim::UnitType>(type)))
                                 : std::nullopt});
            }
        }
        // Page order (deviation 62): the summary, then the economy chain by section.
        for (const StatsPageBlock& block : kStatsPageOrder) {
            if (block.row == kStatsTownHallRow) {
                m_statsModel.rows.push_back(townHall);
            } else if (block.row < built.size()) {
                m_statsModel.rows.push_back(std::move(built[block.row]));
            } else {
                continue;
            }
            m_statsModel.rows.back().sectionStart = block.sectionStart;
        }
        panel.showStats(&m_statsModel);
    }

    void GameInput::showRatios(PanelUi& panel, const GameSession& session) {
        if (!m_ratiosOpen) {
            panel.showRatios(nullptr);
            return;
        }
        const sim::World& world = session.world();
        const auto& houseTypes = world.houseTypes().types;
        const auto& wares = world.wares().types;
        const data::WareDistribution& table = world.wareDistribution();
        const sim::HandStats& stats = world.handStats(m_options.localHand);
        m_ratiosModel.wares.clear();
        m_ratiosModel.selected = std::min(m_ratiosTab, table.rows.size() > 0 ? table.rows.size() - 1 : 0);
        for (std::size_t r = 0; r < table.rows.size(); ++r) {
            const data::DistributionRow& row = table.rows[r];
            ui::RatiosWare& ware = m_ratiosModel.wares.emplace_back();
            if (row.id < wares.size()) {
                ware.icon = wares[row.id].icon;
                ware.title = panel.texts().text(wares[row.id].nameText);
            }
            for (std::size_t s = 0; s < row.slots.size(); ++s) {
                const std::uint8_t type = row.slots[s].houseType;
                const bool built = type < stats.houses.size() && stats.houses[type].quantity > 0;
                ware.slots.push_back(
                    {.icon = type < houseTypes.size() ? houseTypes[type].guiIcon : 0,
                     .name = type < houseTypes.size() ? panel.texts().text(houseTypes[type].scriptId) : "",
                     .value = pendingWareDistribution(world, m_options.localHand, r, s),
                     .locked =
                         !built && world.houseLock(m_options.localHand, type) == sim::HouseLock::Blocked});
            }
        }
        panel.showRatios(&m_ratiosModel);
    }

    void GameInput::openBuild(ui::BuildMode mode) noexcept {
        m_statsOpen = false;
        m_ratiosOpen = false;
        if (!m_buildOpen) {
            m_selection.reset();
            m_house = {};
            m_unit = {};
        }
        m_buildOpen = true;
        m_buildMode = mode;
        m_roadSwitchPending = false;
    }

    void GameInput::leaveBuild() noexcept {
        m_roadSwitchPending = false;
        m_buildOpen = false;
        m_buildMode = ui::BuildMode::None;
        resetBuildDrag();
    }

    void GameInput::resetBuildDrag() noexcept {
        m_buildDown = false;
        m_dragErase = false;
        m_dragRemoved = false;
        m_dragSent.clear();
    }

    void GameInput::visitDragTile(sim::TilePos tile, bool first, GameSession& session) {
        if (std::find(m_dragSent.begin(), m_dragSent.end(), tile) != m_dragSent.end()) {
            return;
        }
        m_dragSent.push_back(tile); // a rejected tile is not retried while the drag continues
        const sim::World& world = session.world();
        const std::uint8_t hand = m_options.localHand;
        const PendingPlans plans(world); // the queue counts as planned, also during the active pause
        std::optional<sim::Command> command;
        if (const auto kind = planKindOf(m_buildMode)) {
            if (first) {
                // The first tile decides: erase only when it holds our plan of this type and takes no new
                // one.
                m_dragErase = !sim::canPlanField(world, plans, hand, tile, *kind) &&
                              hasOwnPlan(plans, hand, tile, kind);
            }
            command = fieldDragCommand(world, plans, hand, *kind, tile, m_dragErase);
        } else {
            command = eraseDragCommand(plans, hand, tile);
        }
        if (command) {
            session.enqueue(hand, *command);
            const bool removal = std::holds_alternative<sim::RemoveFieldPlan>(*command) ||
                                 std::holds_alternative<sim::RemoveHousePlan>(*command);
            m_dragRemoved = m_dragRemoved || removal;
            raiseSound(removal ? kSoundClick : kSoundPlaceMarker);
        } else if (first && planKindOf(m_buildMode) && !m_dragErase) {
            raiseSound(kSoundCantPlace,
                       kSoundCantPlaceGain); // a refused first tile; later ones may only repeat
        }
    }

    void GameInput::updateBuildClick(const platform::Input& input, bool mouseCaptured, GameSession& session) {
        const sim::World& world = session.world();
        const std::uint8_t hand = m_options.localHand;
        std::optional<sim::TilePos> tile;
        if (m_hover && !mouseCaptured) {
            tile = sim::TilePos{m_hover->tileX, m_hover->tileY};
        }
        const bool isPlanMode = planKindOf(m_buildMode).has_value();
        const bool isErase = m_buildMode == ui::BuildMode::Erase;
        bool pressed = false;
        if (tile && input.wasPressed(platform::MouseButton::Left)) {
            resetBuildDrag();
            m_buildDown = true;
            m_pressTile = *tile;
            pressed = true;
        }
        if (m_buildDown && tile && input.isDown(platform::MouseButton::Left)) {
            if (isPlanMode) {
                visitDragTile(*tile, pressed, session);
            } else if (isErase && *tile != m_pressTile) {
                // The press tile waits for the release (click erase) unless the pointer leaves it.
                visitDragTile(m_pressTile, false, session);
                visitDragTile(*tile, false, session);
            }
        }
        if (!input.wasReleased(platform::MouseButton::Left) || !m_buildDown) {
            return;
        }
        const bool removed = m_dragRemoved;
        resetBuildDrag();
        if (!tile) {
            return;
        }
        if (m_buildMode == ui::BuildMode::House) {
            if (const auto place = placeHouseCommand(world, PendingPlans(world), hand, m_buildHouse, *tile)) {
                session.enqueue(hand, *place);
                raiseSound(kSoundPlaceMarker);
                if (!input.isDown(platform::Key::Shift)) {
                    m_roadSwitchPending = true; // M5; Shift keeps the house for repeats
                }
            } else {
                raiseSound(kSoundCantPlace, kSoundCantPlaceGain);
            }
        } else if (isErase && !removed) {
            const sim::House* house = world.houses().get(world.houseAt(*tile));
            if (house != nullptr && house->owner == hand) {
                if (input.isDown(platform::Key::Ctrl) && input.isDown(platform::Key::Shift)) {
                    session.enqueue(hand, sim::DemolishHouse{world.houseAt(*tile)});
                } else {
                    selectHouse(world.houseAt(*tile));
                    m_confirmDemolish = true;
                    leaveBuild();
                    raiseSound(kSoundClick);
                }
            } else if (const auto command = eraseDragCommand(PendingPlans(world), hand, *tile)) {
                session.enqueue(hand, *command);
                raiseSound(kSoundClick);
            } else {
                raiseSound(kSoundCantPlace, kSoundCantPlaceGain);
            }
        }
    }

    bool GameInput::updateBuild(const platform::Input& input, const PanelUpdate& update) {
        const bool before = m_buildOpen;
        const ui::BuildMode modeBefore = m_buildMode;
        const std::uint8_t houseBefore = m_buildHouse;
        // Right click leaves too and is not consumed: the normal order follows in updateMarch.
        if (m_buildOpen && (update.tabClicked || input.wasPressed(platform::Key::Escape) ||
                            input.wasPressed(platform::MouseButton::Right))) {
            leaveBuild();
        } else if (update.buildTabClicked) {
            openBuild(ui::BuildMode::Road);
        }
        if (!m_options.terrainEditor) {
            constexpr std::pair<platform::Key, ui::BuildMode> kHotkeys[] = {
                {platform::Key::Q, ui::BuildMode::Road},
                {platform::Key::W, ui::BuildMode::Field},
                {platform::Key::E, ui::BuildMode::Wine},
                {platform::Key::R, ui::BuildMode::Erase}};
            for (const auto& [key, mode] : kHotkeys) {
                if (input.wasPressed(key)) {
                    openBuild(mode);
                }
            }
        }
        if (m_buildOpen) {
            for (const ui::BuildAction& action : update.build) {
                if (action.mode != ui::BuildMode::House) {
                    m_buildMode = action.mode;
                } else if (action.entry < m_buildModel.entries.size() &&
                           m_buildModel.entries[action.entry].available) {
                    m_buildMode = ui::BuildMode::House;
                    m_buildHouse = m_buildModel.entries[action.entry].type;
                }
            }
        }
        if (modeBefore != m_buildMode || houseBefore != m_buildHouse) {
            m_roadSwitchPending = false;
        }
        if (modeBefore != m_buildMode) {
            resetBuildDrag();
        }
        return before != m_buildOpen || modeBefore != m_buildMode || houseBefore != m_buildHouse;
    }

    void GameInput::updateWorld(const platform::Input& input, const sim::TerrainView& terrain,
                                const MapRect& map, bool mouseCaptured, GameSession& session) {
        m_hover = mouseCaptured ? std::nullopt : pickUnderPointer(input.pointer(), terrain, map);
        m_overOwnUnit = false;
        m_overOwnHouse = false;
        m_overEnemy = false;
        m_joinCursor.reset();
        if (m_options.terrainEditor) {
            m_editor.onFrame(input, m_hover);
            return; // selection is off with the editor (ADR-0010 pkt 5)
        }
        validateSelection(session.world());
        // The join mode ends with Esc, the right button (which orders nothing) and a fight of the group.
        const bool joining = m_joining; // no march order in the frame the mode ends, and none while it lasts
        if (joining) {
            const sim::Group* group =
                m_selection ? session.world().groups().get(m_selection->group) : nullptr;
            if (input.wasPressed(platform::Key::Escape) || input.wasPressed(platform::MouseButton::Right) ||
                group == nullptr || sim::groupInFight(session.world(), *group)) {
                m_joining = false;
            }
        }
        // A build mode takes the left click before selection (M1) and places plans with it.
        if (m_buildOpen) {
            updateBuildClick(input, mouseCaptured, session);
        } else if (!mouseCaptured) {
            updateSelection(input, map, session);
        }
        // Also under capture: a choice started in the map ends wherever the button is released.
        if (!joining) {
            updateMarch(input, map, mouseCaptured, session);
        }
    }

    // The hit-test runs on the list of the last drawn frame, so it uses the camera that frame was drawn with:
    // this frame's camera step comes after the world step.
    void GameInput::updateSelection(const platform::Input& input, const MapRect& map, GameSession& session) {
        const std::optional<render::ScreenPoint> point = mapPoint(input.pointer(), map);
        if (!point) {
            return;
        }
        const sim::World& world = session.world();
        const render::PickPoint at = render::screenToPickPoint(m_camera.terrainCamera(), map.size, *point);
        const sim::EntityId<sim::Unit> unit = session.unitAt(at);
        m_overOwnUnit = isOwnUnit(world, m_options.localHand, unit);
        if (m_joining && m_selection) {
            m_joinCursor = joinTargetFor(world, m_options.localHand, m_selection->group, unit).has_value();
        }
        const sim::TerrainView terrain = world.terrainView();
        const auto tile = marchTargetTile(m_hover, at, terrain.width, terrain.height);
        m_overEnemy = attackTargetAt(world, m_options.localHand, m_selection, unit, tile).has_value();
        // A unit has priority over the house under it (selection-orders research, rule 7).
        const sim::EntityId<sim::House> house =
            unit.empty() ? world.houseAt(tile) : sim::EntityId<sim::House>{};
        const sim::House* placed = world.houses().get(house);
        const bool ownHouse = placed != nullptr && placed->owner == m_options.localHand;
        m_overOwnHouse = ownHouse;
        if (input.wasReleased(platform::MouseButton::Left)) {
            if (m_joining) {
                if (m_selection) {
                    if (const auto target =
                            joinTargetFor(world, m_options.localHand, m_selection->group, unit)) {
                        session.enqueue(m_options.localHand,
                                        sim::OrderGroupLink{m_selection->group, target->group});
                        // The source group dies with the order, so the selection moves now.
                        select(*target);
                        m_joining = input.modifiersAtRelease(platform::MouseButton::Left).shift;
                    }
                }
            } else if (const auto selected = selectionFor(world, m_options.localHand, unit)) {
                select(*selected);
            } else if (isSelectableCitizen(world, m_options.localHand, unit)) {
                selectUnit(unit);
            } else if (ownHouse) {
                selectHouse(house);
            }
        }
    }

    bool GameInput::selectedOwnBarracks(const sim::World& world) const noexcept {
        const sim::House* house = world.houses().get(m_house);
        return house != nullptr && house->owner == m_options.localHand &&
               house->buildState == sim::BuildState::Done &&
               world.houseTypes().types[house->type].accepts == data::HouseAccepts::Arms;
    }

    void GameInput::updateMarch(const platform::Input& input, const MapRect& map, bool mouseCaptured,
                                GameSession& session) {
        std::optional<MarchPress> press;
        const std::optional<render::ScreenPoint> point = mapPoint(input.pointer(), map);
        const sim::TerrainView terrain = session.world().terrainView();
        const std::optional<render::PickPoint> at =
            point ? std::optional(render::screenToPickPoint(m_camera.terrainCamera(), map.size, *point))
                  : std::nullopt;
        if (at && !mouseCaptured && input.wasPressed(platform::MouseButton::Right)) {
            const sim::TilePos tile = marchTargetTile(m_hover, *at, terrain.width, terrain.height);
            // The selected house is what the player sees selected (a click selects exactly one thing), so a
            // selected own barracks takes the press: it sets the rally point and never orders a group.
            if (selectedOwnBarracks(session.world())) {
                if (session.world().canSetRallyPoint(m_house, tile)) {
                    session.enqueue(m_options.localHand, sim::SetRallyPoint{m_house, tile});
                } else {
                    raiseSound(kSoundCantPlace, kSoundCantPlaceGain);
                }
            } else {
                press = MarchPress{tile, m_hover, session.unitAt(*at)};
                m_rightDownInMap = true;
                if (GroupMarch::refusesWalk(session.world(), m_options.localHand, m_selection, *press)) {
                    raiseSound(kSoundCantPlace, kSoundCantPlaceGain);
                }
            }
        }
        if (const auto order =
                m_march.update(input, session.world(), m_options.localHand, m_selection, press)) {
            session.enqueue(m_options.localHand, *order);
        }
        // A press that started a direction choice is that march's, to its release, not an attack.
        if (m_march.active()) {
            m_rightDownInMap = false;
        }
        if (input.wasReleased(platform::MouseButton::Right)) {
            const bool armed = m_rightDownInMap;
            m_rightDownInMap = false;
            if (armed && at && !mouseCaptured) {
                if (const auto attack =
                        attackTargetAt(session.world(), m_options.localHand, m_selection, session.unitAt(*at),
                                       marchTargetTile(m_hover, *at, terrain.width, terrain.height))) {
                    session.enqueue(m_options.localHand, *attack);
                }
            }
        }
    }

    // mouseCaptured is for the wheel and the middle-button drag, which belong to the map only when the UI
    // did not take the mouse. Edge panning ignores it (ADR-0010 point 5).
    void GameInput::updateCameraStep(const platform::Input& input, float seconds, const MapRect& map,
                                     bool mouseCaptured, const std::optional<ScreenPointer>& screen,
                                     bool wheelAtCentre) {
        const CameraPlacement placement{map.x, mouseCaptured, screen, wheelAtCentre};
        updateCamera(m_camera, input, std::min(seconds, kMaxCameraStepSeconds), m_cameraMap, map.size,
                     placement, m_options.scrollSpeed);
    }

    std::optional<render::ScreenPoint> GameInput::mapPoint(platform::PointerPosition pointer,
                                                           const MapRect& map) {
        const float x = pointer.x - static_cast<float>(map.x);
        if (x < 0.0F || pointer.y < 0.0F || x >= static_cast<float>(map.size.width) ||
            pointer.y >= static_cast<float>(map.size.height)) {
            return std::nullopt;
        }
        // The drawn colour of a pixel is sampled at its centre.
        return render::ScreenPoint{std::floor(x) + 0.5F, std::floor(pointer.y) + 0.5F};
    }

    std::optional<render::TerrainPick> GameInput::pickUnderPointer(platform::PointerPosition pointer,
                                                                   const sim::TerrainView& terrain,
                                                                   const MapRect& map) const {
        const std::optional<render::ScreenPoint> centre = mapPoint(pointer, map);
        if (!centre) {
            return std::nullopt;
        }
        return render::pickTerrain(terrain, m_camera.terrainCamera(), map.size, *centre);
    }

}
