#include <kr/content/start_snapshot.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/deflate.hpp>
#include <kr/sim/world_save.hpp>

#include <utility>

namespace kr::content {

    namespace {

        std::uint64_t worldStateHash(const sim::World& world) {
            core::StateHasher hasher;
            world.hashState(hasher);
            return hasher.value();
        }

        LoadStartSnapshotResult refused(StartSnapshotStatus status) {
            return {.status = status, .world = std::nullopt, .worldBytes = {}};
        }

    }

    StartSnapshot packStartSnapshot(const MatchSetup& setup, std::uint64_t rulesFingerprint,
                                    std::string mapKey, std::uint32_t mapHash) {
        return {.rulesFingerprint = rulesFingerprint,
                .mapKey = std::move(mapKey),
                .mapHash = mapHash,
                .mode = setup.mode,
                .playerColors = setup.playerColors,
                .startTiles = setup.startTiles,
                .stateHash = worldStateHash(setup.world),
                .world = data::deflate(sim::saveWorld(setup.world))};
    }

    LoadStartSnapshotResult loadStartSnapshot(const StartSnapshot& snapshot, const SimData& data,
                                              std::optional<std::uint64_t> rulesFingerprint,
                                              std::optional<std::uint32_t> mapHash) {
        // The loaded world keeps the receiver's rules, so other rules would load cleanly and then desync.
        if (!rulesFingerprint || *rulesFingerprint != snapshot.rulesFingerprint) {
            return refused(StartSnapshotStatus::RulesMismatch);
        }
        if (!mapHash || *mapHash != snapshot.mapHash) {
            return refused(StartSnapshotStatus::MapMismatch);
        }
        data::InflateResult inflated = data::inflate(snapshot.world, kMaxStartSnapshotWorldBytes);
        if (inflated.status == data::InflateStatus::OutputLimit) {
            return refused(StartSnapshotStatus::TooLarge);
        }
        if (!inflated.ok()) {
            return refused(StartSnapshotStatus::Corrupt);
        }
        sim::World world = makeRulesWorld(data);
        if (sim::loadWorld(inflated.bytes, world) != core::ReadError::None) {
            return refused(StartSnapshotStatus::Corrupt);
        }
        // Guards the loader itself: a world that loads but hashes differently would desync from tick 0.
        if (worldStateHash(world) != snapshot.stateHash) {
            return refused(StartSnapshotStatus::HashMismatch);
        }
        return {.status = StartSnapshotStatus::Ok,
                .world = std::move(world),
                .worldBytes = std::move(inflated.bytes)};
    }

}
