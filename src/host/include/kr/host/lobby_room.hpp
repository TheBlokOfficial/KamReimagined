#pragma once

#include <kr/host/host.hpp>
#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

namespace kr::host {

    // What the room needs to know of a map the owner picks.
    struct LobbyMap {
        std::uint32_t hash = 0;
        // The 0-based locations (hands) a human may take, in any order; duplicates are ignored.
        std::vector<std::uint8_t> humanLocations;
        bool blockTeams = false;  // the map fixes the teams: team requests are refused, teams reset to none
        bool blockColors = false; // the map fixes the colours: colour requests are refused
    };

    // Finds a map by the key a SetMap request names; none for an unknown key.
    using LobbyMapLookup = std::function<std::optional<LobbyMap>(std::string_view key)>;

    // The lobby's authority (the room of KaM Remake's lobby): owns the lobby state, takes the peers' joins,
    // requests and chat posts, validates each against the state, and broadcasts the new state to every joined
    // peer after each accepted change. On the owner's Start it sends MatchStart to every joined peer; the
    // match's Host then takes the peers over (handOver). Not sim state; deterministic for the same `entropy`,
    // lookup answers and messages in the same order.
    //
    // Rules (Remake's observable lobby): the owner's slot is always ready; a guest edits only his own row and
    // only while not ready; a guest is ready only with a map chosen and held; a location is Random or one of
    // the map's human locations that no other slot holds; a colour is 0 (random) or one no other slot holds;
    // teams need a map. With "host configures players" (SetFlags) the owner sets any human's location and
    // team, a held location is swapped with its holder, every human so changed has to ready again (the owner
    // stays ready), and a guest may no longer set his own location or team (his colour stays his). With
    // "random locations in teams" Start shuffles the locations among each team's members (not team 0), seeded
    // from the entropy. Start also gives every human who chose no colour a distinct palette index nobody
    // holds (none on a map that blocks colours: each shows the map's own). Owner only: map, options, slot
    // kinds (Open or Closed, never Human: the room has no computer slots), kick, ban, promote, start. A new
    // map or new options take back every guest's ready, a new map puts every location back to Random. Chat:
    // All to every joined peer, Team to the sender's team (team 0: the sender only), Whisper to the target
    // and the sender, Spectators to the sender only (the room has no spectator seats). A refused request
    // changes and sends nothing.
    class LobbyRoom {
    public:
        // `owner` is the peer that owns the room; it still has to be added and join. `entropy` seeds the
        // Random locations and the match seed drawn at Start (the caller draws it, e.g. from the clock).
        LobbyRoom(net::PeerId owner, LobbyMapLookup lookup, std::uint64_t entropy);

        // Registers the peer `peer` of `transport`; it gets a slot by sending LobbyJoin. Peer ids are unique
        // across all transports. `transport` must outlive the room and the Host it is handed over to. Returns
        // false, registering nothing, for a banned or an already registered peer.
        bool addPeer(net::Transport& transport, net::PeerId peer);

        // The peer leaves: its slot opens and it no longer receives anything. Returns false for the owner
        // (the owner closes the room by dropping it) and for an unknown peer.
        bool removePeer(net::PeerId peer);

        // Takes everything that arrived at the peers' transports and passes it to receive(). Does nothing
        // once the room has started: from then on the transports belong to the match's Host, and a second
        // reader of an endpoint would take the match's messages away from it.
        void poll();

        // A message from `peer`. Joins, requests and chat posts are handled; everything else, and anything
        // from an unregistered peer or after Start, is dropped.
        void receive(net::PeerId peer, const net::Message& message);

        // Registers every Human slot's peer at `host` as the player of the hand its location plays, in row
        // order. Precondition: started().
        void handOver(Host& host) const;

        // Opens a started room again for the next Start, after its match ended: forgets the MatchStart, takes
        // `entropy` (so the next Start draws another seed and Random locations), takes back every guest's
        // ready (the owner stays ready) and broadcasts the state. Map, options, flags and every slot's
        // location, team and colour stay as the players chose them before Start (Random stays Random).
        // Does nothing unless started().
        void reopen(std::uint64_t entropy);

        [[nodiscard]] const net::LobbyState& state() const noexcept { return m_state; }
        [[nodiscard]] bool started() const noexcept { return m_start.has_value(); }
        // The MatchStart that was sent; none before Start.
        [[nodiscard]] const std::optional<net::MatchStart>& matchStart() const noexcept { return m_start; }
        // Messages dropped and requests refused so far.
        [[nodiscard]] std::size_t refused() const noexcept { return m_refused; }

    private:
        struct Peer {
            net::Transport* transport;
            net::PeerId id;
        };

        [[nodiscard]] const Peer* findPeer(net::PeerId id) const noexcept;
        [[nodiscard]] std::optional<std::size_t> rowOf(net::PeerId peer) const noexcept;
        [[nodiscard]] bool join(net::PeerId peer, const net::LobbyJoin& joining);
        [[nodiscard]] bool apply(net::PeerId peer, const net::LobbyRequest& request);
        [[nodiscard]] bool applyRowEdit(std::size_t row, const net::LobbyRequest& request, bool byOwner);
        [[nodiscard]] bool applyOwnerOnly(const net::LobbyRequest& request);
        [[nodiscard]] bool start();
        [[nodiscard]] bool relay(net::PeerId peer, const net::LobbyChatPost& post);
        void dropPeer(net::PeerId peer);
        void unreadyGuests();
        void send(net::PeerId peer, const net::Message& message) const;
        void broadcast();

        net::PeerId m_owner;
        LobbyMapLookup m_lookup;
        std::uint64_t m_entropy;
        std::optional<LobbyMap> m_map;
        net::LobbyState m_state;
        std::vector<Peer> m_peers; // in registration order
        std::vector<net::PeerId> m_banned;
        std::optional<net::MatchStart> m_start;
        std::size_t m_refused = 0;
    };

}
