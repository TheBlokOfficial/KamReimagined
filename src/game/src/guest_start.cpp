#include "guest_start.hpp"

#include <kr/host/start_snapshot_wire.hpp>
#include <kr/sim/world_save.hpp>

#include <bitset>
#include <utility>

namespace kr::game {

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
        if (setup.localHand >= content::kMaxPlayers) {
            return fail(net::StartFailedReason::Other, "the start seats this player on no hand");
        }
        return GuestLoad{.match = GuestMatch{.world = std::move(*loaded.world),
                                             .look = std::move(setup.look),
                                             .playerColors = unpacked->playerColors,
                                             .localHand = setup.localHand,
                                             .startTile = unpacked->startTiles[setup.localHand],
                                             .mapPath = std::move(setup.mapPath),
                                             .inputDelay = start.inputDelay,
                                             .speedTenths = start.speedTenths},
                         .failure = net::StartFailedReason::Other,
                         .detail = {}};
    }

}
