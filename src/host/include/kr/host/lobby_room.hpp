#pragma once

#include <kr/content/map_meta.hpp>
#include <kr/host/host.hpp>
#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::host {

    // What the room needs to know of a map the owner picks.
    struct LobbyMap {
        std::uint32_t hash = 0;
        // The 0-based locations (hands) a human may take, in any order; duplicates are ignored.
        std::vector<std::uint8_t> humanLocations;
        bool blockTeams = false;  // the map fixes the teams: team requests are refused, teams reset to none
        bool blockColors = false; // the map fixes the colours: colour requests are refused
        // The map's fog of war; a locked one refuses a change of the room's fog. Empty: the owner's choice.
        std::optional<content::MapFog> fog{};
        // Colour numbers (1..net::kMaxLobbyColor) the map's computer-only places have: no human gets one.
        std::vector<std::uint8_t> takenColors{};
    };

    // Finds a map by the key a SetMap request names; none for an unknown key. The room asks again at Start,
    // so the answer has to follow the map's files as they are at the call.
    using LobbyMapLookup = std::function<std::optional<LobbyMap>(std::string_view key)>;

    // Parsed network save metadata supplied by the caller, with the original match seed, speed in tenths
    // of normal speed, and input delay in ticks. Hands are the saved humans in file order.
    struct LobbySave {
        std::string name{};
        std::uint64_t tick = 0;
        std::string mapKey{};
        std::uint32_t mapHash = 0;
        bool fightMode = false;
        std::uint8_t speedTenths = net::kMinSpeedTenths;
        std::uint8_t inputDelay = net::kMinInputDelay;
        std::uint64_t seed = 0;
        std::vector<net::LobbySavedHand> hands{};
        bool fog = false; // the saved world plays dynamic fog of war

        friend bool operator==(const LobbySave&, const LobbySave&) = default;
    };

    // Chooses the input delay D of a match at Start, in ticks, for the speed it starts at (tenths of a
    // multiplier) and its human peers in row order. A value outside [net::kMinInputDelay,
    // net::kMaxInputDelay] is clamped into it.
    using LobbyDelaySource =
        std::function<std::uint8_t(int speedTenths, std::span<const net::PeerId> humans)>;

    // Supplies a fresh draw of a room secret independent of the public match seed. The room redraws zeros
    // and keys held by another member, so repeated calls must eventually supply an unused nonzero key.
    using RejoinKeySource = std::function<std::uint64_t()>;

    // What a joiner's build label and rules fingerprint are checked against. Data only: the host module reads
    // neither the build nor the data files.
    struct JoinPolicy {
        std::string label;                  // the host's build label
        std::uint64_t rulesFingerprint = 0; // the host's rules fingerprint
        // A player build refuses every joiner when its own label or the joiner's marks a modified tree
        // ("-dirty") or a missing git ("unknown"), because equal labels then prove nothing.
        bool playerBuild = false;
    };

    // A peer the room removed and whose link the caller has to close with `reason`.
    struct DroppedPeer {
        net::Transport* transport = nullptr;
        net::PeerId peer = 0;
        net::DisconnectReason reason = net::DisconnectReason::Closed;
    };

    // The lobby's authority (the room of KaM Remake's lobby): owns the lobby state, takes the peers' joins,
    // requests and chat posts, validates each against the state, and broadcasts the new state to every joined
    // peer after each accepted change. On the owner's Start it sends MatchStart to every joined peer, stamped
    // with the owner, each player's name, the start id (1 for the first Start, +1 for each later one, never
    // reset, so a reply to an abandoned start never matches the next). Map starts use the lobby speed and D
    // from the delay source (the minimum without one). Save starts use the saved speed, D and selected hands.
    // The match's Host then takes the remote peers over (handOver). The room is outside the sim and is
    // deterministic for the same `entropy`, lookup answers, delay answers and messages in the same order.
    //
    // Why a join did not seat the peer. InvalidName is a name that is empty, too long or not plain text.
    enum class JoinRefusal : std::uint8_t {
        WrongVersion,
        DataFiles,
        RoomFull,
        NameTaken,
        PasswordRequired,
        WrongPassword,
        InvalidName
    };

    // A refused join, for the caller's log.
    struct RefusedJoin {
        net::PeerId peer = 0;
        JoinRefusal reason = JoinRefusal::WrongVersion;
        std::string name; // as the peer asked for it, unchecked: escape it before showing or logging
    };

    // Rules: the owner's slot is always ready; a guest edits only his own row and only while not ready; a
    // guest is ready only with a map chosen and held; a location is Random or one of the map's human
    // locations that no other slot holds; a colour is 0 (random) or one that no other slot holds and the map
    // has not taken (LobbyMap::takenColors); teams need a map. With "host configures players" (SetFlags) the
    // owner sets any human's location and team, a held location is swapped with its holder, every human so
    // changed has to ready again (the owner stays ready), and a guest may no longer set his own location or
    // team (his colour stays his). With "random locations in teams" Start shuffles the locations among each
    // team's members (not team 0), seeded from the entropy. Start also gives every human who chose no colour
    // a distinct palette index that nobody holds and the map has not taken (none on a map that blocks
    // colours: each shows the map's own). Owner only: map, options, slot kinds (Open or Closed, never Human:
    // the room has no computer slots), kick, ban, promote, start. A new map or new options take back every
    // guest's ready, a new map puts every location back to Random and drops the colour choices it does not
    // allow. A Start on a map whose hash changed since it was chosen starts nothing: the room takes the
    // changed map as a new one and broadcasts it. In save mode the save fixes the setup and the room seats
    // humans on saved hands; Start needs every seated human on a saved hand and ready, but no saved hand has
    // to be taken. Chat: All to every joined peer, Team to the sender's team (team 0: the sender only),
    // Whisper to the target and the sender, Spectators to the sender only (the room has no spectator seats).
    // A refused request changes and sends nothing.
    //
    // Join check, in Remake's order, for a peer that is not the owner's (the owner is exempt from the
    // password, and from the build check unless setRemoteOwner()): a locked room (SetPassword) answers
    // PasswordRequired to a missing or wrong password and keeps the peer registered but unseated; then, with
    // a JoinPolicy (without one, and without acceptAnyBuild(), every joiner is refused as WrongVersion), a
    // different build label or a player build with a dirty or unknown label is JoinRefused{WrongVersion}, a
    // different fingerprint JoinRefused{DataFiles}; then a full room (no open slot, or as many humans seated
    // as setPlayerLimit allows) is RoomFull and a name already seated NameTaken, except the default name
    // (data::kDefaultPlayerName), which is seated numbered from 2 ("NoName 2"); the joiner reads its name
    // from its slot in the state. A refused peer is sent the refusal and handed to takeDropped().
    class LobbyRoom {
    public:
        // `owner` is the peer that owns the room; it still has to be added and join. Without one (a server
        // before anybody joined) the first peer to join becomes the owner, and the state's owner reads 0
        // while the room has none. When the owner leaves (removePeer), ownership passes to the human who
        // joined earliest of those left, as in Remake; with no human left the room is ownerless again.
        // `entropy` seeds the Random locations and the match seed drawn at Start (the caller draws it, e.g.
        // from the clock).
        // `keySource` must be callable and draw from OS entropy in a networked room.
        LobbyRoom(std::optional<net::PeerId> owner, LobbyMapLookup lookup, std::uint64_t entropy,
                  RejoinKeySource keySource);

        // Sets what a joiner's build label and fingerprint are checked against. Until this or
        // acceptAnyBuild() is called, every joiner but the owner is refused as WrongVersion, so a room
        // nobody configured never seats a foreign build.
        void setJoinPolicy(JoinPolicy policy) { m_policy = std::move(policy); }

        // Opts the room out of the build and fingerprint check: only the password and the slot checks apply.
        // For a room whose joiners are all in-process, and for tests. A policy set later takes over.
        void acceptAnyBuild() noexcept { m_acceptAnyBuild = true; }

        // Makes the owner a remote player like any other, as on a dedicated server: its join goes through
        // the build and fingerprint check and is answered with JoinAccepted. By default the owner is the
        // host's own player, exempt from both. The owner stays exempt from the password, which it sets.
        void setRemoteOwner() noexcept { m_remoteOwner = true; }

        // Sets how many humans the room seats at once (net::kMaxLobbySlots until set). A join beyond it is
        // refused as RoomFull; humans already seated stay, and a match peer that rebinds to its slot is not a
        // join.
        void setPlayerLimit(std::size_t limit) noexcept { m_playerLimit = limit; }

        // A SetMap refused because the owner's copy of the map differs from the one the lookup answers with.
        struct RefusedMap {
            std::string key;
            std::uint32_t offered = 0; // the content hash the request named
            std::uint32_t held = 0;    // the content hash of the room's copy
        };

        // Takes the latest such refusal once; the request itself changed and sent nothing.
        [[nodiscard]] std::optional<RefusedMap> takeRefusedMap() {
            return std::exchange(m_refusedMap, std::nullopt);
        }

        // Sets what chooses D at Start; an empty source stamps net::kMinInputDelay.
        void setDelaySource(LobbyDelaySource source) { m_delaySource = std::move(source); }

        // Allows or refuses the owner's Promote (allowed until set). A room hosted in a player's game refuses
        // it: the match runs on that machine, so its owner has to stay the host's own player.
        void setPromoteAllowed(bool allowed) noexcept { m_promoteAllowed = allowed; }

        // Tells the peers, in LobbyState::mapsOffered, that a peer lacking the room's map can fetch it from
        // this machine (false until set). Broadcasts a change while the room is open.
        void setMapsOffered(bool offered);

        // Replaces the offered names in display order and broadcasts changes while the room is open.
        // Empty and overlong names are ignored, and only the first net::kMaxOfferedSaves valid names are
        // kept.
        void setOfferedSaves(std::vector<std::string> names);

        // Takes the latest pending SetSave name once. The caller reads the save and answers with
        // enterSaveMode or refuseSave.
        [[nodiscard]] std::optional<std::string> takeSaveRequest();

        // Enters save mode and broadcasts the new state. Returns false without changing the state for a
        // started room, invalid metadata, too many saved hands for the room, or too many seated humans.
        [[nodiscard]] bool enterSaveMode(LobbySave save);

        // Drops an unreadable save from the offerings and broadcasts while the room is open if it was
        // offered.
        void refuseSave(std::string name);

        // The metadata of the chosen save, if in save mode.
        [[nodiscard]] const std::optional<LobbySave>& saveDescription() const noexcept { return m_save; }

        // Takes the joins refused since the last call, oldest first. A peer that stays registered after a
        // refusal (password, invalid name) is listed once per reason, however often it asks.
        [[nodiscard]] std::vector<RefusedJoin> takeRefusedJoins() {
            return std::exchange(m_refusedJoins, {});
        }

        // Registers the peer `peer` of `transport`; it gets a slot by sending LobbyJoin. Peer ids are unique
        // across all transports. `transport` must outlive the room and the Host it is handed over to. Returns
        // false, registering nothing, for a banned or an already registered peer.
        bool addPeer(net::Transport& transport, net::PeerId peer);

        // True when `peer` is registered and holds a slot (a pending peer is registered without one).
        [[nodiscard]] bool seated(net::PeerId peer) const noexcept { return rowOf(peer).has_value(); }

        // True when the owner barred `peer` from the room.
        [[nodiscard]] bool banned(net::PeerId peer) const noexcept;

        // Takes the peers the room removed since the last call (a refused join, a kick, a ban, a pending peer
        // at Start), in order. The room only forgets them: the caller disconnects each with its reason.
        [[nodiscard]] std::vector<DroppedPeer> takeDropped();

        // The peer leaves: its slot opens and it no longer receives anything. The owner's leaving hands the
        // ownership on (see the constructor); the new owner is ready. Returns false for an unknown peer.
        bool removePeer(net::PeerId peer);

        // Marks a peer that must hold a seat in the running match Away, retaining its slot and key. An Away
        // owner passes ownership to the earliest-joined Connected human, or to nobody if none are connected.
        void markAway(net::PeerId peer);

        // Replaces a seated match peer's id, retaining its slot, key and place in join order. The new id
        // must be unregistered and on the same transport. It fills a vacant ownership role or retains
        // the ownership the peer already holds.
        void rebind(net::PeerId oldPeer, net::PeerId newPeer);

        // The key issued to the member in JoinAccepted, or 0 if no key has been issued to it.
        [[nodiscard]] std::uint64_t rejoinKey(net::PeerId peer) const noexcept;

        // The peer that owns the room; none while the room has no owner.
        [[nodiscard]] std::optional<net::PeerId> owner() const noexcept { return m_owner; }

        // Takes everything that arrived at the peers' transports and passes it to receive(). Does nothing
        // once the room has started: from then on the transports belong to the match's Host, and a second
        // reader of an endpoint would take the match's messages away from it.
        void poll();

        // In the started room: relays a chat post from `peer` as relay() does in the lobby, but only among
        // `reachable` (the host's own player and the handed-over peers that are Connected; the caller knows
        // who they are). The sender and a whisper's target must be in `reachable`. `nowMs` is the caller's
        // clock, never decreasing: a post less than kMinPostGapMs after the same peer's previous accepted one
        // is refused, which bounds a modified client's flood. Returns false, sending nothing, for a refusal
        // or an unstarted room.
        [[nodiscard]] bool relayInMatch(net::PeerId peer, const net::LobbyChatPost& post, std::uint64_t nowMs,
                                        std::span<const net::PeerId> reachable);

        // In the lobby: relays a chat post of a remote peer under the same gap rule as relayInMatch(), with
        // `nowMs` the caller's clock. A refusal counts in refused(). False, sending nothing, for a refusal or
        // a started room. Posts that reach the room through receive() or poll() are not limited.
        [[nodiscard]] bool relayInLobby(net::PeerId peer, const net::LobbyChatPost& post,
                                        std::uint64_t nowMs);

        // The least time between two chat posts of one peer that a remote peer's relay accepts.
        static constexpr std::uint64_t kMinPostGapMs = 250;

        // A chat post the room relayed, as the owner of a log sees it.
        struct RelayedPost {
            net::PeerId peer;
            net::LobbyChatMode mode;
            std::string text;
        };
        // Starts keeping every post that relayInLobby() and relayInMatch() accept, for takeRelayedPosts().
        // Off by default, so a room nobody drains does not grow.
        void keepRelayedPosts() noexcept { m_keepPosts = true; }
        // The accepted posts since the last call, oldest first; never more than one per peer between two
        // distinct clock values because of the gap.
        [[nodiscard]] std::vector<RelayedPost> takeRelayedPosts() {
            return std::exchange(m_relayedPosts, {});
        }

        // A message from `peer`. Joins, requests and chat posts are handled; everything else, and anything
        // from an unregistered peer or after Start, is dropped.
        void receive(net::PeerId peer, const net::Message& message);

        // Registers every Human slot's peer except `local` and `standIns` at `host` as the paced player of
        // the hand its location plays, in row order. `local` is the host's own player, which its own session
        // registers once and which is never paced; none where every player is remote (a server). `standIns`
        // only stand in for players on this machine (PeerRouter::addStandIn) and are never registered: their
        // hands idle. Registers the peers at the saved tick in save mode, and at zero in map mode. Does
        // nothing unless started().
        void handOver(Host& host, std::optional<net::PeerId> local,
                      std::span<const net::PeerId> standIns = {}) const;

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
            std::uint64_t rejoinKey = 0;
            bool away = false;
            std::optional<std::uint64_t> lastPostMs;
            std::uint32_t notedRefusals = 0; // one bit per JoinRefusal already listed
        };

        [[nodiscard]] const Peer* findPeer(net::PeerId id) const noexcept;
        [[nodiscard]] std::optional<std::size_t> rowOf(net::PeerId peer) const noexcept;
        [[nodiscard]] bool join(net::PeerId peer, const net::LobbyJoin& joining);
        [[nodiscard]] bool apply(net::PeerId peer, const net::LobbyRequest& request);
        [[nodiscard]] bool applyRowEdit(std::size_t row, const net::LobbyRequest& request, bool byOwner);
        [[nodiscard]] bool applyOwnerOnly(const net::LobbyRequest& request);
        [[nodiscard]] bool start();
        [[nodiscard]] bool startSaved();
        [[nodiscard]] bool sendStart(net::MatchStart matchStart);
        void seatOnNamedHand(std::size_t row);
        // Takes `map` (none: no map) as the room's: its hash and fog, every location Random, no guest ready,
        // no colour or team choice it does not allow.
        void adoptMap(std::optional<LobbyMap> map);
        // False when the current map fixes the colours or has taken `color` for a computer place.
        [[nodiscard]] bool mapAllowsColor(std::uint32_t color) const noexcept;
        [[nodiscard]] bool relay(net::PeerId peer, const net::LobbyChatPost& post);
        // The delivery shared by both phases; a null `reachable` means every seated human.
        [[nodiscard]] bool deliver(net::PeerId peer, const net::LobbyChatPost& post,
                                   const std::span<const net::PeerId>* reachable);
        void keepPost(net::PeerId peer, const net::LobbyChatPost& post);
        void dropPeer(net::PeerId peer);
        void dropAndReport(net::PeerId peer, net::DisconnectReason reason);
        void refuseJoin(net::PeerId peer, net::JoinRefusedReason reason, const std::string& name);
        void noteRefusal(net::PeerId peer, JoinRefusal reason, const std::string& name);
        void unreadyGuests();
        // Makes `peer` the owner (none: the room has no owner); the new owner's slot is ready.
        void setOwner(std::optional<net::PeerId> peer);
        void passOwnership();
        void send(net::PeerId peer, const net::Message& message) const;
        void broadcast();

        std::optional<net::PeerId> m_owner;
        LobbyMapLookup m_lookup;
        std::uint64_t m_entropy;
        RejoinKeySource m_keySource;
        std::optional<LobbyMap> m_map;
        std::optional<LobbySave> m_save;
        bool m_ownerFog = true; // the owner's last fog choice, for a map that says nothing about it
        std::optional<std::string> m_saveRequest;
        net::LobbyState m_state;
        std::vector<Peer> m_peers;            // in registration order
        std::vector<net::PeerId> m_joinOrder; // the seated peers, in the order they joined
        std::vector<net::PeerId> m_banned;
        bool m_keepPosts = false;
        std::vector<RelayedPost> m_relayedPosts;
        std::vector<DroppedPeer> m_dropped;
        std::vector<RefusedJoin> m_refusedJoins;
        std::optional<JoinPolicy> m_policy;
        bool m_acceptAnyBuild = false;
        bool m_remoteOwner = false;
        std::string m_password;
        std::optional<net::MatchStart> m_start;
        LobbyDelaySource m_delaySource;
        std::uint32_t m_startId = 0; // the id of the last Start
        std::size_t m_refused = 0;
        bool m_promoteAllowed = true;
        std::size_t m_playerLimit = net::kMaxLobbySlots;
        std::optional<RefusedMap> m_refusedMap;
    };

}
