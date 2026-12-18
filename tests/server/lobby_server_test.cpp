#include <kr/core/logger.hpp>
#include <kr/net/enet_library.hpp>
#include <kr/net/enet_transport.hpp>
#include <kr/net/message.hpp>
#include <kr/server/lobby_server.hpp>
#include <kr/server/serve_options.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace {

    using namespace kr;

    class MemorySink final : public core::LogSink {
    public:
        explicit MemorySink(std::vector<std::string>& lines) : m_lines(lines) {}
        void write(std::string_view line) override { m_lines.emplace_back(line); }

    private:
        std::vector<std::string>& m_lines;
    };

    constexpr net::PeerId kServerAtClient = 100;

    // A game client: connects, joins once connected, keeps every decoded message and peer event.
    struct Client {
        std::unique_ptr<net::EnetTransport> link;
        net::LobbyJoin join;
        bool connected = false;
        bool disconnected = false;
        std::vector<net::Message> inbox;

        void service() {
            for (const net::Received& received : link->poll()) {
                if (received.kind == net::ReceivedKind::Connected) {
                    connected = true;
                    REQUIRE(link->send(kServerAtClient, net::encodeMessage(join)));
                } else if (received.kind == net::ReceivedKind::Disconnected) {
                    disconnected = true;
                } else if (auto message = net::decodeMessage(received.bytes)) {
                    inbox.push_back(std::move(*message));
                }
            }
        }

        template <typename T> const T* find() const {
            for (const net::Message& message : inbox) {
                if (const auto* found = std::get_if<T>(&message)) {
                    return found;
                }
            }
            return nullptr;
        }
    };

    // Steps the server and services the clients until `done` holds, at most ~3 s.
    template <typename Done> bool pump(server::LobbyServer& lobby, std::vector<Client*> clients, Done done) {
        for (std::uint64_t ms = 0; ms < 3000; ++ms) {
            lobby.step(ms);
            for (Client* client : clients) {
                client->service();
            }
            if (done()) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return false;
    }

    Client connectClient(const net::EnetLibrary& library, std::uint16_t port, std::string name,
                         std::uint64_t fingerprint) {
        Client client;
        client.link = net::EnetTransport::connect(library, kServerAtClient, "::1", port);
        REQUIRE(client.link != nullptr);
        client.join = {.name = std::move(name), .flag = 0, .label = "label", .rulesFingerprint = fingerprint};
        return client;
    }

    bool hasLine(const std::vector<std::string>& lines, std::string_view part) {
        return std::ranges::any_of(
            lines, [&](const std::string& line) { return line.find(part) != std::string::npos; });
    }

}

TEST_CASE("serve options keep the defaults and read every flag", "[server]") {
    server::ServeOptions defaults;
    defaults.dataDir = "data";
    defaults.mapsDir = "maps";
    defaults.logFile = "server.log";

    const server::ParsedServeOptions none = server::parseServeOptions({}, defaults);
    REQUIRE(none.options);
    CHECK(none.options->port == 56789);
    CHECK(none.options->mapsDir == "maps");

    const std::array<std::string_view, 8> all{"--port",     "1234", "--data-dir", "d",
                                              "--maps-dir", "m",    "--log",      "l.log"};
    const server::ParsedServeOptions parsed = server::parseServeOptions(all, defaults);
    REQUIRE(parsed.options);
    CHECK(parsed.options->port == 1234);
    CHECK(parsed.options->dataDir == "d");
    CHECK(parsed.options->mapsDir == "m");
    CHECK(parsed.options->logFile == "l.log");

    for (const std::string_view bad : {"0", "65536", "x", "12x", ""}) {
        const std::array<std::string_view, 2> args{"--port", bad};
        const server::ParsedServeOptions refused = server::parseServeOptions(args, defaults);
        CHECK_FALSE(refused.options);
        CHECK_FALSE(refused.error.empty());
    }
    const std::array<std::string_view, 1> missing{"--log"};
    CHECK_FALSE(server::parseServeOptions(missing, defaults).options);
    const std::array<std::string_view, 1> unknown{"--map"};
    CHECK_FALSE(server::parseServeOptions(unknown, defaults).error.empty());
    const std::array<std::string_view, 1> help{"--help"};
    CHECK(server::parseServeOptions(help, defaults).help);
}

TEST_CASE("the lobby server seats a matching client and refuses another build's data", "[server]") {
    net::EnetLibrary library;
    REQUIRE(library.ok());
    std::vector<std::string> lines;
    std::vector<std::unique_ptr<core::LogSink>> sinks;
    sinks.push_back(std::make_unique<MemorySink>(lines));
    core::Logger log(core::LogLevel::Info, std::move(sinks));

    server::LobbyServerSetup setup;
    setup.loopbackOnly = true;
    setup.policy = {.label = "label", .rulesFingerprint = 7, .playerBuild = false};
    auto lobby = server::LobbyServer::listen(library, std::move(setup), log);
    REQUIRE(lobby != nullptr);
    REQUIRE(lobby->port() != 0);

    SECTION("the owner joins and a client with other data files is refused") {
        Client owner = connectClient(library, lobby->port(), "Owner", 7);
        REQUIRE(pump(*lobby, {&owner}, [&] { return owner.find<net::LobbyStateMsg>() != nullptr; }));
        const auto* accepted = owner.find<net::JoinAccepted>();
        REQUIRE(accepted != nullptr);
        CHECK(accepted->peer == server::LobbyServer::kFirstPeer);
        CHECK(lobby->state().slots[0].name == "Owner");
        CHECK(hasLine(lines, "event=join peer=1 row=0 name=\"Owner\""));

        Client stranger = connectClient(library, lobby->port(), "Stranger", 8);
        REQUIRE(
            pump(*lobby, {&owner, &stranger}, [&] { return stranger.find<net::JoinRefused>() != nullptr; }));
        CHECK(stranger.find<net::JoinRefused>()->reason == net::JoinRefusedReason::DataFiles);
        CHECK(lobby->state().slots[1].kind == net::LobbySlotKind::Open);
    }

    SECTION("the owner itself goes through the check") {
        Client owner = connectClient(library, lobby->port(), "Owner", 8);
        REQUIRE(pump(*lobby, {&owner}, [&] { return owner.find<net::JoinRefused>() != nullptr; }));
        CHECK(owner.find<net::JoinRefused>()->reason == net::JoinRefusedReason::DataFiles);
        CHECK(lobby->state().slots[0].kind == net::LobbySlotKind::Open);
    }
}
