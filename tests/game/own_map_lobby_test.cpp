// A map of the project's own format played in a lobby: the locations nobody takes, the world host and
// guest start from, and the save of such a match, loaded alone and hosted on.
#include "../content/scenario_support.hpp"
#include "guest_start.hpp"
#include "remote_lobby.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/content/map_catalog.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/content/save_file.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace {

    namespace fs = std::filesystem;
    using kr::content::testing::scenarioData;
    using kr::content::testing::stateHash;
    using kr::content::testing::testLogger;

    constexpr std::uint64_t kSeed = 20240229;
    constexpr std::uint64_t kFingerprint = 0x0123'4567'89AB'CDEFU;
    constexpr kr::net::PeerId kOwner = 1;
    constexpr kr::net::PeerId kGuest = 5;
    constexpr const char* kName = "Four Corners";

    // Four locations, each with a store, a serf and a militia group; the groups of locations 1 to 3 march.
    // Location 1 is allied to location 0 and has a goal of its own.
    fs::path writeMap(const fs::path& mapsDir) {
        const auto* data = scenarioData();
        const kr::content::KrMapRules rules{.tiles = data->import.tileDefinitions,
                                            .houses = data->sim.houseTypes,
                                            .units = data->sim.unitDefinitions.types,
                                            .wares = data->sim.wares,
                                            .fieldStages = data->sim.fieldStages,
                                            .playerColors = data->import.playerColors};
        const auto& houseTypes = data->sim.houseTypes.types;
        const auto store =
            std::ranges::find(houseTypes, std::string("store"), &kr::data::HouseTypeDefinition::key);
        REQUIRE(store != houseTypes.end());
        const auto unit = [data](const char* key) {
            const auto id = data->sim.unitDefinitions.types.idOfKey(key);
            REQUIRE(id);
            return static_cast<kr::sim::UnitType>(*id);
        };

        kr::content::MapDocument document{.map = {.terrain = kr::sim::Terrain(48, 48),
                                                  .look = {},
                                                  .houses = {},
                                                  .playerColors = {},
                                                  .units = {},
                                                  .groups = {},
                                                  .groupOrders = {},
                                                  .alliances = {},
                                                  .houseLocks = {},
                                                  .fields = {}}};
        kr::content::OriginalMap& map = document.map;
        map.playerColors = kr::content::defaultPlayerColors(data->import);
        document.meta.title = kName;
        document.meta.locations.assign(4, {.human = true});
        for (std::uint8_t hand = 0; hand < 4; ++hand) {
            const std::int32_t x = 8 + 24 * (hand % 2);
            const std::int32_t y = 8 + 24 * (hand / 2);
            map.houses.push_back({.type = store->id, .owner = hand, .x = x, .y = y});
            map.units.push_back({.command = 2U * hand,
                                 .type = unit("serf"),
                                 .owner = hand,
                                 .tile = {x, y + 4},
                                 .condition = data->sim.unitDefinitions.types.rules.maxCondition});
            map.groups.push_back({.command = 2U * hand + 1,
                                  .owner = hand,
                                  .members = {{unit("militia"), {x + 3, y + 4}, 50}}});
            if (hand > 0) {
                map.groupOrders.push_back({.group = hand, .tile = {24, 24}, .direction = std::nullopt});
            }
        }
        map.alliances = {{.hand = 1, .other = 0, .alliance = kr::sim::Alliance::Ally}};
        map.goals = {{.hand = 1, .kind = kr::content::MissionGoalKind::Victory, .condition = 3, .target = 0}};

        const auto issues = kr::content::writeKrMap(mapsDir / kName, kName, document, rules);
        for (const auto& issue : issues) {
            UNSCOPED_INFO(issue.where << ": " << issue.message);
        }
        REQUIRE(issues.empty());
        return mapsDir / kName / (std::string(kName) + ".krmap");
    }

    std::vector<kr::content::MapEntry> scanMaps(const fs::path& mapsDir) {
        const auto catalog =
            kr::content::MapCatalog::scan(mapsDir, {}, std::span{scenarioData()->import.playerColors});
        return catalog.maps();
    }

    std::optional<std::uint32_t> contentHash(const kr::content::MapEntry& map) {
        return kr::content::mapContentHash(map);
    }

    // The owner on location 0 and the guest on location 2; 1 is open and 3 has no slot.
    kr::net::MatchStart lobbyStart(std::uint32_t mapHash) {
        using kr::net::LobbySlotKind;
        kr::net::MatchStart start;
        start.mapKey = kName;
        start.mapHash = mapHash;
        start.seed = kSeed;
        start.owner = kOwner;
        start.startId = 9;
        start.inputDelay = 1;
        start.speedTenths = 20;
        start.slots = {
            {.kind = LobbySlotKind::Human, .location = 0, .peer = kOwner, .hand = 0, .name = "Owner"},
            {.kind = LobbySlotKind::Open, .location = 1},
            {.kind = LobbySlotKind::Human, .location = 2, .peer = kGuest, .hand = 2, .name = "Guest"}};
        return start;
    }

    kr::content::MatchSetup assemble(const kr::net::MatchStart& start, kr::net::PeerId self,
                                     const std::vector<kr::content::MapEntry>& maps) {
        const auto* data = scenarioData();
        const auto request = kr::game::lobbyMatchRequest(start, self, maps, contentHash);
        REQUIRE(request.has_value());
        kr::content::AssembleResult assembled =
            kr::content::assembleMatch(*request, data->sim, data->import, testLogger());
        INFO(assembled.error);
        REQUIRE(assembled.ok());
        return std::move(*assembled.setup);
    }

    kr::game::GuestLoad guestLoad(const kr::net::MatchStart& start, const kr::net::MatchSnapshot& wire,
                                  const std::vector<kr::content::MapEntry>& maps) {
        const auto* data = scenarioData();
        return kr::game::loadGuestStart(start, wire, kGuest, maps, contentHash, data->sim, data->import,
                                        kFingerprint, testLogger());
    }

}

TEST_CASE("a lobby start of an own map drops the locations nobody takes", "[game][lobby][snapshot][kr_map]") {
    if (scenarioData() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const fs::path root = fs::temp_directory_path() / "kr_own_map_lobby_drop";
    fs::remove_all(root);
    writeMap(root);
    const auto maps = scanMaps(root);
    REQUIRE(maps.size() == 1);
    const auto hash = contentHash(maps[0]);
    REQUIRE(hash);
    const kr::content::MatchSetup setup = assemble(lobbyStart(*hash), kOwner, maps);
    const kr::sim::World& world = setup.world;

    for (std::uint8_t hand = 0; hand < 4; ++hand) {
        CHECK(kr::sim::hasHousesOrUnits(world.handStats(hand)) == (hand % 2 == 0));
    }
    CHECK(world.alliance(1, 0) == kr::sim::Alliance::Enemy);
    CHECK(world.goals(1).empty());
    // The march order of location 2's group still names that group, not the one that took its index.
    int groups = 0;
    world.groups().forEachAlive([&](kr::sim::EntityId<kr::sim::Group>, const kr::sim::Group& group) {
        ++groups;
        CHECK((group.orderKind != kr::sim::GroupOrderKind::None) == (group.owner == 2));
    });
    CHECK(groups == 2);
    fs::remove_all(root);
}

TEST_CASE("host and guest start an own map from one world, and its save loads alone and hosted on",
          "[game][lobby][snapshot][kr_map][save]") {
    const auto* data = scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const fs::path root = fs::temp_directory_path() / "kr_own_map_lobby_save";
    fs::remove_all(root);
    const fs::path mapPath = writeMap(root);
    const auto maps = scanMaps(root);
    REQUIRE(maps.size() == 1);
    const auto hash = contentHash(maps[0]);
    REQUIRE(hash);
    const kr::net::MatchStart start = lobbyStart(*hash);

    kr::content::MatchSetup host = assemble(start, kOwner, maps);
    CHECK(stateHash(assemble(start, kGuest, maps).world) == stateHash(host.world));
    const kr::content::StartSnapshot snapshot =
        kr::content::packStartSnapshot(host, kFingerprint, start.mapKey, start.mapHash);
    const kr::net::MatchSnapshot wire = kr::host::toMatchSnapshot(snapshot, start.startId, start.inputDelay);
    const kr::game::GuestLoad guest = guestLoad(start, wire, maps);
    INFO(guest.detail);
    REQUIRE(guest.match.has_value());
    CHECK(stateHash(guest.match->world) == stateHash(host.world));

    kr::content::SaveFile save;
    save.startSnapshot = kr::sim::saveWorld(host.world);
    for (int tick = 0; tick < 100; ++tick) {
        host.world.tick();
    }
    save.world = kr::sim::saveWorld(host.world);
    save.header.rulesFingerprint = kFingerprint;
    save.header.mapName = kName;
    save.header.mapPath = mapPath.string();
    save.header.gameTicks = host.world.tickCount();
    save.session.playerColors = host.playerColors;
    save.session.look = host.look;
    save.session.seed = kSeed;
    save.session.netMatch = {.mapKey = start.mapKey,
                             .mapHash = start.mapHash,
                             .speedTenths = start.speedTenths,
                             .stateHash = stateHash(host.world),
                             .hands = {{.hand = 0, .location = 0, .name = "Owner", .inMatch = true},
                                       {.hand = 2, .location = 2, .name = "Guest", .inMatch = true}}};
    const fs::path savePath = root / "own.krsave";
    REQUIRE(kr::content::writeSave(savePath, save));

    const kr::content::LoadSaveResult alone = kr::content::loadSave(savePath, data->sim, kFingerprint);
    REQUIRE(alone.status == kr::content::SaveStatus::Ok);
    CHECK(stateHash(*alone.world) == stateHash(host.world));

    const kr::host::LobbySave description = kr::host::describeSave("own", *alone.save, data->sim);
    kr::host::LoadSavedMatchStartResult resumed =
        kr::host::loadSavedMatchStart(savePath, description, start, host.startTiles, data->sim, kFingerprint);
    REQUIRE(resumed.match.has_value());
    const kr::game::GuestLoad rejoined = guestLoad(start, resumed.match->snapshot, maps);
    INFO(rejoined.detail);
    REQUIRE(rejoined.match.has_value());
    CHECK(rejoined.match->world.tickCount() == host.world.tickCount());
    CHECK(stateHash(rejoined.match->world) == stateHash(resumed.match->world));
    fs::remove_all(root);
}
