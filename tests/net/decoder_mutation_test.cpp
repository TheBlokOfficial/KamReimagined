#include <kr/net/beacon_codec.hpp>
#include <kr/net/lan_details.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace {

    using namespace kr::net;

    // A small fixed-seed generator, so a failing mutation repeats.
    class Mutator {
    public:
        explicit Mutator(std::uint64_t seed) : m_state(seed) {}

        std::uint64_t next() {
            m_state += 0x9E37'79B9'7F4A'7C15ULL;
            std::uint64_t z = m_state;
            z = (z ^ (z >> 30U)) * 0xBF58'476D'1CE4'E5B9ULL;
            z = (z ^ (z >> 27U)) * 0x94D0'49BB'1331'11EBULL;
            return z ^ (z >> 31U);
        }

        // One to three bytes replaced; now and then the input is cut short or padded.
        std::vector<std::byte> mutate(std::vector<std::byte> bytes) {
            const std::uint64_t flips = 1 + next() % 3;
            for (std::uint64_t i = 0; i < flips && !bytes.empty(); ++i) {
                bytes[next() % bytes.size()] = static_cast<std::byte>(next() & 0xFFU);
            }
            switch (next() % 8) {
            case 0:
                bytes.resize(next() % (bytes.size() + 1));
                break;
            case 1:
                bytes.push_back(static_cast<std::byte>(next() & 0xFFU));
                break;
            default:
                break;
            }
            return bytes;
        }

    private:
        std::uint64_t m_state;
    };

    constexpr int kRounds = 10000;

    // Mutates every sample `kRounds` times; whatever still decodes must encode back to the same bytes, so the
    // decoder accepts exactly one spelling of a message, and none of the mutations may crash it.
    void checkMutations(const std::vector<std::vector<std::byte>>& samples,
                        const std::function<bool(const std::vector<std::byte>&)>& roundTrips) {
        Mutator mutator(0xC0FFEE);
        for (const std::vector<std::byte>& sample : samples) {
            REQUIRE(roundTrips(sample));
            for (int round = 0; round < kRounds; ++round) {
                const std::vector<std::byte> mutated = mutator.mutate(sample);
                INFO("sample size " << sample.size() << " round " << round);
                REQUIRE(roundTrips(mutated));
            }
        }
    }

}

TEST_CASE("a mutated message either is refused or decodes to the same bytes it was sent as", "[net]") {
    LobbyState state;
    state.slots.resize(kMaxLobbySlots);
    state.slots[0] = LobbySlotState{.kind = LobbySlotKind::Human, .peer = 1, .name = "Owner"};
    const std::vector<Message> messages = {
        LobbyJoin{.name = "Guest", .flag = 8, .label = "r1", .rulesFingerprint = 77, .password = "pw"},
        LobbyRequest{.kind = LobbyRequestKind::SetMap, .row = 0, .value = 77, .text = "Maps/Other"},
        LobbyChatPost{.mode = LobbyChatMode::Whisper, .target = 2, .text = "hello"},
        LobbyChatLine{.senderRow = 1, .mode = LobbyChatMode::Team, .text = "go"},
        LobbyStateMsg{.state = state},
        MatchStart{},
        MatchSnapshot{},
        TickDone{.ticks = 0x1'0000'0001ULL},
        StateHash{.ticks = 10, .hash = 99},
        DesyncNotice{.ticks = 10, .hostHash = 1, .peer = 2, .peerHash = 3},
        JoinAccepted{.peer = 3, .rejoinKey = 1},
        Waiting{},
        GameSpeed{.tenths = 20},
        MapFetch{.mapHash = 9},
        MapOffer{.transferId = 1, .mapHash = 9, .packedBytes = 100, .rawBytes = 300},
        MapChunk{.transferId = 1, .offset = 16, .bytes = std::vector<std::byte>(32, std::byte{7})},
        MapAbort{.transferId = 1, .reason = MapAbortReason::MapChanged},
    };
    std::vector<std::vector<std::byte>> samples;
    for (const Message& message : messages) {
        samples.push_back(encodeMessage(message));
    }
    checkMutations(samples, [](const std::vector<std::byte>& bytes) {
        const auto decoded = decodeMessage(bytes);
        return !decoded || encodeMessage(*decoded) == bytes;
    });
}

TEST_CASE("a mutated beacon either is refused or decodes to the same bytes it was sent as", "[net]") {
    const BeaconSnapshot snapshot{BeaconState::Loading, 3, 8, true, "Lodz", 0x1234};
    checkMutations({encodeBeacon(0xaabbccdd, snapshot)}, [](const std::vector<std::byte>& bytes) {
        const auto decoded = decodeBeacon(bytes);
        // A beacon of another protocol version decodes on purpose, so the listener can tell it apart;
        // encoding always writes this build's version, so only the same version can come back byte for byte.
        return !decoded || decoded->protocolVersion != kProtocolVersion ||
               encodeBeacon(decoded->instanceId, decoded->snapshot) == bytes;
    });
}

TEST_CASE("a mutated LAN reply either is refused or decodes to the same bytes it was sent as", "[net]") {
    const LanRequest request{.instanceId = 5, .gamePort = 4000, .nonce = 0x1122'3344'5566'7788ULL};
    const LanDetails details{.mapName = "Maps/Two",
                             .speedStep = 3,
                             .players = {{.name = "Owner", .team = 1, .color = 2, .host = true, .flag = 1},
                                         {.name = "Guest", .team = 2, .color = 3, .host = false, .flag = 2}}};
    checkMutations({encodeLanReply(request, details)}, [](const std::vector<std::byte>& bytes) {
        const auto decoded = decodeLanReply(bytes);
        return !decoded || encodeLanReply(decoded->request, decoded->details) == bytes;
    });
}
