#include "lobby_session.hpp"
#include "rejoin_key_source.hpp"

#include <kr/menu/lobby_setup.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>
#include <fstream>
#include <utility>
#include <variant>
#include <vector>

using namespace kr;

namespace {

    // A map with four locations, of which 0, 2 and 3 a human can take, with a .map and a .dat on disk for
    // the content hash.
    content::MapEntry testMap(std::string name) {
        content::MapEntry map;
        map.name = std::move(name);
        const std::filesystem::path folder =
            std::filesystem::temp_directory_path() / "kr_lobby_session_test" / map.name;
        std::filesystem::create_directories(folder);
        std::ofstream(folder / (map.name + ".map"), std::ios::binary) << "map " << map.name;
        std::ofstream(folder / (map.name + ".dat"), std::ios::binary) << "dat";
        map.mapPath = folder / (map.name + ".map");
        map.locCount = 4;
        map.fightMode = true;
        map.sizeX = 96;
        map.sizeY = 96;
        map.locations.locations = {
            {.canBeHuman = true, .canBeClassicAI = false, .canBeAdvancedAI = false, .color = {}},
            {.canBeHuman = false, .canBeClassicAI = true, .canBeAdvancedAI = false, .color = {}},
            {.canBeHuman = true, .canBeClassicAI = false, .canBeAdvancedAI = false, .color = {}},
            {.canBeHuman = true, .canBeClassicAI = false, .canBeAdvancedAI = false, .color = {}}};
        return map;
    }

    menu::LobbyRequest playersRequest(menu::PlayersEventKind kind, int row, int value) {
        return {.kind = menu::LobbyRequest::Kind::Players,
                .players = {.kind = kind, .row = row, .value = value},
                .text = {},
                .value = 0,
                .chatMode = menu::ChatMode::All};
    }

    menu::LobbyRequest pageRequest(menu::LobbyRequest::Kind kind, std::string text = {}, int value = 0) {
        return {.kind = kind,
                .players = {},
                .text = std::move(text),
                .value = value,
                .chatMode = menu::ChatMode::All};
    }

    // The last players model and the match request among `events`.
    struct Answers {
        std::optional<menu::LobbyPlayers> players;
        std::vector<game::LobbyChat> chat;
        std::optional<content::MatchRequest> start;
    };

    Answers collect(std::vector<game::LobbyEvent> events) {
        Answers answers;
        for (game::LobbyEvent& event : events) {
            if (auto* players = std::get_if<menu::LobbyPlayers>(&event)) {
                answers.players = std::move(*players);
            } else if (auto* line = std::get_if<game::LobbyChat>(&event)) {
                answers.chat.push_back(std::move(*line));
            } else {
                answers.start = std::get<content::MatchRequest>(std::move(event));
            }
        }
        return answers;
    }

}

TEST_CASE("Lobby locations and colours convert between the menu and the wire", "[game][lobby]") {
    CHECK(game::wireLocation(0) == net::kRandomLocation);
    CHECK(game::wireLocation(1) == std::uint8_t{0});
    CHECK(game::wireLocation(12) == std::uint8_t{11});
    CHECK_FALSE(game::wireLocation(-1).has_value()); // spectate: no wire kind
    CHECK(game::menuLocation(net::kRandomLocation) == 0);
    CHECK(game::menuLocation(0) == 1);
    CHECK(game::menuLocation(11) == 12);
    for (int location = 0; location <= 12; ++location) {
        CHECK(game::menuLocation(*game::wireLocation(location)) == location);
    }

    CHECK(game::menuColor(0) == 0U);
    CHECK(game::menuColor(1) == menu::kMpColors[0]);
    CHECK(game::menuColor(26) == menu::kMpColors[25]);
    CHECK(game::menuColor(27) == 0U);
    for (std::uint8_t color = 1; color <= 26; ++color) {
        CHECK(menu::mpColorIndex(game::menuColor(color)) == color);
    }
}

TEST_CASE("A lobby map key gives the map's hash and its human locations", "[game][lobby]") {
    const std::vector<content::MapEntry> maps = {testMap("Alpha"), testMap("Beta")};
    const auto hashOf = [](const content::MapEntry& map) -> std::optional<std::uint32_t> {
        return map.name == "Alpha" ? 0x1234U : map.name == "Beta" ? std::optional{0x5678U} : std::nullopt;
    };
    const host::LobbyMap alpha = game::lobbyMap(maps[0], 0x1234U);
    CHECK(alpha.humanLocations == std::vector<std::uint8_t>{0, 2, 3});
    CHECK(alpha.hash == 0x1234U);
    CHECK(game::findLobbyMap(maps, "Beta") == &maps[1]);
    CHECK(game::findLobbyMap(maps, "Gamma") == nullptr);

    const net::LobbyState state{};
    const std::vector<net::Message> setMap =
        game::wireRequests(pageRequest(menu::LobbyRequest::Kind::SetMap, "Alpha"), state, maps, hashOf);
    REQUIRE(setMap.size() == 1);
    const auto& request = std::get<net::LobbyRequest>(setMap[0]);
    CHECK(request.kind == net::LobbyRequestKind::SetMap);
    CHECK(request.text == "Alpha");
    CHECK(request.value == alpha.hash);
    CHECK(game::wireRequests(pageRequest(menu::LobbyRequest::Kind::SetMap, "Gamma"), state, maps, hashOf)
              .empty());
    // A map whose files cannot be hashed is not requested.
    const std::vector<content::MapEntry> unreadable = {testMap("Delta")};
    CHECK(
        game::wireRequests(pageRequest(menu::LobbyRequest::Kind::SetMap, "Delta"), state, unreadable, hashOf)
            .empty());

    // The menu's 1-based location goes out 0-based; spectating has no wire kind.
    const std::vector<net::Message> location =
        game::wireRequests(playersRequest(menu::PlayersEventKind::Location, 0, 3), state, maps, hashOf);
    REQUIRE(location.size() == 1);
    CHECK(std::get<net::LobbyRequest>(location[0]).value == 2U);
    CHECK(game::wireRequests(playersRequest(menu::PlayersEventKind::Location, 0, -1), state, maps, hashOf)
              .empty());
}

TEST_CASE("The player menu's kick, ban and promote reach the wire with their row", "[game][lobby]") {
    const net::LobbyState state{};
    const std::vector<content::MapEntry> maps;
    const game::MapHashLookup noHash = [](const content::MapEntry&) { return std::nullopt; };
    const std::array<std::pair<menu::PlayersEventKind, net::LobbyRequestKind>, 3> kinds = {
        {{menu::PlayersEventKind::Kick, net::LobbyRequestKind::Kick},
         {menu::PlayersEventKind::Ban, net::LobbyRequestKind::Ban},
         {menu::PlayersEventKind::Promote, net::LobbyRequestKind::Promote}}};
    for (const auto& [menuKind, wireKind] : kinds) {
        const std::vector<net::Message> out =
            game::wireRequests(playersRequest(menuKind, 3, 0), state, maps, noHash);
        REQUIRE(out.size() == 1);
        CHECK(std::get<net::LobbyRequest>(out[0]).kind == wireKind);
        CHECK(std::get<net::LobbyRequest>(out[0]).row == 3);
    }
    CHECK(
        game::wireRequests(playersRequest(menu::PlayersEventKind::Mute, 3, 0), state, maps, noHash).empty());
}

TEST_CASE("The lobby room's state comes back to the page in the menu's terms", "[game][lobby]") {
    const std::vector<content::MapEntry> maps = {testMap("Alpha")};
    game::LobbySession session(maps, "Location %d", 42, "Owner", 7, kr::testing::testRejoinKeys());
    Answers joined = collect(session.poll());
    REQUIRE(joined.players);
    CHECK(joined.players->hostRow == 0);
    CHECK(joined.players->myRow == 0);
    CHECK(joined.players->slots[0].kind == menu::LobbySlotKind::Human);
    CHECK(joined.players->slots[0].name == "Owner");
    CHECK(joined.players->slots[0].flagSprite == 7);
    CHECK(joined.players->slots[0].playerId == game::LobbySession::kOwnerPeer);
    CHECK(joined.players->slots[0].ready);
    CHECK_FALSE(joined.players->slots[0].hasMap);
    CHECK(joined.players->locationNumbers.empty());

    session.send(pageRequest(menu::LobbyRequest::Kind::SetMap, "Alpha"));
    session.send(playersRequest(menu::PlayersEventKind::Location, 0, 3));
    session.send(playersRequest(menu::PlayersEventKind::Color, 0, 5));
    session.send(playersRequest(menu::PlayersEventKind::Team, 0, 2));
    session.send(pageRequest(menu::LobbyRequest::Kind::Chat, "hello"));
    Answers edited = collect(session.poll());
    REQUIRE(edited.players);
    CHECK(edited.players->locationNumbers == std::vector<int>{1, 3, 4});
    CHECK(edited.players->locationNames ==
          std::vector<std::string>{"Location 1", "Location 3", "Location 4"});
    CHECK(edited.players->mapSelected);
    const menu::LobbySlot& own = edited.players->slots[0];
    CHECK(own.location == 3);
    CHECK(own.colorAbgr == menu::kMpColors[4]);
    CHECK(own.team == 2);
    CHECK(own.hasMap);
    REQUIRE(edited.chat.size() == 1);
    CHECK(edited.chat[0].senderRow == 0);
    CHECK(edited.chat[0].text == "hello");
    CHECK_FALSE(edited.start);
    CHECK(edited.players->dynamicFog); // a new room plays dynamic fog

    // The owner's checkbox reaches the room and comes back to the page.
    menu::LobbyRequest options = pageRequest(menu::LobbyRequest::Kind::SetOptions);
    options.dynamicFog = false;
    session.send(options);
    const Answers changed = collect(session.poll());
    REQUIRE(changed.players);
    CHECK_FALSE(changed.players->dynamicFog);
    CHECK_FALSE(session.room().state().fog);
}

TEST_CASE("A lobby Start gives the match request of the lobby's slots and seed", "[game][lobby]") {
    const std::vector<content::MapEntry> maps = {testMap("Alpha")};
    game::LobbySession session(maps, "Location %d", 42, "Owner", 0, kr::testing::testRejoinKeys());
    session.send(pageRequest(menu::LobbyRequest::Kind::SetMap, "Alpha"));
    session.send(playersRequest(menu::PlayersEventKind::Location, 0, 4));
    session.send(playersRequest(menu::PlayersEventKind::Team, 0, 1));
    session.send(playersRequest(menu::PlayersEventKind::Color, 0, 3));
    session.send(pageRequest(menu::LobbyRequest::Kind::Start));
    const Answers answers = collect(session.poll());
    REQUIRE(answers.start);
    REQUIRE(session.room().matchStart());
    const net::MatchStart& start = *session.room().matchStart();

    // What a lobby start of the same rows builds directly (7.1a): the map, the Human slots, the own hand and
    // colour, and the room's seed.
    content::MatchRequest expected{.mapPath = maps[0].mapPath,
                                   .seed = start.seed,
                                   .hand = std::uint8_t{3},
                                   .color = data::Rgb8{.r = 0xFF, .g = 0xB5, .b = 0x00}, // kMpColors[2]
                                   .fightMode = true,
                                   .dynamicFog = true,
                                   .slots = {{.kind = content::SlotKind::Human,
                                              .location = 3,
                                              .team = 1,
                                              .color = data::Rgb8{.r = 0xFF, .g = 0xB5, .b = 0x00}}}};
    CHECK(answers.start->mapPath == expected.mapPath);
    CHECK(answers.start->seed == expected.seed);
    CHECK(answers.start->seed != 0U);
    CHECK(answers.start->hand == expected.hand);
    CHECK(answers.start->color == expected.color);
    CHECK(answers.start->fightMode == expected.fightMode);
    CHECK(answers.start->dynamicFog == expected.dynamicFog);
    CHECK(answers.start->slots == expected.slots);

    // The same room history draws the same seed.
    game::LobbySession again(maps, "Location %d", 42, "Owner", 0, kr::testing::testRejoinKeys());
    again.send(pageRequest(menu::LobbyRequest::Kind::SetMap, "Alpha"));
    again.send(playersRequest(menu::PlayersEventKind::Location, 0, 4));
    again.send(playersRequest(menu::PlayersEventKind::Team, 0, 1));
    again.send(playersRequest(menu::PlayersEventKind::Color, 0, 3));
    again.send(pageRequest(menu::LobbyRequest::Kind::Start));
    const Answers repeated = collect(again.poll());
    REQUIRE(repeated.start);
    CHECK(repeated.start->seed == answers.start->seed);
}

TEST_CASE("A match start whose map hash differs from the local map's is refused", "[game][lobby]") {
    const std::vector<content::MapEntry> maps = {testMap("Alpha")};
    const auto hashOf = [](const content::MapEntry&) -> std::optional<std::uint32_t> { return 0x1234U; };
    const auto unreadable = [](const content::MapEntry&) -> std::optional<std::uint32_t> {
        return std::nullopt;
    };
    net::MatchStart start{.mapKey = "Alpha", .mapHash = 0x1234U, .seed = 5};
    start.slots.push_back({.kind = net::LobbySlotKind::Human, .location = 0, .peer = 1, .hand = 0});
    CHECK(game::lobbyMatchRequest(start, 1, maps, hashOf).has_value());
    start.mapHash = 0x1235U;
    CHECK_FALSE(game::lobbyMatchRequest(start, 1, maps, hashOf).has_value());
    start.mapHash = 0x1234U;
    CHECK_FALSE(game::lobbyMatchRequest(start, 1, maps, unreadable).has_value());
}

TEST_CASE("A lobby reopened after its match shows the same slots and starts again with another seed",
          "[game][lobby]") {
    const std::vector<content::MapEntry> maps = {testMap("Alpha")};
    game::LobbySession session(maps, "Location %d", 42, "Owner", 0, kr::testing::testRejoinKeys());
    session.send(pageRequest(menu::LobbyRequest::Kind::SetMap, "Alpha"));
    session.send(playersRequest(menu::PlayersEventKind::Team, 0, 1));
    session.send(playersRequest(menu::PlayersEventKind::Color, 0, 3));
    session.send(pageRequest(menu::LobbyRequest::Kind::Start));
    const Answers first = collect(session.poll());
    REQUIRE(first.start);

    session.reopen(43);
    const menu::LobbyPlayers players = session.players();
    CHECK(players.mapName == "Alpha");
    CHECK(players.slots[0].location == 0); // Random stays Random
    CHECK(players.slots[0].team == 1);
    CHECK(players.slots[0].colorAbgr == menu::kMpColors[2]);
    CHECK(players.slots[0].ready);

    session.send(pageRequest(menu::LobbyRequest::Kind::Start));
    const Answers second = collect(session.poll());
    REQUIRE(second.start);
    CHECK(second.start->seed != first.start->seed);
}

TEST_CASE("Chat that follows the match start reaches the owner, also across a reopen", "[game][lobby]") {
    const std::vector<content::MapEntry> maps = {testMap("Alpha")};
    game::LobbySession session(maps, "Location %d", 42, "Owner", 0, kr::testing::testRejoinKeys());
    session.send(pageRequest(menu::LobbyRequest::Kind::SetMap, "Alpha"));
    session.send(pageRequest(menu::LobbyRequest::Kind::Start));
    // The room relays a line posted in the match only through its router, so the lines are put on the wire
    // by hand, behind the MatchStart the room has just sent.
    session.room().poll();
    const auto relay = [&](std::string text) {
        static_cast<void>(session.roomEnd().send(
            game::LobbySession::kOwnerPeer,
            net::encodeMessage(net::LobbyChatLine{.senderRow = 0, .text = std::move(text)})));
    };
    relay("one");
    relay("two");
    const Answers started = collect(session.poll());
    REQUIRE(started.start);
    REQUIRE(started.chat.size() == 2);
    CHECK(started.chat[0].text == "one");
    CHECK(started.chat[1].text == "two");

    relay("three");
    session.reopen(43);
    const Answers reopened = collect(session.poll());
    REQUIRE(reopened.chat.size() == 1);
    CHECK(reopened.chat[0].text == "three");
}

TEST_CASE("The players model carries the room's game speed step, capped at the bar's end", "[game][lobby]") {
    net::LobbyState state;
    state.speedStep = 7;
    CHECK(game::lobbyPlayers(state, 1, nullptr, "").speedStep == 7);
    state.speedStep = 200;
    CHECK(game::lobbyPlayers(state, 1, nullptr, "").speedStep == menu::kLobbySpeedSteps);
}
