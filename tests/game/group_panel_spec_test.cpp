// The group page of the side panel against the specification (ADR-0010 points 4 and 8, the ui review, in git
// history, "Co przypiac testami": "Uklad panelu", "Mnozniki"): its place under the tabs, the actions it hands
// to the game, and the model the world gives it.

#include <kr/data/localized_texts.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/game/group_panel.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <variant>
#include <vector>

using kr::game::GroupSelection;
using kr::game::PanelUi;
using kr::platform::Input;
using kr::platform::Key;
using kr::platform::MouseButton;
using kr::render::UiDrawList;
using kr::render::UiSprite;
using kr::sim::Direction;
using kr::ui::ArmyButton;
using kr::ui::GroupPanelModel;

namespace {

    constexpr int kTall = 768;  // Top 368
    constexpr int kShort = 749; // Top 190

    PanelUi makePanel() {
        kr::ui::UiAssets assets;
        assets.atlas = kr::render::UiAtlasMap{600};
        assets.spriteSizes.resize(600 + static_cast<std::size_t>(kr::render::kUiFlagCount));
        const auto setSize = [&assets](int number, int width, int height) {
            assets.spriteSizes[assets.atlas.gui(number)] = {width, height};
        };
        setSize(407, 224, 200);
        setSize(554, 224, 168);
        setSize(404, 224, 400);
        setSize(26, 56, 40); // Stop: the icon fills its button, so it is drawn at the button's corner
        setSize(29, 56, 34); // Feed
        for (int i = 0; i < kr::render::kUiFlagCount; ++i) {
            assets.spriteSizes[assets.atlas.flag(i)] = {20, 13};
        }
        return PanelUi(std::move(assets), kr::data::LocalizedTexts{});
    }

    GroupPanelModel shown(bool accepts) {
        GroupPanelModel model;
        model.acceptsOrders = accepts;
        model.memberCount = 5;
        model.unitsPerRow = 2;
        return model;
    }

    std::optional<UiSprite> spriteOf(const PanelUi& panel, int number, int windowHeight) {
        UiDrawList list;
        panel.draw(list, windowHeight);
        for (const auto& command : list.commands()) {
            const auto* sprite = std::get_if<UiSprite>(&command);
            if (sprite != nullptr && sprite->sprite == panel.tree().gui(number)) {
                return *sprite;
            }
        }
        return std::nullopt;
    }

    void frame(Input& input, float x, float y) {
        input.beginFrame();
        input.onPointerMoved({x, y});
    }

    // A click of `button` at (x, y) in two frames, with Shift held when asked; the release frame's result.
    kr::game::PanelUpdate click(PanelUi& panel, Input& input, MouseButton button, float x, float y,
                                bool shift = false) {
        frame(input, x, y);
        input.onKey(Key::Shift, shift);
        input.onMouseButton(button, true);
        static_cast<void>(panel.update(input));
        frame(input, x, y);
        input.onMouseButton(button, false);
        const kr::game::PanelUpdate result = panel.update(input);
        input.onKey(Key::Shift, false);
        return result;
    }

    // The middles of the Stop, RotateRight and MoreRows buttons in a 768 px window (page at (9, 412)).
    constexpr float kStopX = 71 + 28;
    constexpr float kStopY = 572 + 20;
    constexpr float kRotateRightX = 133 + 28;
    constexpr float kRotateRightY = 618 + 20;
    constexpr float kMoreRowsX = 133 + 28;
    constexpr float kMoreRowsY = 664 + 20;

}

TEST_CASE("the page sits at (9, Top + 44): Stop at (71, 572) and Feed at (133, 710) for 768, Top 190 for 749",
          "[game][panel][spec]") {
    // ui.md "Uklad panelu": Top 368 / 190, page (9, Top + 44), army buttons (71,572) ... (133,710) for 768.
    PanelUi panel = makePanel();
    panel.showGroup(shown(true), 0.0F);

    panel.relayout(kTall);
    auto stop = spriteOf(panel, 26, kTall);
    auto feed = spriteOf(panel, 29, kTall);
    REQUIRE(stop);
    REQUIRE(feed);
    CHECK(stop->x == 71);
    CHECK(stop->y == 572);
    CHECK(feed->x == 133);
    CHECK(feed->y == 710);

    panel.relayout(kShort);
    stop = spriteOf(panel, 26, kShort);
    feed = spriteOf(panel, 29, kShort);
    REQUIRE(stop);
    REQUIRE(feed);
    CHECK(stop->x == 71);
    CHECK(stop->y == 190 + 44 + 160);
    CHECK(feed->x == 133);
    CHECK(feed->y == 190 + 44 + 160 + 138);
}

TEST_CASE("a click on a page button gives its action with the button and the modifiers of the release",
          "[game][panel][spec]") {
    PanelUi panel = makePanel();
    panel.relayout(kTall);
    panel.showGroup(shown(true), 0.0F);
    Input input;

    auto update = click(panel, input, MouseButton::Left, kStopX, kStopY);
    REQUIRE(update.army.size() == 1);
    CHECK(update.army[0].kind == ArmyButton::Stop);
    CHECK(update.army[0].button == MouseButton::Left);
    CHECK(update.captured);

    update = click(panel, input, MouseButton::Right, kRotateRightX, kRotateRightY, true);
    REQUIRE(update.army.size() == 1);
    CHECK(update.army[0].kind == ArmyButton::RotateRight);
    CHECK(update.army[0].button == MouseButton::Right);
    CHECK(update.army[0].modifiers.shift);

    update = click(panel, input, MouseButton::Left, kMoreRowsX, kMoreRowsY);
    REQUIRE(update.army.size() == 1);
    CHECK(update.army[0].kind == ArmyButton::MoreRows);
}

TEST_CASE("a group that takes no orders, or no group, gives no action on click or key",
          "[game][panel][spec]") {
    PanelUi panel = makePanel();
    panel.relayout(kTall);
    Input input;

    panel.showGroup(shown(false), 0.0F);
    auto update = click(panel, input, MouseButton::Left, kStopX, kStopY);
    CHECK(update.army.empty());
    CHECK(update.captured); // the panel still holds the mouse

    panel.showGroup(std::nullopt, 0.0F);
    CHECK(click(panel, input, MouseButton::Left, kStopX, kStopY).army.empty());

    panel.showGroup(shown(false), 0.0F);
    frame(input, 500, 300);
    input.onKey(Key::H, true);
    CHECK(panel.update(input).army.empty());
}

TEST_CASE("the shortcut is the left button and is ignored while a direction is being chosen",
          "[game][panel][spec]") {
    PanelUi panel = makePanel();
    panel.relayout(kTall);
    panel.showGroup(shown(true), 0.0F);
    Input input;

    frame(input, 500, 300);
    input.onKey(Key::H, true);
    const auto update = panel.update(input);
    REQUIRE(update.army.size() == 1);
    CHECK(update.army[0].kind == ArmyButton::Stop);
    CHECK(update.army[0].button == MouseButton::Left);

    frame(input, 500, 300);
    input.onKey(Key::H, false);
    static_cast<void>(panel.update(input));
    frame(input, 500, 300);
    input.onKey(Key::H, true);
    CHECK(panel.update(input, false).army.empty());
}

TEST_CASE("the flag turns one frame per 100 ms of real time and wraps", "[game][panel][spec]") {
    // ADR-0010 point 8: the frame changes every 100 ms.
    PanelUi panel = makePanel();
    panel.relayout(kTall);
    const auto flagFrame = [&panel] {
        UiDrawList list;
        panel.draw(list, kTall);
        int found = -1;
        for (const auto& command : list.commands()) {
            const auto* sprite = std::get_if<UiSprite>(&command);
            for (int i = 0; sprite != nullptr && i < kr::render::kUiFlagCount; ++i) {
                if (sprite->sprite == panel.tree().assets().atlas.flag(i)) {
                    found = i;
                }
            }
        }
        return found;
    };

    panel.showGroup(shown(true), 0.0F);
    const int first = flagFrame();
    REQUIRE(first >= 0);
    panel.showGroup(shown(true), 0.06F); // 0.06 s: not yet
    CHECK(flagFrame() == first);
    panel.showGroup(shown(true), 0.06F); // 0.12 s: one frame on
    CHECK(flagFrame() == (first + 1) % kr::render::kUiFlagCount);
    for (int i = 1; i < kr::render::kUiFlagCount; ++i) {
        panel.showGroup(shown(true), 0.11F);
    }
    CHECK(flagFrame() == first); // five frames in all: back to the first
}

namespace {

    constexpr kr::sim::UnitType kMilitia{14};
    constexpr kr::sim::UnitType kBowman{17};
    constexpr kr::sim::UnitType kWolf{28}; // type 28, unit.dat record 30
    constexpr std::int32_t kMaxCondition = 2700;

    kr::sim::World makeWorld() {
        const auto types = kr::data::readUnitTypes(std::filesystem::path(KR_UNITS_ASSETS_DIR) / "units.json");
        REQUIRE(types.ok());
        const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
        REQUIRE(kinds.ok());
        kr::data::UnitDatFile dat;
        dat.records.resize(kr::data::kUnitDatRecordCount);
        for (kr::data::UnitDatRecord& record : dat.records) {
            record.stats.hitPoints = 5;
        }
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        kr::sim::UnitDefinitions definitions = kr::sim::makeUnitDefinitions(types.table, dat, {});
        definitions.stepTicks.assign(definitions.stats.size(), kr::data::StepTicks{10, 14, 7, 9});
        definitions.combat.storm = {.staminaMin = 12, .staminaRandom = 2, .rowDelay = 5, .groupTypes = {}};
        definitions.combat.storm.groupTypes[static_cast<std::size_t>(kr::data::UnitGroupType::Melee)] = true;
        return kr::sim::World(kr::sim::Terrain(16, 16), 1, {}, std::move(definitions),
                              kr::sim::PassabilityRules(kinds.table, objects));
    }

    struct Scene {
        kr::sim::World world = makeWorld();
        kr::sim::EntityId<kr::sim::Group> group;
        kr::sim::EntityId<kr::sim::Group> other;

        // Two militia of hand 0, in two columns, at full and half condition; a militia group of hand 1.
        Scene() {
            const std::vector<kr::sim::World::MemberPlacement> members{
                {.type = kMilitia, .tile = {2, 2}, .condition = kMaxCondition},
                {.type = kMilitia, .tile = {3, 2}, .condition = kMaxCondition / 2}};
            group = world.insertGroup(0, Direction::N, 2, members);
            const std::vector<kr::sim::World::MemberPlacement> others{
                {.type = kMilitia, .tile = {8, 8}, .condition = 100}};
            other = world.insertGroup(1, Direction::N, 1, others);
            REQUIRE_FALSE(group.empty());
            REQUIRE_FALSE(other.empty());
        }

        kr::sim::EntityId<kr::sim::Unit> member(std::size_t index) const {
            return world.groups().get(group)->members[index];
        }
    };

}

TEST_CASE("groupPanelModel: condition is the shown member's condition over the maximum, clamped to 0..1",
          "[game][army][spec]") {
    Scene scene;
    const auto leader =
        kr::game::groupPanelModel(scene.world, {scene.group, scene.member(0)}, 0, std::nullopt);
    REQUIRE(leader);
    CHECK(leader->condition == 1.0F);

    // The selected member, while it lives and belongs to the group, is the one shown.
    const auto second =
        kr::game::groupPanelModel(scene.world, {scene.group, scene.member(1)}, 0, std::nullopt);
    REQUIRE(second);
    CHECK(second->condition == 0.5F);

    // A unit of another group, or no unit, shows the leader.
    for (const auto& member :
         {kr::sim::EntityId<kr::sim::Unit>{}, scene.world.groups().get(scene.other)->members[0]}) {
        const auto fallback = kr::game::groupPanelModel(scene.world, {scene.group, member}, 0, std::nullopt);
        REQUIRE(fallback);
        CHECK(fallback->condition == 1.0F);
    }
}

TEST_CASE("groupPanelModel: counts, row width and the local hand's right to give orders",
          "[game][army][spec]") {
    Scene scene;
    const GroupSelection selection{scene.group, scene.member(0)};
    const kr::data::Rgb8 color{10, 20, 30};

    const auto own = kr::game::groupPanelModel(scene.world, selection, 0, color);
    REQUIRE(own);
    CHECK(own->memberCount == 2);
    CHECK(own->unitsPerRow == 2);
    CHECK(own->acceptsOrders);
    REQUIRE(own->teamColor);
    CHECK(own->teamColor->r == 10);

    // The same group seen from another hand is shown but takes no orders.
    const auto foreign = kr::game::groupPanelModel(scene.world, selection, 1, std::nullopt);
    REQUIRE(foreign);
    CHECK_FALSE(foreign->acceptsOrders);
    CHECK_FALSE(foreign->teamColor);

    // No group, or one that is gone: nothing to show.
    CHECK_FALSE(kr::game::groupPanelModel(scene.world, {}, 0, std::nullopt));
}

TEST_CASE("groupPanelModel: the name text and the scroll follow the unit.dat record, not the type id",
          "[game][army][spec]") {
    // ADR-0010 point 7: name = text 58 + datRecord, scroll = GUI.rxx 521 + datRecord.
    Scene scene;
    const auto militia =
        kr::game::groupPanelModel(scene.world, {scene.group, scene.member(0)}, 0, std::nullopt);
    REQUIRE(militia);
    CHECK(militia->unitNameText == 58 + 14);
    CHECK(militia->scrollSprite == 521 + 14);

    const std::vector<kr::sim::World::MemberPlacement> wolves{
        {.type = kWolf, .tile = {5, 5}, .condition = 1}};
    const auto wolfGroup = scene.world.insertGroup(0, Direction::N, 1, wolves);
    REQUIRE_FALSE(wolfGroup.empty());
    const auto wolf = kr::game::groupPanelModel(
        scene.world, {wolfGroup, scene.world.groups().get(wolfGroup)->members[0]}, 0, std::nullopt);
    REQUIRE(wolf);
    CHECK(wolf->unitNameText == 58 + 30);
    CHECK(wolf->scrollSprite == 521 + 30);
}

TEST_CASE("groupPanelModel: a walking member shows another activity than a standing one",
          "[game][army][spec]") {
    Scene scene;
    const GroupSelection selection{scene.group, scene.member(0)};
    const auto standing = kr::game::groupPanelModel(scene.world, selection, 0, std::nullopt);
    const std::array<Direction, 1> route{Direction::S};
    REQUIRE(scene.world.walkUnit(scene.member(0), route));
    const auto walking = kr::game::groupPanelModel(scene.world, selection, 0, std::nullopt);
    REQUIRE(standing);
    REQUIRE(walking);
    CHECK(walking->activityText != standing->activityText);
}

TEST_CASE("stormRunTicks: last row's delay plus the longest run at the slowest step, from the rules data",
          "[game][army][spec]") {
    // Deviation #27. Stamina 12 + below(2) is at most 13 tiles: 12 stormed at the slower of 7 and 9, the last
    // walked at the slower of 10 and 14; rows start 5 ticks apart.
    Scene scene;
    CHECK(kr::game::stormRunTicks(scene.world, *scene.world.groups().get(scene.group)) == 12 * 9 + 14);

    const std::vector<kr::sim::World::MemberPlacement> five{
        {.type = kMilitia, .tile = {2, 5}, .condition = 1},
        {.type = kMilitia, .tile = {3, 5}, .condition = 1},
        {.type = kMilitia, .tile = {2, 6}, .condition = 1},
        {.type = kMilitia, .tile = {3, 6}, .condition = 1},
        {.type = kMilitia, .tile = {2, 7}, .condition = 1}};
    const auto rows = scene.world.insertGroup(0, Direction::N, 2, five);
    REQUIRE_FALSE(rows.empty());
    CHECK(kr::game::stormRunTicks(scene.world, *scene.world.groups().get(rows)) == 2 * 5 + 12 * 9 + 14);
}

TEST_CASE("StormCooldowns: greyed from the order tick until the run time has passed, per group",
          "[game][army][spec]") {
    Scene scene;
    kr::game::StormCooldowns cooldowns;
    CHECK_FALSE(cooldowns.active(scene.group, 100));

    cooldowns.start(scene.group, 100, 122);
    CHECK(cooldowns.active(scene.group, 100)); // right after the order
    CHECK(cooldowns.active(scene.group, 221)); // one tick before it expires
    CHECK_FALSE(cooldowns.active(scene.group, 222));
    CHECK_FALSE(cooldowns.active(scene.other, 150));

    // The model carries it to the button and the shortcut.
    const GroupSelection selection{scene.group, scene.member(0)};
    const auto cooling = kr::game::groupPanelModel(scene.world, selection, 0, std::nullopt, true);
    REQUIRE(cooling);
    CHECK(cooling->acceptsOrders);
    CHECK_FALSE(cooling->acceptsStorm);
    CHECK_FALSE(kr::ui::armyButtonEnabled(ArmyButton::Storm, *cooling));
    const auto ready = kr::game::groupPanelModel(scene.world, selection, 0, std::nullopt, false);
    REQUIRE(ready);
    CHECK(ready->acceptsStorm);
}

TEST_CASE("the storm shortcut gives no action while the model refuses storm", "[game][panel][spec]") {
    PanelUi panel = makePanel();
    panel.relayout(kTall);
    Input input;

    GroupPanelModel model = shown(true);
    model.acceptsStorm = false;
    panel.showGroup(model, 0.0F);
    frame(input, 500, 300);
    input.onKey(Key::X, true);
    CHECK(panel.update(input).army.empty());

    model.acceptsStorm = true;
    panel.showGroup(model, 0.0F);
    frame(input, 500, 300);
    input.onKey(Key::X, false);
    static_cast<void>(panel.update(input));
    frame(input, 500, 300);
    input.onKey(Key::X, true);
    const auto update = panel.update(input);
    REQUIRE(update.army.size() == 1);
    CHECK(update.army[0].kind == ArmyButton::Storm);
}

TEST_CASE("warriorActivityText: fight, storm, house attack, walk and idle in the original's order",
          "[game][army][spec]") {
    // gui-unit-panel.md Q3: fight (Firing for a ranged type) > storm > house attack > walk > Idle.
    using namespace kr::game;
    Scene scene;
    kr::sim::Unit unit;
    unit.type = kMilitia;
    kr::sim::Group group;
    const auto text = [&] { return warriorActivityText(scene.world, unit, group); };
    CHECK(text() == kActivityIdleText);

    unit.action = kr::sim::WalkAction{};
    CHECK(text() == kActivityMovingText);
    group.order = kr::sim::GroupOrder::AttackUnit;
    CHECK(text() == kActivityAttackingText);
    group.order = kr::sim::GroupOrder::AttackHouse;
    CHECK(text() == kActivityMovingText);

    kr::sim::MemberOrderTask order;
    order.current = kr::sim::MemberOrder::AttackHouse;
    unit.task = order;
    CHECK(text() == kActivityAttackingHouseText); // before the walk it comes with

    unit.action = kr::sim::StormAction{};
    CHECK(text() == kActivityStormText);
    unit.action = kr::sim::FightAction{};
    CHECK(text() == kActivityFightingText);
    unit.type = kBowman;
    CHECK(text() == kActivityFiringText);
}
