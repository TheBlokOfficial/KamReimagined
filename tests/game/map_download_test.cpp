#include "lobby_session.hpp"
#include "rejoin_key_source.hpp"
#include "remote_lobby.hpp"

#include <kr/content/map_catalog.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/host/peer_router.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace kr;

namespace {

    namespace fs = std::filesystem;

    constexpr net::PeerId kGuest = 7;

    // A Remake map of 2 x 2 tiles under `root`, with `textBytes` of incompressible text so that it travels
    // in several chunks. `name` is UTF-8.
    void writeMap(const fs::path& root, const std::u8string& name, std::size_t textBytes) {
        const fs::path folder = root / name;
        fs::create_directories(folder);
        std::string map(8 + 4 * 23 + 22, '\0');
        map[0] = 2;
        map[4] = 2;
        std::ofstream(folder / (name + u8".map"), std::ios::binary) << map;
        std::ofstream(folder / (name + u8".dat"), std::ios::binary) << "!SET_MAX_PLAYER 2\n";
        std::string text(textBytes, '\0');
        std::uint32_t state = 1;
        for (char& c : text) {
            state = state * 1664525U + 1013904223U;
            c = static_cast<char>(state >> 24U);
        }
        std::ofstream(folder / (name + u8".eng.libx"), std::ios::binary) << text;
    }

    menu::LobbyRequest pageRequest(menu::LobbyRequest::Kind kind, std::string text = {}, int value = 0) {
        return {.kind = kind,
                .players = {},
                .text = std::move(text),
                .value = value,
                .chatMode = menu::ChatMode::All};
    }

    struct Tables {
        data::HouseTypeTable houses{};
        data::UnitTypeTable units{};
        data::WareTable wares{};
        data::FieldStages fields{};
    };

    game::MapDownloadTarget downloadTarget(const Tables& tables, fs::path directory) {
        return {.directory = std::move(directory),
                .rules = {.tiles = {},
                          .houses = tables.houses,
                          .units = tables.units,
                          .wares = tables.wares,
                          .fieldStages = tables.fields,
                          .playerColors = {}},
                .languageChain = {"eng"}};
    }

    // A room hosted in a game that sends the maps of `catalog`, and its guests over loopback, each without
    // maps and installing into its own folder under `root`.
    struct HostedRoom {
        const content::MapCatalog& catalog;
        fs::path root;
        Tables tables;
        // Before the session and the router, which refer to them.
        std::vector<std::unique_ptr<net::Transport>> hostEnds;
        game::LobbySession session;
        host::PeerRouter router;
        std::vector<std::unique_ptr<game::RemoteLobby>> guests;
        std::uint64_t now = 0;
        bool sendsMaps = true; // false: the host's source has none of the maps

        HostedRoom(const content::MapCatalog& maps, fs::path directory)
            : catalog(maps), root(std::move(directory)),
              session(catalog.maps(), "Location %d", 42, "Owner", 0, kr::testing::testRejoinKeys()),
              router(session.room(), game::LobbySession::kOwnerPeer) {
            session.room().acceptAnyBuild();
            router.addLocal(session.roomEnd(), game::LobbySession::kOwnerPeer);
            session.setRouted();
            router.offerMapDownloads([this](std::string_view key) {
                return sendsMaps ? host::findLobbyMap(catalog.maps(), key) : nullptr;
            });
        }

        game::RemoteLobby& join(net::PeerId peer, const std::string& name) {
            net::LoopbackPair link = net::makeLoopbackPair(game::LobbySession::kRoomPeer, peer);
            REQUIRE(session.room().addPeer(*link.first, peer));
            router.addLocal(*link.first, peer);
            static_cast<void>(link.second->send(
                game::LobbySession::kRoomPeer,
                net::encodeMessage(net::LobbyJoin{.name = name, .flag = 0, .label = {}, .password = {}})));
            router.poll(++now);
            game::JoinedLink joined;
            joined.host = game::LobbySession::kRoomPeer;
            joined.self = peer;
            for (const net::Received& received : link.second->poll()) {
                const auto message = net::decodeMessage(received.bytes);
                if (const auto* state = message ? std::get_if<net::LobbyStateMsg>(&*message) : nullptr) {
                    joined.state = state->state;
                }
            }
            REQUIRE(joined.state.mapsOffered);
            joined.transport = std::move(link.second);
            hostEnds.push_back(std::move(link.first));
            guests.push_back(std::make_unique<game::RemoteLobby>(
                std::move(joined), std::span<const content::MapEntry>{}, "Location %d",
                [](const content::MapEntry& map) { return content::mapContentHash(map); }));
            guests.back()->enableMapDownloads(downloadTarget(tables, root / name));
            return *guests.back();
        }

        void frame() {
            router.poll(++now);
            static_cast<void>(session.poll());
            for (const auto& guest : guests) {
                static_cast<void>(guest->poll());
            }
        }
    };
    // A guest without maps whose host is the test itself, which says exactly what arrives and when.
    struct ScriptedHost {
        net::LoopbackPair link = net::makeLoopbackPair(game::LobbySession::kRoomPeer, kGuest);
        net::LobbyState state;
        Tables tables;
        std::unique_ptr<game::RemoteLobby> guest;

        ScriptedHost() {
            state.version = 1;
            state.mapKey = "A";
            state.mapHash = 1;
            state.mapsOffered = true;
            game::JoinedLink joined;
            joined.host = game::LobbySession::kRoomPeer;
            joined.self = kGuest;
            joined.state = state;
            joined.transport = std::move(link.second);
            guest = std::make_unique<game::RemoteLobby>(
                std::move(joined), std::span<const content::MapEntry>{}, "Location %d",
                [](const content::MapEntry& map) { return content::mapContentHash(map); });
            guest->enableMapDownloads(downloadTarget(tables, fs::temp_directory_path() / "kr_never_written"));
        }

        void tell(const net::Message& message) {
            REQUIRE(link.first->send(kGuest, net::encodeMessage(message)));
            static_cast<void>(guest->poll());
        }

        void chooseMap(const std::string& key) {
            ++state.version;
            state.mapKey = key;
            tell(net::LobbyStateMsg{state});
        }

        void click() { guest->send(pageRequest(menu::LobbyRequest::Kind::DownloadMap)); }
    };

}

TEST_CASE("A guest downloads the host's map, again after a change of map, and can ready", "[game][lobby]") {
    const fs::path root = fs::temp_directory_path() / "kr_map_download_test";
    fs::remove_all(root);
    // A name outside ASCII, which the folder, the hash and the installed copy all have to agree on.
    writeMap(root / "host", u8"\u0141\u0105ka", 200'000);
    writeMap(root / "host", u8"Other", 150'000);
    const content::MapCatalog catalog =
        content::MapCatalog::scan(root / "host", std::vector<std::string>{"eng"});
    REQUIRE(catalog.maps().size() == 2);
    const std::string other = "Other";
    const auto& named =
        *std::ranges::find_if(catalog.maps(), [&](const auto& map) { return map.name != other; });
    const std::string meadow = named.name;
    CHECK(meadow == "\xC5\x81\xC4\x85ka");

    HostedRoom hosted(catalog, root);
    game::RemoteLobby& guest = hosted.join(kGuest, "Guest");
    game::LobbySession& session = hosted.session;
    host::LobbyRoom& room = session.room();
    host::PeerRouter& router = hosted.router;
    const Tables& tables = hosted.tables;
    std::uint64_t& now = hosted.now;
    const auto frame = [&] { hosted.frame(); };
    const auto download = [&] {
        guest.send(pageRequest(menu::LobbyRequest::Kind::DownloadMap));
        for (int i = 0; i < 100 && guest.mapDownload().status != game::MapDownloadStatus::Done; ++i) {
            frame();
        }
    };

    session.send(pageRequest(menu::LobbyRequest::Kind::SetMap, meadow));
    frame();
    REQUIRE(guest.canDownloadMap());
    CHECK(guest.players().mapDownload == menu::MapDownloadView::Button);
    guest.send(pageRequest(menu::LobbyRequest::Kind::DownloadMap));
    frame();
    frame();
    REQUIRE(guest.mapDownload().status == game::MapDownloadStatus::Receiving);
    CHECK(guest.players().mapDownload == menu::MapDownloadView::Bar);
    REQUIRE(guest.mapDownload().received < guest.mapDownload().total);

    // A guest that stops acknowledging loses its transfer at the sender.
    router.poll(++now);
    now += net::kMapStallMs;
    router.poll(now);
    static_cast<void>(guest.poll());
    REQUIRE(guest.mapDownload().status == game::MapDownloadStatus::Aborted);
    guest.send(pageRequest(menu::LobbyRequest::Kind::DownloadMap));
    frame();
    frame();
    REQUIRE(guest.mapDownload().status == game::MapDownloadStatus::Receiving);

    session.send(pageRequest(menu::LobbyRequest::Kind::SetMap, other));
    for (int i = 0; i < 3; ++i) {
        frame();
    }
    CHECK(guest.mapDownload().status == game::MapDownloadStatus::Aborted);
    CHECK(room.state().slots[1].mapBytesDone == 0);
    CHECK_FALSE(fs::exists(root / "Guest"));
    CHECK(guest.players().mapDownload == menu::MapDownloadView::Button);
    CHECK_FALSE(guest.takeInstalled());

    REQUIRE(guest.canDownloadMap());
    download();
    REQUIRE(guest.mapDownload().status == game::MapDownloadStatus::Done);
    frame();
    CHECK(room.state().slots[1].mapBytesTotal == 0);

    // Back on the first map, under its non-ASCII name.
    session.send(pageRequest(menu::LobbyRequest::Kind::SetMap, meadow));
    frame();
    download();
    REQUIRE(guest.mapDownload().status == game::MapDownloadStatus::Done);
    const content::MapEntry* held = host::findLobbyMap(guest.maps(), meadow, room.state().mapHash);
    REQUIRE(held != nullptr);
    CHECK(held->name == content::downloadedMapName(meadow, room.state().mapHash));
    CHECK(content::mapContentHash(*held) == room.state().mapHash);
    CHECK(data::readMap(held->mapPath).ok());
    // Both downloads are listed, the page names the guest's own copy and the last one is handed out once.
    CHECK(guest.maps().size() == 2);
    CHECK(guest.players().heldMapName == held->name);
    const std::optional<content::MapEntry> installed = guest.takeInstalled();
    REQUIRE(installed);
    CHECK(installed->name == held->name);
    CHECK_FALSE(guest.takeInstalled());
    CHECK_FALSE(guest.canDownloadMap());
    guest.send(pageRequest(menu::LobbyRequest::Kind::SetReady, {}, 1));
    frame();
    CHECK(room.state().slots[1].ready);

    // A room that sends no maps, as a dedicated server's, leaves neither button nor bar.
    net::LoopbackPair silent = net::makeLoopbackPair(game::LobbySession::kRoomPeer, kGuest);
    game::JoinedLink unoffered;
    unoffered.host = game::LobbySession::kRoomPeer;
    unoffered.self = kGuest;
    unoffered.state = room.state();
    unoffered.state.mapsOffered = false;
    unoffered.transport = std::move(silent.second);
    game::RemoteLobby lacking(std::move(unoffered), {}, "Location %d",
                              [](const content::MapEntry& map) { return content::mapContentHash(map); });
    lacking.enableMapDownloads(downloadTarget(tables, root / "other"));
    CHECK(lacking.players().mapDownload == menu::MapDownloadView::None);
    fs::remove_all(root);
}

TEST_CASE("A late answer to an earlier map request leaves the running one", "[game][lobby]") {
    ScriptedHost host;
    host.click();
    host.chooseMap("B");
    host.click();
    REQUIRE(host.guest->mapDownload().status == game::MapDownloadStatus::Requested);

    const net::MapAbort refusal{.transferId = 0, .reason = net::MapAbortReason::Unavailable};
    host.tell(refusal);
    CHECK(host.guest->mapDownload().status == game::MapDownloadStatus::Requested);
    host.tell(refusal);
    CHECK(host.guest->mapDownload().status == game::MapDownloadStatus::Failed);

    // The same for an offer of the same map, which would feed the newer request with a dropped transfer.
    host.click();
    host.chooseMap("C");
    host.click();
    host.tell(net::MapOffer{.transferId = 1, .mapHash = 1, .packedBytes = 10, .rawBytes = 10});
    CHECK(host.guest->mapDownload().status == game::MapDownloadStatus::Requested);
    host.tell(net::MapOffer{.transferId = 2, .mapHash = 1, .packedBytes = 20, .rawBytes = 20});
    CHECK(host.guest->mapDownload().total == 20);
}

TEST_CASE("A guest whose host goes silent gets the download button back", "[game][lobby]") {
    ScriptedHost host;
    host.click();
    host.guest->expireDownload(1'000);
    host.tell(net::MapOffer{.transferId = 1, .mapHash = 1, .packedBytes = 10, .rawBytes = 10});
    host.guest->expireDownload(20'000);
    host.tell(net::MapChunk{.transferId = 1, .offset = 0, .bytes = {std::byte{0}}});
    host.guest->expireDownload(40'000);
    host.guest->expireDownload(40'000 + net::kMapStallMs - 1);
    REQUIRE(host.guest->mapDownload().status == game::MapDownloadStatus::Receiving);
    host.guest->expireDownload(40'000 + net::kMapStallMs);
    CHECK(host.guest->mapDownload().status == game::MapDownloadStatus::Failed);
    CHECK(host.guest->players().mapDownload == menu::MapDownloadView::Button);
}

TEST_CASE("Guests download at once, and one that leaves does not hold up the other", "[game][lobby]") {
    const fs::path root = fs::temp_directory_path() / "kr_map_download_two_test";
    fs::remove_all(root);
    writeMap(root / "host", u8"Meadow", 300'000);
    const content::MapCatalog catalog =
        content::MapCatalog::scan(root / "host", std::vector<std::string>{"eng"});

    HostedRoom hosted(catalog, root);
    game::RemoteLobby& first = hosted.join(kGuest, "First");
    game::RemoteLobby& second = hosted.join(kGuest + 1, "Second");
    hosted.session.send(pageRequest(menu::LobbyRequest::Kind::SetMap, "Meadow"));
    hosted.frame();
    first.send(pageRequest(menu::LobbyRequest::Kind::DownloadMap));
    second.send(pageRequest(menu::LobbyRequest::Kind::DownloadMap));
    hosted.frame();
    hosted.frame();
    REQUIRE(first.mapDownload().status == game::MapDownloadStatus::Receiving);
    REQUIRE(second.mapDownload().status == game::MapDownloadStatus::Receiving);

    second.leave();
    for (int i = 0; i < 100 && first.mapDownload().status != game::MapDownloadStatus::Done; ++i) {
        hosted.frame();
    }
    CHECK(first.mapDownload().status == game::MapDownloadStatus::Done);
    CHECK(second.mapDownload().status == game::MapDownloadStatus::Aborted);
    CHECK_FALSE(fs::exists(root / "Second"));
    CHECK_FALSE(fs::exists(root / "First" / ".incoming"));
    fs::remove_all(root);
}
TEST_CASE("A room offers no download of a map its machine cannot send", "[game][lobby]") {
    const fs::path root = fs::temp_directory_path() / "kr_map_download_unheld_test";
    fs::remove_all(root);
    writeMap(root / "host", u8"Meadow", 1'000);
    const content::MapCatalog catalog =
        content::MapCatalog::scan(root / "host", std::vector<std::string>{"eng"});

    HostedRoom hosted(catalog, root);
    game::RemoteLobby& guest = hosted.join(kGuest, "Guest");
    hosted.sendsMaps = false;
    hosted.session.send(pageRequest(menu::LobbyRequest::Kind::SetMap, "Meadow"));
    hosted.frame();
    hosted.frame();
    CHECK_FALSE(hosted.session.room().state().mapsOffered);
    CHECK_FALSE(guest.canDownloadMap());
    CHECK(guest.players().mapDownload == menu::MapDownloadView::None);
    fs::remove_all(root);
}