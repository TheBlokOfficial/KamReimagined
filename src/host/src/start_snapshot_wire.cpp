#include <kr/host/start_snapshot_wire.hpp>
#include <kr/sim/world_save.hpp>

namespace kr::host {

    namespace {

        constexpr std::int32_t kNoTile = -1;

    }

    net::StartFailedReason startFailure(content::StartSnapshotStatus status) noexcept {
        switch (status) {
        case content::StartSnapshotStatus::RulesMismatch:
            return net::StartFailedReason::Fingerprint;
        case content::StartSnapshotStatus::MapMismatch:
            return net::StartFailedReason::MapHash;
        case content::StartSnapshotStatus::HashMismatch:
            return net::StartFailedReason::StateHash;
        case content::StartSnapshotStatus::Corrupt:
        case content::StartSnapshotStatus::TooLarge:
            return net::StartFailedReason::Decode;
        case content::StartSnapshotStatus::Ok:
            break;
        }
        return net::StartFailedReason::Other;
    }

    net::MatchSnapshot toMatchSnapshot(const content::StartSnapshot& snapshot, std::uint32_t startId,
                                       std::uint8_t inputDelay) {
        net::MatchSnapshot message{.startId = startId,
                                   .rulesFingerprint = snapshot.rulesFingerprint,
                                   .worldVersion = sim::kWorldSaveVersion,
                                   .inputDelay = inputDelay,
                                   .mapKey = snapshot.mapKey,
                                   .mapHash = snapshot.mapHash,
                                   .mode = static_cast<std::uint8_t>(snapshot.mode),
                                   .hands = {},
                                   .stateHash = snapshot.stateHash,
                                   .world = snapshot.world};
        for (std::size_t hand = 0; hand < content::kMaxPlayers; ++hand) {
            const data::Rgb8 color = snapshot.playerColors[hand];
            const std::optional<sim::TilePos>& tile = snapshot.startTiles[hand];
            message.hands.push_back({.color = (std::uint32_t{color.r} << 16U) |
                                              (std::uint32_t{color.g} << 8U) | std::uint32_t{color.b},
                                     .tileX = tile ? tile->x : kNoTile,
                                     .tileY = tile ? tile->y : kNoTile});
        }
        return message;
    }

    std::optional<content::StartSnapshot> toStartSnapshot(const net::MatchSnapshot& snapshot) {
        if (snapshot.mode > static_cast<std::uint8_t>(content::MissionMode::Fight)) {
            return std::nullopt;
        }
        content::StartSnapshot result{.rulesFingerprint = snapshot.rulesFingerprint,
                                      .mapKey = snapshot.mapKey,
                                      .mapHash = snapshot.mapHash,
                                      .mode = static_cast<content::MissionMode>(snapshot.mode),
                                      .playerColors = {},
                                      .startTiles = {},
                                      .stateHash = snapshot.stateHash,
                                      .world = snapshot.world};
        for (std::size_t hand = 0; hand < snapshot.hands.size() && hand < content::kMaxPlayers; ++hand) {
            const net::SnapshotHand& sent = snapshot.hands[hand];
            result.playerColors[hand] = {.r = static_cast<std::uint8_t>(sent.color >> 16U),
                                         .g = static_cast<std::uint8_t>(sent.color >> 8U),
                                         .b = static_cast<std::uint8_t>(sent.color)};
            if (sent.tileX >= 0 && sent.tileY >= 0) {
                result.startTiles[hand] = sim::TilePos{.x = sent.tileX, .y = sent.tileY};
            }
        }
        return result;
    }

}
