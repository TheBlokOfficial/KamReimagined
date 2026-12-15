#pragma once

#include <kr/content/match_assembly.hpp>
#include <kr/content/original_map.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/data/color.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The start snapshot of a network match (docs/design/network-session.md section 4): the host assembles the
// match once and packs its tick-0 world; the host and every peer load that one byte string with the same
// function, so all of them start from a loaded world, never from an assembled one.
namespace kr::content {

    // The largest world a snapshot may inflate to, in bytes: far above the ~1 MB world of a 256x256 map, and
    // a bound on what a malformed or hostile snapshot can make the receiver allocate.
    inline constexpr std::size_t kMaxStartSnapshotWorldBytes = std::size_t{64} * 1024U * 1024U;

    // A match at tick 0. The terrain look is not carried (the receiver reads it from its own copy of the
    // map), nor are the rules (the receiver keeps its own, which rulesFingerprint guards) or the computer
    // hands' controllers (they stay with the host's assembly). The seed and the mission events travel inside
    // the world bytes.
    struct StartSnapshot {
        std::uint64_t rulesFingerprint = 0; // rulesFingerprint() of the host's game
        std::string mapKey;        // the lobby's key of the map; the receiver finds its map file by it
        std::uint32_t mapHash = 0; // mapContentHash() of the host's map file
        MissionMode mode = MissionMode::Build;
        std::array<data::Rgb8, kMaxPlayers> playerColors{};
        // Each hand's camera start (its CENTER_SCREEN), by hand; empty = the map centre.
        std::array<std::optional<sim::TilePos>, kMaxPlayers> startTiles{};
        std::uint64_t stateHash = 0;  // World::hashState() of the packed world
        std::vector<std::byte> world; // data::deflate() of sim::saveWorld() of the packed world
    };

    // Packs `setup`'s world (normally fresh from assembleMatch, before its first tick) with its mode,
    // colours and start tiles. Deterministic: the same setup gives the same snapshot. `setup` is not changed.
    [[nodiscard]] StartSnapshot packStartSnapshot(const MatchSetup& setup, std::uint64_t rulesFingerprint,
                                                  std::string mapKey, std::uint32_t mapHash);

    enum class StartSnapshotStatus : std::uint8_t {
        Ok,
        RulesMismatch, // the receiver's rules fingerprint is unknown or differs from the snapshot's
        MapMismatch,   // the receiver holds no map of the snapshot's key, or one with another hash
        Corrupt,      // the world bytes do not inflate or do not load (truncated, malformed, another version)
        TooLarge,     // the world bytes inflate to more than kMaxStartSnapshotWorldBytes
        HashMismatch, // the loaded world's state hash differs from the snapshot's
    };

    struct LoadStartSnapshotResult {
        StartSnapshotStatus status = StartSnapshotStatus::Corrupt;
        std::optional<sim::World> world; // makeRulesWorld(data) filled from the snapshot, with Ok only
        // The inflated sim::saveWorld() bytes, the replay's start; with Ok only.
        std::vector<std::byte> worldBytes;

        [[nodiscard]] bool ok() const noexcept { return status == StartSnapshotStatus::Ok; }
    };

    // Loads `snapshot` into makeRulesWorld(data). `rulesFingerprint` is rulesFingerprint() of the receiving
    // game and `mapHash` mapContentHash() of its map of snapshot.mapKey; an empty one (an input or the map
    // cannot be read) is refused like a different one. The checks run in the order of the statuses, so a
    // receiver with other rules or another map decodes nothing. Bad input is reported in the status, never
    // thrown.
    [[nodiscard]] LoadStartSnapshotResult loadStartSnapshot(const StartSnapshot& snapshot,
                                                            const SimData& data,
                                                            std::optional<std::uint64_t> rulesFingerprint,
                                                            std::optional<std::uint32_t> mapHash);

}
