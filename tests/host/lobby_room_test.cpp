#include "../support/rejoin_key_source.hpp"

#include <kr/host/host.hpp>
#include <kr/host/lobby_room.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/house.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

    using kr::host::LobbyMap;
    using kr::host::LobbyRoom;
    using kr::host::LobbySave;
    using namespace kr::net;

    constexpr PeerId kRoomId = 100;
    constexpr PeerId kOwner = 1;
    constexpr PeerId kGuest = 2;
    constexpr std::uint32_t kTwoHash = 7;
    constexpr std::uint32_t kFixedHash = 9;
    constexpr std::uint32_t kLockedHash = 11;
    constexpr std::uint32_t kComputerHash = 13;

    // "Maps/Two": humans may take locations 0 and 1. "Maps/Fixed": teams and colours fixed by the map.
    // "Maps/Locked": classic fog, locked. "Maps/Computer": computer places have every colour but 1 and 2.
    std::optional<LobbyMap> lookup(std::string_view key) {
        if (key == "Maps/Two") {
            return LobbyMap{
                .hash = kTwoHash, .humanLocations = {1, 0}, .blockTeams = false, .blockColors = false};
        }
        if (key == "Maps/Fixed") {
            return LobbyMap{
                .hash = kFixedHash, .humanLocations = {0, 1}, .blockTeams = true, .blockColors = true};
        }
        if (key == "Maps/Locked") {
            return LobbyMap{.hash = kLockedHash,
                            .humanLocations = {0, 1},
                            .fog = kr::content::MapFog{.dynamic = false, .locked = true}};
        }
        if (key == "Maps/Computer") {
            LobbyMap map{.hash = kComputerHash, .humanLocations = {0, 1}};
            for (std::uint8_t color = 3; color <= kMaxLobbyColor; ++color) {
                map.takenColors.push_back(color);
            }
            return map;
        }
        return std::nullopt;
    }

    // A peer's end of its loopback link to the room.
    struct Client {
        explicit Client(PeerId id) : link(makeLoopbackPair(kRoomId, id)) {}

        void send(const Message& message) const {
            static_cast<void>(link.second->send(kRoomId, encodeMessage(message)));
        }

        std::vector<Message> received() const {
            std::vector<Message> result;
            for (const Received& message : link.second->poll()) {
                const auto decoded = decodeMessage(message.bytes);
                REQUIRE(decoded.has_value());
                result.push_back(*decoded);
            }
            return result;
        }

        LoopbackPair link;
    };

    LobbyRequest request(LobbyRequestKind kind, std::uint8_t row = 0, std::uint32_t value = 0,
                         std::string text = {}) {
        return LobbyRequest{.kind = kind, .row = row, .value = value, .text = std::move(text)};
    }

    // The owner in row 0 and the guest in row 1, both joined, their join broadcasts taken.
    struct Room {
        explicit Room(std::uint64_t entropy = 42, kr::host::LobbyMapLookup maps = lookup)
            : room(kOwner, std::move(maps), entropy, kr::testing::testRejoinKeys()) {
            room.acceptAnyBuild();
            REQUIRE(room.addPeer(*owner.link.first, kOwner));
            REQUIRE(room.addPeer(*guest.link.first, kGuest));
            owner.send(LobbyJoin{.name = "Owner", .flag = 1});
            guest.send(LobbyJoin{.name = "Guest", .flag = 2});
            room.poll();
            static_cast<void>(owner.received());
            static_cast<void>(guest.received());
        }

        // Sends `message` from `client`, lets the room take it and returns whether the state changed.
        bool ask(const Client& client, const Message& message) {
            const std::uint32_t before = room.state().version;
            client.send(message);
            room.poll();
            return room.state().version != before;
        }

        void readyGuestOnMap() {
            REQUIRE(ask(owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
            REQUIRE(ask(guest, request(LobbyRequestKind::SetReady, 1, 1)));
        }

        Client owner{kOwner};
        Client guest{kGuest};
        LobbyRoom room;
    };

    LobbySave savedMatch() {
        return {
            .name = "Saved match",
            .tick = 0x1'0000'0002ULL,
            .mapKey = "Maps/Two",
            .mapHash = kTwoHash,
            .fightMode = true,
            .speedTenths = 17,
            .inputDelay = 5,
            .seed = 0xA'1234'5678ULL,
            .hands = {{.hand = 0, .location = 1, .name = "Owner", .team = 2, .color = 7, .inMatch = true},
                      {.hand = 4, .location = 0, .name = "Returning", .team = 3, .color = 9, .inMatch = true},
                      {.hand = 9, .location = 2, .name = "Departed", .team = 3, .color = 10}}};
    }

    LobbyState lastState(const std::vector<Message>& messages) {
        REQUIRE(!messages.empty());
        REQUIRE(std::holds_alternative<LobbyStateMsg>(messages.back()));
        return std::get<LobbyStateMsg>(messages.back()).state;
    }

}

TEST_CASE("the room redraws zero and duplicate keys and gives each key only to its joiner", "[host]") {
    constexpr std::uint64_t firstKey = 0x1234'5678'FEDC'BA98;
    constexpr std::uint64_t secondKey = 0xABCDE'F012'3456'789;
    constexpr std::array draws{std::uint64_t{0}, firstKey, firstKey, secondKey};
    std::size_t draw = 0;
    Client owner(kOwner);
    Client guest(kGuest);
    LobbyRoom room(kOwner, lookup, 42, [&] { return draws.at(draw++); });
    room.setRemoteOwner();
    room.acceptAnyBuild();
    REQUIRE(room.addPeer(*owner.link.first, kOwner));
    REQUIRE(room.addPeer(*guest.link.first, kGuest));
    owner.send(LobbyJoin{.name = "Owner"});
    guest.send(LobbyJoin{.name = "Guest"});
    room.poll();
    CHECK(draw == draws.size());

    owner.send(request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two"));
    room.poll();
    guest.send(request(LobbyRequestKind::SetReady, 1, 1));
    room.poll();
    owner.send(request(LobbyRequestKind::Start));
    room.poll();
    REQUIRE(room.started());

    const auto checkMessages = [=](const Client& client, PeerId peer, std::uint64_t key) {
        std::size_t acceptedCount = 0;
        std::size_t states = 0;
        std::size_t starts = 0;
        for (const Message& message : client.received()) {
            if (const auto* accepted = std::get_if<JoinAccepted>(&message)) {
                CHECK(accepted->peer == peer);
                CHECK(accepted->rejoinKey == key);
                ++acceptedCount;
            } else {
                states += std::holds_alternative<LobbyStateMsg>(message);
                starts += std::holds_alternative<MatchStart>(message);
                const auto bytes = encodeMessage(message);
                for (const std::uint64_t secret : {firstKey, secondKey}) {
                    const auto rejoin = encodeMessage(Rejoin{.rejoinKey = secret});
                    const auto keyBytes = std::span(rejoin).subspan(2, sizeof(secret));
                    CHECK(std::ranges::search(bytes, keyBytes).empty());
                }
            }
        }
        CHECK(acceptedCount == 1);
        CHECK(states > 0);
        CHECK(starts == 1);
    };
    checkMessages(owner, kOwner, firstKey);
    checkMessages(guest, kGuest, secondKey);
}

TEST_CASE("lobby room seats joiners and broadcasts every accepted change to every joined peer", "[host]") {
    Room fixture;
    const LobbyState& state = fixture.room.state();
    CHECK(state.owner == kOwner);
    REQUIRE(state.slots.size() == kMaxLobbySlots);
    CHECK(state.slots[0].peer == kOwner);
    CHECK(state.slots[0].ready);
    CHECK(state.slots[1].peer == kGuest);
    CHECK(state.slots[1].name == "Guest");
    CHECK_FALSE(state.slots[1].ready);

    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetColor, 1, 26)));
    const std::uint32_t version = fixture.room.state().version;
    for (const Client* client : {&fixture.owner, &fixture.guest}) {
        const LobbyState seen = lastState(client->received());
        CHECK(seen.version == version);
        CHECK(seen.slots[1].color == 26);
    }
}

TEST_CASE("lobby room refuses owner-only requests from a guest and sends nothing", "[host]") {
    Room fixture;
    fixture.readyGuestOnMap();
    static_cast<void>(fixture.owner.received());
    static_cast<void>(fixture.guest.received());
    for (const LobbyRequest& asked :
         {request(LobbyRequestKind::Kick, 0), request(LobbyRequestKind::Ban, 0),
          request(LobbyRequestKind::Promote, 1), request(LobbyRequestKind::Start),
          request(LobbyRequestKind::SetMap, 0, 0, ""), request(LobbyRequestKind::SetOptions, 0, 3),
          request(LobbyRequestKind::SetFlags, 0, 1), request(LobbyRequestKind::SetSlotKind, 2, 1)}) {
        CHECK_FALSE(fixture.ask(fixture.guest, asked));
    }
    CHECK_FALSE(fixture.room.started());
    CHECK(fixture.owner.received().empty());
    CHECK(fixture.guest.received().empty());
}

TEST_CASE("a lobby save fixes the setup and seats humans by saved owner name", "[host]") {
    Room fixture;
    const LobbySave save = savedMatch();
    fixture.readyGuestOnMap();
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetFlags, 0, 3)));
    fixture.room.setOfferedSaves({save.name});
    CHECK(lastState(fixture.guest.received()).offeredSaves == std::vector{save.name});

    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetSave, 0, 0, save.name)));
    CHECK(fixture.room.takeSaveRequest() == save.name);
    CHECK_FALSE(fixture.room.takeSaveRequest().has_value());
    REQUIRE(fixture.room.enterSaveMode(save));
    const LobbyState state = lastState(fixture.guest.received());
    CHECK(state.saveName == save.name);
    CHECK(state.saveTick == save.tick);
    CHECK(state.mapKey == save.mapKey);
    CHECK(state.mapHash == save.mapHash);
    CHECK(state.fightMode);
    CHECK(state.speedStep == 7);
    REQUIRE(fixture.room.saveDescription().has_value());
    CHECK(fixture.room.saveDescription()->inputDelay == save.inputDelay);
    CHECK(fixture.room.saveDescription()->seed == save.seed);
    CHECK_FALSE(state.hostDoesSetup);
    CHECK_FALSE(state.randomizeTeamLocations);
    REQUIRE(state.savedHands.size() == 3);
    CHECK(state.savedHands[0].location == 1);
    CHECK_FALSE(state.savedHands[2].inMatch);
    CHECK(state.slots[0].location == 0);
    CHECK(state.slots[0].team == 2);
    CHECK(state.slots[0].color == 7);
    CHECK(state.slots[0].ready);
    CHECK(state.slots[1].location == kRandomLocation);
    CHECK_FALSE(state.slots[1].ready);
    CHECK(state.slots[2].kind == LobbySlotKind::Open);
    CHECK(std::ranges::all_of(std::span(state.slots).subspan(3),
                              [](const LobbySlotState& slot) { return slot.kind == LobbySlotKind::Closed; }));

    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::Start)));
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetLocation, 1, 0)));
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetLocation, 1, 1)));
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetLocation, 1, 9)));
    CHECK(fixture.room.state().slots[1].location == 9);
    CHECK(fixture.room.state().slots[1].team == 3);
    CHECK(fixture.room.state().slots[1].color == 10);
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetTeam, 0, 1)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetColor, 0, 5)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetOptions, 0, 0)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetFlags, 0, 3)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetSlotKind, 3)));

    constexpr PeerId returning = 3;
    Client joiner(returning);
    REQUIRE(fixture.room.addPeer(*joiner.link.first, returning));
    REQUIRE(fixture.ask(joiner, LobbyJoin{.name = "Returning"}));
    CHECK(lastState(joiner.received()).slots[2].location == 4);
    REQUIRE(fixture.ask(joiner, request(LobbyRequestKind::SetReady, 2, 1)));

    SECTION("Start uses the saved setup and hands") {
        fixture.owner.send(request(LobbyRequestKind::Start));
        fixture.room.poll();
        REQUIRE(fixture.room.matchStart());
        const MatchStart& start = *fixture.room.matchStart();
        CHECK(start.inputDelay == save.inputDelay);
        CHECK(start.speedTenths == save.speedTenths);
        CHECK(start.seed == save.seed);
        REQUIRE(start.slots.size() == 3);
        CHECK(start.slots[2].peer == returning);
        CHECK(start.slots[2].location == 0);
        CHECK(start.slots[2].hand == 4);
    }

    SECTION("SetMap restores the map setup") {
        REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
        const LobbyState& map = fixture.room.state();
        CHECK(map.saveName.empty());
        CHECK(map.saveTick == 0);
        CHECK(map.savedHands.empty());
        CHECK(map.offeredSaves == std::vector{save.name});
        CHECK(map.slots[0].location == kRandomLocation);
        CHECK(map.slots[0].color == 0);
        CHECK(map.slots[3].kind == LobbySlotKind::Open);
        CHECK_FALSE(fixture.room.saveDescription().has_value());
    }
}

TEST_CASE("a resumed save keeps its fog, and leaving it restores the owner's choice", "[host]") {
    Room fixture;
    fixture.readyGuestOnMap();
    const bool saved = GENERATE(false, true);
    // The room's choice is the opposite of the save's.
    if (saved) {
        REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetOptions, 0, 0)));
    }
    LobbySave save = savedMatch();
    save.fog = saved;
    REQUIRE(fixture.room.enterSaveMode(save));
    CHECK(fixture.room.state().fog == saved);
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetOptions, 0, saved ? 0 : 2)));
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetLocation, 1, 9)));
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));

    SECTION("Start sends the saved fog") {
        fixture.owner.send(request(LobbyRequestKind::Start));
        fixture.room.poll();
        REQUIRE(fixture.room.matchStart());
        CHECK(fixture.room.matchStart()->fog == saved);
    }
    SECTION("SetMap brings back the choice") {
        REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
        CHECK(fixture.room.state().fog != saved);
    }
}

TEST_CASE("a map sets the room's fog, a locked one refuses a change, and others keep the owner's choice",
          "[host]") {
    Room fixture;
    const auto choose = [&](std::uint32_t hash, std::string key) {
        REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, hash, std::move(key))));
    };
    choose(kLockedHash, "Maps/Locked");
    CHECK_FALSE(fixture.room.state().fog);
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetOptions, 0, 2)));
    CHECK_FALSE(fixture.room.state().fog);
    // The other options still pass with the fog as shown, which is not the owner's choice of fog.
    CHECK(fixture.ask(fixture.owner, request(LobbyRequestKind::SetOptions, 0, 1U << 8U)));
    choose(kTwoHash, "Maps/Two");
    CHECK(fixture.room.state().fog);

    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetOptions, 0, 0)));
    choose(kLockedHash, "Maps/Locked");
    choose(kTwoHash, "Maps/Two");
    CHECK_FALSE(fixture.room.state().fog);
}

TEST_CASE("a lobby save of three hands starts with two players", "[host]") {
    Room fixture;
    const LobbySave save = savedMatch();
    fixture.readyGuestOnMap();
    fixture.room.setOfferedSaves({save.name});
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetSave, 0, 0, save.name)));
    REQUIRE(fixture.room.takeSaveRequest() == save.name);
    REQUIRE(fixture.room.enterSaveMode(save));
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetLocation, 1, 9)));
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));

    fixture.owner.send(request(LobbyRequestKind::Start));
    fixture.room.poll();
    REQUIRE(fixture.room.matchStart());
    const MatchStart& start = *fixture.room.matchStart();
    REQUIRE(start.slots.size() == 2);
    CHECK(start.slots[0].hand == 0);
    CHECK(start.slots[1].hand == 9);
    const auto absent = kr::host::absentSavedHands(save.hands, start);
    REQUIRE(absent.size() == 1);
    CHECK(absent[0].hand == 4);
    CHECK(absent[0].name == "Returning");
    CHECK(absent[0].location == 0);
    CHECK_FALSE(absent[0].inMatch);
}

TEST_CASE("the room refuses unavailable saves and saves with too few seats", "[host]") {
    Room fixture;
    fixture.readyGuestOnMap();
    const LobbySave save = savedMatch();
    fixture.room.setOfferedSaves({save.name, "Unreadable"});
    const auto refusedBefore = fixture.room.refused();
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetSave, 0, 0, save.name)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetSave, 0, 0, "Not offered")));
    CHECK(fixture.room.refused() == refusedBefore + 2);
    CHECK_FALSE(fixture.room.takeSaveRequest().has_value());

    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetSave, 0, 0, "Unreadable")));
    CHECK(fixture.room.takeSaveRequest() == "Unreadable");
    fixture.room.refuseSave("Unreadable");
    CHECK(lastState(fixture.guest.received()).offeredSaves == std::vector{save.name});
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetSave, 0, 0, "Unreadable")));

    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetSave, 0, 0, save.name)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::Start)));
    CHECK_FALSE(fixture.room.started());
    CHECK(fixture.room.takeSaveRequest() == save.name);
    LobbySave tooSmall = save;
    tooSmall.hands.resize(1);
    const auto version = fixture.room.state().version;
    CHECK_FALSE(fixture.room.enterSaveMode(std::move(tooSmall)));
    CHECK(fixture.room.state().version == version);
    CHECK(fixture.room.state().saveName.empty());
    CHECK(fixture.room.state().offeredSaves == std::vector{save.name});
}

TEST_CASE("lobby room lets a peer edit only its own row, a guest only while not ready", "[host]") {
    Room fixture;
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetTeam, 0, 2)));
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetLocation, 0, 1)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetColor, 1, 3)));

    CHECK(fixture.ask(fixture.guest, request(LobbyRequestKind::SetLocation, 1, 1)));
    CHECK(fixture.ask(fixture.guest, request(LobbyRequestKind::SetTeam, 1, 2)));
    // A location another slot holds, one the map does not offer and a team over the bound are refused.
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetLocation, 0, 1)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetLocation, 0, 5)));
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetTeam, 1, kMaxLobbyTeam + 1)));

    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetTeam, 1, 3)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetReady, 0, 0)));
}

TEST_CASE("lobby room offers only Open and Closed slot kinds to the owner", "[host]") {
    Room fixture;
    CHECK(fixture.ask(fixture.owner, request(LobbyRequestKind::SetSlotKind, 2, 1)));
    CHECK(fixture.room.state().slots[2].kind == LobbySlotKind::Closed);
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetSlotKind, 3, 2)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetSlotKind, 3, 3)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetSlotKind, 1, 1)));
}

TEST_CASE("lobby room takes back the guests' ready on new options or a new map", "[host]") {
    Room fixture;
    fixture.readyGuestOnMap();
    CHECK(fixture.room.state().fog); // a new room plays dynamic fog
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetOptions, 0, 0)));
    CHECK(fixture.room.state().fog);
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetOptions, 0, 0)));
    CHECK_FALSE(fixture.room.state().fog);
    CHECK(fixture.room.state().slots[0].ready);
    CHECK_FALSE(fixture.room.state().slots[1].ready);

    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetLocation, 1, 0)));
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kFixedHash, "Maps/Fixed")));
    CHECK_FALSE(fixture.room.state().slots[1].ready);
    CHECK(fixture.room.state().slots[1].location == kRandomLocation);
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetTeam, 1, 1)));
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetColor, 1, 1)));
}

TEST_CASE("lobby room keeps the owner's flags and leaves the guests' ready", "[host]") {
    Room fixture;
    fixture.readyGuestOnMap();
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetFlags, 0, 2)));
    CHECK_FALSE(fixture.room.state().hostDoesSetup);
    CHECK(fixture.room.state().randomizeTeamLocations);
    CHECK(fixture.room.state().slots[1].ready);
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetFlags, 0, 2)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetFlags, 0, 4)));
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetFlags, 0, 1)));
    CHECK(fixture.room.state().hostDoesSetup);
    CHECK_FALSE(fixture.room.state().randomizeTeamLocations);
}

TEST_CASE("lobby room starts only with a map and every human ready, then sends MatchStart", "[host]") {
    Room fixture;
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::Start)));
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
    fixture.owner.send(request(LobbyRequestKind::Start));
    fixture.room.poll();
    CHECK_FALSE(fixture.room.started());

    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetTeam, 0, 1)));
    static_cast<void>(fixture.owner.received());
    static_cast<void>(fixture.guest.received());
    fixture.owner.send(request(LobbyRequestKind::Start));
    fixture.room.poll();
    REQUIRE(fixture.room.started());

    const MatchStart& start = *fixture.room.matchStart();
    CHECK(start.mapKey == "Maps/Two");
    CHECK(start.seed != 0);
    REQUIRE(start.slots.size() == 2);
    CHECK(start.slots[0].peer == kOwner);
    CHECK(start.slots[0].team == 1);
    CHECK(start.slots[1].peer == kGuest);
    CHECK(start.slots[0].location != start.slots[1].location);
    for (const MatchStartSlot& slot : start.slots) {
        CHECK(slot.kind == LobbySlotKind::Human);
        CHECK(slot.location <= 1);
        CHECK(slot.hand == slot.location);
    }
    for (const Client* client : {&fixture.owner, &fixture.guest}) {
        const std::vector<Message> messages = client->received();
        REQUIRE(messages.size() == 1);
        REQUIRE(std::holds_alternative<MatchStart>(messages[0]));
        CHECK(encodeMessage(messages[0]) == encodeMessage(start));
    }

    // After Start the room no longer reads the endpoints: the match's Host does.
    fixture.guest.send(request(LobbyRequestKind::SetReady, 1, 0));
    fixture.room.poll();
    CHECK(fixture.guest.link.first->poll().size() == 1);
}

TEST_CASE("lobby room starts nothing on a map changed since it was chosen, then starts with its new hash",
          "[host]") {
    std::uint32_t hash = kTwoHash;
    Room fixture(42, [&hash](std::string_view key) {
        std::optional<LobbyMap> map = lookup(key);
        if (map) {
            map->hash = hash;
        }
        return map;
    });
    fixture.readyGuestOnMap();

    hash = kTwoHash + 1;
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::Start)));
    CHECK_FALSE(fixture.room.started());
    CHECK(fixture.room.state().mapHash == hash);
    CHECK_FALSE(fixture.room.state().slots[1].ready);

    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));
    fixture.owner.send(request(LobbyRequestKind::Start));
    fixture.room.poll();
    REQUIRE(fixture.room.started());
    CHECK(fixture.room.matchStart()->mapHash == hash);
}

TEST_CASE("lobby room resolves Random locations and the seed the same for the same history", "[host]") {
    const auto startOf = [](std::uint64_t entropy) {
        Room fixture(entropy);
        fixture.readyGuestOnMap();
        fixture.owner.send(request(LobbyRequestKind::Start));
        fixture.room.poll();
        REQUIRE(fixture.room.started());
        return encodeMessage(*fixture.room.matchStart());
    };
    CHECK(startOf(5) == startOf(5));
    CHECK(startOf(5) != startOf(6));
}

TEST_CASE("lobby room reopens after its match with the choices kept, the guests not ready and a new seed",
          "[host]") {
    Room fixture;
    fixture.readyGuestOnMap();
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetTeam, 0, 1)));
    fixture.owner.send(request(LobbyRequestKind::Start));
    fixture.room.poll();
    REQUIRE(fixture.room.started());
    const LobbyState before = fixture.room.state();
    const std::uint64_t firstSeed = fixture.room.matchStart()->seed;
    static_cast<void>(fixture.owner.received());
    static_cast<void>(fixture.guest.received());

    fixture.room.reopen(43);
    CHECK_FALSE(fixture.room.started());
    CHECK_FALSE(fixture.room.matchStart().has_value());
    const LobbyState after = lastState(fixture.guest.received());
    CHECK(after.version > before.version);
    CHECK(after.mapKey == before.mapKey);
    REQUIRE(after.slots.size() == before.slots.size());
    for (std::size_t row = 0; row < after.slots.size(); ++row) {
        CHECK(after.slots[row].location == before.slots[row].location); // Random stays Random
        CHECK(after.slots[row].team == before.slots[row].team);
        CHECK(after.slots[row].color == before.slots[row].color);
    }
    CHECK(after.slots[0].ready);
    CHECK_FALSE(after.slots[1].ready);

    // The room takes requests again, and the next Start draws another seed.
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));
    fixture.owner.send(request(LobbyRequestKind::Start));
    fixture.room.poll();
    REQUIRE(fixture.room.started());
    CHECK(fixture.room.matchStart()->seed != firstSeed);
}

TEST_CASE("lobby room hands every remote human peer to the match host with its hand, paced", "[host]") {
    Room fixture;
    fixture.readyGuestOnMap();
    fixture.owner.send(request(LobbyRequestKind::Start));
    fixture.room.poll();
    REQUIRE(fixture.room.started());
    static_cast<void>(fixture.owner.received());
    static_cast<void>(fixture.guest.received());

    kr::host::Host host;
    fixture.room.handOver(host, kOwner);
    fixture.guest.send(Intent{.clientSeq = 3, .command = kr::sim::SetWareDistribution{}});
    host.poll();
    CHECK(host.dropped() == 0);
    const std::vector<kr::host::SealedTurn> turns = host.seal(0);
    REQUIRE(turns.size() == 1);
    REQUIRE(turns[0].commands.size() == 1);
    CHECK(turns[0].commands[0].issued.hand == fixture.room.matchStart()->slots[1].hand);
    // Only the guest got the bundle: the local owner is registered by its own session.
    CHECK(fixture.owner.received().empty());
    CHECK(fixture.guest.received().size() == 1);
    // The guest is paced: tick 2 (D = 1) waits for its TickDone of tick 1.
    CHECK_FALSE(host.mayRun(2));
    fixture.guest.send(TickDone{.ticks = 1});
    host.poll();
    CHECK(host.mayRun(2));
}

TEST_CASE("lobby room kicks and bans a guest on the owner's request", "[host]") {
    Room fixture;
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::Ban, 1)));
    CHECK(fixture.room.state().slots[1].kind == LobbySlotKind::Open);
    CHECK_FALSE(fixture.ask(fixture.guest, LobbyJoin{.name = "Guest", .flag = 2}));
    CHECK_FALSE(fixture.room.addPeer(*fixture.guest.link.first, kGuest));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::Kick, 0)));
}

TEST_CASE("lobby room promotes a guest to owner", "[host]") {
    Room fixture;
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::Promote, 1)));
    CHECK(fixture.room.state().owner == kGuest);
    CHECK(fixture.room.state().slots[1].ready);
    CHECK_FALSE(fixture.room.state().slots[0].ready);
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetOptions, 0, 1)));
    CHECK(fixture.ask(fixture.guest, request(LobbyRequestKind::SetOptions, 0, 1)));
}

TEST_CASE("lobby room refuses a game speed step above the lobby maximum", "[host]") {
    Room fixture;
    CHECK(fixture.ask(fixture.owner, request(LobbyRequestKind::SetOptions, 0, kMaxLobbySpeedStep << 8U)));
    CHECK(fixture.room.state().speedStep == kMaxLobbySpeedStep);
    CHECK_FALSE(
        fixture.ask(fixture.owner, request(LobbyRequestKind::SetOptions, 0, (kMaxLobbySpeedStep + 1) << 8U)));
    CHECK(fixture.room.state().speedStep == kMaxLobbySpeedStep);
}

TEST_CASE("lobby room relays chat by mode", "[host]") {
    Room fixture;
    fixture.owner.send(LobbyChatPost{.mode = LobbyChatMode::All, .target = 0, .text = "hi"});
    fixture.room.poll();
    for (const Client* client : {&fixture.owner, &fixture.guest}) {
        const std::vector<Message> messages = client->received();
        REQUIRE(messages.size() == 1);
        const auto& line = std::get<LobbyChatLine>(messages[0]);
        CHECK(line.senderRow == 0);
        CHECK(line.text == "hi");
    }
    // Team chat without a team reaches only the sender; a whisper reaches the target and the sender.
    fixture.guest.send(LobbyChatPost{.mode = LobbyChatMode::Team, .target = 0, .text = "t"});
    fixture.guest.send(LobbyChatPost{.mode = LobbyChatMode::Whisper, .target = 0, .text = "w"});
    fixture.room.poll();
    CHECK(fixture.owner.received().size() == 1);
    const std::vector<Message> guestLines = fixture.guest.received();
    REQUIRE(guestLines.size() == 2);
    CHECK(std::get<LobbyChatLine>(guestLines[1]).target == 0);
    CHECK(fixture.room.state().version == 2);
}

TEST_CASE("lobby room tracks a guest's missing map, refuses bad reports and blocks Start until it arrives",
          "[host]") {
    Room fixture;
    const auto missing = [](std::uint32_t bytes) { return request(LobbyRequestKind::MapMissing, 0, bytes); };
    const auto progress = [](std::uint32_t bytes) {
        return request(LobbyRequestKind::MapProgress, 0, bytes);
    };

    CHECK_FALSE(fixture.ask(fixture.guest, missing(1000))); // no map chosen yet
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
    CHECK_FALSE(fixture.ask(fixture.guest, missing(0)));
    CHECK_FALSE(fixture.ask(fixture.owner, missing(1000))); // the owner holds the map
    CHECK_FALSE(fixture.ask(fixture.guest, progress(10)));  // nothing missing yet

    REQUIRE(fixture.ask(fixture.guest, missing(1000)));
    CHECK(fixture.room.state().slots[1].mapBytesTotal == 1000);
    CHECK(fixture.room.state().slots[1].mapBytesDone == 0);
    CHECK_FALSE(fixture.ask(fixture.guest, missing(1000)));
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));

    REQUIRE(fixture.ask(fixture.guest, progress(400)));
    CHECK(fixture.room.state().slots[1].mapBytesDone == 400);
    CHECK_FALSE(fixture.ask(fixture.guest, progress(400)));
    CHECK_FALSE(fixture.ask(fixture.guest, progress(300)));
    CHECK_FALSE(fixture.ask(fixture.owner, progress(500)));

    REQUIRE(fixture.ask(fixture.guest, progress(1000)));
    CHECK(fixture.room.state().slots[1].mapBytesTotal == 0);
    CHECK(fixture.room.state().slots[1].mapBytesDone == 0);
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));

    // Start stays blocked while a ready guest lacks the map, and a map change zeroes the fields again.
    REQUIRE(fixture.ask(fixture.guest, missing(500)));
    fixture.owner.send(request(LobbyRequestKind::Start));
    fixture.room.poll();
    CHECK_FALSE(fixture.room.started());
    REQUIRE(fixture.ask(fixture.guest, progress(200)));
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kFixedHash, "Maps/Fixed")));
    CHECK(fixture.room.state().slots[1].mapBytesTotal == 0);
    CHECK(fixture.room.state().slots[1].mapBytesDone == 0);
    CHECK_FALSE(fixture.ask(fixture.guest, progress(300))); // a stale report of the old map
}

TEST_CASE("lobby room lets the owner place guests only with host configures players on", "[host]") {
    Room fixture;
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetLocation, 0, 0)));
    // Flag off: the owner is bound like a guest and cannot touch another row.
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetLocation, 1, 1)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetTeam, 1, 2)));
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetLocation, 1, 1)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetLocation, 0, 1)));

    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetFlags, 0, 1)));
    // A guest has no say in his own location and team, but keeps his colour; nobody edits a guest's colour.
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetLocation, 1, 1)));
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetTeam, 1, 2)));
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetTeam, 0, 2)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetColor, 1, 3)));
    CHECK(fixture.ask(fixture.guest, request(LobbyRequestKind::SetColor, 1, 3)));

    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetTeam, 1, 2)));
    CHECK(fixture.room.state().slots[1].team == 2);
    CHECK_FALSE(fixture.room.state().slots[1].ready);
    CHECK(fixture.room.state().slots[0].ready);
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetTeam, 5, 2)));
}

TEST_CASE("lobby room swaps a held location with the owner's pick and takes back the displaced ready",
          "[host]") {
    Room fixture;
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetLocation, 0, 0)));
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetLocation, 1, 1)));
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetFlags, 0, 1)));
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));

    // The owner takes the guest's location: the guest gets the owner's and has to ready again.
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetLocation, 0, 1)));
    CHECK(fixture.room.state().slots[0].location == 1);
    CHECK(fixture.room.state().slots[1].location == 0);
    CHECK(fixture.room.state().slots[0].ready);
    CHECK_FALSE(fixture.room.state().slots[1].ready);

    // A guest's row moved onto a held location: the owner, holder of the target, stays ready.
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetLocation, 1, 1)));
    CHECK(fixture.room.state().slots[0].location == 0);
    CHECK(fixture.room.state().slots[1].location == 1);
    CHECK(fixture.room.state().slots[0].ready);
    CHECK_FALSE(fixture.room.state().slots[1].ready);
}

TEST_CASE("lobby room shuffles locations within a team at Start, the same for the same history", "[host]") {
    // Owner and guest hold locations 0 and 1; `team` is both humans' team.
    const auto locationsOf = [](std::uint64_t entropy, std::uint32_t team, bool randomize) {
        Room fixture(entropy);
        REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
        REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetLocation, 0, 0)));
        REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetLocation, 1, 1)));
        if (team != 0) {
            REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetTeam, 0, team)));
            REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetTeam, 1, team)));
        }
        if (randomize) {
            REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetFlags, 0, 2)));
        }
        REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));
        fixture.owner.send(request(LobbyRequestKind::Start));
        fixture.room.poll();
        REQUIRE(fixture.room.started());
        const MatchStart& start = *fixture.room.matchStart();
        return std::vector<std::uint32_t>{start.slots[0].location, start.slots[1].location,
                                          static_cast<std::uint32_t>(start.seed), start.slots[0].hand};
    };

    bool swapped = false;
    bool kept = false;
    for (std::uint64_t entropy = 1; entropy <= 16; ++entropy) {
        const std::vector<std::uint32_t> result = locationsOf(entropy, 1, true);
        CHECK(result == locationsOf(entropy, 1, true));
        // The team's location set is unchanged and the hand follows the location.
        CHECK(result[0] + result[1] == 1);
        CHECK(result[3] == result[0]);
        (result[0] == 1 ? swapped : kept) = true;
        // Without the flag, or in team 0, nobody moves.
        CHECK(locationsOf(entropy, 1, false)[0] == 0);
        CHECK(locationsOf(entropy, 0, true)[0] == 0);
    }
    CHECK(swapped);
    CHECK(kept);
}
TEST_CASE("lobby room fills unset colours at Start with distinct free palette entries, the same for the same "
          "history",
          "[host]") {
    // The guest holds colour `guestColor` (0 = unset); the owner is unset.
    const auto colorsOf = [](std::uint64_t entropy, std::uint32_t guestColor, const char* map) {
        Room fixture(entropy);
        REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
        if (guestColor != 0) {
            REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetColor, 1, guestColor)));
        }
        if (std::string_view(map) == "Maps/Fixed") {
            REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kFixedHash, map)));
        }
        REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));
        fixture.owner.send(request(LobbyRequestKind::Start));
        fixture.room.poll();
        REQUIRE(fixture.room.started());
        const MatchStart& start = *fixture.room.matchStart();
        return std::vector<std::uint32_t>{start.slots[0].color, start.slots[1].color};
    };

    for (std::uint64_t entropy = 1; entropy <= 32; ++entropy) {
        const std::vector<std::uint32_t> colors = colorsOf(entropy, 5, "Maps/Two");
        CHECK(colors == colorsOf(entropy, 5, "Maps/Two"));
        CHECK(colors[1] == 5);
        CHECK(colors[0] >= 1);
        CHECK(colors[0] <= kMaxLobbyColor);
        CHECK(colors[0] != colors[1]);
        const std::vector<std::uint32_t> both = colorsOf(entropy, 0, "Maps/Two");
        CHECK(both[0] != 0);
        CHECK(both[1] != 0);
        CHECK(both[0] != both[1]);
        // A map that fixes the colours keeps them unset: each player shows the map's own colour.
        CHECK(colorsOf(entropy, 0, "Maps/Fixed") == std::vector<std::uint32_t>{0, 0});
    }
}

TEST_CASE("lobby room drops an earlier colour choice on a map that blocks colours", "[host]") {
    Room fixture;
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetColor, 1, 5)));
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kFixedHash, "Maps/Fixed")));
    CHECK(fixture.room.state().slots[1].color == 0);
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));
    fixture.owner.send(request(LobbyRequestKind::Start));
    fixture.room.poll();
    REQUIRE(fixture.room.started());
    CHECK(fixture.room.matchStart()->slots[1].color == 0);
}

TEST_CASE("lobby room neither accepts nor draws a colour of a computer place", "[host]") {
    Room fixture;
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetColor, 1, 5)));
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kComputerHash, "Maps/Computer")));
    CHECK(fixture.room.state().slots[1].color == 0);
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetColor, 1, 5)));
    REQUIRE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetReady, 1, 1)));
    fixture.owner.send(request(LobbyRequestKind::Start));
    fixture.room.poll();
    REQUIRE(fixture.room.started());
    const MatchStart& start = *fixture.room.matchStart();
    CHECK(start.slots[0].color + start.slots[1].color == 3); // the two left, 1 and 2
}

TEST_CASE("lobby room without an owner gives it to the first joiner and hands it on in join order",
          "[host]") {
    LobbyRoom room(std::nullopt, lookup, 42, kr::testing::testRejoinKeys());
    room.acceptAnyBuild();
    room.setRemoteOwner();
    CHECK(room.state().owner == 0);
    std::vector<std::unique_ptr<Client>> clients;
    const auto joinAs = [&](PeerId id) -> Client& {
        Client& client = *clients.emplace_back(std::make_unique<Client>(id));
        REQUIRE(room.addPeer(*client.link.first, id));
        client.send(LobbyJoin{.name = "P" + std::to_string(id), .flag = 1});
        room.poll();
        return client;
    };
    joinAs(3);
    CHECK(room.state().owner == 3);
    CHECK(room.state().slots[0].ready);
    joinAs(4);
    Client& third = joinAs(5);
    REQUIRE(room.removePeer(4));
    joinAs(6); // takes row 1, the row 4 left, but joined after 5
    REQUIRE(room.state().slots[1].peer == 6);
    static_cast<void>(third.received());

    // The owner leaves: the earliest joiner left (5, row 2) owns the room, not the lowest row (6, row 1).
    REQUIRE(room.removePeer(3));
    CHECK(room.owner() == PeerId{5});
    const LobbyState seen = lastState(third.received());
    CHECK(seen.owner == 5);
    CHECK(seen.slots[2].ready);

    REQUIRE(room.removePeer(5));
    CHECK(room.state().owner == 6);
    REQUIRE(room.removePeer(6));
    CHECK(room.state().owner == 0);
    CHECK_FALSE(room.owner().has_value());
    joinAs(7);
    CHECK(room.state().owner == 7);
}

TEST_CASE("lobby room refuses a join whose name is empty, holds a bar, a control byte or broken UTF-8",
          "[host]") {
    Room fixture;
    Client stranger(3);
    REQUIRE(fixture.room.addPeer(*stranger.link.first, 3));
    const auto version = fixture.room.state().version;
    for (const std::string& name :
         {std::string{}, std::string{"a|b"}, std::string{"a\nb"}, std::string{"a\x01"}, std::string{"\xC3"},
          std::string{"\xED\xA0\x80"}, std::string(256, 'x')}) {
        const auto refusedBefore = fixture.room.refused();
        stranger.send(LobbyJoin{.name = name, .flag = 1});
        fixture.room.poll();
        CHECK(fixture.room.refused() == refusedBefore + 1);
        CHECK(fixture.room.state().version == version);
    }
    stranger.send(LobbyJoin{.name = "Zoë", .flag = 1});
    fixture.room.poll();
    CHECK(fixture.room.state().version != version);
}

TEST_CASE("lobby room relays chat of exactly 255 bytes and refuses the other bad posts without relaying",
          "[host]") {
    Room fixture;
    Client stranger(3);
    REQUIRE(fixture.room.addPeer(*stranger.link.first, 3)); // registered, never joined, so no row

    const auto refuses = [&](const Client& from, const LobbyChatPost& post) {
        const auto refusedBefore = fixture.room.refused();
        from.send(post);
        fixture.room.poll();
        return fixture.room.refused() == refusedBefore + 1 && fixture.owner.received().empty() &&
               fixture.guest.received().empty() && stranger.received().empty();
    };
    CHECK(refuses(fixture.owner, {.mode = LobbyChatMode::All, .target = 0, .text = ""}));
    CHECK(refuses(fixture.owner, {.mode = LobbyChatMode::All, .target = 0, .text = "a|b"}));
    CHECK(refuses(fixture.owner, {.mode = LobbyChatMode::All, .target = 0, .text = "\xC3\x28"}));
    CHECK(refuses(fixture.owner, {.mode = LobbyChatMode::All, .target = 0, .text = "a\x07"}));
    CHECK(refuses(fixture.owner, {.mode = LobbyChatMode::Whisper, .target = 0, .text = "self"}));
    CHECK(refuses(fixture.owner, {.mode = LobbyChatMode::Whisper, .target = 5, .text = "empty slot"}));
    CHECK(refuses(fixture.owner, {.mode = LobbyChatMode::Whisper, .target = 12, .text = "no row"}));
    CHECK(refuses(stranger, {.mode = LobbyChatMode::All, .target = 0, .text = "hi"}));

    fixture.owner.send(LobbyChatPost{.mode = LobbyChatMode::All, .target = 0, .text = std::string(255, 'x')});
    fixture.room.poll();
    CHECK(fixture.guest.received().size() == 1);
}

TEST_CASE("lobby room drops an oversized or undecodable packet before it reaches a request", "[host]") {
    Room fixture;
    const auto version = fixture.room.state().version;
    auto refusedBefore = fixture.room.refused();
    static_cast<void>(fixture.guest.link.second->send(kRoomId, std::vector<std::byte>(64 * 1024 + 1)));
    fixture.room.poll();
    CHECK(fixture.room.refused() == refusedBefore + 1);
    refusedBefore = fixture.room.refused();
    static_cast<void>(fixture.guest.link.second->send(kRoomId, std::vector<std::byte>{std::byte{0xFF}}));
    fixture.room.poll();
    CHECK(fixture.room.refused() == refusedBefore + 1);
    CHECK(fixture.room.state().version == version);
}

TEST_CASE("lobby room refuses a row at or past the slot count without changing the state", "[host]") {
    Room fixture;
    REQUIRE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetMap, 0, kTwoHash, "Maps/Two")));
    for (const std::uint8_t row : {std::uint8_t{kMaxLobbySlots}, std::uint8_t{255}}) {
        for (const LobbyRequestKind kind :
             {LobbyRequestKind::TakeSlot, LobbyRequestKind::SetLocation, LobbyRequestKind::SetSlotKind,
              LobbyRequestKind::Kick, LobbyRequestKind::Ban, LobbyRequestKind::Promote}) {
            const auto refusedBefore = fixture.room.refused();
            CHECK_FALSE(fixture.ask(fixture.owner, request(kind, row, 1)));
            CHECK(fixture.room.refused() == refusedBefore + 1);
        }
    }
    CHECK(fixture.room.state().slots[1].peer == kGuest);
}

TEST_CASE("lobby room refuses a colour above the maximum and option bits outside the mask", "[host]") {
    Room fixture;
    CHECK_FALSE(fixture.ask(fixture.guest, request(LobbyRequestKind::SetColor, 1, kMaxLobbyColor + 1)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetOptions, 0, 1U << 31U)));
    CHECK_FALSE(fixture.ask(fixture.owner, request(LobbyRequestKind::SetFlags, 0, 1U << 31U)));
}

TEST_CASE("lobby room leaves its state unchanged for a save whose container fields are out of range",
          "[host]") {
    Room fixture;
    const auto version = fixture.room.state().version;
    const auto refuses = [&](const std::function<void(LobbySave&)>& damage) {
        LobbySave save = savedMatch();
        damage(save);
        return !fixture.room.enterSaveMode(std::move(save)) && fixture.room.state().version == version &&
               fixture.room.state().saveName.empty();
    };
    CHECK(refuses([](LobbySave& save) { save.hands[1].hand = save.hands[0].hand; }));
    CHECK(refuses([](LobbySave& save) { save.hands[0].hand = kr::sim::kMaxPlayers; }));
    CHECK(refuses([](LobbySave& save) { save.hands[0].location = kr::sim::kMaxPlayers; }));
    CHECK(refuses([](LobbySave& save) { save.hands[0].name = std::string(256, 'x'); }));
    CHECK(refuses([](LobbySave& save) { save.name = std::string(256, 'x'); }));
    CHECK(refuses([](LobbySave& save) { save.hands[0].team = kMaxLobbyTeam + 1; }));
    CHECK(refuses([](LobbySave& save) { save.hands[0].color = kMaxLobbyColor + 1; }));
    CHECK(refuses([](LobbySave& save) { save.speedTenths = 0; }));
    CHECK(refuses([](LobbySave& save) { save.speedTenths = kMaxSpeedTenths + 1; }));
    CHECK(refuses([](LobbySave& save) { save.inputDelay = 0; }));
    CHECK(refuses([](LobbySave& save) { save.inputDelay = kMaxInputDelay + 1; }));
    CHECK(refuses([](LobbySave& save) { save.mapKey.clear(); }));
}

TEST_CASE("lobby room accepts a remote peer's chat in the lobby no more often than the post gap", "[host]") {
    Room fixture;
    fixture.room.keepRelayedPosts();
    const LobbyChatPost post{.mode = LobbyChatMode::All, .target = 0, .text = "hi"};
    CHECK(fixture.room.relayInLobby(kGuest, post, 1000));
    CHECK_FALSE(fixture.room.relayInLobby(kGuest, post, 1000 + LobbyRoom::kMinPostGapMs - 1));
    CHECK(fixture.room.relayInLobby(kOwner, post, 1001));
    CHECK(fixture.room.relayInLobby(kGuest, post, 1000 + LobbyRoom::kMinPostGapMs));
    CHECK(fixture.room.takeRelayedPosts().size() == 3);
    CHECK(fixture.room.takeRelayedPosts().empty());
}
