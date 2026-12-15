#pragma once

#include "lobby_session.hpp"

#include <kr/content/map_catalog.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/color.hpp>
#include <kr/data/saved_terrain_look.hpp>
#include <kr/host/host.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace kr::game {

    // The reason a start snapshot that did not load is reported with (StartFailed); Other for Ok.
    [[nodiscard]] net::StartFailedReason startFailure(content::StartSnapshotStatus status) noexcept;

    // What a guest's load of a network start gives its match: the world loaded from the host's snapshot
    // (deterministic state, at tick 0) and what this machine adds to it for the screen.
    struct GuestMatch {
        sim::World world;
        data::SavedTerrainLook look;
        std::array<data::Rgb8, content::kMaxPlayers> playerColors{}; // the host's, from the snapshot
        std::uint8_t localHand = 0;                                  // the hand of this guest's slot
        std::optional<sim::TilePos> startTile;                       // that hand's camera start
        std::string mapPath;                                         // this machine's copy of the map
        std::uint32_t inputDelay = 1;                                // the MatchStart's D
        int speedTenths = host::kNormalSpeed;                        // the MatchStart's speed
    };

    // A guest's load: the match, or why there is none (with a detail for the log).
    struct GuestLoad {
        std::optional<GuestMatch> match;
        net::StartFailedReason failure = net::StartFailedReason::Other; // meaningful without a match
        std::string detail;
    };

    // Loads the host's `snapshot` of `start` as the player `self`. The snapshot must name the start's map,
    // and is checked against this machine's rules (`rulesFingerprint`; none is refused) and its own copy of
    // that map (`maps`, hashed by `mapHash`) before its world is decoded; the decoded world's state hash
    // must equal the snapshot's. The terrain look comes from assembling the lobby request `start` gives
    // `self`, the same request the host assembled: the mission lays the enabled hands' fields on the map
    // file's look, so the map file alone would draw another picture. Failures are reported, never thrown;
    // warnings of the assembly go to `log`.
    [[nodiscard]] GuestLoad loadGuestStart(const net::MatchStart& start, const net::MatchSnapshot& snapshot,
                                           net::PeerId self, std::span<const content::MapEntry> maps,
                                           const MapHashLookup& mapHash, const content::SimData& sim,
                                           const content::ImportData& importData,
                                           std::optional<std::uint64_t> rulesFingerprint, core::Logger& log);

}
