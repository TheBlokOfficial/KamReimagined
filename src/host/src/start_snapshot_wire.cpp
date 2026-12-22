#include <kr/content/world_assembly.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/deflate.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/sim/command_codec.hpp>
#include <kr/sim/world_save.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace kr::host {

    namespace {

        constexpr std::int32_t kNoTile = -1;

        bool invalidHand(const sim::IssuedCommand& issued) {
            return issued.hand >= sim::kMaxPlayers && issued.hand != sim::kNoHand;
        }

        // Removes from `commands` (encoded) every departure of a hand a human of `start` plays. Undecodable
        // bytes are returned as they are, for the restore to treat as it treats any.
        std::vector<std::byte> dropRetakenDepartures(const std::vector<std::byte>& commands,
                                                     const net::MatchStart& start) {
            std::optional<std::vector<sim::IssuedCommand>> decoded = sim::decodeCommands(commands);
            if (!decoded) {
                return commands;
            }
            const auto retaken = [&start](const sim::IssuedCommand& issued) {
                const auto* left = std::get_if<sim::HandLeft>(&issued.command);
                return left != nullptr &&
                       std::ranges::any_of(start.slots, [left](const net::MatchStartSlot& slot) {
                           return slot.kind == net::LobbySlotKind::Human && slot.hand == left->target;
                       });
            };
            if (std::erase_if(*decoded, retaken) == 0) {
                return commands;
            }
            return decoded->empty() ? std::vector<std::byte>{} : sim::encodeCommands(*decoded);
        }

        // `turns` without the departures of hands a human of `start` plays again. A player dropped just
        // before the save has a departure sealed or waiting that would otherwise run after the resume and
        // announce, to everyone, that the returned player left.
        content::SavedTurns withoutRetakenDepartures(content::SavedTurns turns,
                                                     const net::MatchStart& start) {
            turns.waiting = dropRetakenDepartures(turns.waiting, start);
            for (content::CommandLogEntry& entry : turns.sealed) {
                entry.commands = dropRetakenDepartures(entry.commands, start);
            }
            std::erase_if(turns.sealed,
                          [](const content::CommandLogEntry& entry) { return entry.commands.empty(); });
            return turns;
        }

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

    LobbySave describeSave(std::string name, const content::SaveFile& save, const content::SimData& sim) {
        const content::SaveNetMatch& match = save.session.netMatch;
        sim::World world = content::makeRulesWorld(sim);
        const bool dynamicFog = sim::loadWorld(save.world, world) == core::ReadError::None &&
                                world.fog().mode() == sim::FogMode::Dynamic;
        LobbySave description{.name = std::move(name),
                              .tick = save.header.gameTicks,
                              .mapKey = match.mapKey,
                              .mapHash = match.mapHash,
                              .fightMode = save.session.mode == content::MissionMode::Fight,
                              .speedTenths = match.speedTenths,
                              .inputDelay = static_cast<std::uint8_t>(save.turns.delay),
                              .seed = save.session.seed,
                              .fog = dynamicFog};
        for (const content::SaveNetHand& hand : match.hands) {
            description.hands.push_back({.hand = hand.hand,
                                         .location = hand.location,
                                         .name = hand.name,
                                         .team = hand.team,
                                         .color = hand.color,
                                         .inMatch = hand.inMatch});
        }
        return description;
    }

    std::vector<content::SaveNetHand> absentSavedHands(std::span<const net::LobbySavedHand> saved,
                                                       const net::MatchStart& start) {
        std::vector<content::SaveNetHand> absent;
        for (const net::LobbySavedHand& hand : saved) {
            const bool taken = std::ranges::any_of(start.slots, [&hand](const net::MatchStartSlot& slot) {
                return slot.kind == net::LobbySlotKind::Human && slot.hand == hand.hand;
            });
            if (!taken) {
                absent.push_back({.hand = hand.hand,
                                  .location = hand.location,
                                  .team = hand.team,
                                  .color = hand.color,
                                  .name = hand.name,
                                  .inMatch = false});
            }
        }
        return absent;
    }

    LoadSavedMatchStartResult
    loadSavedMatchStart(const std::filesystem::path& path, const LobbySave& description,
                        const net::MatchStart& start,
                        const std::array<std::optional<sim::TilePos>, content::kMaxPlayers>& mapTiles,
                        const content::SimData& sim, std::uint64_t rulesFingerprint) {
        content::ReadSaveResult read = content::readSave(path, rulesFingerprint);
        const LoadSavedMatchStartResult corrupt{.match = std::nullopt,
                                                .failure = net::StartFailedReason::Decode};
        if (!read.save || describeSave(description.name, *read.save, sim) != description ||
            description.inputDelay != start.inputDelay) {
            return corrupt;
        }
        content::SaveFile& save = *read.save;
        if (save.world.size() > content::kMaxStartSnapshotWorldBytes) {
            return corrupt;
        }
        content::StartSnapshot snapshot{.rulesFingerprint = rulesFingerprint,
                                        .mapKey = description.mapKey,
                                        .mapHash = description.mapHash,
                                        .mode = save.session.mode,
                                        .playerColors = save.session.playerColors,
                                        .stateHash = save.session.netMatch.stateHash,
                                        .world = data::deflate(save.world)};
        for (const net::LobbySavedHand& hand : description.hands) {
            snapshot.startTiles[hand.hand] = mapTiles[hand.location];
        }
        content::LoadStartSnapshotResult loaded =
            content::loadStartSnapshot(snapshot, sim, rulesFingerprint, start.mapHash);
        if (!loaded.ok()) {
            return {.match = std::nullopt, .failure = startFailure(loaded.status)};
        }
        const std::uint64_t tick = loaded.world->tickCount();
        const content::SavedTurns& turns = save.turns;
        if (tick != description.tick || (!save.commandLog.empty() && save.commandLog.back().tick >= tick) ||
            (!turns.sealed.empty() &&
             (turns.sealed.front().tick <= tick || turns.sealed.back().tick > tick + turns.sealedAhead))) {
            return corrupt;
        }
        // The turn of the saved tick is already in the world's queue. The guests load the host's world bytes,
        // so a departure dropped here is dropped on every peer, and the hash they check is of that world.
        bool dropped = false;
        for (const net::MatchStartSlot& slot : start.slots) {
            if (slot.kind == net::LobbySlotKind::Human) {
                dropped = loaded.world->dropPendingDepartures(slot.hand) || dropped;
            }
        }
        if (dropped) {
            core::StateHasher hasher;
            loaded.world->hashState(hasher);
            snapshot.stateHash = hasher.value();
            snapshot.world = data::deflate(sim::saveWorld(*loaded.world));
        }
        RestoredTurns restored = restoreTurns(withoutRetakenDepartures(turns, start), tick);
        if (std::ranges::any_of(restored.scheduler.waitingCommands(), invalidHand, &SealedCommand::issued)) {
            return corrupt;
        }
        net::MatchSnapshot wire = toMatchSnapshot(snapshot, start.startId, start.inputDelay);
        wire.tick = tick;
        wire.firstKey = restored.inbox.nextKey();
        for (const auto& [key, bundle] : restored.inbox.keptBundles()) {
            if (std::ranges::any_of(bundle.commands, invalidHand)) {
                return corrupt;
            }
            wire.turns.push_back({.key = key, .commands = bundle.commands});
        }
        // Submitted after the restore, so the turns sealed before the save stay as they were and every peer
        // gets the command in the same later turn.
        std::vector<content::SaveNetHand> absent = absentSavedHands(description.hands, start);
        for (const content::SaveNetHand& hand : absent) {
            restored.scheduler.submit(sim::kNoHand, net::kNoSeq, sim::HandAbsent{.target = hand.hand});
        }
        return {.match = SavedMatchStart{.world = std::move(*loaded.world),
                                         .save = std::move(save),
                                         .turns = std::move(restored),
                                         .snapshot = std::move(wire),
                                         .absentHands = std::move(absent)}};
    }

}
