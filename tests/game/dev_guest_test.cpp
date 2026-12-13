#include "dev_guest.hpp"

#include <kr/host/lobby_room.hpp>
#include <kr/net/loopback.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <variant>
#include <vector>

using namespace kr;

namespace {

    constexpr net::PeerId kRoomPeer = 0;
    constexpr net::PeerId kOwnerPeer = 1;

    struct Fixture {
        net::LoopbackPair owner = net::makeLoopbackPair(kRoomPeer, kOwnerPeer);
        host::LobbyRoom room{
            kOwnerPeer, [](std::string_view) { return host::LobbyMap{.hash = 7, .humanLocations = {0, 1}}; },
            1};
        std::vector<std::string> ownerChat; // the chat lines the owner has received

        Fixture() {
            REQUIRE(room.addPeer(*owner.first, kOwnerPeer));
            ownerSend(net::LobbyJoin{.name = "Owner", .flag = 0});
        }

        void ownerSend(const net::Message& message) {
            REQUIRE(owner.second->send(kRoomPeer, net::encodeMessage(message)));
        }

        // One frame: the guest answers what it has received, the room handles it, the owner reads its lines.
        void frame(game::DevGuest& guest) {
            guest.step(room.state());
            room.poll();
            for (const net::Received& received : owner.second->poll()) {
                if (const auto message = net::decodeMessage(received.bytes)) {
                    if (const auto* line = std::get_if<net::LobbyChatLine>(&*message)) {
                        ownerChat.push_back(line->text);
                    }
                }
            }
        }

        void frames(game::DevGuest& guest, int count) {
            for (int i = 0; i < count; ++i) {
                frame(guest);
            }
        }

        [[nodiscard]] std::ptrdiff_t echoes(const std::string& text) const {
            return std::ranges::count(ownerChat, "Echo: " + text);
        }

        [[nodiscard]] bool guestSeated() const {
            return std::ranges::any_of(room.state().slots, [](const net::LobbySlotState& slot) {
                return slot.kind == net::LobbySlotKind::Human && slot.peer == game::DevGuest::kGuestPeer;
            });
        }
    };

}

TEST_CASE("The dev guest joins, readies, echoes a chat line once and is silent after a kick",
          "[game][lobby][dev_guest]") {
    Fixture fixture;
    game::DevGuest guest(fixture.room, kRoomPeer);
    fixture.frames(guest, 3);
    REQUIRE(fixture.guestSeated());
    REQUIRE_FALSE(fixture.room.state().slots[1].ready);

    fixture.ownerSend(
        net::LobbyRequest{.kind = net::LobbyRequestKind::SetMap, .row = 0, .value = 7, .text = "m"});
    fixture.frames(guest, 4);
    const auto& slots = fixture.room.state().slots;
    const auto guestRow = static_cast<std::uint8_t>(
        std::ranges::find(slots, game::DevGuest::kGuestPeer, &net::LobbySlotState::peer) - slots.begin());
    CHECK(slots[guestRow].name == "Guest");
    CHECK(slots[guestRow].ready);

    fixture.ownerSend(net::LobbyChatPost{.mode = net::LobbyChatMode::All, .target = 0, .text = "hi"});
    fixture.frames(guest, 6);
    CHECK(fixture.echoes("hi") == 1);

    fixture.ownerSend(
        net::LobbyRequest{.kind = net::LobbyRequestKind::Kick, .row = guestRow, .value = 0, .text = {}});
    fixture.frames(guest, 3);
    CHECK_FALSE(fixture.guestSeated());
    CHECK(guest.gone());

    fixture.ownerSend(net::LobbyChatPost{.mode = net::LobbyChatMode::All, .target = 0, .text = "again"});
    fixture.frames(guest, 6);
    CHECK(fixture.echoes("again") == 0);
}
