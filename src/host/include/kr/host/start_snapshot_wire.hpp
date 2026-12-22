#pragma once

#include <kr/content/start_snapshot.hpp>
#include <kr/host/lobby_room.hpp>
#include <kr/host/turn_save.hpp>
#include <kr/net/message.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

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

    // The lobby setup stored in `save`. Its metadata must remain the same between selection and Start. The
    // fog mode is read by loading the saved world with the rules of `sim`; a world that does not load gives
    // classic fog.
    [[nodiscard]] LobbySave describeSave(std::string name, const content::SaveFile& save,
                                         const content::SimData& sim);

    // The saved human hands of `saved` that no human slot of `start` plays, as the rows a save of the
    // resumed match keeps for them: not in the match, so the next resume offers them without requiring them.
    // In the order of `saved`; empty when every saved hand is taken.
    [[nodiscard]] std::vector<content::SaveNetHand>
    absentSavedHands(std::span<const net::LobbySavedHand> saved, const net::MatchStart& start);

    // Verified world and history of a saved start, with its restored host turns and outgoing snapshot.
    // `absentHands` are absentSavedHands() of the start; the restored scheduler already holds a host
    // sim::HandAbsent for each, so it reaches every peer through the next sealed turn.
    struct SavedMatchStart {
        sim::World world;
        content::SaveFile save;
        RestoredTurns turns;
        net::MatchSnapshot snapshot;
        std::vector<content::SaveNetHand> absentHands;
    };

    struct LoadSavedMatchStartResult {
        std::optional<SavedMatchStart> match;
        net::StartFailedReason failure = net::StartFailedReason::Other;
    };

    // Rereads the chosen save and checks the lobby description, tick, rules and world hash before returning
    // a start. `mapTiles` are the original map's centre screens, indexed by map location. Failed reads and
    // validation return no match with a reason for StartAborted. The saved turns and the world's queue lose
    // every sim::HandLeft of a hand a human of `start` plays, on the host and in the snapshot alike, so a
    // player dropped just before the save is not announced as gone after taking their hand again. The
    // snapshot's world and state hash are those of the returned world.
    [[nodiscard]] LoadSavedMatchStartResult
    loadSavedMatchStart(const std::filesystem::path& path, const LobbySave& description,
                        const net::MatchStart& start,
                        const std::array<std::optional<sim::TilePos>, content::kMaxPlayers>& mapTiles,
                        const content::SimData& sim, std::uint64_t rulesFingerprint);

    // The reason a start snapshot that did not load is reported with (StartFailed); Other for Ok.
    [[nodiscard]] net::StartFailedReason startFailure(content::StartSnapshotStatus status) noexcept;

}
