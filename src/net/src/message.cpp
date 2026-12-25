#include <kr/core/binary_stream.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/command_codec.hpp>
#include <kr/sim/house.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace kr::net {

    namespace {

        std::optional<Message> decodeIntent(core::BinaryReader& reader) {
            Intent intent;
            intent.clientSeq = reader.readU32();
            const std::span<const std::byte> block = reader.readBytes();
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            auto commands = sim::decodeCommands(block);
            if (!commands || commands->size() != 1) {
                return std::nullopt;
            }
            intent.command = std::move(commands->front().command);
            return intent;
        }

        std::optional<Message> decodeBundle(core::BinaryReader& reader) {
            TurnBundle bundle;
            bundle.key = reader.readU64();
            const std::span<const std::byte> block = reader.readBytes();
            const std::uint32_t ackCount = reader.readU32();
            // Checked before reserving: each ack takes four bytes, so a larger count cannot be satisfied.
            if (!reader.ok() || ackCount > reader.remaining() / sizeof(std::uint32_t)) {
                return std::nullopt;
            }
            bundle.ackSeqs.reserve(ackCount);
            for (std::uint32_t i = 0; i < ackCount; ++i) {
                bundle.ackSeqs.push_back(reader.readU32());
            }
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            auto commands = sim::decodeCommands(block);
            if (!commands || commands->size() != ackCount) {
                return std::nullopt;
            }
            // A hand outside the player range would index past the world's per-hand tables.
            for (const sim::IssuedCommand& issued : *commands) {
                if (issued.hand >= sim::kMaxPlayers && issued.hand != sim::kNoHand) {
                    return std::nullopt;
                }
            }
            bundle.commands = std::move(*commands);
            return bundle;
        }

        // A string over the lobby text bound fails the reader, so the caller refuses the message.
        std::string readText(core::BinaryReader& reader) {
            std::string text = reader.readString();
            if (text.size() > kMaxLobbyText) {
                reader.fail(core::ReadError::InvalidValue);
                return {};
            }
            return text;
        }

        // Reads an enum stored as u8; a value above `last` fails the reader.
        template <typename Enum> Enum readEnum(core::BinaryReader& reader, Enum last) {
            const std::uint8_t value = reader.readU8();
            if (value > static_cast<std::uint8_t>(last)) {
                reader.fail(core::ReadError::InvalidValue);
                return Enum{};
            }
            return static_cast<Enum>(value);
        }

        // Reads a slot count; refused above the bound before anything is reserved.
        std::uint8_t readSlotCount(core::BinaryReader& reader) {
            const std::uint8_t count = reader.readU8();
            if (count > kMaxLobbySlots) {
                reader.fail(core::ReadError::InvalidValue);
                return 0;
            }
            return count;
        }

        void checkTeamAndColor(core::BinaryReader& reader, std::uint8_t team, std::uint8_t color) {
            if (team > kMaxLobbyTeam || color > kMaxLobbyColor) {
                reader.fail(core::ReadError::InvalidValue);
            }
        }

        void writeSlot(core::BinaryWriter& writer, const LobbySlotState& slot) {
            writer.writeU8(static_cast<std::uint8_t>(slot.kind));
            writer.writeU32(slot.peer);
            writer.writeString(slot.name);
            writer.writeU32(slot.flag);
            writer.writeU8(slot.location);
            writer.writeU8(slot.team);
            writer.writeU8(slot.color);
            writer.writeBool(slot.ready);
            writer.writeU32(slot.mapBytesDone);
            writer.writeU32(slot.mapBytesTotal);
        }

        LobbySlotState readSlot(core::BinaryReader& reader) {
            LobbySlotState slot;
            slot.kind = readEnum(reader, LobbySlotKind::Human);
            slot.peer = reader.readU32();
            slot.name = readText(reader);
            slot.flag = reader.readU32();
            slot.location = reader.readU8();
            slot.team = reader.readU8();
            slot.color = reader.readU8();
            slot.ready = reader.readBool();
            slot.mapBytesDone = reader.readU32();
            slot.mapBytesTotal = reader.readU32();
            checkTeamAndColor(reader, slot.team, slot.color);
            if (slot.location != kRandomLocation && slot.location >= sim::kMaxPlayers) {
                reader.fail(core::ReadError::InvalidValue);
            }
            return slot;
        }

        void writeMatchSlot(core::BinaryWriter& writer, const MatchStartSlot& slot) {
            writer.writeU8(static_cast<std::uint8_t>(slot.kind));
            writer.writeU8(slot.location);
            writer.writeU8(slot.team);
            writer.writeU8(slot.color);
            writer.writeU32(slot.peer);
            writer.writeU8(slot.hand);
            writer.writeString(slot.name);
        }

        MatchStartSlot readMatchSlot(core::BinaryReader& reader) {
            MatchStartSlot slot;
            slot.kind = readEnum(reader, LobbySlotKind::Human);
            slot.location = reader.readU8();
            slot.team = reader.readU8();
            slot.color = reader.readU8();
            slot.peer = reader.readU32();
            slot.hand = reader.readU8();
            slot.name = readText(reader);
            checkTeamAndColor(reader, slot.team, slot.color);
            if (slot.location >= sim::kMaxPlayers || slot.hand >= sim::kMaxPlayers) {
                reader.fail(core::ReadError::InvalidValue);
            }
            return slot;
        }

        std::optional<Message> decodeLobbyJoin(core::BinaryReader& reader) {
            LobbyJoin join;
            join.name = readText(reader);
            join.flag = reader.readU32();
            join.label = readText(reader);
            join.rulesFingerprint = reader.readU64();
            join.password = readText(reader);
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return join;
        }

        std::optional<Message> decodeLobbyRequest(core::BinaryReader& reader) {
            LobbyRequest request;
            request.kind = readEnum(reader, LobbyRequestKind::SetSave);
            request.row = reader.readU8();
            request.value = reader.readU32();
            request.text = readText(reader);
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return request;
        }

        std::optional<Message> decodeChatPost(core::BinaryReader& reader) {
            LobbyChatPost post;
            post.mode = readEnum(reader, LobbyChatMode::Whisper);
            post.target = reader.readU8();
            post.text = readText(reader);
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return post;
        }

        std::optional<Message> decodeLobbyState(core::BinaryReader& reader) {
            LobbyStateMsg message;
            LobbyState& state = message.state;
            state.version = reader.readU32();
            state.owner = reader.readU32();
            state.mapKey = readText(reader);
            state.mapHash = reader.readU32();
            state.fightMode = reader.readBool();
            state.fog = reader.readBool();
            state.speedStep = reader.readU8();
            if (state.speedStep > kMaxLobbySpeedStep) {
                reader.fail(core::ReadError::InvalidValue);
            }
            state.hostDoesSetup = reader.readBool();
            state.randomizeTeamLocations = reader.readBool();
            state.locked = reader.readBool();
            state.mapsOffered = reader.readBool();
            const std::uint8_t count = readSlotCount(reader);
            for (std::uint8_t i = 0; i < count && reader.ok(); ++i) {
                state.slots.push_back(readSlot(reader));
            }
            state.saveName = readText(reader);
            state.saveTick = reader.readU64();
            const std::uint8_t handCount = reader.readU8();
            if (handCount > sim::kMaxPlayers) {
                return std::nullopt;
            }
            for (std::uint8_t i = 0; i < handCount && reader.ok(); ++i) {
                LobbySavedHand hand;
                hand.hand = reader.readU8();
                hand.location = reader.readU8();
                hand.name = readText(reader);
                hand.team = reader.readU8();
                hand.color = reader.readU8();
                hand.inMatch = reader.readBool();
                if (hand.hand >= sim::kMaxPlayers || hand.location >= sim::kMaxPlayers) {
                    return std::nullopt;
                }
                checkTeamAndColor(reader, hand.team, hand.color);
                state.savedHands.push_back(std::move(hand));
            }
            const std::uint8_t saveCount = reader.readU8();
            if (saveCount > kMaxOfferedSaves) {
                return std::nullopt;
            }
            for (std::uint8_t i = 0; i < saveCount && reader.ok(); ++i) {
                state.offeredSaves.push_back(readText(reader));
            }
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return message;
        }

        std::optional<Message> decodeChatLine(core::BinaryReader& reader) {
            LobbyChatLine line;
            line.senderRow = reader.readU8();
            if (line.senderRow >= kMaxLobbySlots) {
                reader.fail(core::ReadError::InvalidValue);
            }
            line.mode = readEnum(reader, LobbyChatMode::Whisper);
            line.text = readText(reader);
            line.target = reader.readU8();
            if (line.target >= kMaxLobbySlots) {
                reader.fail(core::ReadError::InvalidValue);
            }
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return line;
        }

        std::optional<Message> decodeMatchStart(core::BinaryReader& reader) {
            MatchStart start;
            start.mapKey = readText(reader);
            start.mapHash = reader.readU32();
            start.seed = reader.readU64();
            start.fightMode = reader.readBool();
            start.fog = reader.readBool();
            start.owner = reader.readU32();
            start.startId = reader.readU32();
            start.inputDelay = reader.readU8();
            start.speedTenths = reader.readU8();
            if (start.inputDelay == 0 || start.inputDelay > kMaxInputDelay ||
                start.speedTenths < kMinSpeedTenths || start.speedTenths > kMaxSpeedTenths) {
                reader.fail(core::ReadError::InvalidValue);
            }
            const std::uint8_t count = readSlotCount(reader);
            for (std::uint8_t i = 0; i < count && reader.ok(); ++i) {
                start.slots.push_back(readMatchSlot(reader));
            }
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return start;
        }

        // Ends a decoder: the message is valid only when every byte was read without error.
        std::optional<Message> finish(const core::BinaryReader& reader, Message message) {
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return message;
        }

        std::optional<Message> decodeWaiting(core::BinaryReader& reader) {
            Waiting waiting;
            const std::uint8_t count = reader.readU8();
            if (!reader.ok() || count > sim::kMaxPlayers) {
                return std::nullopt;
            }
            for (std::uint8_t i = 0; i < count; ++i) {
                const std::uint8_t hand = reader.readU8();
                if (hand >= sim::kMaxPlayers) {
                    return std::nullopt;
                }
                waiting.hands.push_back(hand);
            }
            return finish(reader, waiting);
        }

        template <typename Empty> std::optional<Message> decodeEmpty(const core::BinaryReader& reader) {
            return finish(reader, Empty{});
        }

        std::optional<Message> decodeJoinRefused(core::BinaryReader& reader) {
            JoinRefused refused;
            refused.reason = readEnum(reader, JoinRefusedReason::NameTaken);
            refused.hostLabel = readText(reader);
            return finish(reader, refused);
        }

        std::optional<Message> decodeSnapshot(core::BinaryReader& reader,
                                              std::optional<std::uint32_t>* failedSnapshot) {
            MatchSnapshot snapshot;
            snapshot.startId = reader.readU32();
            if (reader.ok() && failedSnapshot != nullptr) {
                *failedSnapshot = snapshot.startId;
            }
            snapshot.rulesFingerprint = reader.readU64();
            snapshot.worldVersion = reader.readU32();
            snapshot.inputDelay = reader.readU8();
            snapshot.mapKey = readText(reader);
            snapshot.mapHash = reader.readU32();
            snapshot.mode = reader.readU8();
            const std::uint8_t count = reader.readU8();
            if (count > sim::kMaxPlayers) {
                reader.fail(core::ReadError::InvalidValue);
            }
            for (std::uint8_t i = 0; i < count && reader.ok(); ++i) {
                SnapshotHand hand;
                hand.color = reader.readU32();
                hand.tileX = reader.readI32();
                hand.tileY = reader.readI32();
                snapshot.hands.push_back(hand);
            }
            snapshot.stateHash = reader.readU64();
            // The length is checked against the remaining bytes by readBytes, so the copy is bounded by the
            // packet; the cap is checked before copying.
            const std::span<const std::byte> world = reader.readBytes();
            if (world.size() > kMaxSnapshotBytes) {
                reader.fail(core::ReadError::InvalidValue);
            }
            if (reader.ok()) {
                snapshot.world.assign(world.begin(), world.end());
            }
            snapshot.tick = reader.readU64();
            snapshot.firstKey = reader.readU64();
            const std::uint32_t turns = reader.readU32();
            // Sent turns follow the saved tick, so only a resumed start, which waits from tick + 1, has any.
            const bool resumed = snapshot.firstKey != snapshot.tick;
            if (turns > kMaxSnapshotTurns || snapshot.tick == std::numeric_limits<std::uint64_t>::max() ||
                turns > std::numeric_limits<std::uint64_t>::max() - snapshot.tick ||
                (resumed && snapshot.firstKey != snapshot.tick + 1) || (!resumed && turns != 0)) {
                return std::nullopt;
            }
            for (std::uint32_t i = 0; i < turns && reader.ok(); ++i) {
                const std::uint64_t key = reader.readU64();
                auto commands = sim::decodeCommands(reader.readBytes());
                if (key != snapshot.tick + i + 1 || !commands ||
                    std::ranges::any_of(*commands, [](const sim::IssuedCommand& issued) {
                        return issued.hand >= sim::kMaxPlayers && issued.hand != sim::kNoHand;
                    })) {
                    return std::nullopt;
                }
                snapshot.turns.push_back({.key = key, .commands = std::move(*commands)});
            }
            auto decoded = finish(reader, std::move(snapshot));
            if (decoded && failedSnapshot != nullptr) {
                failedSnapshot->reset();
            }
            return decoded;
        }

        std::optional<Message> decodeStartFailed(core::BinaryReader& reader) {
            StartFailed failed;
            failed.startId = reader.readU32();
            failed.reason = readEnum(reader, StartFailedReason::Other);
            return finish(reader, failed);
        }

        std::optional<Message> decodeMapOffer(core::BinaryReader& reader) {
            const MapOffer offer{.transferId = reader.readU32(),
                                 .mapHash = reader.readU32(),
                                 .packedBytes = reader.readU32(),
                                 .rawBytes = reader.readU32()};
            if (offer.transferId == 0 || offer.packedBytes == 0 || offer.packedBytes > kMaxMapPackedBytes ||
                offer.rawBytes == 0 || offer.rawBytes > kMaxMapRawBytes) {
                return std::nullopt;
            }
            return finish(reader, offer);
        }

        std::optional<Message> decodeMapChunk(core::BinaryReader& reader) {
            MapChunk chunk;
            chunk.transferId = reader.readU32();
            chunk.offset = reader.readU32();
            const std::span<const std::byte> bytes = reader.readBytes();
            // The offset is compared with what the size leaves, so their sum cannot wrap.
            if (!reader.ok() || chunk.transferId == 0 || bytes.empty() || bytes.size() > kMaxMapChunkBytes ||
                chunk.offset > kMaxMapPackedBytes - bytes.size()) {
                return std::nullopt;
            }
            chunk.bytes.assign(bytes.begin(), bytes.end());
            return finish(reader, std::move(chunk));
        }

        std::optional<Message> decodeStartAborted(core::BinaryReader& reader) {
            StartAborted aborted;
            aborted.row = reader.readU8();
            if (aborted.row >= kMaxLobbySlots) {
                reader.fail(core::ReadError::InvalidValue);
            }
            aborted.reason = readEnum(reader, StartAbortedReason::PeerFailed);
            aborted.failure = readEnum(reader, StartFailedReason::Other);
            return finish(reader, aborted);
        }

    }

    std::vector<std::byte> encodeMessage(const Message& message) {
        core::BinaryWriter writer;
        writer.writeU8(kProtocolVersion);
        writer.writeU8(static_cast<std::uint8_t>(message.index()));
        if (const auto* intent = std::get_if<Intent>(&message)) {
            writer.writeU32(intent->clientSeq);
            const std::array<sim::IssuedCommand, 1> one{
                sim::IssuedCommand{.hand = sim::kNoHand, .command = intent->command}};
            writer.writeBytes(sim::encodeCommands(one));
        } else if (const auto* bundle = std::get_if<TurnBundle>(&message)) {
            writer.writeU64(bundle->key);
            writer.writeBytes(sim::encodeCommands(bundle->commands));
            writer.writeU32(static_cast<std::uint32_t>(bundle->ackSeqs.size()));
            for (const std::uint32_t seq : bundle->ackSeqs) {
                writer.writeU32(seq);
            }
        } else if (const auto* join = std::get_if<LobbyJoin>(&message)) {
            writer.writeString(join->name);
            writer.writeU32(join->flag);
            writer.writeString(join->label);
            writer.writeU64(join->rulesFingerprint);
            writer.writeString(join->password);
        } else if (const auto* request = std::get_if<LobbyRequest>(&message)) {
            writer.writeU8(static_cast<std::uint8_t>(request->kind));
            writer.writeU8(request->row);
            writer.writeU32(request->value);
            writer.writeString(request->text);
        } else if (const auto* post = std::get_if<LobbyChatPost>(&message)) {
            writer.writeU8(static_cast<std::uint8_t>(post->mode));
            writer.writeU8(post->target);
            writer.writeString(post->text);
        } else if (const auto* lobby = std::get_if<LobbyStateMsg>(&message)) {
            const LobbyState& state = lobby->state;
            writer.writeU32(state.version);
            writer.writeU32(state.owner);
            writer.writeString(state.mapKey);
            writer.writeU32(state.mapHash);
            writer.writeBool(state.fightMode);
            writer.writeBool(state.fog);
            writer.writeU8(state.speedStep);
            writer.writeBool(state.hostDoesSetup);
            writer.writeBool(state.randomizeTeamLocations);
            writer.writeBool(state.locked);
            writer.writeBool(state.mapsOffered);
            writer.writeU8(static_cast<std::uint8_t>(state.slots.size()));
            for (const LobbySlotState& slot : state.slots) {
                writeSlot(writer, slot);
            }
            writer.writeString(state.saveName);
            writer.writeU64(state.saveTick);
            writer.writeU8(static_cast<std::uint8_t>(
                std::min(state.savedHands.size(), std::size_t{sim::kMaxPlayers} + 1)));
            for (const LobbySavedHand& hand : state.savedHands) {
                writer.writeU8(hand.hand);
                writer.writeU8(hand.location);
                writer.writeString(hand.name);
                writer.writeU8(hand.team);
                writer.writeU8(hand.color);
                writer.writeBool(hand.inMatch);
            }
            writer.writeU8(
                static_cast<std::uint8_t>(std::min(state.offeredSaves.size(), kMaxOfferedSaves + 1)));
            for (const std::string& save : state.offeredSaves) {
                writer.writeString(save);
            }
        } else if (const auto* line = std::get_if<LobbyChatLine>(&message)) {
            writer.writeU8(line->senderRow);
            writer.writeU8(static_cast<std::uint8_t>(line->mode));
            writer.writeString(line->text);
            writer.writeU8(line->target);
        } else if (const auto* start = std::get_if<MatchStart>(&message)) {
            writer.writeString(start->mapKey);
            writer.writeU32(start->mapHash);
            writer.writeU64(start->seed);
            writer.writeBool(start->fightMode);
            writer.writeBool(start->fog);
            writer.writeU32(start->owner);
            writer.writeU32(start->startId);
            writer.writeU8(start->inputDelay);
            writer.writeU8(start->speedTenths);
            writer.writeU8(static_cast<std::uint8_t>(start->slots.size()));
            for (const MatchStartSlot& slot : start->slots) {
                writeMatchSlot(writer, slot);
            }
        } else if (const auto* refused = std::get_if<JoinRefused>(&message)) {
            writer.writeU8(static_cast<std::uint8_t>(refused->reason));
            writer.writeString(refused->hostLabel);
        } else if (const auto* snapshot = std::get_if<MatchSnapshot>(&message)) {
            writer.writeU32(snapshot->startId);
            writer.writeU64(snapshot->rulesFingerprint);
            writer.writeU32(snapshot->worldVersion);
            writer.writeU8(snapshot->inputDelay);
            writer.writeString(snapshot->mapKey);
            writer.writeU32(snapshot->mapHash);
            writer.writeU8(snapshot->mode);
            writer.writeU8(static_cast<std::uint8_t>(snapshot->hands.size()));
            for (const SnapshotHand& hand : snapshot->hands) {
                writer.writeU32(hand.color);
                writer.writeI32(hand.tileX);
                writer.writeI32(hand.tileY);
            }
            writer.writeU64(snapshot->stateHash);
            writer.writeBytes(snapshot->world);
            writer.writeU64(snapshot->tick);
            writer.writeU64(snapshot->firstKey);
            writer.writeU32(static_cast<std::uint32_t>(snapshot->turns.size()));
            for (const SnapshotTurn& turn : snapshot->turns) {
                writer.writeU64(turn.key);
                writer.writeBytes(sim::encodeCommands(turn.commands));
            }
        } else if (const auto* loaded = std::get_if<MatchLoaded>(&message)) {
            writer.writeU32(loaded->startId);
        } else if (const auto* failed = std::get_if<StartFailed>(&message)) {
            writer.writeU32(failed->startId);
            writer.writeU8(static_cast<std::uint8_t>(failed->reason));
        } else if (const auto* aborted = std::get_if<StartAborted>(&message)) {
            writer.writeU8(aborted->row);
            writer.writeU8(static_cast<std::uint8_t>(aborted->reason));
            writer.writeU8(static_cast<std::uint8_t>(aborted->failure));
        } else if (const auto* done = std::get_if<TickDone>(&message)) {
            writer.writeU64(done->ticks);
        } else if (const auto* accepted = std::get_if<JoinAccepted>(&message)) {
            writer.writeU32(accepted->peer);
            writer.writeU64(accepted->rejoinKey);
        } else if (const auto* state = std::get_if<StateHash>(&message)) {
            writer.writeU64(state->ticks);
            writer.writeU64(state->hash);
        } else if (const auto* notice = std::get_if<DesyncNotice>(&message)) {
            writer.writeU64(notice->ticks);
            writer.writeU64(notice->hostHash);
            writer.writeU32(notice->peer);
            writer.writeU64(notice->peerHash);
        } else if (const auto* waiting = std::get_if<Waiting>(&message)) {
            writer.writeU8(static_cast<std::uint8_t>(waiting->hands.size()));
            for (const std::uint8_t hand : waiting->hands) {
                writer.writeU8(hand);
            }
        } else if (const auto* speed = std::get_if<GameSpeed>(&message)) {
            writer.writeU8(speed->tenths);
        } else if (const auto* rejoin = std::get_if<Rejoin>(&message)) {
            writer.writeU64(rejoin->rejoinKey);
            writer.writeU64(rejoin->nextKey);
        } else if (const auto* rejoined = std::get_if<RejoinAccepted>(&message)) {
            writer.writeU32(rejoined->peer);
            writer.writeU32(rejoined->lastIntentSeq);
        } else if (const auto* rejoinRefused = std::get_if<RejoinRefused>(&message)) {
            writer.writeU8(static_cast<std::uint8_t>(rejoinRefused->reason));
        } else if (const auto* status = std::get_if<PeerStatus>(&message)) {
            writer.writeU8(status->hand);
            writer.writeU8(static_cast<std::uint8_t>(status->status));
            writer.writeU8(status->owner);
            writer.writeU8(status->dropped ? 1 : 0);
        } else if (const auto* drop = std::get_if<DropRequest>(&message)) {
            writer.writeU8(drop->hand);
        } else if (const auto* vote = std::get_if<VoteState>(&message)) {
            writer.writeU8(vote->hand);
            writer.writeU8(vote->needMore);
            writer.writeU8(static_cast<std::uint8_t>(vote->outcome));
        } else if (const auto* back = std::get_if<ReturnToLobby>(&message)) {
            writer.writeString(back->saveName);
            writer.writeU64(back->tick);
        } else if (const auto* fetch = std::get_if<MapFetch>(&message)) {
            writer.writeU32(fetch->mapHash);
        } else if (const auto* offer = std::get_if<MapOffer>(&message)) {
            writer.writeU32(offer->transferId);
            writer.writeU32(offer->mapHash);
            writer.writeU32(offer->packedBytes);
            writer.writeU32(offer->rawBytes);
        } else if (const auto* chunk = std::get_if<MapChunk>(&message)) {
            writer.writeU32(chunk->transferId);
            writer.writeU32(chunk->offset);
            writer.writeBytes(chunk->bytes);
        } else if (const auto* abort = std::get_if<MapAbort>(&message)) {
            writer.writeU32(abort->transferId);
            writer.writeU8(static_cast<std::uint8_t>(abort->reason));
        }
        return writer.takeBuffer();
    }

    std::optional<Message> decodeMessage(std::span<const std::byte> bytes,
                                         std::optional<std::uint32_t>* failedSnapshot) {
        if (failedSnapshot != nullptr) {
            failedSnapshot->reset();
        }
        core::BinaryReader reader(bytes);
        const std::uint8_t version = reader.readU8();
        const std::uint8_t kind = reader.readU8();
        if (!reader.ok() || version != kProtocolVersion) {
            return std::nullopt;
        }
        switch (kind) {
        case 0:
            return decodeIntent(reader);
        case 1:
            return decodeBundle(reader);
        case 2:
            return decodeLobbyJoin(reader);
        case 3:
            return decodeLobbyRequest(reader);
        case 4:
            return decodeChatPost(reader);
        case 5:
            return decodeLobbyState(reader);
        case 6:
            return decodeChatLine(reader);
        case 7:
            return decodeMatchStart(reader);
        case 8:
            return decodeEmpty<PasswordRequired>(reader);
        case 9:
            return decodeJoinRefused(reader);
        case 10:
            return decodeSnapshot(reader, failedSnapshot);
        case 11: {
            MatchLoaded loaded;
            loaded.startId = reader.readU32();
            return finish(reader, loaded);
        }
        case 12:
            return decodeStartFailed(reader);
        case 13:
            return decodeStartAborted(reader);
        case 14:
            return decodeEmpty<MatchBegin>(reader);
        case 15: {
            TickDone done;
            done.ticks = reader.readU64();
            return finish(reader, done);
        }
        case 16: {
            JoinAccepted accepted;
            accepted.peer = reader.readU32();
            accepted.rejoinKey = reader.readU64();
            if (accepted.rejoinKey == 0) {
                return std::nullopt;
            }
            return finish(reader, accepted);
        }
        case 17: {
            StateHash state;
            state.ticks = reader.readU64();
            state.hash = reader.readU64();
            return finish(reader, state);
        }
        case 18: {
            DesyncNotice notice;
            notice.ticks = reader.readU64();
            notice.hostHash = reader.readU64();
            notice.peer = reader.readU32();
            notice.peerHash = reader.readU64();
            return finish(reader, notice);
        }
        case 19:
            return decodeWaiting(reader);
        case 20: {
            GameSpeed speed;
            speed.tenths = reader.readU8();
            if (speed.tenths == 0) {
                return std::nullopt;
            }
            return finish(reader, speed);
        }
        case 21: {
            const Rejoin rejoin{.rejoinKey = reader.readU64(), .nextKey = reader.readU64()};
            return finish(reader, rejoin);
        }
        case 22: {
            const RejoinAccepted accepted{.peer = reader.readU32(), .lastIntentSeq = reader.readU32()};
            return finish(reader, accepted);
        }
        case 23:
            return finish(reader, RejoinRefused{.reason = readEnum(reader, RejoinRefusedReason::NotInMatch)});
        case 24: {
            const PeerStatus status{.hand = reader.readU8(),
                                    .status = readEnum(reader, PeerPresence::Left),
                                    .owner = reader.readU8(),
                                    .dropped = reader.readU8() != 0};
            if (status.hand >= sim::kMaxPlayers ||
                (status.owner >= sim::kMaxPlayers && status.owner != sim::kNoHand)) {
                return std::nullopt;
            }
            return finish(reader, status);
        }
        case 25: {
            const DropRequest drop{.hand = reader.readU8()};
            if (drop.hand >= sim::kMaxPlayers) {
                return std::nullopt;
            }
            return finish(reader, drop);
        }
        case 26:
            return decodeEmpty<VoteReturn>(reader);
        case 27: {
            const VoteState vote{.hand = reader.readU8(),
                                 .needMore = reader.readU8(),
                                 .outcome = readEnum(reader, VoteOutcome::Failed)};
            if (vote.hand >= sim::kMaxPlayers && vote.hand != sim::kNoHand) {
                return std::nullopt;
            }
            return finish(reader, vote);
        }
        case 28: {
            ReturnToLobby back;
            back.saveName = readText(reader);
            back.tick = reader.readU64();
            return finish(reader, back);
        }
        case 29:
            return finish(reader, MapFetch{.mapHash = reader.readU32()});
        case 30:
            return decodeMapOffer(reader);
        case 31:
            return decodeMapChunk(reader);
        case 32: {
            const MapAbort abort{.transferId = reader.readU32(),
                                 .reason = readEnum(reader, MapAbortReason::Failed)};
            return finish(reader, abort);
        }
        default:
            return std::nullopt;
        }
    }

}
