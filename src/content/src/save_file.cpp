#include <kr/content/save_file.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/json.hpp>
#include <kr/data/pack_file.hpp>
#include <kr/sim/command_codec.hpp>

#include <bit>
#include <cmath>
#include <fstream>
#include <span>
#include <string_view>
#include <utility>

namespace kr::content {

    namespace {

        namespace fs = std::filesystem;

        constexpr std::uint32_t kSaveMagic = 0x5653524BU; // "KRSV"
        constexpr std::size_t kPreambleBytes = 12;        // magic, container version, header block length
        constexpr std::size_t kMaxHeaderBytes = 64U * 1024U;
        constexpr std::size_t kTileLookBytes = 4 + 4 * data::kTileLookMaxLayers;
        constexpr std::size_t kSavedNoticeBytes = 8 + 8 + 4 + 4 + 4 + 1;
        constexpr std::size_t kMinLogEntryBytes = 12;   // u64 tick and the u32 length of the commands
        constexpr std::size_t kMinControllerBytes = 25; // u8 hand, four u32 fields and two u32 lengths

        // One rules input: a data file, or a raw entry of defines.krpk when `file` is empty.
        struct RulesInput {
            fs::path file;
            std::string_view packEntry;
            data::PackKind kind = data::PackKind::MapElementTable;
        };

        // Every input of the rules loadWorld() keeps, as loadSimData() reads them; build_menu.json and
        // market.json only feed the UI and drawing. Pack entries are hashed raw, so the zlib level does not
        // change the value; tiles comes last because it joined after the save format existed.
        std::vector<RulesInput> rulesInputs(const fs::path& dataDir) {
            const auto file = [&](const fs::path& relative) {
                return RulesInput{.file = dataDir / relative, .packEntry = {}, .kind = {}};
            };
            const auto entry = [](std::string_view name, data::PackKind kind) {
                return RulesInput{.file = {}, .packEntry = name, .kind = kind};
            };
            return {file("terrain/terrain_kinds.json"),
                    file("terrain/deposits.json"),
                    entry("mapelem", data::PackKind::MapElementTable),
                    file("houses/houses.json"),
                    entry("houses", data::PackKind::HouseDat),
                    file("units/movement.json"),
                    file("units/units.json"),
                    entry("units", data::PackKind::UnitDat),
                    file("units/combat.json"),
                    file("wares/wares.json"),
                    file("wares/market_ratios.json"),
                    file("houses/ware_distribution.json"),
                    file("houses/work_plans.json"),
                    file("objects/map_objects.json"),
                    file("missions/goal_sets.json"),
                    file("sound/house_work.json"),
                    file("sound/worker_steps.json"),
                    file("ai/tactics.json"),
                    entry("tiles", data::PackKind::Tiles)};
        }

        std::span<const std::byte> asBytes(std::string_view text) {
            return std::as_bytes(std::span(text.data(), text.size()));
        }

        void writeFloat(core::BinaryWriter& writer, float value) {
            writer.writeU32(std::bit_cast<std::uint32_t>(value));
        }

        float readFloat(core::BinaryReader& reader) {
            const float value = std::bit_cast<float>(reader.readU32());
            if (!std::isfinite(value)) {
                reader.fail(core::ReadError::InvalidValue);
                return 0.0F;
            }
            return value;
        }

        MissionMode readMode(core::BinaryReader& reader) {
            const std::uint8_t value = reader.readU8();
            if (value > static_cast<std::uint8_t>(MissionMode::Fight)) {
                reader.fail(core::ReadError::InvalidValue);
                return MissionMode::Build;
            }
            return static_cast<MissionMode>(value);
        }

        std::uint8_t readBounded(core::BinaryReader& reader, std::uint8_t max) {
            const std::uint8_t value = reader.readU8();
            if (value > max) {
                reader.fail(core::ReadError::InvalidValue);
            }
            return value;
        }

        std::uint8_t readLocalHand(core::BinaryReader& reader) {
            const std::uint8_t hand = reader.readU8();
            if (hand >= sim::kMaxPlayers && hand != sim::kNoHand) {
                reader.fail(core::ReadError::InvalidValue);
            }
            return hand;
        }

        std::vector<std::byte> encodeHeader(const SaveHeader& header) {
            core::BinaryWriter writer;
            writer.writeU32(header.worldVersion);
            writer.writeU64(header.rulesFingerprint);
            writer.writeString(header.buildId);
            writer.writeI64(header.saveTime);
            writer.writeString(header.mapName);
            writer.writeString(header.mapPath);
            writer.writeU8(static_cast<std::uint8_t>(header.mode));
            writer.writeU32(header.gameTicks);
            writer.writeU8(header.localHand);
            return writer.takeBuffer();
        }

        std::optional<SaveHeader> decodeHeader(std::span<const std::byte> bytes) {
            core::BinaryReader reader(bytes);
            SaveHeader header;
            header.worldVersion = reader.readU32();
            header.rulesFingerprint = reader.readU64();
            header.buildId = reader.readString();
            header.saveTime = reader.readI64();
            header.mapName = reader.readString();
            header.mapPath = reader.readString();
            header.mode = readMode(reader);
            header.gameTicks = reader.readU32();
            header.localHand = readLocalHand(reader);
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return header;
        }

        void writeNetMatch(core::BinaryWriter& writer, const SaveNetMatch& match) {
            writer.writeU32(static_cast<std::uint32_t>(match.hands.size()));
            if (match.hands.empty()) {
                return;
            }
            writer.writeString(match.mapKey);
            writer.writeU32(match.mapHash);
            writer.writeU8(match.speedTenths);
            writer.writeU64(match.stateHash);
            for (const SaveNetHand& hand : match.hands) {
                writer.writeU8(hand.hand);
                writer.writeU8(hand.location);
                writer.writeU8(hand.team);
                writer.writeU8(hand.color);
                writer.writeString(hand.name);
                writer.writeU8(static_cast<std::uint8_t>(hand.kind));
                writer.writeBool(hand.inMatch);
            }
        }

        bool readNetMatch(core::BinaryReader& reader, SaveNetMatch& match) {
            const std::uint32_t count = reader.readU32();
            if (count == 0 || count > sim::kMaxPlayers) {
                return count == 0 && reader.ok();
            }
            match.mapKey = reader.readString();
            match.mapHash = reader.readU32();
            match.speedTenths = reader.readU8();
            match.stateHash = reader.readU64();
            match.hands.resize(count);
            std::array<bool, sim::kMaxPlayers> seen{};
            for (SaveNetHand& hand : match.hands) {
                hand.hand = reader.readU8();
                if (hand.hand >= seen.size() || seen[hand.hand]) {
                    return false;
                }
                seen[hand.hand] = true;
                hand.location = reader.readU8();
                hand.team = reader.readU8();
                hand.color = reader.readU8();
                hand.name = reader.readString();
                hand.kind = static_cast<SaveNetHandKind>(
                    readBounded(reader, static_cast<std::uint8_t>(SaveNetHandKind::Human)));
                hand.inMatch = reader.readBool();
            }
            return reader.ok();
        }

        std::vector<std::byte> encodeSession(const SaveSession& session) {
            core::BinaryWriter writer;
            for (const data::Rgb8& color : session.playerColors) {
                writer.writeU8(color.r);
                writer.writeU8(color.g);
                writer.writeU8(color.b);
            }
            writer.writeU32(static_cast<std::uint32_t>(session.look.looks.size()));
            for (const data::TileLook& look : session.look.looks) {
                writer.writeU16(look.baseTile);
                writer.writeU8(look.rotation);
                writer.writeU8(look.blendingLvl);
                for (const data::TileLayerLook& layer : look.layers) {
                    writer.writeU8(layer.kind);
                    writer.writeU8(layer.maskImage);
                    writer.writeU8(layer.rotation);
                    writer.writeU8(layer.corners);
                }
            }
            writer.writeBytes(std::as_bytes(std::span(session.look.kindSnapshot)));
            writer.writeBytes(std::as_bytes(std::span(session.look.styles)));
            writer.writeU64(session.seed);
            writer.writeU8(session.localHand);
            writer.writeU8(static_cast<std::uint8_t>(session.mode));
            writer.writeString(session.lastSaveName);
            writeFloat(writer, session.camera.centreX);
            writeFloat(writer, session.camera.centreY);
            writeFloat(writer, session.camera.zoom);
            writer.writeU32(static_cast<std::uint32_t>(session.deletedMessages.size()));
            for (const std::uint32_t id : session.deletedMessages) {
                writer.writeU32(id);
            }
            writer.writeString(session.campaignId);
            writer.writeU8(session.campaignMission);
            writer.writeU32(static_cast<std::uint32_t>(session.notices.size()));
            for (const SavedNotice& notice : session.notices) {
                writer.writeU32(notice.group.slot);
                writer.writeU32(notice.group.generation);
                writer.writeU32(notice.house.slot);
                writer.writeU32(notice.house.generation);
                writer.writeI32(notice.tile.x);
                writer.writeI32(notice.tile.y);
                writer.writeU32(notice.text);
                writer.writeBool(notice.read);
            }
            writer.writeBool(session.noticesUnseen);
            writeNetMatch(writer, session.netMatch);
            return writer.takeBuffer();
        }

        bool decodeSession(std::span<const std::byte> bytes, const SaveHeader& header, SaveSession& session) {
            core::BinaryReader reader(bytes);
            for (data::Rgb8& color : session.playerColors) {
                color = {reader.readU8(), reader.readU8(), reader.readU8()};
            }
            const std::uint32_t lookCount = reader.readU32();
            if (lookCount > reader.remaining() / kTileLookBytes) {
                return false;
            }
            session.look.looks.resize(lookCount);
            for (data::TileLook& look : session.look.looks) {
                look.baseTile = reader.readU16();
                look.rotation = readBounded(reader, 3);
                look.blendingLvl = readBounded(reader, data::kTileLookMaxBlending);
                for (data::TileLayerLook& layer : look.layers) {
                    layer.kind = reader.readU8();
                    layer.maskImage = readBounded(reader, data::kMaskImageCount - 1);
                    layer.rotation = readBounded(reader, 3);
                    layer.corners = readBounded(reader, 15);
                }
            }
            const auto kinds = reader.readBytes();
            session.look.kindSnapshot.resize(kinds.size());
            for (std::size_t i = 0; i < kinds.size(); ++i) {
                session.look.kindSnapshot[i] = static_cast<std::uint8_t>(kinds[i]);
            }
            const auto styles = reader.readBytes();
            session.look.styles.resize(styles.size());
            for (std::size_t i = 0; i < styles.size(); ++i) {
                session.look.styles[i] = static_cast<std::uint8_t>(styles[i]);
                if (!data::isValidTileStyle(session.look.styles[i])) {
                    return false;
                }
            }
            session.seed = reader.readU64();
            session.localHand = readLocalHand(reader);
            session.mode = readMode(reader);
            session.lastSaveName = reader.readString();
            session.camera.centreX = readFloat(reader);
            session.camera.centreY = readFloat(reader);
            session.camera.zoom = readFloat(reader);
            const std::uint32_t deletedCount = reader.readU32();
            if (deletedCount > reader.remaining() / 4) {
                return false;
            }
            session.deletedMessages.resize(deletedCount);
            for (std::uint32_t& id : session.deletedMessages) {
                id = reader.readU32();
            }
            session.campaignId = reader.readString();
            session.campaignMission = reader.readU8();
            const std::uint32_t noticeCount = reader.readU32();
            if (noticeCount > reader.remaining() / kSavedNoticeBytes) {
                return false;
            }
            session.notices.resize(noticeCount);
            for (SavedNotice& notice : session.notices) {
                notice.group.slot = reader.readU32();
                notice.group.generation = reader.readU32();
                notice.house.slot = reader.readU32();
                notice.house.generation = reader.readU32();
                notice.tile.x = reader.readI32();
                notice.tile.y = reader.readI32();
                notice.text = reader.readU32();
                notice.read = reader.readBool();
                if (!notice.group.empty() && !notice.house.empty()) {
                    reader.fail(core::ReadError::InvalidValue);
                }
            }
            session.noticesUnseen = reader.readBool();
            if (!readNetMatch(reader, session.netMatch) || reader.remaining() != 0) {
                return false;
            }
            // The save list decides whose save it is from the header and loading from the session, so the two
            // must name the same hand.
            if (session.localHand != header.localHand) {
                return false;
            }
            return !session.netMatch.hands.empty() || session.localHand != sim::kNoHand;
        }

        std::vector<std::byte> encodeLog(const std::vector<CommandLogEntry>& log) {
            core::BinaryWriter writer;
            writer.writeU32(static_cast<std::uint32_t>(log.size()));
            for (const CommandLogEntry& entry : log) {
                writer.writeU64(entry.tick);
                writer.writeBytes(entry.commands);
            }
            return writer.takeBuffer();
        }

        // Ticks rise strictly and every entry decodes to at least one command, as the recorder writes them.
        bool decodeLog(std::span<const std::byte> bytes, std::vector<CommandLogEntry>& log) {
            core::BinaryReader reader(bytes);
            const std::uint32_t count = reader.readU32();
            if (count > reader.remaining() / kMinLogEntryBytes) {
                return false;
            }
            log.resize(count);
            for (std::size_t i = 0; i < log.size(); ++i) {
                log[i].tick = reader.readU64();
                const auto commands = reader.readBytes();
                const auto decoded = sim::decodeCommands(commands);
                if (!reader.ok() || !decoded || decoded->empty() ||
                    (i > 0 && log[i].tick <= log[i - 1].tick)) {
                    return false;
                }
                log[i].commands.assign(commands.begin(), commands.end());
            }
            return reader.ok() && reader.remaining() == 0;
        }

        std::vector<std::byte> encodeControllers(const std::vector<SavedController>& controllers) {
            core::BinaryWriter writer;
            writer.writeU32(static_cast<std::uint32_t>(controllers.size()));
            for (const SavedController& controller : controllers) {
                writer.writeU8(controller.assignment.hand);
                writer.writeU32(controller.assignment.kind);
                writer.writeU32(controller.assignment.setupVersion);
                writer.writeBytes(controller.assignment.setup);
                writer.writeU32(controller.state.kind);
                writer.writeU32(controller.state.version);
                writer.writeBytes(controller.state.bytes);
            }
            return writer.takeBuffer();
        }

        bool decodeControllers(std::span<const std::byte> bytes, std::vector<SavedController>& controllers) {
            core::BinaryReader reader(bytes);
            const std::uint32_t count = reader.readU32();
            if (count > reader.remaining() / kMinControllerBytes) {
                return false;
            }
            controllers.resize(count);
            std::uint32_t seen = 0; // one controller per hand, or the hand would act twice a tick
            for (SavedController& controller : controllers) {
                controller.assignment.hand =
                    readBounded(reader, static_cast<std::uint8_t>(sim::kMaxPlayers - 1));
                if (((seen >> controller.assignment.hand) & 1U) != 0) {
                    reader.fail(core::ReadError::InvalidValue);
                }
                seen |= 1U << controller.assignment.hand;
                controller.assignment.kind = reader.readU32();
                controller.assignment.setupVersion = reader.readU32();
                const auto setup = reader.readBytes();
                controller.assignment.setup.assign(setup.begin(), setup.end());
                controller.state.kind = reader.readU32();
                controller.state.version = reader.readU32();
                const auto state = reader.readBytes();
                controller.state.bytes.assign(state.begin(), state.end());
            }
            return reader.ok() && reader.remaining() == 0;
        }

        std::vector<std::byte> encodeTurns(const SavedTurns& turns) {
            core::BinaryWriter writer;
            writer.writeU32(turns.delay);
            writer.writeU32(turns.sealedAhead);
            writer.writeBytes(encodeLog(turns.sealed));
            writer.writeBytes(turns.waiting);
            return writer.takeBuffer();
        }

        // The bounds that need no world: the delay, how far ahead turns are sealed, the turns' commands
        // and ticks as in the log, and waiting intents that decode. The ticks against the world's tick are
        // loadSave()'s check.
        bool decodeTurns(std::span<const std::byte> bytes, SavedTurns& turns) {
            core::BinaryReader reader(bytes);
            turns.delay = reader.readU32();
            turns.sealedAhead = reader.readU32();
            const bool sealedOk = decodeLog(reader.readBytes(), turns.sealed);
            const auto waiting = reader.readBytes();
            if (!sealedOk || turns.delay < 1 || turns.delay > kMaxSavedTurnDelay ||
                turns.sealedAhead >= kMaxSavedTurnsAhead || turns.sealed.size() > turns.sealedAhead ||
                (!waiting.empty() && !sim::decodeCommands(waiting))) {
                return false;
            }
            turns.waiting.assign(waiting.begin(), waiting.end());
            return reader.ok() && reader.remaining() == 0;
        }

        // The magic, the container version and the header block, from a reader at the start of the file.
        SaveHeaderResult readPreamble(core::BinaryReader& reader, std::uint64_t fingerprint) {
            const std::uint32_t magic = reader.readU32();
            const std::uint32_t version = reader.readU32();
            if (!reader.ok() || magic != kSaveMagic) {
                return {.status = SaveStatus::Corrupt, .header = std::nullopt};
            }
            if (version != kSaveContainerVersion) {
                return {.status = SaveStatus::Incompatible, .header = std::nullopt};
            }
            auto header = decodeHeader(reader.readBytes());
            if (!reader.ok() || !header) {
                return {.status = SaveStatus::Corrupt, .header = std::nullopt};
            }
            const bool compatible =
                header->worldVersion == sim::kWorldSaveVersion && header->rulesFingerprint == fingerprint;
            return {.status = compatible ? SaveStatus::Ok : SaveStatus::Incompatible,
                    .header = std::move(header)};
        }

        SaveHeaderResult readPreamble(std::istream& stream, std::uint64_t fingerprint) {
            std::string bytes(kPreambleBytes, '\0');
            if (!stream.read(bytes.data(), static_cast<std::streamsize>(bytes.size()))) {
                return {.status = SaveStatus::Corrupt, .header = std::nullopt};
            }
            core::BinaryReader lengthReader(asBytes(bytes).subspan(kPreambleBytes - 4));
            const std::uint32_t headerBytes = lengthReader.readU32();
            if (headerBytes > kMaxHeaderBytes) {
                return {.status = SaveStatus::Corrupt, .header = std::nullopt};
            }
            bytes.resize(kPreambleBytes + headerBytes);
            if (!stream.read(bytes.data() + kPreambleBytes, static_cast<std::streamsize>(headerBytes))) {
                return {.status = SaveStatus::Corrupt, .header = std::nullopt};
            }
            core::BinaryReader reader(asBytes(bytes));
            return readPreamble(reader, fingerprint);
        }

        bool readSessionBlock(std::istream& stream, const SaveHeader& header, SaveSession& session) {
            std::array<char, 4> length{};
            if (!stream.read(length.data(), static_cast<std::streamsize>(length.size()))) {
                return false;
            }
            core::BinaryReader reader(std::as_bytes(std::span(length)));
            const std::uint32_t size = reader.readU32();
            // A damaged length must not trigger an allocation larger than the file's remaining bytes.
            const auto payload = stream.tellg();
            stream.seekg(0, std::ios::end);
            const auto end = stream.tellg();
            if (!stream || end - payload < static_cast<std::streamoff>(size)) {
                return false;
            }
            stream.seekg(payload);
            std::string bytes(size, '\0');
            return stream.read(bytes.data(), static_cast<std::streamsize>(bytes.size())) &&
                   decodeSession(asBytes(bytes), header, session);
        }

    }

    std::optional<std::uint64_t> rulesFingerprint(const fs::path& dataDir, const fs::path& packDir) {
        const data::PackResult defines = data::readPack(packDir / "defines.krpk");
        if (!defines.ok()) {
            return std::nullopt;
        }
        core::StateHasher hasher;
        hasher.add(sim::kWorldSaveVersion);
        for (const RulesInput& input : rulesInputs(dataDir)) {
            if (input.file.empty()) {
                const data::PackPayloadResult payload =
                    data::readPackPayload(defines.pack, input.packEntry, input.kind);
                if (!payload.ok()) {
                    return std::nullopt;
                }
                hasher.add(static_cast<std::uint64_t>(payload.bytes.size()));
                hasher.addBytes(payload.bytes);
                continue;
            }
            const auto bytes = data::readTextFile(input.file);
            if (!bytes) {
                return std::nullopt;
            }
            hasher.add(static_cast<std::uint64_t>(bytes->size()));
            hasher.addBytes(asBytes(*bytes));
        }
        return hasher.value();
    }

    void appendCommandLog(const sim::World& world, std::vector<CommandLogEntry>& log) {
        const std::span<const sim::IssuedCommand> pending = world.pendingCommands();
        if (!pending.empty()) {
            log.push_back({.tick = world.tickCount(), .commands = sim::encodeCommands(pending)});
        }
    }

    bool writeSave(const fs::path& path, const SaveFile& save) {
        core::BinaryWriter writer;
        writer.writeU32(kSaveMagic);
        writer.writeU32(kSaveContainerVersion);
        writer.writeBytes(encodeHeader(save.header));
        writer.writeBytes(encodeSession(save.session));
        writer.writeBytes(save.startSnapshot);
        writer.writeBytes(encodeLog(save.commandLog));
        writer.writeBytes(save.world);
        writer.writeBytes(encodeControllers(save.controllers));
        writer.writeBytes(encodeTurns(save.turns));
        const std::vector<std::byte>& bytes = writer.buffer();
        return data::writeTextFileAtomic(
            path, std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    }

    SaveHeaderResult readSaveHeader(const fs::path& path, std::uint64_t fingerprint) {
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            return {.status = SaveStatus::Unreadable, .header = std::nullopt};
        }
        auto result = readPreamble(stream, fingerprint);
        if (result.header && result.header->localHand == sim::kNoHand) {
            SaveSession session;
            if (!readSessionBlock(stream, *result.header, session)) {
                return {.status = SaveStatus::Corrupt, .header = std::nullopt};
            }
        }
        return result;
    }

    SaveSessionResult readSaveSession(const fs::path& path, std::uint64_t fingerprint) {
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            return {.status = SaveStatus::Unreadable, .header = std::nullopt, .session = std::nullopt};
        }
        auto result = readPreamble(stream, fingerprint);
        if (result.status != SaveStatus::Ok) {
            return {.status = result.status, .header = std::nullopt, .session = std::nullopt};
        }
        SaveSession session;
        if (!readSessionBlock(stream, *result.header, session)) {
            return {.status = SaveStatus::Corrupt, .header = std::nullopt, .session = std::nullopt};
        }
        return {.status = SaveStatus::Ok, .header = std::move(result.header), .session = std::move(session)};
    }

    ReadSaveResult readSave(const fs::path& path, std::uint64_t fingerprint) {
        const auto bytes = data::readTextFile(path);
        if (!bytes) {
            return {.status = SaveStatus::Unreadable, .save = std::nullopt};
        }
        core::BinaryReader reader(asBytes(*bytes));
        SaveHeaderResult header = readPreamble(reader, fingerprint);
        if (header.status != SaveStatus::Ok) {
            return {.status = header.status, .save = std::nullopt};
        }
        SaveFile save;
        save.header = std::move(*header.header);
        if (!decodeSession(reader.readBytes(), save.header, save.session)) {
            return {.status = SaveStatus::Corrupt, .save = std::nullopt};
        }
        const auto snapshot = reader.readBytes();
        const bool logOk = decodeLog(reader.readBytes(), save.commandLog);
        const auto world = reader.readBytes();
        const bool controllersOk = decodeControllers(reader.readBytes(), save.controllers);
        const bool turnsOk = decodeTurns(reader.readBytes(), save.turns);
        if (!logOk || !controllersOk || !turnsOk || !reader.ok() || reader.remaining() != 0) {
            return {.status = SaveStatus::Corrupt, .save = std::nullopt};
        }
        save.startSnapshot.assign(snapshot.begin(), snapshot.end());
        save.world.assign(world.begin(), world.end());
        return {.status = SaveStatus::Ok, .save = std::move(save)};
    }

    LoadSaveResult loadSave(const fs::path& path, const SimData& data, std::uint64_t fingerprint) {
        ReadSaveResult read = readSave(path, fingerprint);
        if (!read.save) {
            return {.status = read.status, .save = std::nullopt, .world = std::nullopt};
        }
        sim::World world = makeRulesWorld(data);
        // A log entry of tick T holds what was queued before tick T ran, so every entry precedes the saved
        // tick; one that does not belongs to another match's history.
        const std::vector<CommandLogEntry>& log = read.save->commandLog;
        // A turn sealed ahead runs after the saved tick and no later than the last turn sealed.
        const SavedTurns& turns = read.save->turns;
        if (sim::loadWorld(read.save->world, world) != core::ReadError::None ||
            (!log.empty() && log.back().tick >= world.tickCount()) ||
            (!turns.sealed.empty() && (turns.sealed.front().tick <= world.tickCount() ||
                                       turns.sealed.back().tick > world.tickCount() + turns.sealedAhead))) {
            return {.status = SaveStatus::Corrupt, .save = std::nullopt, .world = std::nullopt};
        }
        return {.status = SaveStatus::Ok, .save = std::move(read.save), .world = std::move(world)};
    }

}
