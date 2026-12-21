#include <kr/sim/command_codec.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <variant>
#include <vector>

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::IssuedCommand;

namespace {

    std::vector<IssuedCommand> sampleCommands() {
        const EntityId<Group> group{.slot = 7, .generation = 3};
        return {
            {.hand = kr::sim::kNoHand, .command = kr::sim::SetVertexHeight{.x = 1, .y = -2, .height = 200}},
            {.hand = kr::sim::kNoHand,
             .command = kr::sim::AdjustVertexHeight{.x = 3, .y = 4, .delta = -70000}},
            {.hand = kr::sim::kNoHand,
             .command = kr::sim::SetVertexKind{.x = 5, .y = 6, .kind = kr::sim::TerrainKind::Sand}},
            {.hand = 0,
             .command = kr::sim::OrderGroupWalk{.group = group, .tile = {9, 8}, .direction = Direction::SW}},
            {.hand = 1,
             .command = kr::sim::OrderGroupWalk{.group = group, .tile = {0, 0}, .direction = std::nullopt}},
            {.hand = 2, .command = kr::sim::OrderGroupHalt{.group = EntityId<Group>{}}},
            {.hand = 26,
             .command = kr::sim::OrderGroupFormation{.group = group, .turnSteps = -3, .rowDelta = -300}},
            {.hand = 3,
             .command =
                 kr::sim::OrderGroupAttackUnit{
                     .group = group, .target = EntityId<kr::sim::Unit>{.slot = 70000, .generation = 9}}},
            {.hand = 4,
             .command =
                 kr::sim::OrderGroupAttackHouse{
                     .group = group, .house = EntityId<kr::sim::House>{.slot = 513, .generation = 2}}},
            {.hand = 5, .command = kr::sim::OrderGroupStorm{.group = group}},
            {.hand = 6, .command = kr::sim::PlaceHousePlan{.type = 13, .x = -1, .y = 40}},
            {.hand = 7, .command = kr::sim::RemoveHousePlan{.tile = {2, 3}}},
            {.hand = 8, .command = kr::sim::AddFieldPlan{.kind = kr::sim::PlanKind::Wine, .tile = {4, 5}}},
            {.hand = 9, .command = kr::sim::RemoveFieldPlan{.tile = {6, 7}}},
            {.hand = 10,
             .command = kr::sim::SetRepair{.house = EntityId<kr::sim::House>{.slot = 300, .generation = 4},
                                           .on = true}},
            {.hand = 11,
             .command =
                 kr::sim::DemolishHouse{.house = EntityId<kr::sim::House>{.slot = 301, .generation = 5}}},
            {.hand = 12,
             .command = kr::sim::SetWareOrder{.house = EntityId<kr::sim::House>{.slot = 302, .generation = 6},
                                              .slot = 2,
                                              .delta = -500}},
            {.hand = 13,
             .command =
                 kr::sim::SchoolEnqueue{.house = EntityId<kr::sim::House>{.slot = 303, .generation = 7},
                                        .unitType = 4,
                                        .count = 10,
                                        .moveTo = 2}},
            {.hand = 14,
             .command = kr::sim::SetUnitChoice{.building = kr::sim::UnitChooser::Barracks,
                                               .unitType = kr::sim::UnitType{21}}},
            {.hand = 15,
             .command = kr::sim::SchoolRemove{.house = EntityId<kr::sim::House>{.slot = 304, .generation = 8},
                                              .slot = 3,
                                              .andFollowing = true}},
            {.hand = 16,
             .command = kr::sim::SchoolMove{.house = EntityId<kr::sim::House>{.slot = 305, .generation = 9},
                                            .from = 5,
                                            .to = 0}},
            {.hand = 17,
             .command =
                 kr::sim::EquipWarriors{.house = EntityId<kr::sim::House>{.slot = 306, .generation = 10},
                                        .unitType = 22,
                                        .count = 100}},
            {.hand = 18,
             .command =
                 kr::sim::SetRallyPoint{.house = EntityId<kr::sim::House>{.slot = 307, .generation = 11},
                                        .tile = {-3, 70000}}},
            {.hand = 19,
             .command =
                 kr::sim::OrderGroupFeed{.group = EntityId<kr::sim::Group>{.slot = 308, .generation = 12},
                                         .hungryOnly = true}},
            {.hand = 20,
             .command =
                 kr::sim::SetMarketWares{.house = EntityId<kr::sim::House>{.slot = 309, .generation = 13},
                                         .side = kr::sim::MarketSide::To,
                                         .ware = 27}},
            {.hand = 21,
             .command =
                 kr::sim::SetMarketAmount{.house = EntityId<kr::sim::House>{.slot = 310, .generation = 14},
                                          .delta = -1000}},
            {.hand = 22,
             .command =
                 kr::sim::SetDeliveryMode{.house = EntityId<kr::sim::House>{.slot = 311, .generation = 15},
                                          .mode = kr::sim::DeliveryMode::TakeOut}},
            {.hand = 23,
             .command =
                 kr::sim::SetHouseAccept{.house = EntityId<kr::sim::House>{.slot = 312, .generation = 16},
                                         .ware = 27,
                                         .accept = false,
                                         .all = true}},
            {.hand = 24,
             .command =
                 kr::sim::SetBarracksRecruitAccept{
                     .house = EntityId<kr::sim::House>{.slot = 313, .generation = 17}, .accept = false}},
            {.hand = 25, .command = kr::sim::SetWareDistribution{.ware = 3, .house = 2, .value = 4}},
            {.hand = 26,
             .command = kr::sim::SetClosedForWorker{.house = EntityId<kr::sim::House>{.slot = 314,
                                                                                      .generation = 18}}},
            {.hand = 27,
             .command =
                 kr::sim::SetHouseTakeOut{.house = EntityId<kr::sim::House>{.slot = 315, .generation = 19},
                                          .ware = 26,
                                          .allow = false,
                                          .all = true}},
            {.hand = 28,
             .command =
                 kr::sim::SetWoodcutterMode{.house = EntityId<kr::sim::House>{.slot = 316, .generation = 20},
                                            .mode = kr::sim::WoodcutterMode::PlantOnly}},
            {.hand = 29,
             .command = kr::sim::OrderGroupSplit{.group = EntityId<Group>{.slot = 317, .generation = 21},
                                                 .single = true}},
            {.hand = 30,
             .command = kr::sim::OrderGroupLink{.group = EntityId<Group>{.slot = 318, .generation = 22},
                                                .target = EntityId<Group>{.slot = 319, .generation = 23}}},
            {.hand = kr::sim::kNoHand, .command = kr::sim::HandLeft{.target = 26}},
            {.hand = 31, .command = kr::sim::Surrender{}},
            {.hand = kr::sim::kNoHand, .command = kr::sim::HandAbsent{.target = 27}},
        };
    }

}

TEST_CASE("Commands survive an encode and decode, every alternative", "[sim][command]") {
    const std::vector<IssuedCommand> commands = sampleCommands();
    const std::vector<std::byte> bytes = kr::sim::encodeCommands(commands);
    const std::optional<std::vector<IssuedCommand>> decoded = kr::sim::decodeCommands(bytes);
    REQUIRE(decoded.has_value());
    REQUIRE(decoded->size() == commands.size());
    for (std::size_t i = 0; i < commands.size(); ++i) {
        CHECK(decoded->at(i).hand == commands[i].hand);
        CHECK(decoded->at(i).command.index() == commands[i].command.index());
    }
    const auto& walk = std::get<kr::sim::OrderGroupWalk>(decoded->at(3).command);
    CHECK(walk.group == EntityId<Group>{.slot = 7, .generation = 3});
    CHECK(walk.tile == kr::sim::TilePos{9, 8});
    CHECK(walk.direction == Direction::SW);
    CHECK_FALSE(std::get<kr::sim::OrderGroupWalk>(decoded->at(4).command).direction.has_value());
    CHECK(std::get<kr::sim::OrderGroupFormation>(decoded->at(6).command).rowDelta == -300);
    const auto& attack = std::get<kr::sim::OrderGroupAttackUnit>(decoded->at(7).command);
    CHECK(attack.group == EntityId<Group>{.slot = 7, .generation = 3});
    CHECK(attack.target == EntityId<kr::sim::Unit>{.slot = 70000, .generation = 9});
    const auto& house = std::get<kr::sim::OrderGroupAttackHouse>(decoded->at(8).command);
    CHECK(house.group == EntityId<Group>{.slot = 7, .generation = 3});
    CHECK(house.house == EntityId<kr::sim::House>{.slot = 513, .generation = 2});
    CHECK(std::get<kr::sim::OrderGroupStorm>(decoded->at(9).command).group ==
          EntityId<Group>{.slot = 7, .generation = 3});
    const auto& place = std::get<kr::sim::PlaceHousePlan>(decoded->at(10).command);
    CHECK((place.type == 13 && place.x == -1 && place.y == 40));
    CHECK(std::get<kr::sim::AddFieldPlan>(decoded->at(12).command).kind == kr::sim::PlanKind::Wine);
    CHECK(std::get<kr::sim::RemoveFieldPlan>(decoded->at(13).command).tile == kr::sim::TilePos{6, 7});
    const auto& repair = std::get<kr::sim::SetRepair>(decoded->at(14).command);
    CHECK((repair.house == EntityId<kr::sim::House>{.slot = 300, .generation = 4} && repair.on));
    CHECK(std::get<kr::sim::DemolishHouse>(decoded->at(15).command).house ==
          EntityId<kr::sim::House>{.slot = 301, .generation = 5});
    const auto& order = std::get<kr::sim::SetWareOrder>(decoded->at(16).command);
    CHECK((order.house == EntityId<kr::sim::House>{.slot = 302, .generation = 6} && order.slot == 2 &&
           order.delta == -500));
    const auto& enqueue = std::get<kr::sim::SchoolEnqueue>(decoded->at(17).command);
    CHECK((enqueue.house == EntityId<kr::sim::House>{.slot = 303, .generation = 7} && enqueue.unitType == 4 &&
           enqueue.count == 10 && enqueue.moveTo == 2));
    const auto& choice = std::get<kr::sim::SetUnitChoice>(decoded->at(18).command);
    CHECK((choice.building == kr::sim::UnitChooser::Barracks && choice.unitType == kr::sim::UnitType{21}));
    const auto& remove = std::get<kr::sim::SchoolRemove>(decoded->at(19).command);
    CHECK((remove.house == EntityId<kr::sim::House>{.slot = 304, .generation = 8} && remove.slot == 3 &&
           remove.andFollowing));
    const auto& move = std::get<kr::sim::SchoolMove>(decoded->at(20).command);
    CHECK((move.house == EntityId<kr::sim::House>{.slot = 305, .generation = 9} && move.from == 5 &&
           move.to == 0));
    const auto& equip = std::get<kr::sim::EquipWarriors>(decoded->at(21).command);
    CHECK((equip.house == EntityId<kr::sim::House>{.slot = 306, .generation = 10} && equip.unitType == 22 &&
           equip.count == 100));
    const auto& rally = std::get<kr::sim::SetRallyPoint>(decoded->at(22).command);
    CHECK((rally.house == EntityId<kr::sim::House>{.slot = 307, .generation = 11} &&
           rally.tile == kr::sim::TilePos{-3, 70000}));
    const auto& feed = std::get<kr::sim::OrderGroupFeed>(decoded->at(23).command);
    CHECK((feed.group == EntityId<kr::sim::Group>{.slot = 308, .generation = 12} && feed.hungryOnly));
    const auto& wares = std::get<kr::sim::SetMarketWares>(decoded->at(24).command);
    CHECK((wares.house == EntityId<kr::sim::House>{.slot = 309, .generation = 13} &&
           wares.side == kr::sim::MarketSide::To && wares.ware == 27));
    const auto& amount = std::get<kr::sim::SetMarketAmount>(decoded->at(25).command);
    CHECK((amount.house == EntityId<kr::sim::House>{.slot = 310, .generation = 14} && amount.delta == -1000));
    const auto& delivery = std::get<kr::sim::SetDeliveryMode>(decoded->at(26).command);
    CHECK((delivery.house == EntityId<kr::sim::House>{.slot = 311, .generation = 15} &&
           delivery.mode == kr::sim::DeliveryMode::TakeOut));
    const auto& accept = std::get<kr::sim::SetHouseAccept>(decoded->at(27).command);
    CHECK((accept.house == EntityId<kr::sim::House>{.slot = 312, .generation = 16} && accept.ware == 27 &&
           !accept.accept && accept.all));
    const auto& recruits = std::get<kr::sim::SetBarracksRecruitAccept>(decoded->at(28).command);
    CHECK((recruits.house == EntityId<kr::sim::House>{.slot = 313, .generation = 17} && !recruits.accept));
    const auto& distribution = std::get<kr::sim::SetWareDistribution>(decoded->at(29).command);
    CHECK((distribution.ware == 3 && distribution.house == 2 && distribution.value == 4));
    const auto& closed = std::get<kr::sim::SetClosedForWorker>(decoded->at(30).command);
    CHECK(closed.house == EntityId<kr::sim::House>{.slot = 314, .generation = 18});
    const auto& takeOut = std::get<kr::sim::SetHouseTakeOut>(decoded->at(31).command);
    CHECK((takeOut.house == EntityId<kr::sim::House>{.slot = 315, .generation = 19} && takeOut.ware == 26 &&
           !takeOut.allow && takeOut.all));
    const auto& woodcutter = std::get<kr::sim::SetWoodcutterMode>(decoded->at(32).command);
    CHECK((woodcutter.house == EntityId<kr::sim::House>{.slot = 316, .generation = 20} &&
           woodcutter.mode == kr::sim::WoodcutterMode::PlantOnly));
    const auto& split = std::get<kr::sim::OrderGroupSplit>(decoded->at(33).command);
    CHECK((split.group == EntityId<Group>{.slot = 317, .generation = 21} && split.single));
    const auto& link = std::get<kr::sim::OrderGroupLink>(decoded->at(34).command);
    CHECK((link.group == EntityId<Group>{.slot = 318, .generation = 22} &&
           link.target == EntityId<Group>{.slot = 319, .generation = 23}));
    CHECK(std::get<kr::sim::HandLeft>(decoded->at(35).command).target == 26);
    CHECK(std::holds_alternative<kr::sim::Surrender>(decoded->at(36).command));
    CHECK(std::get<kr::sim::HandAbsent>(decoded->at(37).command).target == 27);
    // The encoding is canonical and covers every field, so equal bytes mean equal commands.
    CHECK(kr::sim::encodeCommands(*decoded) == bytes);

    const std::optional<std::vector<IssuedCommand>> none =
        kr::sim::decodeCommands(kr::sim::encodeCommands({}));
    REQUIRE(none.has_value());
    CHECK(none->empty());
}

TEST_CASE("Command decoding rejects malformed bytes", "[sim][command]") {
    const std::vector<std::byte> bytes = kr::sim::encodeCommands(sampleCommands());

    CHECK_FALSE(kr::sim::decodeCommands({}).has_value());
    for (std::size_t size = 0; size < bytes.size(); ++size) {
        CHECK_FALSE(kr::sim::decodeCommands(std::span{bytes}.first(size)).has_value());
    }

    auto trailing = bytes;
    trailing.push_back(std::byte{0});
    CHECK_FALSE(kr::sim::decodeCommands(trailing).has_value());

    // u32 count, then the first command's hand and alternative index.
    auto unknown = bytes;
    unknown[5] = std::byte{std::variant_size_v<kr::sim::Command>};
    CHECK_FALSE(kr::sim::decodeCommands(unknown).has_value());

    auto hugeCount = bytes;
    hugeCount[3] = std::byte{0xFF};
    CHECK_FALSE(kr::sim::decodeCommands(hugeCount).has_value());

    // SetUnitChoice alone: u8 chooser, u8 unit type.
    const std::vector<IssuedCommand> choice{
        {.hand = 0, .command = kr::sim::SetUnitChoice{.building = kr::sim::UnitChooser::School}}};
    auto chooser = kr::sim::encodeCommands(choice);
    chooser[chooser.size() - 2] = std::byte{2};
    CHECK_FALSE(kr::sim::decodeCommands(chooser).has_value());

    // SetDeliveryMode alone: u8 mode last, Delivery..TakeOut.
    const std::vector<IssuedCommand> delivery{{.hand = 0, .command = kr::sim::SetDeliveryMode{}}};
    auto mode = kr::sim::encodeCommands(delivery);
    mode[mode.size() - 1] = std::byte{3};
    CHECK_FALSE(kr::sim::decodeCommands(mode).has_value());

    // SetWoodcutterMode alone: u8 mode last, PlantAndFell..PlantOnly.
    const std::vector<IssuedCommand> woodcutter{{.hand = 0, .command = kr::sim::SetWoodcutterMode{}}};
    auto woodcutterMode = kr::sim::encodeCommands(woodcutter);
    woodcutterMode[woodcutterMode.size() - 1] = std::byte{3};
    CHECK_FALSE(kr::sim::decodeCommands(woodcutterMode).has_value());
}

TEST_CASE("Command decoding keeps values World drops at apply", "[sim][command]") {
    // enqueue() does not judge values, so a stale UI value must still round-trip (and keep a save loadable).
    const std::vector<IssuedCommand> commands{
        {.hand = 0, .command = kr::sim::SchoolMove{.house = {}, .from = 5, .to = 5}},
        {.hand = 1,
         .command = kr::sim::SetHouseAccept{.house = {}, .ware = 28, .accept = true, .all = false}}};
    const auto decoded = kr::sim::decodeCommands(kr::sim::encodeCommands(commands));
    REQUIRE(decoded.has_value());
    REQUIRE(decoded->size() == 2);
    const auto& move = std::get<kr::sim::SchoolMove>(decoded->at(0).command);
    CHECK((move.from == 5 && move.to == 5));
    CHECK(std::get<kr::sim::SetHouseAccept>(decoded->at(1).command).ware == 28);
}
