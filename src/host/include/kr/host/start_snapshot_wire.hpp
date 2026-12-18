#pragma once

#include <kr/content/start_snapshot.hpp>
#include <kr/net/message.hpp>

#include <cstdint>
#include <optional>

namespace kr::host {

    // The wire form of `snapshot` for the start `startId` whose input delay is `inputDelay`. Every one of the
    // content::kMaxPlayers hands is sent, indexed by hand: its colour as 0xRRGGBB and its start tile, (-1,
    // -1) for none (the map centre). The world bytes are copied as they are, stamped with the sim's
    // world-save version.
    [[nodiscard]] net::MatchSnapshot toMatchSnapshot(const content::StartSnapshot& snapshot,
                                                     std::uint32_t startId, std::uint8_t inputDelay);

    // The start snapshot `snapshot` carries; none when its mode names no mission mode. A hand the message
    // does not list gets colour 0 and no start tile, and a tile with a negative coordinate is none. The
    // world bytes are not checked here: content::loadStartSnapshot checks them.
    [[nodiscard]] std::optional<content::StartSnapshot> toStartSnapshot(const net::MatchSnapshot& snapshot);

    // The reason a start snapshot that did not load is reported with (StartFailed); Other for Ok.
    [[nodiscard]] net::StartFailedReason startFailure(content::StartSnapshotStatus status) noexcept;

}
