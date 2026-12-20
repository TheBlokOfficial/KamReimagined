#include "guest_start.hpp"

#include <kr/host/start_snapshot_wire.hpp>
#include <kr/sim/world_save.hpp>

#include <bitset>
#include <utility>

namespace kr::game {

    GuestLoad loadGuestStart(const net::MatchStart& start, const net::MatchSnapshot& snapshot,
                             net::PeerId self, std::span<const content::MapEntry> maps,
                             const MapHashLookup& mapHash, const content::SimData& sim,
                             const content::ImportData& importData,
                             std::optional<std::uint64_t> rulesFingerprint, core::Logger& log) {
        const auto fail = [](net::StartFailedReason reason, std::string detail) {
            return GuestLoad{.match = std::nullopt, .failure = reason, .detail = std::move(detail)};
        };
        if (snapshot.mapKey != start.mapKey) {
            return fail(net::StartFailedReason::MapHash, "the snapshot names another map than the start");
        }
        if (snapshot.worldVersion != sim::kWorldSaveVersion) {
            return fail(net::StartFailedReason::Decode, "the snapshot's world format is another version");
        }
        const std::optional<content::StartSnapshot> unpacked = host::toStartSnapshot(snapshot);
        if (!unpacked) {
            return fail(net::StartFailedReason::Decode, "the snapshot names no mission mode");
        }
        if ((unpacked->mode == content::MissionMode::Fight) != start.fightMode) {
            return fail(net::StartFailedReason::Decode, "the snapshot's mode differs from the start's");
        }
        if (snapshot.inputDelay != start.inputDelay) {
            return fail(net::StartFailedReason::Decode,
                        "the snapshot's input delay differs from the start's");
        }
        // The snapshot lists every hand by index; a seated hand it does not list, or one two slots share,
        // means the host's assignment and the world disagree.
        std::bitset<content::kMaxPlayers> seated;
        for (const net::MatchStartSlot& slot : start.slots) {
            if (slot.kind != net::LobbySlotKind::Human) {
                continue;
            }
            if (slot.hand >= snapshot.hands.size() || slot.hand >= content::kMaxPlayers ||
                seated[slot.hand]) {
                return fail(net::StartFailedReason::Decode,
                            "the start's hand assignment does not fit the snapshot");
            }
            seated[slot.hand] = true;
        }
        const content::MapEntry* map = findLobbyMap(maps, start.mapKey);
        // Read once: the lobby request below checks the same hash against the start's.
        const std::optional<std::uint32_t> hash = map != nullptr ? mapHash(*map) : std::nullopt;
        content::LoadStartSnapshotResult loaded =
            content::loadStartSnapshot(*unpacked, sim, rulesFingerprint, hash);
        if (!loaded.ok()) {
            return fail(startFailure(loaded.status), "the snapshot did not load");
        }
        if (loaded.world->tickCount() != snapshot.tick || snapshot.turns.size() > net::kMaxSnapshotTurns) {
            return fail(net::StartFailedReason::Decode, "the snapshot's turn range does not fit the world");
        }
        // A resumed world already has its due turn queued. Only a save can start at D = 1, so a save taken
        // at tick 0 with that delay starts at turn 1 even though it has no turns sealed ahead.
        const bool resumed = snapshot.tick != 0 || !snapshot.turns.empty() || start.inputDelay == 1;
        host::TurnInbox inbox(snapshot.tick + (resumed ? 1U : 0U));
        std::uint64_t nextKey = snapshot.tick + 1;
        for (const net::SnapshotTurn& turn : snapshot.turns) {
            if (turn.key != nextKey++) {
                return fail(net::StartFailedReason::Decode, "the snapshot's turns are not consecutive");
            }
            static_cast<void>(inbox.push({.key = turn.key,
                                          .commands = turn.commands,
                                          .ackSeqs = std::vector(turn.commands.size(), net::kNoSeq)}));
        }
        const std::optional<content::MatchRequest> request =
            lobbyMatchRequest(start, self, maps, [hash](const content::MapEntry&) { return hash; });
        if (!request) {
            return fail(net::StartFailedReason::MapHash, "this machine's map differs from the start's");
        }
        if (!request->hand) {
            return fail(net::StartFailedReason::Other, "the start seats no slot of this player");
        }
        // The world the assembly builds is dropped: the snapshot's is the match. Only what the snapshot does
        // not carry is kept, above all the terrain look, on which the mission lays the seated hands' fields.
        content::AssembleResult assembled = content::assembleMatch(*request, sim, importData, log);
        if (!assembled.ok()) {
            return fail(net::StartFailedReason::Other, std::move(assembled.error));
        }
        content::MatchSetup& setup = *assembled.setup;
        const std::uint8_t hand = *request->hand;
        return GuestLoad{.match = GuestMatch{.world = std::move(*loaded.world),
                                             .inbox = std::move(inbox),
                                             .look = std::move(setup.look),
                                             .playerColors = unpacked->playerColors,
                                             .localHand = hand,
                                             .startTile = unpacked->startTiles[hand],
                                             .mapPath = std::move(setup.mapPath),
                                             .mapName = std::move(setup.mapName),
                                             .mode = unpacked->mode,
                                             .inputDelay = start.inputDelay,
                                             .speedTenths = start.speedTenths},
                         .failure = net::StartFailedReason::Other,
                         .detail = {}};
    }

}
