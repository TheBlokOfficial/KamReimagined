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
    bytes[1] = std::byte{8};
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
                         .randomizeTeamLocations = true};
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
                         .fog = true};
        start.slots.push_back(
            {.kind = LobbySlotKind::Human, .location = 2, .team = 1, .color = 4, .peer = 4, .hand = 0});
        start.slots.push_back(
            {.kind = LobbySlotKind::Open, .location = 0, .team = 0, .color = 1, .peer = 0, .hand = 1});
        return start;
    }

    std::vector<Message> lobbyMessages() {
        return {LobbyJoin{.name = "Guest", .flag = 8},
                LobbyRequest{.kind = LobbyRequestKind::SetMap, .row = 0, .value = 77, .text = "Maps/Other"},
                LobbyRequest{.kind = LobbyRequestKind::Start},
                LobbyRequest{.kind = LobbyRequestKind::MapMissing, .value = 786432},
                LobbyRequest{.kind = LobbyRequestKind::MapProgress, .value = 3072},
                LobbyRequest{.kind = LobbyRequestKind::SetFlags, .value = 3},
                LobbyChatPost{.mode = LobbyChatMode::Whisper, .target = 2, .text = "hello"},
                LobbyStateMsg{.state = sampleLobbyState()},
                LobbyStateMsg{},
                LobbyChatLine{.senderRow = 1, .mode = LobbyChatMode::Team, .text = "go"},
                sampleMatchStart(),
                MatchStart{}};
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
    CHECK_FALSE(decodeMessage(bytesOf(LobbyRequest{.kind = static_cast<LobbyRequestKind>(15)})).has_value());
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
