#include <kr/core/binary_stream.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/command_codec.hpp>
#include <kr/sim/house.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

using kr::net::Intent;
using kr::net::Message;
using kr::net::TurnBundle;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::IssuedCommand;

namespace {

    std::vector<IssuedCommand> sampleCommands() {
        const EntityId<Group> group{.slot = 7, .generation = 3};
        return {
            {.hand = 0,
             .command = kr::sim::OrderGroupWalk{.group = group, .tile = {9, 8}, .direction = std::nullopt}},
            {.hand = 3, .command = kr::sim::PlaceHousePlan{.type = 13, .x = -1, .y = 40}},
            {.hand = 1, .command = kr::sim::OrderGroupHalt{.group = EntityId<Group>{}}},
        };
    }

    Intent sampleIntent() {
        return {.clientSeq = 41, .command = kr::sim::PlaceHousePlan{.type = 5, .x = 2, .y = 3}};
    }

    TurnBundle sampleBundle() {
        return {.key = 0x1'0000'0002ULL, .commands = sampleCommands(), .ackSeqs = {7, kr::net::kNoSeq, 9}};
    }

    // Not every command type has operator==, so equality is equality of the codec's bytes.
    std::vector<std::byte> wire(const IssuedCommand& issued) {
        return kr::sim::encodeCommands(std::span(&issued, 1));
    }

    std::vector<std::byte> bytesOf(const Message& message) {
        return kr::net::encodeMessage(message);
    }

}

TEST_CASE("an Intent survives a round trip without a hand", "[net]") {
    const Intent intent = sampleIntent();
    const auto decoded = kr::net::decodeMessage(bytesOf(intent));
    REQUIRE(decoded.has_value());
    const auto* back = std::get_if<Intent>(&*decoded);
    REQUIRE(back != nullptr);
    CHECK(back->clientSeq == intent.clientSeq);
    CHECK(wire({.hand = kr::sim::kNoHand, .command = back->command}) ==
          wire({.hand = kr::sim::kNoHand, .command = intent.command}));
}

TEST_CASE("a TurnBundle survives a round trip with hands and acks", "[net]") {
    const TurnBundle bundle = sampleBundle();
    const auto decoded = kr::net::decodeMessage(bytesOf(bundle));
    REQUIRE(decoded.has_value());
    const auto* back = std::get_if<TurnBundle>(&*decoded);
    REQUIRE(back != nullptr);
    CHECK(back->key == bundle.key);
    CHECK(back->ackSeqs == bundle.ackSeqs);
    REQUIRE(back->commands.size() == bundle.commands.size());
    for (std::size_t i = 0; i < bundle.commands.size(); ++i) {
        CHECK(back->commands[i].hand == bundle.commands[i].hand);
        CHECK(wire(back->commands[i]) == wire(bundle.commands[i]));
    }
}

TEST_CASE("a bundle command with a hand beyond the players is refused unless it is kNoHand", "[net]") {
    TurnBundle bundle = sampleBundle();
    bundle.commands[1].hand = kr::sim::kMaxPlayers;
    CHECK_FALSE(kr::net::decodeMessage(bytesOf(bundle)).has_value());
    bundle.commands[1].hand = 200;
    CHECK_FALSE(kr::net::decodeMessage(bytesOf(bundle)).has_value());
    bundle.commands[1].hand = kr::sim::kMaxPlayers - 1;
    CHECK(kr::net::decodeMessage(bytesOf(bundle)).has_value());
    bundle.commands[1].hand = kr::sim::kNoHand;
    CHECK(kr::net::decodeMessage(bytesOf(bundle)).has_value());
}

TEST_CASE("an empty TurnBundle round trips", "[net]") {
    const auto decoded =
        kr::net::decodeMessage(bytesOf(TurnBundle{.key = 12, .commands = {}, .ackSeqs = {}}));
    REQUIRE(decoded.has_value());
    const auto* back = std::get_if<TurnBundle>(&*decoded);
    REQUIRE(back != nullptr);
    CHECK(back->key == 12);
    CHECK(back->commands.empty());
    CHECK(back->ackSeqs.empty());
}

TEST_CASE("every strict prefix of a message is refused", "[net]") {
    for (const Message& message : {Message{sampleIntent()}, Message{sampleBundle()}, Message{TurnBundle{}}}) {
        const std::vector<std::byte> bytes = bytesOf(message);
        for (std::size_t length = 0; length < bytes.size(); ++length) {
            CHECK_FALSE(kr::net::decodeMessage(std::span(bytes).first(length)).has_value());
        }
    }
}

TEST_CASE("a trailing byte is refused", "[net]") {
    for (const Message& message : {Message{sampleIntent()}, Message{sampleBundle()}}) {
        std::vector<std::byte> bytes = bytesOf(message);
        bytes.push_back(std::byte{0});
        CHECK_FALSE(kr::net::decodeMessage(bytes).has_value());
    }
}

TEST_CASE("a wrong version or an unknown kind is refused", "[net]") {
    std::vector<std::byte> bytes = bytesOf(sampleIntent());
    bytes[0] = std::byte{kr::net::kProtocolVersion + 1};
    CHECK_FALSE(kr::net::decodeMessage(bytes).has_value());
    bytes[0] = std::byte{kr::net::kProtocolVersion};
    bytes[1] = std::byte{17};
    CHECK_FALSE(kr::net::decodeMessage(bytes).has_value());
    bytes[1] = std::byte{255};
    CHECK_FALSE(kr::net::decodeMessage(bytes).has_value());
}

TEST_CASE("an Intent must hold exactly one command", "[net]") {
    // Hand-built wire form: version, kind 0, clientSeq, then a length-prefixed command block.
    const auto intentWith = [](std::span<const IssuedCommand> commands) {
        kr::core::BinaryWriter writer;
        writer.writeU8(kr::net::kProtocolVersion);
        writer.writeU8(0);
        writer.writeU32(1);
        writer.writeBytes(kr::sim::encodeCommands(commands));
        return writer.takeBuffer();
    };
    const std::vector<IssuedCommand> commands = sampleCommands();
    CHECK_FALSE(kr::net::decodeMessage(intentWith({})).has_value());
    CHECK_FALSE(kr::net::decodeMessage(intentWith(std::span(commands).first(2))).has_value());
    CHECK(kr::net::decodeMessage(intentWith(std::span(commands).first(1))).has_value());
}

TEST_CASE("a bundle whose ack count differs from its command count is refused", "[net]") {
    const std::vector<IssuedCommand> commands = sampleCommands();
    kr::core::BinaryWriter writer;
    writer.writeU8(kr::net::kProtocolVersion);
    writer.writeU8(1);
    writer.writeU64(4);
    writer.writeBytes(kr::sim::encodeCommands(commands));
    writer.writeU32(1);
    writer.writeU32(kr::net::kNoSeq);
    CHECK_FALSE(kr::net::decodeMessage(writer.buffer()).has_value());
}

TEST_CASE("an ack count larger than the input is refused without allocating it", "[net]") {
    kr::core::BinaryWriter writer;
    writer.writeU8(kr::net::kProtocolVersion);
    writer.writeU8(1);
    writer.writeU64(4);
    writer.writeBytes(kr::sim::encodeCommands({}));
    writer.writeU32(0xFFFFFFFFu);
    CHECK_FALSE(kr::net::decodeMessage(writer.buffer()).has_value());
}

namespace {

    using namespace kr::net;

    LobbyState sampleLobbyState() {
        LobbyState state{.version = 9,
                         .owner = 4,
                         .mapKey = "Maps/Test",
                         .mapHash = 0xABCDu,
                         .fightMode = true,
                         .fog = true,
                         .speedStep = 3,
                         .hostDoesSetup = true,
                         .randomizeTeamLocations = true,
                         .locked = true};
        state.slots.push_back({.kind = LobbySlotKind::Human,
                               .peer = 4,
                               .name = "Host",
                               .flag = 2,
                               .location = 1,
                               .team = 2,
                               .color = 5,
                               .ready = true});
        state.slots.push_back({.kind = LobbySlotKind::Human,
                               .peer = 7,
                               .name = "Guest",
                               .flag = 3,
                               .location = kRandomLocation,
                               .team = 0,
                               .color = 6,
                               .ready = false,
                               .mapBytesDone = 10,
                               .mapBytesTotal = 100});
        state.slots.push_back({.kind = LobbySlotKind::Closed});
        return state;
    }

    MatchStart sampleMatchStart() {
        MatchStart start{.mapKey = "Maps/Test",
                         .mapHash = 0xCAFE'F00Du,
                         .seed = 0x1'2345'6789ULL,
                         .fightMode = false,
                         .fog = true,
                         .owner = 4,
                         .startId = 0xFFFF'FFFFu,
                         .inputDelay = kMaxInputDelay,
                         .speedTenths = kMaxSpeedTenths};
        start.slots.push_back({.kind = LobbySlotKind::Human,
                               .location = 2,
                               .team = 1,
                               .color = 4,
                               .peer = 4,
                               .hand = 0,
                               .name = "Host"});
        start.slots.push_back(
            {.kind = LobbySlotKind::Open, .location = 0, .team = 0, .color = 1, .peer = 0, .hand = 1});
        return start;
    }

    MatchSnapshot sampleSnapshot() {
        return {.startId = 5,
                .rulesFingerprint = 0x1234'5678'9ABC'DEF0ULL,
                .worldVersion = 0x0102'0304u,
                .inputDelay = 6,
                .mapKey = "Maps/Test",
                .mapHash = 0xCAFE'F00Du,
                .mode = 1,
                .hands = {{.color = 0xFF0000u, .tileX = 10, .tileY = -3}, {.color = 0x00FF00u}},
                .stateHash = 0xDEAD'BEEF'0000'0001ULL,
                .world = {std::byte{1}, std::byte{2}, std::byte{3}}};
    }

    LobbyState savedLobbyState() {
        LobbyState state = sampleLobbyState();
        state.saveName = std::string(kMaxLobbyText, 's');
        state.saveTick = 0x1'0000'0002ULL;
        for (std::uint8_t hand = 0; hand < kr::sim::kMaxPlayers; ++hand) {
            state.savedHands.push_back(
                {.hand = hand,
                 .location = static_cast<std::uint8_t>(kr::sim::kMaxPlayers - 1 - hand),
                 .name = std::string(kMaxLobbyText, 'h')});
        }
        state.savedHands.back().team = kMaxLobbyTeam;
        state.savedHands.back().color = kMaxLobbyColor;
        state.savedHands.back().inMatch = true;
        for (std::size_t i = 0; i < kMaxOfferedSaves; ++i) {
            const std::string prefix = std::to_string(i);
            state.offeredSaves.push_back(prefix + std::string(kMaxLobbyText - prefix.size(), 'o'));
        }
        return state;
    }

    std::vector<Message> lobbyMessages() {
        MatchStart lowest = sampleMatchStart();
        lowest.inputDelay = kMinInputDelay;
        lowest.speedTenths = kMinSpeedTenths;
        return {LobbyJoin{.name = "Guest", .flag = 8},
                LobbyJoin{.name = "Guest",
                          .flag = 8,
                          .label = "r1234",
                          .rulesFingerprint = 0xFEED'FACE'0123'4567ULL,
                          .password = "secret"},
                LobbyRequest{.kind = LobbyRequestKind::SetPassword, .text = "secret"},
                PasswordRequired{},
                JoinRefused{.reason = JoinRefusedReason::WrongVersion, .hostLabel = "r1234"},
                JoinRefused{.reason = JoinRefusedReason::NameTaken},
                sampleSnapshot(),
                MatchSnapshot{},
                MatchLoaded{.startId = 5},
                StartFailed{.startId = 5, .reason = StartFailedReason::StateHash},
                StartAborted{
                    .row = 2, .reason = StartAbortedReason::PeerFailed, .failure = StartFailedReason::Decode},
                MatchBegin{},
                TickDone{.ticks = 0x1'0000'0001ULL},
                JoinAccepted{.peer = 3, .rejoinKey = 1},
                lowest,
                LobbyRequest{.kind = LobbyRequestKind::SetMap, .row = 0, .value = 77, .text = "Maps/Other"},
                LobbyRequest{.kind = LobbyRequestKind::Start},
                LobbyRequest{.kind = LobbyRequestKind::MapMissing, .value = 786432},
                LobbyRequest{.kind = LobbyRequestKind::MapProgress, .value = 3072},
                LobbyRequest{.kind = LobbyRequestKind::SetFlags, .value = 3},
                LobbyRequest{.kind = LobbyRequestKind::SetSave, .text = "Saved match"},
                LobbyChatPost{.mode = LobbyChatMode::Whisper, .target = 2, .text = "hello"},
                LobbyStateMsg{.state = sampleLobbyState()},
                LobbyStateMsg{},
                LobbyChatLine{.senderRow = 1, .mode = LobbyChatMode::Team, .text = "go"},
                LobbyChatLine{.senderRow = 1, .mode = LobbyChatMode::Whisper, .text = "psst", .target = 3},
                sampleMatchStart(),
                MatchStart{}};
    }

    // A snapshot whose world length prefix claims `declared` bytes while `actual` follow it.
    std::vector<std::byte> snapshotWithWorldLength(std::uint32_t declared, std::size_t actual) {
        kr::core::BinaryWriter writer;
        writer.writeU8(kProtocolVersion);
        writer.writeU8(10);
        writer.writeU32(1);
        writer.writeU64(0);
        writer.writeU32(0);
        writer.writeU8(0);
        writer.writeString("");
        writer.writeU32(0);
        writer.writeU8(0);
        writer.writeU8(0);
        writer.writeU64(0);
        writer.writeU32(declared);
        std::vector<std::byte> bytes = writer.takeBuffer();
        bytes.resize(bytes.size() + actual + 2 * sizeof(std::uint64_t) + sizeof(std::uint32_t));
        return bytes;
    }

    // A lobby state with `count` empty rows, built by hand so the count can exceed the bound.
    std::vector<std::byte> stateWithSlotCount(std::uint8_t count) {
        kr::core::BinaryWriter writer;
        writer.writeU8(kProtocolVersion);
        writer.writeU8(5);
        writer.writeU32(1);
        writer.writeU32(0);
        writer.writeString("");
        writer.writeU32(0);
        writer.writeBool(false);
        writer.writeBool(false);
        writer.writeU8(0);
        writer.writeBool(false);
        writer.writeBool(false);
        writer.writeBool(false);
        writer.writeBool(false);
        writer.writeU8(count);
        for (std::uint8_t i = 0; i < count; ++i) {
            writer.writeU8(0);
            writer.writeU32(0);
            writer.writeString("");
            writer.writeU32(0);
            writer.writeU8(0);
            writer.writeU8(0);
            writer.writeU8(0);
            writer.writeBool(false);
            writer.writeU32(0);
            writer.writeU32(0);
        }
        writer.writeString("");
        writer.writeU64(0);
        writer.writeU8(0);
        writer.writeU8(0);
        return writer.takeBuffer();
    }

}

TEST_CASE("every lobby message survives a round trip byte for byte", "[net]") {
    for (const Message& message : lobbyMessages()) {
        const std::vector<std::byte> bytes = bytesOf(message);
        const auto decoded = decodeMessage(bytes);
        REQUIRE(decoded.has_value());
        CHECK(decoded->index() == message.index());
        CHECK(bytesOf(*decoded) == bytes);
    }
}

TEST_CASE("lobby fields keep their values through a round trip", "[net]") {
    const auto state = decodeMessage(bytesOf(LobbyStateMsg{.state = sampleLobbyState()}));
    REQUIRE(state.has_value());
    const LobbyState& back = std::get<LobbyStateMsg>(*state).state;
    REQUIRE(back.slots.size() == 3);
    CHECK(back.version == 9);
    CHECK(back.owner == 4);
    CHECK(back.mapKey == "Maps/Test");
    CHECK(back.hostDoesSetup);
    CHECK(back.randomizeTeamLocations);
    CHECK(back.slots[1].name == "Guest");
    CHECK(back.slots[1].location == kRandomLocation);
    CHECK(back.slots[1].mapBytesTotal == 100);
    CHECK(back.slots[2].kind == LobbySlotKind::Closed);

    const auto start = decodeMessage(bytesOf(sampleMatchStart()));
    REQUIRE(start.has_value());
    const auto& backStart = std::get<MatchStart>(*start);
    CHECK(backStart.mapHash == 0xCAFE'F00Du);
    CHECK(backStart.seed == 0x1'2345'6789ULL);
    REQUIRE(backStart.slots.size() == 2);
    CHECK(backStart.slots[0].peer == 4);
}

TEST_CASE("lobby save requests and lobby save fields round trip at their bounds", "[net]") {
    const LobbyState state = savedLobbyState();
    const auto request =
        decodeMessage(bytesOf(LobbyRequest{.kind = LobbyRequestKind::SetSave, .text = state.saveName}));
    REQUIRE(request.has_value());
    CHECK(std::get<LobbyRequest>(*request).kind == LobbyRequestKind::SetSave);
    CHECK(std::get<LobbyRequest>(*request).text == state.saveName);

    const auto decoded = decodeMessage(bytesOf(LobbyStateMsg{.state = state}));
    REQUIRE(decoded.has_value());
    const LobbyState& back = std::get<LobbyStateMsg>(*decoded).state;
    CHECK(back.saveName == state.saveName);
    CHECK(back.saveTick == state.saveTick);
    CHECK(back.offeredSaves == state.offeredSaves);
    REQUIRE(back.savedHands.size() == kr::sim::kMaxPlayers);
    for (std::size_t i = 0; i < back.savedHands.size(); ++i) {
        const auto& expected = state.savedHands[i];
        const auto& hand = back.savedHands[i];
        CHECK(hand.hand == expected.hand);
        CHECK(hand.location == expected.location);
        CHECK(hand.name == expected.name);
        CHECK(hand.team == expected.team);
        CHECK(hand.color == expected.color);
        CHECK(hand.inMatch == expected.inMatch);
    }
}

TEST_CASE("lobby save lists over their bounds are refused", "[net]") {
    LobbyState state = savedLobbyState();
    SECTION("too many saved hands") {
        state.savedHands.push_back({});
    }
    SECTION("too many offered saves") {
        state.offeredSaves.push_back("one more");
    }
    SECTION("save name too long") {
        state.saveName.push_back('x');
    }
    SECTION("saved owner name too long") {
        state.savedHands.back().name.push_back('x');
    }
    SECTION("offered save name too long") {
        state.offeredSaves.back().push_back('x');
    }
    SECTION("saved hand id out of range") {
        state.savedHands.back().hand = kr::sim::kMaxPlayers;
    }
    SECTION("saved map location out of range") {
        state.savedHands.back().location = kr::sim::kMaxPlayers;
    }
    CHECK_FALSE(decodeMessage(bytesOf(LobbyStateMsg{.state = state})).has_value());
}

TEST_CASE("every strict prefix and a trailing byte of a lobby message are refused", "[net]") {
    for (const Message& message : lobbyMessages()) {
        std::vector<std::byte> bytes = bytesOf(message);
        for (std::size_t length = 0; length < bytes.size(); ++length) {
            CHECK_FALSE(decodeMessage(std::span(bytes).first(length)).has_value());
        }
        bytes.push_back(std::byte{0});
        CHECK_FALSE(decodeMessage(bytes).has_value());
    }
}

TEST_CASE("a lobby slot list at the bound decodes and one over it is refused", "[net]") {
    CHECK(decodeMessage(stateWithSlotCount(kMaxLobbySlots)).has_value());
    CHECK_FALSE(decodeMessage(stateWithSlotCount(kMaxLobbySlots + 1)).has_value());
    CHECK_FALSE(decodeMessage(stateWithSlotCount(255)).has_value());

    MatchStart start;
    start.slots.resize(kMaxLobbySlots + 1);
    CHECK_FALSE(decodeMessage(bytesOf(start)).has_value());
    start.slots.resize(kMaxLobbySlots);
    CHECK(decodeMessage(bytesOf(start)).has_value());
}

TEST_CASE("a lobby text over the bound is refused", "[net]") {
    const std::string longest(kMaxLobbyText, 'x');
    CHECK(decodeMessage(bytesOf(LobbyChatPost{.text = longest})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(LobbyChatPost{.text = longest + "x"})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(LobbyJoin{.name = longest + "x"})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(LobbyChatLine{.text = longest + "x"})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(LobbyRequest{.text = longest + "x"})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(MatchStart{.mapKey = longest + "x"})).has_value());
    LobbyState state = sampleLobbyState();
    state.slots[0].name = longest + "x";
    CHECK_FALSE(decodeMessage(bytesOf(LobbyStateMsg{.state = state})).has_value());
}

TEST_CASE("a lobby enum or a team or colour out of range is refused", "[net]") {
    CHECK_FALSE(decodeMessage(bytesOf(LobbyRequest{.kind = static_cast<LobbyRequestKind>(17)})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(LobbyChatPost{.mode = static_cast<LobbyChatMode>(4)})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(LobbyChatLine{.mode = static_cast<LobbyChatMode>(4)})).has_value());

    LobbyState state = sampleLobbyState();
    state.slots[0].kind = static_cast<LobbySlotKind>(3);
    CHECK_FALSE(decodeMessage(bytesOf(LobbyStateMsg{.state = state})).has_value());
    state = sampleLobbyState();
    state.slots[0].team = kMaxLobbyTeam + 1;
    CHECK_FALSE(decodeMessage(bytesOf(LobbyStateMsg{.state = state})).has_value());
    state = sampleLobbyState();
    state.slots[0].color = kMaxLobbyColor + 1;
    CHECK_FALSE(decodeMessage(bytesOf(LobbyStateMsg{.state = state})).has_value());
    // The last of the original's 26 multiplayer colours is on the wire.
    state.slots[0].color = 26;
    CHECK(decodeMessage(bytesOf(LobbyStateMsg{.state = state})).has_value());

    MatchStart start = sampleMatchStart();
    start.slots[0].team = kMaxLobbyTeam + 1;
    CHECK_FALSE(decodeMessage(bytesOf(start)).has_value());
    start = sampleMatchStart();
    start.slots[0].kind = static_cast<LobbySlotKind>(3);
    CHECK_FALSE(decodeMessage(bytesOf(start)).has_value());
}

TEST_CASE("a speed step, location, hand or sender row out of range is refused", "[net]") {
    LobbyState state = sampleLobbyState();
    state.speedStep = kMaxLobbySpeedStep;
    CHECK(decodeMessage(bytesOf(LobbyStateMsg{.state = state})).has_value());
    state.speedStep = kMaxLobbySpeedStep + 1;
    CHECK_FALSE(decodeMessage(bytesOf(LobbyStateMsg{.state = state})).has_value());
    state = sampleLobbyState();
    state.slots[0].location = kr::sim::kMaxPlayers;
    CHECK_FALSE(decodeMessage(bytesOf(LobbyStateMsg{.state = state})).has_value());
    state.slots[0].location = kr::sim::kMaxPlayers - 1;
    CHECK(decodeMessage(bytesOf(LobbyStateMsg{.state = state})).has_value());

    MatchStart start = sampleMatchStart();
    start.slots[0].hand = kr::sim::kMaxPlayers;
    CHECK_FALSE(decodeMessage(bytesOf(start)).has_value());
    start = sampleMatchStart();
    start.slots[0].location = kr::sim::kMaxPlayers;
    CHECK_FALSE(decodeMessage(bytesOf(start)).has_value());
    start = sampleMatchStart();
    start.slots[0].location = kRandomLocation; // a started match has every location resolved
    CHECK_FALSE(decodeMessage(bytesOf(start)).has_value());

    constexpr auto lastRow = static_cast<std::uint8_t>(kMaxLobbySlots - 1);
    CHECK(decodeMessage(bytesOf(LobbyChatLine{.senderRow = lastRow})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(LobbyChatLine{.senderRow = lastRow + 1})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(LobbyChatLine{.senderRow = 255})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(LobbyChatLine{.target = lastRow + 1})).has_value());
}

TEST_CASE("a message of another protocol version is refused", "[net]") {
    std::vector<std::byte> bytes = bytesOf(sampleMatchStart());
    bytes[0] = std::byte{kProtocolVersion - 1};
    CHECK_FALSE(decodeMessage(bytes).has_value());
}

TEST_CASE("Intent and TurnBundle keep their wire kinds beside the lobby kinds", "[net]") {
    CHECK(bytesOf(sampleIntent())[1] == std::byte{0});
    CHECK(bytesOf(sampleBundle())[1] == std::byte{1});
}

TEST_CASE("the v4 messages keep their wire kinds", "[net]") {
    CHECK(bytesOf(PasswordRequired{})[1] == std::byte{8});
    CHECK(bytesOf(JoinRefused{})[1] == std::byte{9});
    CHECK(bytesOf(MatchSnapshot{})[1] == std::byte{10});
    CHECK(bytesOf(MatchLoaded{})[1] == std::byte{11});
    CHECK(bytesOf(StartFailed{})[1] == std::byte{12});
    CHECK(bytesOf(StartAborted{})[1] == std::byte{13});
    CHECK(bytesOf(MatchBegin{})[1] == std::byte{14});
    CHECK(bytesOf(TickDone{})[1] == std::byte{15});
    CHECK(bytesOf(JoinAccepted{})[1] == std::byte{16});
    CHECK(bytesOf(StateHash{})[1] == std::byte{17});
    CHECK(bytesOf(DesyncNotice{})[1] == std::byte{18});
    CHECK(bytesOf(Waiting{})[1] == std::byte{19});
    CHECK(bytesOf(GameSpeed{})[1] == std::byte{20});
    CHECK(bytesOf(Rejoin{})[1] == std::byte{21});
    CHECK(bytesOf(RejoinAccepted{})[1] == std::byte{22});
    CHECK(bytesOf(RejoinRefused{})[1] == std::byte{23});
    CHECK(bytesOf(PeerStatus{})[1] == std::byte{24});
    CHECK(bytesOf(DropRequest{})[1] == std::byte{25});
    CHECK(bytesOf(VoteReturn{})[1] == std::byte{26});
    CHECK(bytesOf(VoteState{})[1] == std::byte{27});
    CHECK(bytesOf(ReturnToLobby{})[1] == std::byte{28});
    CHECK(bytesOf(MapFetch{})[1] == std::byte{29});
    CHECK(bytesOf(MapOffer{})[1] == std::byte{30});
    CHECK(bytesOf(MapChunk{})[1] == std::byte{31});
    CHECK(bytesOf(MapAbort{})[1] == std::byte{32});
    CHECK(kProtocolVersion == 21);
}

TEST_CASE("GameSpeed round trips 1..255 and refuses zero and a wrong length", "[net]") {
    for (const std::uint8_t tenths : {std::uint8_t{1}, std::uint8_t{100}, std::uint8_t{255}}) {
        const auto decoded = decodeMessage(bytesOf(GameSpeed{.tenths = tenths}));
        REQUIRE(decoded.has_value());
        const auto* speed = std::get_if<GameSpeed>(&*decoded);
        REQUIRE(speed != nullptr);
        CHECK(speed->tenths == tenths);
    }
    CHECK_FALSE(decodeMessage(bytesOf(GameSpeed{.tenths = 0})).has_value());
    std::vector<std::byte> bytes = bytesOf(GameSpeed{.tenths = 15});
    bytes.push_back(std::byte{0});
    CHECK_FALSE(decodeMessage(bytes).has_value());
    bytes.resize(bytes.size() - 2);
    CHECK_FALSE(decodeMessage(bytes).has_value());
}

TEST_CASE("Waiting round trips its hands and refuses a bad hand or count", "[net]") {
    for (const std::vector<std::uint8_t>& hands :
         {std::vector<std::uint8_t>{}, std::vector<std::uint8_t>{2, 0}}) {
        const auto decoded = decodeMessage(bytesOf(Waiting{.hands = hands}));
        REQUIRE(decoded.has_value());
        const auto* waiting = std::get_if<Waiting>(&*decoded);
        REQUIRE(waiting != nullptr);
        CHECK(waiting->hands == hands);
    }
    CHECK_FALSE(decodeMessage(bytesOf(Waiting{.hands = {static_cast<std::uint8_t>(kr::sim::kMaxPlayers)}}))
                    .has_value());
    CHECK_FALSE(
        decodeMessage(bytesOf(Waiting{.hands = std::vector<std::uint8_t>(kr::sim::kMaxPlayers + 1, 0)}))
            .has_value());
    std::vector<std::byte> bytes = bytesOf(Waiting{.hands = {1}});
    bytes.push_back(std::byte{0});
    CHECK_FALSE(decodeMessage(bytes).has_value());
    bytes.resize(bytes.size() - 2);
    CHECK_FALSE(decodeMessage(bytes).has_value());
}

TEST_CASE("StateHash and DesyncNotice round trip and refuse a short or long body", "[net]") {
    const auto hash = decodeMessage(bytesOf(StateHash{.ticks = 0x0102'0304'0506'0708, .hash = ~0ULL - 5}));
    REQUIRE(hash.has_value());
    const auto* state = std::get_if<StateHash>(&*hash);
    REQUIRE(state != nullptr);
    CHECK(state->ticks == 0x0102'0304'0506'0708);
    CHECK(state->hash == ~0ULL - 5);

    const auto notice = decodeMessage(
        bytesOf(DesyncNotice{.ticks = 90, .hostHash = 11, .peer = 0x0A0B'0C0D, .peerHash = 22}));
    REQUIRE(notice.has_value());
    const auto* desync = std::get_if<DesyncNotice>(&*notice);
    REQUIRE(desync != nullptr);
    CHECK(desync->ticks == 90);
    CHECK(desync->hostHash == 11);
    CHECK(desync->peer == 0x0A0B'0C0D);
    CHECK(desync->peerHash == 22);

    for (const Message& message :
         {Message{StateHash{.ticks = 1, .hash = 2}},
          Message{DesyncNotice{.ticks = 1, .hostHash = 2, .peer = 3, .peerHash = 4}}}) {
        const std::vector<std::byte> bytes = bytesOf(message);
        for (std::size_t length = 0; length < bytes.size(); ++length) {
            CHECK_FALSE(decodeMessage(std::span(bytes).first(length)).has_value());
        }
        std::vector<std::byte> longer = bytes;
        longer.push_back(std::byte{0});
        CHECK_FALSE(decodeMessage(longer).has_value());
    }
}

TEST_CASE("JoinAccepted round trips its peer id and key and refuses an invalid body", "[net]") {
    constexpr std::uint64_t key = 0x0123'4567'89AB'CDEF;
    const auto decoded = decodeMessage(bytesOf(JoinAccepted{.peer = 0x0102'0304, .rejoinKey = key}));
    REQUIRE(decoded.has_value());
    const auto* accepted = std::get_if<JoinAccepted>(&*decoded);
    REQUIRE(accepted != nullptr);
    CHECK(accepted->peer == 0x0102'0304);
    CHECK(accepted->rejoinKey == key);

    CHECK_FALSE(decodeMessage(bytesOf(JoinAccepted{.peer = 7})).has_value());
    std::vector<std::byte> bytes = bytesOf(JoinAccepted{.peer = 7, .rejoinKey = key});
    bytes.push_back(std::byte{0});
    CHECK_FALSE(decodeMessage(bytes).has_value());
    bytes.resize(bytes.size() - 3);
    CHECK_FALSE(decodeMessage(bytes).has_value());
}

TEST_CASE("rejoin messages preserve fields and reject invalid framing, enums and hands", "[net]") {
    const auto roundTrip = []<class T>(const T& original) {
        auto bytes = bytesOf(original);
        const auto decoded = decodeMessage(bytes);
        REQUIRE(decoded.has_value());
        REQUIRE(std::holds_alternative<T>(*decoded));
        CHECK(bytesOf(*decoded) == bytes);
        bytes.push_back(std::byte{0});
        CHECK_FALSE(decodeMessage(bytes).has_value());
        bytes.resize(bytes.size() - 2);
        CHECK_FALSE(decodeMessage(bytes).has_value());
    };
    roundTrip(Rejoin{.rejoinKey = 0xAAAA'BBBB'CCCC'DDDD, .nextKey = 0x1'0000'0002});
    roundTrip(RejoinAccepted{.peer = 57, .lastIntentSeq = 258});
    roundTrip(RejoinAccepted{.peer = 65, .lastIntentSeq = kNoSeq});
    for (const auto reason :
         {RejoinRefusedReason::Dropped, RejoinRefusedReason::Unknown, RejoinRefusedReason::NotInMatch}) {
        roundTrip(RejoinRefused{.reason = reason});
    }
    for (const auto presence : {PeerPresence::Lost, PeerPresence::Returned, PeerPresence::Left}) {
        roundTrip(PeerStatus{.hand = 1, .status = presence, .owner = kr::sim::kNoHand});
    }
    roundTrip(PeerStatus{.hand = 1, .status = PeerPresence::Returned, .owner = 2});
    roundTrip(PeerStatus{.hand = 1, .status = PeerPresence::Left, .owner = 2, .dropped = true});
    roundTrip(DropRequest{.hand = kr::sim::kMaxPlayers - 1});
    CHECK_FALSE(decodeMessage(bytesOf(RejoinRefused{static_cast<RejoinRefusedReason>(3)})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(PeerStatus{.status = static_cast<PeerPresence>(3)})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(PeerStatus{.hand = kr::sim::kMaxPlayers})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(PeerStatus{.owner = kr::sim::kMaxPlayers})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(DropRequest{.hand = kr::sim::kNoHand})).has_value());

    roundTrip(VoteReturn{});
    for (const auto outcome : {VoteOutcome::Open, VoteOutcome::Passed, VoteOutcome::Failed}) {
        roundTrip(VoteState{.hand = 3, .needMore = 2, .outcome = outcome});
    }
    roundTrip(VoteState{.hand = kr::sim::kNoHand, .needMore = 0, .outcome = VoteOutcome::Failed});
    CHECK_FALSE(decodeMessage(bytesOf(VoteState{.outcome = static_cast<VoteOutcome>(3)})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(VoteState{.hand = kr::sim::kMaxPlayers})).has_value());

    roundTrip(ReturnToLobby{});
    roundTrip(ReturnToLobby{.saveName = std::string(kMaxLobbyText, 'p'), .tick = 0x1'0000'0002ULL});
    CHECK_FALSE(decodeMessage(bytesOf(ReturnToLobby{.saveName = std::string(kMaxLobbyText + 1, 'p')})));
}

TEST_CASE("v4 fields keep their values through a round trip", "[net]") {
    const auto join = decodeMessage(
        bytesOf(LobbyJoin{.name = "G", .label = "r1", .rulesFingerprint = 77, .password = "pw"}));
    REQUIRE(join.has_value());
    CHECK(std::get<LobbyJoin>(*join).label == "r1");
    CHECK(std::get<LobbyJoin>(*join).rulesFingerprint == 77);
    CHECK(std::get<LobbyJoin>(*join).password == "pw");

    const auto state = decodeMessage(bytesOf(LobbyStateMsg{.state = sampleLobbyState()}));
    REQUIRE(state.has_value());
    CHECK(std::get<LobbyStateMsg>(*state).state.locked);

    const auto start = decodeMessage(bytesOf(sampleMatchStart()));
    REQUIRE(start.has_value());
    const auto& backStart = std::get<MatchStart>(*start);
    CHECK(backStart.owner == 4);
    CHECK(backStart.startId == 0xFFFF'FFFFu);
    CHECK(backStart.inputDelay == kMaxInputDelay);
    CHECK(backStart.speedTenths == kMaxSpeedTenths);
    CHECK(backStart.slots[0].name == "Host");

    const auto snapshot = decodeMessage(bytesOf(sampleSnapshot()));
    REQUIRE(snapshot.has_value());
    const auto& backSnapshot = std::get<MatchSnapshot>(*snapshot);
    CHECK(backSnapshot.worldVersion == 0x0102'0304u);
    CHECK(backSnapshot.inputDelay == 6);
    CHECK(backSnapshot.hands.size() == 2);
    CHECK(backSnapshot.hands[0].tileY == -3);
    CHECK(backSnapshot.stateHash == 0xDEAD'BEEF'0000'0001ULL);
    CHECK(backSnapshot.world == sampleSnapshot().world);

    const auto aborted = decodeMessage(bytesOf(StartAborted{
        .row = 2, .reason = StartAbortedReason::PeerFailed, .failure = StartFailedReason::Decode}));
    REQUIRE(aborted.has_value());
    CHECK(std::get<StartAborted>(*aborted).failure == StartFailedReason::Decode);
}

TEST_CASE("a MatchStart input delay or speed outside its range is refused", "[net]") {
    MatchStart start = sampleMatchStart();
    for (const std::uint8_t delay : {std::uint8_t{1}, kMinInputDelay, kMaxInputDelay}) {
        start.inputDelay = delay;
        CHECK(decodeMessage(bytesOf(start)).has_value());
    }
    for (const std::uint8_t delay : {static_cast<std::uint8_t>(kMaxInputDelay + 1), std::uint8_t{0}}) {
        start.inputDelay = delay;
        CHECK_FALSE(decodeMessage(bytesOf(start)).has_value());
    }
    start = sampleMatchStart();
    for (const std::uint8_t speed : {kMinSpeedTenths, kMaxSpeedTenths}) {
        start.speedTenths = speed;
        CHECK(decodeMessage(bytesOf(start)).has_value());
    }
    for (const std::uint8_t speed : {static_cast<std::uint8_t>(kMinSpeedTenths - 1),
                                     static_cast<std::uint8_t>(kMaxSpeedTenths + 1), std::uint8_t{0}}) {
        start.speedTenths = speed;
        CHECK_FALSE(decodeMessage(bytesOf(start)).has_value());
    }
}

TEST_CASE("a v4 enum, row or text out of range is refused", "[net]") {
    CHECK_FALSE(decodeMessage(bytesOf(JoinRefused{.reason = static_cast<JoinRefusedReason>(4)})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(StartFailed{.reason = static_cast<StartFailedReason>(5)})).has_value());
    CHECK_FALSE(
        decodeMessage(bytesOf(StartAborted{.reason = static_cast<StartAbortedReason>(2)})).has_value());
    CHECK_FALSE(
        decodeMessage(bytesOf(StartAborted{.failure = static_cast<StartFailedReason>(5)})).has_value());
    CHECK(decodeMessage(bytesOf(StartAborted{.row = kMaxLobbySlots - 1})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(StartAborted{.row = kMaxLobbySlots})).has_value());

    const std::string longest(kMaxLobbyText, 'x');
    CHECK(decodeMessage(bytesOf(JoinRefused{.hostLabel = longest})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(JoinRefused{.hostLabel = longest + "x"})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(LobbyJoin{.label = longest + "x"})).has_value());
    CHECK_FALSE(decodeMessage(bytesOf(LobbyJoin{.password = longest + "x"})).has_value());
    MatchStart start = sampleMatchStart();
    start.slots[0].name = longest + "x";
    CHECK_FALSE(decodeMessage(bytesOf(start)).has_value());
}

TEST_CASE("a snapshot over its hand or size bound is refused", "[net]") {
    MatchSnapshot snapshot = sampleSnapshot();
    snapshot.hands.resize(kr::sim::kMaxPlayers);
    CHECK(decodeMessage(bytesOf(snapshot)).has_value());
    snapshot.hands.resize(kr::sim::kMaxPlayers + 1);
    CHECK_FALSE(decodeMessage(bytesOf(snapshot)).has_value());

    // A declared length beyond the bytes present is refused before anything is allocated.
    CHECK(decodeMessage(snapshotWithWorldLength(4, 4)).has_value());
    CHECK_FALSE(decodeMessage(snapshotWithWorldLength(5, 4)).has_value());
    CHECK_FALSE(decodeMessage(snapshotWithWorldLength(0xFFFFFFFFu, 4)).has_value());

    MatchSnapshot atCap;
    atCap.world.resize(kMaxSnapshotBytes);
    CHECK(decodeMessage(bytesOf(atCap)).has_value());
    atCap.world.push_back(std::byte{0});
    CHECK_FALSE(decodeMessage(bytesOf(atCap)).has_value());
}

TEST_CASE("a saved MatchSnapshot carries consecutive sealed turns including empty ones", "[net][save]") {
    MatchSnapshot snapshot = sampleSnapshot();
    snapshot.tick = 0x1'0000'0002ULL;
    snapshot.firstKey = snapshot.tick + 1;
    snapshot.turns = {{.key = snapshot.tick + 1},
                      {.key = snapshot.tick + 2, .commands = {{.hand = 2, .command = kr::sim::Surrender{}}}}};
    const auto decoded = decodeMessage(bytesOf(snapshot));
    REQUIRE(decoded);
    const auto& back = std::get<MatchSnapshot>(*decoded);
    CHECK(back.tick == snapshot.tick);
    CHECK(back.firstKey == snapshot.tick + 1);
    REQUIRE(back.turns.size() == 2);
    CHECK(back.turns[0].key == snapshot.tick + 1);
    CHECK(back.turns[0].commands.empty());
    CHECK(back.turns[1].key == snapshot.tick + 2);
    REQUIRE(back.turns[1].commands.size() == 1);
    CHECK(back.turns[1].commands[0].hand == 2);
    CHECK(std::holds_alternative<kr::sim::Surrender>(back.turns[1].commands[0].command));

    SECTION("a gap") {
        ++snapshot.turns[1].key;
    }
    SECTION("a key at the saved tick") {
        snapshot.turns[0].key = snapshot.tick;
    }
    SECTION("turns on a start that waits from the saved tick") {
        snapshot.firstKey = snapshot.tick;
    }
    SECTION("a first key past the turn after the saved tick") {
        snapshot.firstKey = snapshot.tick + 2;
    }
    SECTION("too many turns") {
        for (std::size_t i = 2; i < kMaxSnapshotTurns; ++i) {
            snapshot.turns.push_back({.key = snapshot.tick + i + 1});
        }
        CHECK(decodeMessage(bytesOf(snapshot)).has_value());
        snapshot.turns.push_back({.key = snapshot.tick + kMaxSnapshotTurns + 1});
    }
    std::optional<std::uint32_t> failedStart;
    CHECK_FALSE(decodeMessage(bytesOf(snapshot), &failedStart).has_value());
    CHECK(failedStart == snapshot.startId);
}

TEST_CASE("the map download messages round trip and refuse what is out of bounds", "[net]") {
    const std::vector<std::byte> piece(kMaxMapChunkBytes, std::byte{7});
    const std::vector<Message> messages = {
        MapFetch{.mapHash = 9}, MapOffer{.transferId = 1, .mapHash = 9, .packedBytes = 100, .rawBytes = 300},
        MapChunk{.transferId = 1, .offset = 16, .bytes = piece},
        MapAbort{.transferId = 0, .reason = MapAbortReason::Unavailable}};
    for (const Message& message : messages) {
        const std::vector<std::byte> bytes = bytesOf(message);
        const auto decoded = decodeMessage(bytes);
        REQUIRE(decoded.has_value());
        CHECK(decoded->index() == message.index());
        CHECK(bytesOf(*decoded) == bytes);
        CHECK_FALSE(decodeMessage({bytes.data(), bytes.size() - 1}).has_value());
        std::vector<std::byte> longer = bytes;
        longer.push_back(std::byte{0});
        CHECK_FALSE(decodeMessage(longer).has_value());
    }

    const auto refused = [](const Message& message) { return !decodeMessage(bytesOf(message)).has_value(); };
    constexpr auto packed = static_cast<std::uint32_t>(kMaxMapPackedBytes);
    constexpr auto raw = static_cast<std::uint32_t>(kMaxMapRawBytes);
    CHECK(refused(MapOffer{.transferId = 0, .mapHash = 9, .packedBytes = 1, .rawBytes = 1}));
    CHECK(refused(MapOffer{.transferId = 1, .mapHash = 9, .packedBytes = 0, .rawBytes = 1}));
    CHECK(refused(MapOffer{.transferId = 1, .mapHash = 9, .packedBytes = packed + 1, .rawBytes = 1}));
    CHECK(refused(MapOffer{.transferId = 1, .mapHash = 9, .packedBytes = 1, .rawBytes = 0}));
    CHECK(refused(MapOffer{.transferId = 1, .mapHash = 9, .packedBytes = 1, .rawBytes = raw + 1}));
    CHECK(refused(MapChunk{.transferId = 0, .offset = 0, .bytes = piece}));
    CHECK(refused(MapChunk{.transferId = 1, .offset = 0, .bytes = {}}));
    CHECK(refused(
        MapChunk{.transferId = 1, .offset = 0, .bytes = std::vector<std::byte>(kMaxMapChunkBytes + 1)}));
    CHECK(refused(MapChunk{.transferId = 1, .offset = 0xFFFF'FFFFU, .bytes = piece}));
    std::vector<std::byte> abort = bytesOf(MapAbort{});
    abort.back() = std::byte{3}; // no such reason
    CHECK_FALSE(decodeMessage(abort).has_value());
}
