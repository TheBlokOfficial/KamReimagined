#include <kr/core/binary_stream.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/command_codec.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <optional>
#include <span>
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
    bytes[1] = std::byte{2};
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
