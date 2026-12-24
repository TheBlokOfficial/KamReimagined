#include <kr/content/command_loop.hpp>
#include <kr/content/map_catalog.hpp>
#include <kr/content/save_file.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/logger.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/net/beacon.hpp>
#include <kr/net/enet_library.hpp>
#include <kr/net/enet_transport.hpp>
#include <kr/net/message.hpp>
#include <kr/server/lobby_server.hpp>
#include <kr/server/serve_options.hpp>
#include <kr/server/server_match.hpp>
#include <kr/server/soak.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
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
        std::optional<net::Rejoin> rejoin;

        void service() {
            for (const net::Received& received : link->poll()) {
                if (received.kind == net::ReceivedKind::Connected) {
                    connected = true;
                    const net::Message hello = rejoin ? net::Message{*rejoin} : net::Message{join};
                    REQUIRE(link->send(kServerAtClient, net::encodeMessage(hello)));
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

        void loseLink() {
            link->disconnect(kServerAtClient,
                             net::packDisconnectData(net::DisconnectReason::TimedOut, net::kProtocolVersion));
        }
    };

    // Steps the server at the server clock `nowMs`, which moves `stepMs` per step, and services the clients
    // until `done` holds, at most `steps` steps of about 1 ms of real time each.
    template <typename Done>
    bool pumpSteps(server::LobbyServer& lobby, const std::vector<Client*>& clients, Done done,
                   std::uint64_t& nowMs, std::uint64_t steps, std::uint64_t stepMs) {
        for (std::uint64_t step = 0; step < steps; ++step, nowMs += stepMs) {
            lobby.step(nowMs);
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

    // Steps the server and services the clients until `done` holds, at most ~3 s.
    template <typename Done> bool pump(server::LobbyServer& lobby, std::vector<Client*> clients, Done done) {
        std::uint64_t nowMs = 0;
        return pumpSteps(lobby, clients, done, nowMs, 3000, 1);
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

    bool packsBuilt() {
        std::error_code error;
        return std::filesystem::is_regular_file(
            std::filesystem::path(KR_GAME_DATA_DIR) / "packs" / "manifest.json", error);
    }

    // A guest's side of the match over `client`: loads the start snapshot, then runs every tick whose turn
    // arrived, reporting TickDone after each and its state hash every 10 ticks, as the game's guest does.
    struct Guest {
        Client& client;
        const content::SimData& sim;
        std::uint64_t fingerprint = 0;
        std::uint32_t mapHash = 0;
        std::uint64_t stopAt = 0; // the guest runs no tick past this count
        std::size_t seen = 0;     // client.inbox messages handled so far
        std::optional<sim::World> world{};
        host::TurnInbox turns{0};
        bool begun = false;
        bool desync = false;
        std::map<std::uint64_t, std::uint64_t> hashes{}; // by tick count

        void send(const net::Message& message) const {
            REQUIRE(client.link->send(kServerAtClient, net::encodeMessage(message)));
        }

        void update() {
            for (; seen < client.inbox.size(); ++seen) {
                const net::Message& message = client.inbox[seen];
                if (const auto* snapshot = std::get_if<net::MatchSnapshot>(&message)) {
                    const std::optional<content::StartSnapshot> start = host::toStartSnapshot(*snapshot);
                    REQUIRE(start.has_value());
                    content::LoadStartSnapshotResult loaded =
                        content::loadStartSnapshot(*start, sim, fingerprint, mapHash);
                    REQUIRE(loaded.ok());
                    world = std::move(*loaded.world);
                    // The snapshot names the first turn to wait for, as the game's guest reads it; the turns
                    // sealed after a resumed world's tick come along.
                    turns = host::TurnInbox(snapshot->firstKey);
                    for (const net::SnapshotTurn& turn : snapshot->turns) {
                        REQUIRE(turns.push({.key = turn.key,
                                            .commands = turn.commands,
                                            .ackSeqs = std::vector(turn.commands.size(), net::kNoSeq)}));
                    }
                    send(net::MatchLoaded{.startId = snapshot->startId});
                } else if (std::holds_alternative<net::MatchBegin>(message)) {
                    begun = true;
                } else if (const auto* bundle = std::get_if<net::TurnBundle>(&message)) {
                    REQUIRE(turns.push(*bundle));
                } else if (std::holds_alternative<net::DesyncNotice>(message)) {
                    desync = true;
                }
            }
            while (begun && world && world->tickCount() < stopAt && turns.ready(world->tickCount())) {
                const content::CommandTick sources{
                    .preTick =
                        [&](sim::World& ticking) {
                            if (const auto due = turns.take(ticking.tickCount())) {
                                for (const sim::IssuedCommand& issued : due->commands) {
                                    ticking.enqueue(issued.hand, issued.command);
                                }
                            }
                        },
                    .log = nullptr,
                    .observe = {},
                    .controllers = {}};
                content::runCommandTick(*world, sources);
                const std::uint64_t ticks = world->tickCount();
                send(net::TickDone{.ticks = ticks});
                if (ticks % server::ServerMatch::kHashEveryTicks == 0) {
                    core::StateHasher hasher;
                    world->hashState(hasher);
                    hashes[ticks] = hasher.value();
                    send(net::StateHash{.ticks = ticks, .hash = hasher.value()});
                }
            }
        }
    };

}

TEST_CASE("serve options keep the defaults and read every flag", "[server]") {
    server::ServeOptions defaults;
    defaults.dataDir = "data";
    defaults.mapsDir = "maps";
    defaults.logFile = "server.log";

    const server::ParsedServeOptions none = server::parseServeOptions({}, defaults);
    REQUIRE(none.options);
    CHECK(none.options->port == 56789);
    CHECK(none.options->beacon);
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

    const std::array<std::string_view, 4> extra{"--name", "My room", "--max-players", "4"};
    const server::ParsedServeOptions named = server::parseServeOptions(extra, defaults);
    REQUIRE(named.options);
    CHECK(named.options->name == "My room");
    CHECK(named.options->maxPlayers == 4);
    for (const std::string_view bad : {"0", "13", "x"}) {
        const std::array<std::string_view, 2> args{"--max-players", bad};
        CHECK_FALSE(server::parseServeOptions(args, defaults).options);
    }
    const std::array<std::string_view, 3> other{"--port", "1", "--config"};
    CHECK_FALSE(server::parseServeOptions(other, defaults).options);
    const std::array<std::string_view, 2> config{"--config", "a.cfg"};
    CHECK(server::findConfigPath(config) == "a.cfg");
}

TEST_CASE("the serve config file is key=value, flags override it and mistakes are named", "[server]") {
    server::ServeOptions defaults;
    defaults.mapsDir = "maps";

    const server::ParsedServeOptions parsed = server::applyServeConfig(
        "# a comment\n\n  port = 4000 \nname=Room one\r\nmax-players=6\nbeacon=false\nlog=s.log", defaults);
    REQUIRE(parsed.options);
    CHECK(parsed.options->port == 4000);
    CHECK(parsed.options->name == "Room one");
    CHECK(parsed.options->maxPlayers == 6);
    CHECK_FALSE(parsed.options->beacon);
    CHECK(parsed.options->logFile == "s.log");
    CHECK(parsed.options->mapsDir == "maps");

    // The command line wins over the file.
    const std::array<std::string_view, 4> args{"--port", "5000", "--beacon", "true"};
    const server::ParsedServeOptions merged = server::parseServeOptions(args, *parsed.options);
    REQUIRE(merged.options);
    CHECK(merged.options->port == 5000);
    CHECK(merged.options->beacon);
    CHECK_FALSE(server::applyServeConfig("beacon=off", defaults).options);
    CHECK(merged.options->maxPlayers == 6);

    const server::ParsedServeOptions unknown = server::applyServeConfig("port=1\nspeed=3\n", defaults);
    CHECK_FALSE(unknown.options);
    CHECK(unknown.error.find("line 2") != std::string::npos);
    CHECK(unknown.error.find("speed") != std::string::npos);
    const server::ParsedServeOptions badValue = server::applyServeConfig("port=99999\n", defaults);
    CHECK_FALSE(badValue.options);
    CHECK(badValue.error.find("line 1") != std::string::npos);
    CHECK_FALSE(server::applyServeConfig("port 80\n", defaults).options);
    CHECK_FALSE(server::applyServeConfig("=1\n", defaults).options);
    CHECK_FALSE(server::applyServeConfig("port=99999999999\n", defaults).options);
    const server::ParsedServeOptions withBom =
        server::applyServeConfig("\xEF\xBB\xBFport=4001\nname=x\n", defaults);
    REQUIRE(withBom.options);
    CHECK(withBom.options->port == 4001);
    CHECK_FALSE(server::loadServeConfig("no/such/server.properties", defaults).options);

    // The file the server writes on the first start reads back to the same options.
    server::ServeOptions known;
    known.dataDir = "some/data";
    known.mapsDir = "some/maps";
    known.logFile = "server.log";
    known.beacon = false;
    const server::ParsedServeOptions back = server::applyServeConfig(server::serveConfigText(known), {});
    REQUIRE(back.options);
    CHECK(back.options->port == known.port);
    CHECK(back.options->name == known.name);
    CHECK_FALSE(back.options->beacon);
    CHECK(back.options->maxPlayers == known.maxPlayers);
    CHECK(back.options->dataDir == known.dataDir);
    CHECK(back.options->mapsDir == known.mapsDir);
    CHECK(back.options->logFile == known.logFile);
}

TEST_CASE("serve advertises separate LAN instances and honours beacon=false", "[server][kam][slow]") {
    if (!packsBuilt()) {
        SKIP("the packs are not built");
    }
    net::EnetLibrary library;
    REQUIRE(library.ok());
    net::BeaconListener listener(net::openBeaconReceiver());
    REQUIRE(listener.listening());
    std::vector<std::string> lines;
    std::vector<std::unique_ptr<core::LogSink>> sinks;
    sinks.push_back(std::make_unique<MemorySink>(lines));
    core::Logger log(core::LogLevel::Info, std::move(sinks));
    server::ServeOptions options;
    options.port = 0;
    options.dataDir = KR_GAME_DATA_DIR;
    options.mapsDir = options.dataDir / "no-maps";
    options.maxPlayers = 5;
    // Even with a stop already requested the server runs one complete step, including the first send.
    const std::atomic<bool> stop{true};
    for (const std::string_view name : {"KR test silent", "KR test A", "KR test B"}) {
        lines.clear();
        options.name = name;
        options.beacon = name != "KR test silent";
        REQUIRE(server::runServe(options, log, stop));
        CHECK(hasLine(lines, "event=beacon_started") == options.beacon);
        CHECK_FALSE(hasLine(lines, "event=beacon_failed"));
        listener.poll(0);
    }
    const auto entries = listener.entries();
    const auto byName = [](const net::BeaconEntry& row) { return row.snapshot.name; };
    CHECK(std::ranges::find(entries, "KR test silent", byName) == entries.end());
    const auto a = std::ranges::find(entries, "KR test A", byName);
    const auto b = std::ranges::find(entries, "KR test B", byName);
    REQUIRE(a != entries.end());
    REQUIRE(b != entries.end());
    CHECK(a->instanceId != b->instanceId);
    CHECK(a->snapshot.maxPlayers == 5);
    CHECK(a->snapshot.gamePort != 0);
    CHECK(a->snapshot.state == net::BeaconState::Lobby);
    CHECK(a->snapshot.players == 0);
    CHECK_FALSE(a->snapshot.locked);
}

TEST_CASE("a stop flag ends the serve loop and tells the connected peers", "[server]") {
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
    Client owner = connectClient(library, lobby->port(), "Owner", 7);
    REQUIRE(pump(*lobby, {&owner}, [&] { return owner.find<net::LobbyStateMsg>() != nullptr; }));

    const std::atomic<bool> stop{true};
    server::serveUntilStopped(*lobby, stop);
    CHECK(hasLine(lines, "event=stopped peers=1"));
    for (int round = 0; round < 500 && !owner.disconnected; ++round) {
        owner.service();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(owner.disconnected);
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
        CHECK(lobby->beaconSnapshot({}).players == 1);
    }

    SECTION("the owner itself goes through the check") {
        Client owner = connectClient(library, lobby->port(), "Owner", 8);
        REQUIRE(pump(*lobby, {&owner}, [&] { return owner.find<net::JoinRefused>() != nullptr; }));
        CHECK(owner.find<net::JoinRefused>()->reason == net::JoinRefusedReason::DataFiles);
        CHECK(lobby->state().slots[0].kind == net::LobbySlotKind::Open);
    }
}

TEST_CASE("the lobby server sends a guest the map it holds", "[server]") {
    namespace fs = std::filesystem;
    const fs::path mapsDir = fs::temp_directory_path() / "kr_server_download_test_maps";
    fs::remove_all(mapsDir);
    fs::create_directories(mapsDir / "Meadow");
    // A Remake map of 2 x 2 tiles.
    std::string tiles(8 + 4 * 23 + 22, '\0');
    tiles[0] = 2;
    tiles[4] = 2;
    std::ofstream(mapsDir / "Meadow" / "Meadow.map", std::ios::binary) << tiles;
    std::ofstream(mapsDir / "Meadow" / "Meadow.dat", std::ios::binary) << "!SET_MAX_PLAYER 2\n";
    const content::MapCatalog catalog = content::MapCatalog::scan(mapsDir, std::vector<std::string>{"eng"});
    REQUIRE(catalog.maps().size() == 1);

    net::EnetLibrary library;
    REQUIRE(library.ok());
    core::Logger log(core::LogLevel::Info, {});
    server::LobbyServerSetup setup;
    setup.loopbackOnly = true;
    setup.policy = {.label = "label", .rulesFingerprint = 7, .playerBuild = false};
    setup.maps = catalog.maps();
    auto lobby = server::LobbyServer::listen(library, std::move(setup), log);
    REQUIRE(lobby != nullptr);

    Client owner = connectClient(library, lobby->port(), "Owner", 7);
    REQUIRE(pump(*lobby, {&owner}, [&] { return owner.find<net::LobbyStateMsg>() != nullptr; }));
    Client guest = connectClient(library, lobby->port(), "Guest", 7);
    REQUIRE(pump(*lobby, {&owner, &guest}, [&] { return guest.find<net::LobbyStateMsg>() != nullptr; }));
    REQUIRE(owner.link->send(kServerAtClient, net::encodeMessage(net::LobbyRequest{
                                                  .kind = net::LobbyRequestKind::SetMap,
                                                  .row = 0,
                                                  .value = *content::mapContentHash(catalog.maps()[0]),
                                                  .text = "Meadow"})));
    REQUIRE(pump(*lobby, {&owner, &guest}, [&] { return lobby->state().mapKey == "Meadow"; }));
    CHECK(lobby->state().mapsOffered);
    REQUIRE(guest.link->send(kServerAtClient,
                             net::encodeMessage(net::MapFetch{.mapHash = lobby->state().mapHash})));
    REQUIRE(pump(*lobby, {&owner, &guest}, [&] { return guest.find<net::MapChunk>() != nullptr; }));
    CHECK(guest.find<net::MapOffer>() != nullptr);
    fs::remove_all(mapsDir);
}

TEST_CASE("the lobby server refuses a join over its player limit and admits one after a leave", "[server]") {
    net::EnetLibrary library;
    REQUIRE(library.ok());
    std::vector<std::string> lines;
    std::vector<std::unique_ptr<core::LogSink>> sinks;
    sinks.push_back(std::make_unique<MemorySink>(lines));
    core::Logger log(core::LogLevel::Info, std::move(sinks));

    server::LobbyServerSetup setup;
    setup.loopbackOnly = true;
    setup.policy = {.label = "label", .rulesFingerprint = 7, .playerBuild = false};
    setup.maxPlayers = 1;
    auto lobby = server::LobbyServer::listen(library, std::move(setup), log);
    REQUIRE(lobby != nullptr);

    Client owner = connectClient(library, lobby->port(), "Owner", 7);
    REQUIRE(pump(*lobby, {&owner}, [&] { return owner.find<net::LobbyStateMsg>() != nullptr; }));

    // The listener takes the link, so it is the room that has to turn the player away.
    Client extra = connectClient(library, lobby->port(), "Extra", 7);
    REQUIRE(pump(*lobby, {&owner, &extra}, [&] { return extra.disconnected; }));
    REQUIRE(extra.find<net::JoinRefused>() != nullptr);
    CHECK(extra.find<net::JoinRefused>()->reason == net::JoinRefusedReason::RoomFull);
    CHECK(lobby->state().slots[1].kind == net::LobbySlotKind::Open);

    owner.loseLink();
    REQUIRE(pump(*lobby, {&owner}, [&] { return lobby->state().slots[0].kind == net::LobbySlotKind::Open; }));
    Client next = connectClient(library, lobby->port(), "Next", 7);
    REQUIRE(pump(*lobby, {&next}, [&] { return next.find<net::JoinAccepted>() != nullptr; }));
}

TEST_CASE("the lobby server logs only the chat posts the room relays, one per gap", "[server]") {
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
    Client owner = connectClient(library, lobby->port(), "Owner", 7);
    REQUIRE(pump(*lobby, {&owner}, [&] { return owner.find<net::LobbyStateMsg>() != nullptr; }));

    const std::vector<std::byte> post =
        net::encodeMessage(net::LobbyChatPost{.mode = net::LobbyChatMode::All, .target = 0, .text = "flood"});
    const std::vector<std::byte> bad =
        net::encodeMessage(net::LobbyChatPost{.mode = net::LobbyChatMode::All, .target = 0, .text = "a|b"});
    for (int i = 0; i < 50; ++i) {
        REQUIRE(owner.link->send(kServerAtClient, post));
        REQUIRE(owner.link->send(kServerAtClient, bad));
    }
    std::uint64_t nowMs = 5000;
    static_cast<void>(pumpSteps(*lobby, {&owner}, [] { return false; }, nowMs, 150, 0));
    const auto chatLines = std::ranges::count_if(
        lines, [](const std::string& line) { return line.find("event=chat") != std::string::npos; });
    CHECK(chatLines == 1);
    CHECK_FALSE(hasLine(lines, "a|b"));
}

// The server plays the match it starts in step with its guest: every state hash both computed is the same,
// and once the only human leaves, the match ends and the room takes joiners again.
TEST_CASE("the lobby server runs a match in step with its guest and reopens the lobby after it",
          "[server][kam][determinism][slow]") {
    const char* remakeDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (remakeDir == nullptr || !packsBuilt()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    namespace fs = std::filesystem;
    const fs::path dataDir = KR_GAME_DATA_DIR;
    const content::SimDataResult sim = content::loadSimData(dataDir, dataDir / "packs");
    REQUIRE(sim.ok());
    const content::ImportDataResult imported = content::loadImportData(dataDir, dataDir / "packs", *sim.data);
    REQUIRE(imported.ok());
    const std::optional<std::uint64_t> fingerprint = content::rulesFingerprint(dataDir, dataDir / "packs");
    REQUIRE(fingerprint.has_value());

    // The server's only map, copied alone so the catalogue scan stays short.
    const std::string mapName = "Across the Desert";
    const fs::path mapsDir = fs::temp_directory_path() / "kr_server_match_test_maps";
    fs::remove_all(mapsDir);
    fs::create_directories(mapsDir);
    fs::copy(fs::path(remakeDir) / "MapsMP" / mapName, mapsDir / mapName, fs::copy_options::recursive);
    const std::vector<std::string> languages{"eng"};
    const content::MapCatalog catalog = content::MapCatalog::scan(mapsDir, languages);
    REQUIRE(catalog.maps().size() == 1);
    const std::optional<std::uint32_t> mapHash = content::mapContentHash(catalog.maps()[0]);
    REQUIRE(mapHash.has_value());

    net::EnetLibrary library;
    REQUIRE(library.ok());
    std::vector<std::string> lines;
    std::vector<std::unique_ptr<core::LogSink>> sinks;
    sinks.push_back(std::make_unique<MemorySink>(lines));
    core::Logger log(core::LogLevel::Info, std::move(sinks));

    server::LobbyServerSetup setup;
    setup.loopbackOnly = true;
    setup.policy = {.label = "label", .rulesFingerprint = *fingerprint, .playerBuild = false};
    setup.maps = catalog.maps();
    setup.entropy = 20261218;
    setup.data = {.sim = &*sim.data, .importData = &*imported.data, .rulesFingerprint = *fingerprint};
    auto lobby = server::LobbyServer::listen(library, std::move(setup), log);
    REQUIRE(lobby != nullptr);

    std::uint64_t nowMs = 0;
    Client owner = connectClient(library, lobby->port(), "Owner", *fingerprint);
    REQUIRE(pumpSteps(
        *lobby, {&owner}, [&] { return owner.find<net::LobbyStateMsg>() != nullptr; }, nowMs, 3000, 1));
    const auto request = [&](net::LobbyRequestKind kind, std::uint32_t value, std::string text) {
        REQUIRE(owner.link->send(kServerAtClient,
                                 net::encodeMessage(net::LobbyRequest{
                                     .kind = kind, .row = 0, .value = value, .text = std::move(text)})));
    };
    request(net::LobbyRequestKind::SetMap, *mapHash, mapName);
    REQUIRE(pumpSteps(*lobby, {&owner}, [&] { return lobby->state().mapKey == mapName; }, nowMs, 3000, 1));
    request(net::LobbyRequestKind::Start, 0, {});

    // About 100 ticks at x1: the server clock moves one tick per step.
    Guest guest{
        .client = owner, .sim = *sim.data, .fingerprint = *fingerprint, .mapHash = *mapHash, .stopAt = 100};
    REQUIRE(pumpSteps(
        *lobby, {&owner},
        [&] {
            guest.update();
            return guest.world && guest.world->tickCount() == guest.stopAt;
        },
        nowMs, 5000, 100));
    CHECK(hasLine(lines, "event=start start_id="));
    CHECK_FALSE(hasLine(lines, "event=start_aborted"));

    owner.link->disconnect(kServerAtClient, 0);
    REQUIRE(pumpSteps(
        *lobby, {&owner}, [&] { return hasLine(lines, "event=lobby_reopened"); }, nowMs, 5000, 100));
    guest.update();
    CHECK_FALSE(guest.desync);
    CHECK(hasLine(lines, "event=match_end tick="));

    // Every hash the server logged for a tick the guest also ran is the guest's.
    std::size_t compared = 0;
    for (const std::string& line : lines) {
        const std::size_t at = line.find("tick=");
        if (at == std::string::npos || line.find(" event=hash ") == std::string::npos) {
            continue;
        }
        std::uint64_t tick = 0;
        const std::string_view text = std::string_view(line).substr(at + 5);
        static_cast<void>(std::from_chars(text.data(), text.data() + text.size(), tick));
        if (const auto own = guest.hashes.find(tick); own != guest.hashes.end()) {
            CHECK(line.ends_with(server::hashLineText(tick, own->second)));
            ++compared;
        }
    }
    CHECK(compared >= 9);

    CHECK(std::ranges::none_of(lobby->state().slots, [](const net::LobbySlotState& slot) {
        return slot.kind == net::LobbySlotKind::Human;
    }));
    Client next = connectClient(library, lobby->port(), "Next", *fingerprint);
    REQUIRE(pumpSteps(
        *lobby, {&next}, [&] { return next.find<net::JoinAccepted>() != nullptr; }, nowMs, 3000, 1));
    CHECK(lobby->state().owner == next.find<net::JoinAccepted>()->peer);
    fs::remove_all(mapsDir);
}

namespace {

    // A lobby server on one map of the Remake install, for tests that play whole matches against it.
    struct MatchRig {
        std::string mapName = "Across the Desert";
        std::filesystem::path mapsDir;
        content::SimDataResult sim;
        content::ImportDataResult imported;
        std::uint64_t fingerprint = 0;
        content::MapCatalog catalog;
        std::uint32_t mapHash = 0;
        net::EnetLibrary library;
        std::vector<std::string> lines;
        core::Logger log;
        std::unique_ptr<server::LobbyServer> lobby;
        std::uint64_t nowMs = 0;

        static std::filesystem::path copyMap(const std::string& name) {
            namespace fs = std::filesystem;
            // CTest can run several match cases at once, each cleaning up its own map at the end.
            const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
            const fs::path dir = fs::temp_directory_path() / std::format("kr_server_match_{}", stamp);
            REQUIRE(fs::create_directory(dir));
            fs::copy(fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "MapsMP" / name, dir / name,
                     fs::copy_options::recursive);
            return dir;
        }

        static std::filesystem::path dataDir() { return std::filesystem::path(KR_GAME_DATA_DIR); }

        core::Logger makeLog() {
            std::vector<std::unique_ptr<core::LogSink>> sinks;
            sinks.push_back(std::make_unique<MemorySink>(lines));
            return core::Logger(core::LogLevel::Info, std::move(sinks));
        }

        // Without `listening` the server starts only at listen(), so a test can first put a save where the
        // server finds it when it starts.
        explicit MatchRig(bool listening = true)
            : mapsDir(copyMap(mapName)), sim(content::loadSimData(dataDir(), dataDir() / "packs")),
              imported(content::loadImportData(dataDir(), dataDir() / "packs", *sim.data)),
              catalog(content::MapCatalog::scan(mapsDir, std::vector<std::string>{"eng"})), log(makeLog()) {
            REQUIRE(sim.ok());
            REQUIRE(imported.ok());
            const std::optional<std::uint64_t> rules =
                content::rulesFingerprint(dataDir(), dataDir() / "packs");
            REQUIRE(rules.has_value());
            fingerprint = *rules;
            REQUIRE(catalog.maps().size() == 1);
            const std::optional<std::uint32_t> hash = content::mapContentHash(catalog.maps()[0]);
            REQUIRE(hash.has_value());
            mapHash = *hash;
            REQUIRE(library.ok());
            if (listening) {
                listen();
            }
        }

        void listen() {
            server::LobbyServerSetup setup;
            setup.loopbackOnly = true;
            setup.policy = {.label = "label", .rulesFingerprint = fingerprint, .playerBuild = false};
            setup.maps = catalog.maps();
            setup.entropy = 20261218;
            setup.data = {.sim = &*sim.data, .importData = &*imported.data, .rulesFingerprint = fingerprint};
            setup.savesMpDir = mapsDir / "SavesMP";
            lobby = server::LobbyServer::listen(library, std::move(setup), log);
            REQUIRE(lobby != nullptr);
        }

        ~MatchRig() { std::filesystem::remove_all(mapsDir); }
        MatchRig(const MatchRig&) = delete;
        MatchRig& operator=(const MatchRig&) = delete;

        // Connects a client and pumps until the room accepted it.
        Client join(const std::string& name) {
            Client client = connectClient(library, lobby->port(), name, fingerprint);
            REQUIRE(pumpSteps(
                *lobby, {&client}, [&] { return client.find<net::JoinAccepted>() != nullptr; }, nowMs, 3000,
                1));
            return client;
        }

        void request(Client& client, net::LobbyRequestKind kind, std::uint8_t row, std::uint32_t value,
                     std::string text = {}) {
            REQUIRE(client.link->send(
                kServerAtClient, net::encodeMessage(net::LobbyRequest{
                                     .kind = kind, .row = row, .value = value, .text = std::move(text)})));
        }

        // The owner picks the map, `guests` ready up and the owner starts; pumps until the room started.
        void start(Client& owner, const std::vector<Client*>& guests) {
            std::vector<Client*> all{&owner};
            all.insert(all.end(), guests.begin(), guests.end());
            request(owner, net::LobbyRequestKind::SetMap, 0, mapHash, mapName);
            REQUIRE(pumpSteps(*lobby, all, [&] { return lobby->state().mapKey == mapName; }, nowMs, 3000, 1));
            for (Client* guest : guests) {
                const std::uint32_t peer = guest->find<net::JoinAccepted>()->peer;
                const auto& slots = lobby->state().slots;
                const auto row = static_cast<std::uint8_t>(
                    std::ranges::find_if(slots,
                                         [peer](const net::LobbySlotState& slot) {
                                             return slot.kind == net::LobbySlotKind::Human &&
                                                    slot.peer == peer;
                                         }) -
                    slots.begin());
                request(*guest, net::LobbyRequestKind::SetReady, row, 1);
                REQUIRE(
                    pumpSteps(*lobby, all, [&] { return lobby->state().slots[row].ready; }, nowMs, 3000, 1));
            }
            request(owner, net::LobbyRequestKind::Start, 0, 0);
        }

        Guest guestOf(Client& client, std::uint64_t stopAt) {
            return Guest{.client = client,
                         .sim = *sim.data,
                         .fingerprint = fingerprint,
                         .mapHash = mapHash,
                         .stopAt = stopAt};
        }

        std::size_t lineCount(std::string_view part) const {
            return static_cast<std::size_t>(std::ranges::count_if(
                lines, [&](const std::string& line) { return line.find(part) != std::string::npos; }));
        }

        // How many hashes the guest computed equal the server's logged ones, over the log lines from
        // `fromLine` on; every one that both have must be equal.
        std::size_t matchingHashes(const Guest& guest, std::size_t fromLine) {
            std::size_t compared = 0;
            for (std::size_t at = fromLine; at < lines.size(); ++at) {
                const std::string& line = lines[at];
                const std::size_t tickAt = line.find("tick=");
                if (tickAt == std::string::npos || line.find(" event=hash ") == std::string::npos) {
                    continue;
                }
                std::uint64_t tick = 0;
                const std::string_view text = std::string_view(line).substr(tickAt + 5);
                static_cast<void>(std::from_chars(text.data(), text.data() + text.size(), tick));
                if (const auto own = guest.hashes.find(tick); own != guest.hashes.end()) {
                    CHECK(line.ends_with(server::hashLineText(tick, own->second)));
                    ++compared;
                }
            }
            return compared;
        }
    };

    bool kamDataAvailable() {
        return std::getenv("KR_KAM_REMAKE_DIR") != nullptr && packsBuilt();
    }

}

TEST_CASE("LAN announcements leave a dedicated match's hashes unchanged",
          "[server][kam][determinism][slow]") {
    if (!kamDataAvailable()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const auto play = [](bool enabled) {
        MatchRig rig;
        server::ServeOptions options;
        net::BeaconAnnouncer beacon(enabled ? net::openBeaconSender() : nullptr);
        Client owner = rig.join("Owner");
        rig.start(owner, {});
        Guest guest = rig.guestOf(owner, 60);
        bool loading = false;
        REQUIRE(pumpSteps(
            *rig.lobby, {&owner},
            [&] {
                if (enabled) {
                    const auto snapshot = rig.lobby->beaconSnapshot(options);
                    CHECK(snapshot.players == 1);
                    loading |= snapshot.state == net::BeaconState::Loading;
                    REQUIRE(beacon.tick(rig.nowMs, snapshot));
                }
                guest.update();
                return guest.world && guest.world->tickCount() == guest.stopAt;
            },
            rig.nowMs, 5000, 100));
        if (enabled) {
            CHECK(loading);
            CHECK(rig.lobby->beaconSnapshot(options).state == net::BeaconState::Game);
        }
        REQUIRE(rig.matchingHashes(guest, 0) >= 5);
        return guest.hashes;
    };
    const auto without = play(false);
    CHECK(play(true) == without);
}

TEST_CASE("the lobby server waits for the current owner's drop request at the wait deadline",
          "[server][kam][slow]") {
    if (!kamDataAvailable()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    MatchRig rig;
    Client owner = rig.join("Owner");
    Client successor = rig.join("Successor");
    Client guest = rig.join("Guest");
    rig.start(owner, {&successor, &guest});
    Guest ownerGuest = rig.guestOf(owner, 120);
    Guest successorGuest = rig.guestOf(successor, 120);
    Guest thirdGuest = rig.guestOf(guest, 120);
    const net::PeerId oldOwner = owner.find<net::JoinAccepted>()->peer;
    const net::PeerId newOwner = successor.find<net::JoinAccepted>()->peer;

    REQUIRE(pumpSteps(
        *rig.lobby, {&owner, &successor, &guest},
        [&] {
            ownerGuest.update();
            successorGuest.update();
            thirdGuest.update();
            return ownerGuest.begun && successorGuest.begun && thirdGuest.begun;
        },
        rig.nowMs, 3000, 1));

    owner.loseLink();
    const std::vector<Client*> clients{&successor, &guest};
    REQUIRE(pumpSteps(
        *rig.lobby, clients,
        [&] {
            return successor.find<net::PeerStatus>() != nullptr && successor.find<net::Waiting>() != nullptr;
        },
        rig.nowMs, 3000, 0));
    const std::uint64_t waitedSince = rig.nowMs;
    CHECK(rig.lobby->state().owner == newOwner);
    const net::PeerStatus& lost = *successor.find<net::PeerStatus>();
    CHECK(lost.status == net::PeerPresence::Lost);
    const auto& slots = successor.find<net::MatchStart>()->slots;
    CHECK(lost.owner == std::ranges::find(slots, newOwner, &net::MatchStartSlot::peer)->hand);
    CHECK(lost.hand == std::ranges::find(slots, oldOwner, &net::MatchStartSlot::peer)->hand);
    const net::Waiting* waiting = successor.find<net::Waiting>();
    REQUIRE(waiting != nullptr);
    CHECK(waiting->hands == std::vector{lost.hand});
    const net::DropRequest drop{lost.hand};
    const std::string dropped = std::format("event=peer_dropped peer={} ", oldOwner);
    const std::string left = std::format("event=peer_lost peer={} ", oldOwner);

    rig.nowMs = waitedSince + 14'999;
    successorGuest.send(drop);
    CHECK_FALSE(
        pumpSteps(*rig.lobby, clients, [&] { return rig.lineCount(dropped) != 0; }, rig.nowMs, 10, 0));
    rig.nowMs = waitedSince + 15'000;
    thirdGuest.send(drop);
    CHECK_FALSE(pumpSteps(*rig.lobby, clients, [&] { return rig.lineCount(left) != 0; }, rig.nowMs, 10, 0));
    CHECK(rig.lineCount(dropped) == 0);

    successorGuest.send(drop);
    REQUIRE(pumpSteps(*rig.lobby, clients, [&] { return rig.lineCount(dropped) == 1; }, rig.nowMs, 3000, 0));
    REQUIRE(pumpSteps(
        *rig.lobby, clients,
        [&] {
            successorGuest.update();
            thirdGuest.update();
            return successorGuest.world->tickCount() == successorGuest.stopAt;
        },
        rig.nowMs, 3000, 100));
    CHECK(rig.lineCount(left) == 1);
    CHECK(std::ranges::any_of(successor.inbox, [&](const net::Message& message) {
        const auto* status = std::get_if<net::PeerStatus>(&message);
        return status != nullptr && status->hand == drop.hand && status->status == net::PeerPresence::Left;
    }));
    CHECK_FALSE(successorGuest.desync);
}

TEST_CASE("the lobby server accepts returns before the all-away deadline and reopens at 60 seconds",
          "[server][kam][slow]") {
    if (!kamDataAvailable()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    MatchRig rig;
    Client owner = rig.join("Owner");
    Client guest = rig.join("Guest");
    rig.start(owner, {&guest});
    Guest ownerGuest = rig.guestOf(owner, 0);
    Guest otherGuest = rig.guestOf(guest, 0);
    REQUIRE(pumpSteps(
        *rig.lobby, {&owner, &guest},
        [&] {
            ownerGuest.update();
            otherGuest.update();
            return ownerGuest.begun && otherGuest.begun;
        },
        rig.nowMs, 3000, 1));

    const auto loseBoth = [&](Client& first, Client& second, std::size_t count) {
        first.loseLink();
        second.loseLink();
        REQUIRE(pumpSteps(
            *rig.lobby, {&first, &second}, [&] { return rig.lineCount("reason=timed_out") == count; },
            rig.nowMs, 3000, 0));
        CHECK(rig.lobby->state().owner == 0);
    };
    loseBoth(owner, guest, 2);
    rig.nowMs += 59'999;
    rig.lobby->step(rig.nowMs);
    CHECK(rig.lineCount("event=match_end") == 0);

    const auto connectForRejoin = [&](const Client& old, const Guest& state) {
        Client returning;
        returning.link = net::EnetTransport::connect(rig.library, kServerAtClient, "::1", rig.lobby->port());
        REQUIRE(returning.link != nullptr);
        returning.rejoin = net::Rejoin{.rejoinKey = old.find<net::JoinAccepted>()->rejoinKey,
                                       .nextKey = state.turns.nextKey()};
        return returning;
    };
    const auto rejoin = [&](const Client& old, const Guest& state) {
        Client returning = connectForRejoin(old, state);
        REQUIRE(pumpSteps(
            *rig.lobby, {&returning}, [&] { return returning.find<net::PeerStatus>() != nullptr; }, rig.nowMs,
            3000, 0));
        REQUIRE(returning.find<net::RejoinAccepted>() != nullptr);
        return returning;
    };
    Client firstBack = rejoin(guest, otherGuest);
    const auto firstStatus = *firstBack.find<net::PeerStatus>();
    CHECK(firstStatus.status == net::PeerPresence::Returned);
    CHECK(firstStatus.owner == firstStatus.hand);
    CHECK(rig.lobby->state().owner == firstBack.find<net::RejoinAccepted>()->peer);

    Client formerOwner = rejoin(owner, ownerGuest);
    const auto secondStatus = *formerOwner.find<net::PeerStatus>();
    CHECK(secondStatus.status == net::PeerPresence::Returned);
    CHECK(secondStatus.hand != firstStatus.hand);
    CHECK(secondStatus.owner == firstStatus.hand);
    CHECK(rig.lobby->state().owner == firstBack.find<net::RejoinAccepted>()->peer);

    loseBoth(firstBack, formerOwner, 4);
    rig.nowMs += 59'999;
    Client late = connectForRejoin(owner, ownerGuest);
    REQUIRE(pumpSteps(*rig.lobby, {&late}, [&] { return late.connected; }, rig.nowMs, 3000, 0));
    CHECK(rig.lineCount("event=match_end") == 0);
    rig.lobby->step(++rig.nowMs);
    CHECK(rig.lineCount("event=match_end") == 1);
    CHECK(rig.lineCount("event=lobby_reopened") == 1);
    REQUIRE(pumpSteps(
        *rig.lobby, {&late}, [&] { return late.find<net::RejoinRefused>() != nullptr; }, rig.nowMs, 3000, 0));
    CHECK(late.find<net::RejoinRefused>()->reason == net::RejoinRefusedReason::NotInMatch);
}

// Two matches in a row on one lobby server: the second one starts from its own snapshot, with its own
// ticks and hashes, which a guest of that match computes the same.
TEST_CASE("the lobby server runs a second match from a clean state", "[server][kam][determinism][slow]") {
    if (!kamDataAvailable()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    MatchRig rig;
    for (std::size_t round = 1; round <= 2; ++round) {
        const std::string name = round == 1 ? "First" : "Second";
        const std::size_t fromLine = rig.lines.size();
        Client owner = rig.join(name);
        rig.start(owner, {});
        Guest guest = rig.guestOf(owner, 60);
        REQUIRE(pumpSteps(
            *rig.lobby, {&owner},
            [&] {
                guest.update();
                return guest.world && guest.world->tickCount() == guest.stopAt;
            },
            rig.nowMs, 5000, 100));
        owner.link->disconnect(kServerAtClient, 0);
        REQUIRE(pumpSteps(
            *rig.lobby, {&owner}, [&] { return rig.lineCount("event=lobby_reopened") == round; }, rig.nowMs,
            5000, 100));
        CHECK_FALSE(guest.desync);
        CHECK(rig.matchingHashes(guest, fromLine) >= 5);
        CHECK(rig.lineCount("event=start start_id=") == round);
    }
}

// A save of two humans resumed by one: the untaken hand is reported absent through the host's turns, and the
// resumed match's save still lists it, not in the match, so a later resume can seat a player on it again.
// Resumed from the server's room, the match runs on with that hand absent on the server and on the player's
// machine alike.
TEST_CASE("a saved match resumed without one of its humans keeps that hand in its next save",
          "[server][kam][save][determinism][slow]") {
    if (!kamDataAvailable()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    MatchRig rig(false);
    const server::MatchData data{
        .sim = &*rig.sim.data, .importData = &*rig.imported.data, .rulesFingerprint = rig.fingerprint};
    const host::MapHashLookup lookup = [&rig](const content::MapEntry&) {
        return std::optional<std::uint32_t>(rig.mapHash);
    };
    net::MatchStart start{.mapKey = rig.mapName,
                          .mapHash = rig.mapHash,
                          .seed = 7,
                          .fog = true,
                          .owner = 1,
                          .inputDelay = 3,
                          .speedTenths = 10};
    start.startId = 1;
    for (const std::uint8_t hand : {std::uint8_t{0}, std::uint8_t{1}}) {
        start.slots.push_back({.kind = net::LobbySlotKind::Human,
                               .location = hand,
                               .peer = static_cast<net::PeerId>(hand + 1),
                               .hand = hand,
                               .name = hand == 0 ? "Stays" : "Away"});
    }
    server::MatchBuild first = server::ServerMatch::build(start, rig.catalog.maps(), lookup, data, rig.log);
    REQUIRE(first.match);
    const std::filesystem::path firstPath = rig.mapsDir / "SavesMP" / "two.krsave";
    REQUIRE(first.match->save(firstPath, "two"));

    content::ReadSaveResult read = content::readSave(firstPath, rig.fingerprint);
    REQUIRE(read.save);
    const server::SavedStartSource source{
        .path = firstPath, .description = host::describeSave("two", *read.save, *rig.sim.data)};
    CHECK(source.description.fog); // read from the saved world, which plays dynamic fog
    REQUIRE(source.description.hands.size() == 2);
    net::MatchStart resume = start;
    resume.startId = 2;
    resume.seed = source.description.seed;
    resume.inputDelay = source.description.inputDelay;
    resume.slots.resize(1);
    server::MatchBuild resumed =
        server::ServerMatch::build(resume, rig.catalog.maps(), lookup, data, rig.log, &source);
    REQUIRE(resumed.match);
    const auto& waiting = resumed.match->matchHost().scheduler().waitingCommands();
    CHECK(std::ranges::count_if(waiting, [](const host::SealedCommand& sealed) {
              const auto* absent = std::get_if<sim::HandAbsent>(&sealed.issued.command);
              return absent != nullptr && absent->target == 1 && sealed.issued.hand == sim::kNoHand;
          }) == 1);

    const std::filesystem::path nextPath = rig.mapsDir / "SavesMP" / "next.krsave";
    REQUIRE(resumed.match->save(nextPath, "next"));
    const content::LoadSaveResult loaded = content::loadSave(nextPath, *rig.sim.data, rig.fingerprint);
    REQUIRE(loaded.status == content::SaveStatus::Ok);
    const std::vector<content::SaveNetHand>& hands = loaded.save->session.netMatch.hands;
    REQUIRE(hands.size() == 2);
    const auto away = std::ranges::find(hands, std::uint8_t{1}, &content::SaveNetHand::hand);
    REQUIRE(away != hands.end());
    CHECK(away->name == "Away");
    CHECK(away->location == 1);
    CHECK_FALSE(away->inMatch);
    const auto stays = std::ranges::find(hands, std::uint8_t{0}, &content::SaveNetHand::hand);
    REQUIRE(stays != hands.end());
    CHECK(stays->inMatch);

    // The room offers its paused save, and the one player joining takes the hand saved under their name.
    std::filesystem::copy_file(firstPath, rig.mapsDir / "SavesMP" / "paused.krsave");
    rig.listen();
    Client player = rig.join("Stays");
    rig.request(player, net::LobbyRequestKind::SetSave, 0, 0, "paused");
    REQUIRE(pumpSteps(
        *rig.lobby, {&player}, [&] { return rig.lobby->state().saveName == "paused"; }, rig.nowMs, 3000, 1));
    const std::size_t fromLine = rig.lines.size();
    Guest machine = rig.guestOf(player, 120);
    machine.seen = player.inbox.size();
    rig.request(player, net::LobbyRequestKind::Start, 0, 0);
    std::optional<std::uint64_t> absentBy; // a tick count by which the player's world had hand 1 absent
    REQUIRE(pumpSteps(
        *rig.lobby, {&player},
        [&] {
            machine.update();
            if (!absentBy && machine.world && machine.world->handAbsent(1)) {
                absentBy = machine.world->tickCount();
            }
            return machine.world && machine.world->tickCount() == machine.stopAt;
        },
        rig.nowMs, 5000, 100));
    CHECK(rig.lineCount("event=start_aborted") == 0);
    CHECK_FALSE(machine.desync);
    REQUIRE(absentBy);
    CHECK_FALSE(machine.world->handAbsent(0));
    // At least five of the hashes the server logged after the absent hand's turn equal the player's.
    const auto beforeAbsent = static_cast<std::size_t>(
        std::ranges::count_if(machine.hashes, [&](const auto& entry) { return entry.first <= *absentBy; }));
    CHECK(rig.matchingHashes(machine, fromLine) >= beforeAbsent + 5);
}

// A passed return vote on the dedicated server: the match is saved as "paused" at its tick with no hand of
// the server's, the player stays in the room with that save selected, and a Start from it continues the
// match, which a guest loading the resumed snapshot computes the same.
TEST_CASE("the lobby server saves a match on a passed return vote and continues it",
          "[server][kam][determinism][slow]") {
    if (!kamDataAvailable()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    MatchRig rig;
    Client owner = rig.join("Owner");
    const net::PeerId ownerPeer = owner.find<net::JoinAccepted>()->peer;
    rig.start(owner, {});
    Guest guest = rig.guestOf(owner, 40);
    REQUIRE(pumpSteps(
        *rig.lobby, {&owner},
        [&] {
            guest.update();
            return guest.world && guest.world->tickCount() == guest.stopAt;
        },
        rig.nowMs, 5000, 100));
    guest.send(net::VoteReturn{});
    REQUIRE(pumpSteps(
        *rig.lobby, {&owner}, [&] { return owner.find<net::ReturnToLobby>() != nullptr; }, rig.nowMs, 3000,
        1));
    const net::ReturnToLobby notice = *owner.find<net::ReturnToLobby>();
    CHECK(notice.saveName == "paused");
    CHECK_FALSE(owner.disconnected);
    CHECK(rig.lineCount("event=match_saved") == 1);

    // The file loads as any network save does, its stored hash that of the world it holds.
    const content::LoadSaveResult loaded =
        content::loadSave(rig.mapsDir / "SavesMP" / "paused.krsave", *rig.sim.data, rig.fingerprint);
    REQUIRE(loaded.status == content::SaveStatus::Ok);
    const content::SaveFile& save = *loaded.save;
    CHECK(save.header.gameTicks == notice.tick);
    CHECK(loaded.world->tickCount() == notice.tick);
    core::StateHasher hasher;
    loaded.world->hashState(hasher);
    CHECK(save.session.netMatch.stateHash == hasher.value());
    CHECK(save.header.localHand == sim::kNoHand);
    CHECK(save.session.localHand == sim::kNoHand);
    REQUIRE(save.session.netMatch.hands.size() == 1);
    CHECK(save.session.netMatch.hands[0].name == "Owner");
    CHECK(save.session.netMatch.hands[0].inMatch);

    const net::LobbyState& room = rig.lobby->state();
    CHECK(room.saveName == "paused");
    CHECK(room.offeredSaves == std::vector<std::string>{"paused"});
    CHECK(std::ranges::any_of(room.slots, [ownerPeer](const net::LobbySlotState& slot) {
        return slot.kind == net::LobbySlotKind::Human && slot.peer == ownerPeer;
    }));

    const std::size_t fromLine = rig.lines.size();
    Guest resumed = rig.guestOf(owner, notice.tick + 60);
    resumed.seen = owner.inbox.size();
    rig.request(owner, net::LobbyRequestKind::Start, 0, 0);
    REQUIRE(pumpSteps(
        *rig.lobby, {&owner},
        [&] {
            resumed.update();
            return resumed.world && resumed.world->tickCount() == resumed.stopAt;
        },
        rig.nowMs, 5000, 100));
    CHECK(rig.lineCount("event=start_aborted") == 0);
    CHECK_FALSE(resumed.desync);
    CHECK(rig.matchingHashes(resumed, fromLine) >= 5);
}
