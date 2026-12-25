#include <kr/core/random.hpp>
#include <kr/data/settings.hpp>
#include <kr/host/lobby_room.hpp>
#include <kr/net/beacon_codec.hpp>
#include <kr/sim/house.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace kr::host {

    namespace {

        using net::LobbySlotKind;
        using net::LobbySlotState;

        bool isHuman(const LobbySlotState& slot) noexcept {
            return slot.kind == LobbySlotKind::Human;
        }

        // A location or saved hand is available only if no other human holds it.
        bool locationHeld(const net::LobbyState& state, std::size_t row, std::uint32_t location) noexcept {
            for (std::size_t i = 0; i < state.slots.size(); ++i) {
                if (i != row && isHuman(state.slots[i]) && state.slots[i].location == location) {
                    return true;
                }
            }
            return false;
        }

        void setSavedHand(LobbySlotState& slot, const net::LobbySavedHand* hand) {
            slot.location = hand ? hand->hand : net::kRandomLocation;
            slot.team = hand ? hand->team : 0;
            slot.color = hand ? hand->color : 0;
        }

        bool colorHeld(const net::LobbyState& state, std::size_t row, std::uint32_t color) noexcept {
            for (std::size_t i = 0; i < state.slots.size(); ++i) {
                if (i != row && isHuman(state.slots[i]) && state.slots[i].color == color) {
                    return true;
                }
            }
            return false;
        }

        // The options word of a SetOptions request: bit 0 fight mode, bit 1 fog, bits 8..15 speed step.
        constexpr std::uint32_t kFightBit = 1U;
        constexpr std::uint32_t kFogBit = 2U;
        constexpr std::uint32_t kSpeedShift = 8U;
        constexpr std::uint32_t kOptionBits = kFightBit | kFogBit | (0xFFU << kSpeedShift);

        // The flags word of a SetFlags request: bit 0 host configures players, bit 1 random locations in
        // teams.
        constexpr std::uint32_t kHostSetsBit = 1U;
        constexpr std::uint32_t kRandomizeBit = 2U;
        constexpr std::uint32_t kFlagBits = kHostSetsBit | kRandomizeBit;

        constexpr std::size_t kMaxRoomMessageBytes = 64 * 1024;

        // A label of a modified tree ("-dirty") or of a build made without git ("unknown").
        bool labelUntrusted(std::string_view label) noexcept {
            return label.find("-dirty") != std::string_view::npos ||
                   label.find("unknown") != std::string_view::npos;
        }

    }

    LobbyRoom::LobbyRoom(std::optional<net::PeerId> owner, LobbyMapLookup lookup, std::uint64_t entropy,
                         RejoinKeySource keySource)
        : m_owner(owner), m_lookup(std::move(lookup)), m_entropy(entropy), m_keySource(std::move(keySource)) {
        m_state.owner = owner.value_or(0);
        m_state.slots.resize(net::kMaxLobbySlots);
        m_state.fog = true;
    }

    void LobbyRoom::setMapsOffered(bool offered) {
        if (m_state.mapsOffered != offered) {
            m_state.mapsOffered = offered;
            broadcast();
        }
    }

    void LobbyRoom::setOfferedSaves(std::vector<std::string> names) {
        std::erase_if(
            names, [](const std::string& name) { return name.empty() || name.size() > net::kMaxLobbyText; });
        if (names.size() > net::kMaxOfferedSaves) {
            names.resize(net::kMaxOfferedSaves);
        }
        if (m_state.offeredSaves != names) {
            if (m_saveRequest && std::ranges::find(names, *m_saveRequest) == names.end()) {
                m_saveRequest.reset();
            }
            m_state.offeredSaves = std::move(names);
            broadcast();
        }
    }

    std::optional<std::string> LobbyRoom::takeSaveRequest() {
        return std::exchange(m_saveRequest, std::nullopt);
    }

    bool LobbyRoom::enterSaveMode(LobbySave save) {
        const std::size_t handCount = save.hands.size();
        if (started() || save.name.empty() || save.name.size() > net::kMaxLobbyText || save.mapKey.empty() ||
            save.mapKey.size() > net::kMaxLobbyText || handCount == 0 || handCount > m_state.slots.size() ||
            m_joinOrder.size() > handCount || save.speedTenths < net::kMinSpeedTenths ||
            save.speedTenths > net::kMaxSpeedTenths || save.inputDelay == 0 ||
            save.inputDelay > net::kMaxInputDelay) {
            return false;
        }
        std::array<bool, sim::kMaxPlayers> seen{};
        for (const net::LobbySavedHand& hand : save.hands) {
            if (hand.hand >= seen.size() || seen[hand.hand] || hand.location >= sim::kMaxPlayers ||
                hand.name.size() > net::kMaxLobbyText || hand.team > net::kMaxLobbyTeam ||
                hand.color > net::kMaxLobbyColor) {
                return false;
            }
            seen[hand.hand] = true;
        }

        std::ranges::stable_partition(m_state.slots, isHuman);
        for (std::size_t row = 0; row < m_state.slots.size(); ++row) {
            LobbySlotState& slot = m_state.slots[row];
            if (isHuman(slot)) {
                setSavedHand(slot, nullptr);
                slot.mapBytesDone = 0;
                slot.mapBytesTotal = 0;
            } else {
                slot = LobbySlotState{.kind = row < handCount ? LobbySlotKind::Open : LobbySlotKind::Closed};
            }
        }

        m_map.reset();
        m_saveRequest.reset();
        m_save = std::move(save);
        m_state.saveName = m_save->name;
        m_state.saveTick = m_save->tick;
        m_state.savedHands = m_save->hands;
        m_state.mapKey = m_save->mapKey;
        m_state.mapHash = m_save->mapHash;
        m_state.fightMode = m_save->fightMode;
        m_state.fog = m_save->fog;
        m_state.speedStep = static_cast<std::uint8_t>(m_save->speedTenths - net::kMinSpeedTenths);
        m_state.hostDoesSetup = false;
        m_state.randomizeTeamLocations = false;
        for (std::size_t row = 0; row < m_joinOrder.size(); ++row) {
            seatOnNamedHand(row);
        }
        unreadyGuests();
        broadcast();
        return true;
    }

    void LobbyRoom::refuseSave(std::string name) {
        if (std::erase(m_state.offeredSaves, name) != 0) {
            if (m_saveRequest == name) {
                m_saveRequest.reset();
            }
            broadcast();
        }
    }

    void LobbyRoom::seatOnNamedHand(std::size_t row) {
        LobbySlotState& slot = m_state.slots[row];
        const auto hand = std::ranges::find_if(m_state.savedHands, [&](const net::LobbySavedHand& saved) {
            return saved.name == slot.name && !locationHeld(m_state, row, saved.hand);
        });
        if (hand != m_state.savedHands.end()) {
            setSavedHand(slot, &*hand);
        }
    }

    bool LobbyRoom::addPeer(net::Transport& transport, net::PeerId peer) {
        if (findPeer(peer) != nullptr || std::ranges::find(m_banned, peer) != m_banned.end()) {
            return false;
        }
        m_peers.push_back({.transport = &transport,
                           .id = peer,
                           .rejoinKey = 0,
                           .away = false,
                           .lastPostMs = {},
                           .notedRefusals = 0});
        return true;
    }

    bool LobbyRoom::banned(net::PeerId peer) const noexcept {
        return std::ranges::find(m_banned, peer) != m_banned.end();
    }

    std::vector<DroppedPeer> LobbyRoom::takeDropped() {
        return std::exchange(m_dropped, {});
    }

    bool LobbyRoom::removePeer(net::PeerId peer) {
        if (findPeer(peer) == nullptr) {
            return false;
        }
        const bool hadSlot = rowOf(peer).has_value();
        dropPeer(peer);
        if (peer == m_owner) {
            passOwnership();
        }
        if (hadSlot && !started()) {
            broadcast();
        }
        return true;
    }

    void LobbyRoom::markAway(net::PeerId peer) {
        std::ranges::find(m_peers, peer, &Peer::id)->away = true;
        if (m_owner == peer) {
            passOwnership();
        }
    }

    void LobbyRoom::rebind(net::PeerId oldPeer, net::PeerId newPeer) {
        Peer& peer = *std::ranges::find(m_peers, oldPeer, &Peer::id);
        m_state.slots[*rowOf(oldPeer)].peer = newPeer;
        *std::ranges::find(m_joinOrder, oldPeer) = newPeer;
        peer.id = newPeer;
        peer.away = false;
        if (!m_owner || m_owner == oldPeer) {
            setOwner(newPeer);
        }
    }

    std::uint64_t LobbyRoom::rejoinKey(net::PeerId peer) const noexcept {
        const Peer* member = findPeer(peer);
        return member == nullptr ? 0 : member->rejoinKey;
    }

    const LobbyRoom::Peer* LobbyRoom::findPeer(net::PeerId id) const noexcept {
        const auto found = std::ranges::find(m_peers, id, &Peer::id);
        return found == m_peers.end() ? nullptr : &*found;
    }

    std::optional<std::size_t> LobbyRoom::rowOf(net::PeerId peer) const noexcept {
        for (std::size_t row = 0; row < m_state.slots.size(); ++row) {
            if (isHuman(m_state.slots[row]) && m_state.slots[row].peer == peer) {
                return row;
            }
        }
        return std::nullopt;
    }

    void LobbyRoom::poll() {
        // One transport may carry several peers, so each is polled once, in registration order.
        std::vector<net::Transport*> polled;
        for (std::size_t i = 0; i < m_peers.size() && !started(); ++i) {
            net::Transport* transport = m_peers[i].transport;
            if (std::ranges::find(polled, transport) != polled.end()) {
                continue;
            }
            polled.push_back(transport);
            for (const net::Received& received : transport->poll()) {
                // The room only takes joins, requests and chat, all far below this; a larger packet is
                // dropped before decoding so an unjoined stranger cannot make the host copy megabytes.
                if (received.bytes.size() > kMaxRoomMessageBytes) {
                    ++m_refused;
                    continue;
                }
                const auto message = net::decodeMessage(received.bytes);
                const Peer* sender = findPeer(received.from);
                if (!message || sender == nullptr || sender->transport != transport) {
                    ++m_refused;
                    continue;
                }
                receive(received.from, *message);
            }
        }
    }

    void LobbyRoom::receive(net::PeerId peer, const net::Message& message) {
        bool accepted = false;
        if (!started() && findPeer(peer) != nullptr) {
            if (const auto* joining = std::get_if<net::LobbyJoin>(&message)) {
                accepted = join(peer, *joining);
            } else if (const auto* request = std::get_if<net::LobbyRequest>(&message)) {
                accepted = apply(peer, *request);
                // The caller supplies the save metadata before any visible lobby change.
                if (accepted && request->kind == net::LobbyRequestKind::SetSave) {
                    return;
                }
            } else if (const auto* post = std::get_if<net::LobbyChatPost>(&message)) {
                accepted = relay(peer, *post);
            }
        }
        if (!accepted) {
            ++m_refused;
        } else if (!started() && !std::holds_alternative<net::LobbyChatPost>(message)) {
            if ((peer != m_owner || m_remoteOwner) && std::holds_alternative<net::LobbyJoin>(message)) {
                std::uint64_t key;
                do {
                    key = m_keySource();
                } while (key == 0 || std::ranges::find(m_peers, key, &Peer::rejoinKey) != m_peers.end());
                std::ranges::find(m_peers, peer, &Peer::id)->rejoinKey = key;
                send(peer, net::JoinAccepted{.peer = peer, .rejoinKey = key});
            }
            broadcast();
        }
    }

    bool LobbyRoom::join(net::PeerId peer, const net::LobbyJoin& joining) {
        // A name is drawn inside a colour tag and joined into chat lines with `|`, so it must be plain text.
        if (rowOf(peer)) {
            return false;
        }
        if (joining.name.empty() || joining.name.size() > net::kMaxLobbyText ||
            joining.name.find('|') != std::string::npos || !net::validLanText(joining.name)) {
            noteRefusal(peer, JoinRefusal::InvalidName, joining.name);
            return false;
        }
        if (peer != m_owner && !m_password.empty() && joining.password != m_password) {
            noteRefusal(peer,
                        joining.password.empty() ? JoinRefusal::PasswordRequired : JoinRefusal::WrongPassword,
                        joining.name);
            send(peer, net::PasswordRequired{});
            return false;
        }
        const bool checkBuild = peer != m_owner || m_remoteOwner;
        if (!m_policy && !m_acceptAnyBuild && checkBuild) {
            refuseJoin(peer, net::JoinRefusedReason::WrongVersion, joining.name);
            return false;
        }
        if (m_policy && checkBuild) {
            if (joining.label != m_policy->label ||
                (m_policy->playerBuild &&
                 (labelUntrusted(m_policy->label) || labelUntrusted(joining.label)))) {
                refuseJoin(peer, net::JoinRefusedReason::WrongVersion, joining.name);
                return false;
            }
            if (joining.rulesFingerprint != m_policy->rulesFingerprint) {
                refuseJoin(peer, net::JoinRefusedReason::DataFiles, joining.name);
                return false;
            }
        }
        const auto open = std::ranges::find(m_state.slots, LobbySlotKind::Open, &LobbySlotState::kind);
        if (open == m_state.slots.end() || m_joinOrder.size() >= m_playerLimit) {
            refuseJoin(peer, net::JoinRefusedReason::RoomFull, joining.name);
            return false;
        }
        const auto taken = [this](std::string_view name) {
            return std::ranges::any_of(m_state.slots, [&](const LobbySlotState& slot) {
                return isHuman(slot) && slot.name == name;
            });
        };
        // Nobody chose the default name, so two players who both have it did not ask to be told apart by
        // hand: the later one is numbered. The room's state carries the name, so everybody sees the same.
        std::string name = joining.name;
        for (int number = 2; joining.name == data::kDefaultPlayerName && taken(name); ++number) {
            name = joining.name + " " + std::to_string(number);
        }
        if (taken(name)) {
            refuseJoin(peer, net::JoinRefusedReason::NameTaken, joining.name);
            return false;
        }
        *open = LobbySlotState{.kind = LobbySlotKind::Human,
                               .peer = peer,
                               .name = std::move(name),
                               .flag = joining.flag,
                               .ready = peer == m_owner};
        if (m_save) {
            seatOnNamedHand(static_cast<std::size_t>(open - m_state.slots.begin()));
        }
        m_joinOrder.push_back(peer);
        if (!m_owner) {
            setOwner(peer);
        }
        return true;
    }

    bool LobbyRoom::apply(net::PeerId peer, const net::LobbyRequest& request) {
        const std::optional<std::size_t> row = rowOf(peer);
        if (!row) {
            return false;
        }
        const bool owner = peer == m_owner;
        LobbySlotState& slot = m_state.slots[*row];
        switch (request.kind) {
        case net::LobbyRequestKind::TakeSlot: {
            if (request.row >= m_state.slots.size() ||
                m_state.slots[request.row].kind != LobbySlotKind::Open || (!owner && slot.ready)) {
                return false;
            }
            m_state.slots[request.row] = std::move(slot);
            m_state.slots[*row] = LobbySlotState{};
            return true;
        }
        case net::LobbyRequestKind::SetLocation:
        case net::LobbyRequestKind::SetTeam:
        case net::LobbyRequestKind::SetColor: {
            // With "host configures players" the owner sets any human's location and team and a guest may
            // not; a colour is always the own row's. A guest edits only while not ready, so an edit never
            // leaves a guest ready; a guest whose row the owner changed has to ready again.
            const bool placement = request.kind != net::LobbyRequestKind::SetColor;
            if (request.row == *row) {
                return (owner || (!slot.ready && !(placement && m_state.hostDoesSetup))) &&
                       applyRowEdit(*row, request, owner);
            }
            if (!owner || !placement || !m_state.hostDoesSetup || request.row >= m_state.slots.size() ||
                !isHuman(m_state.slots[request.row]) || !applyRowEdit(request.row, request, true)) {
                return false;
            }
            m_state.slots[request.row].ready = false;
            return true;
        }
        case net::LobbyRequestKind::SetReady: {
            const bool ready = request.value == 1;
            if (owner || request.value > 1 || slot.ready == ready ||
                (ready && ((!m_map && !m_save) || slot.mapBytesTotal != 0))) {
                return false;
            }
            slot.ready = ready;
            return true;
        }
        case net::LobbyRequestKind::MapMissing:
            if (owner || (!m_map && !m_save) || request.value == 0 ||
                (slot.mapBytesTotal == request.value && slot.mapBytesDone == 0)) {
                return false;
            }
            slot.mapBytesTotal = request.value;
            slot.mapBytesDone = 0;
            return true;
        case net::LobbyRequestKind::MapProgress: {
            if (owner || slot.mapBytesTotal == 0 || request.value <= slot.mapBytesDone) {
                return false;
            }
            // The whole map has arrived: the peer holds it now, which a total of 0 says.
            const bool complete = request.value >= slot.mapBytesTotal;
            slot.mapBytesDone = complete ? 0 : request.value;
            slot.mapBytesTotal = complete ? 0 : slot.mapBytesTotal;
            return true;
        }
        default:
            return owner && applyOwnerOnly(request);
        }
    }

    bool LobbyRoom::applyRowEdit(std::size_t row, const net::LobbyRequest& request, bool byOwner) {
        LobbySlotState& slot = m_state.slots[row];
        const std::uint32_t value = request.value;
        if (m_save) {
            if (request.kind != net::LobbyRequestKind::SetLocation || value == slot.location) {
                return false;
            }
            const auto hand = std::ranges::find(m_state.savedHands, value, &net::LobbySavedHand::hand);
            if (value != net::kRandomLocation &&
                (hand == m_state.savedHands.end() || locationHeld(m_state, row, value))) {
                return false;
            }
            setSavedHand(slot, hand != m_state.savedHands.end() ? &*hand : nullptr);
            return true;
        }
        switch (request.kind) {
        case net::LobbyRequestKind::SetLocation: {
            const bool onMap = m_map && value <= 0xFFU &&
                               std::ranges::find(m_map->humanLocations, static_cast<std::uint8_t>(value)) !=
                                   m_map->humanLocations.end();
            const bool held = onMap && locationHeld(m_state, row, value);
            // The owner with "host configures players" takes a held location by swapping with its holder.
            const bool swap = held && byOwner && m_state.hostDoesSetup;
            if (!(value == net::kRandomLocation || (onMap && (!held || swap))) || slot.location == value) {
                return false;
            }
            if (swap) {
                for (std::size_t i = 0; i < m_state.slots.size(); ++i) {
                    LobbySlotState& holder = m_state.slots[i];
                    if (i != row && isHuman(holder) && holder.location == value) {
                        holder.location = slot.location;
                        holder.ready = holder.ready && holder.peer == m_owner;
                    }
                }
            }
            slot.location = static_cast<std::uint8_t>(value);
            return true;
        }
        case net::LobbyRequestKind::SetTeam:
            if (!m_map || m_map->blockTeams || value > net::kMaxLobbyTeam || slot.team == value) {
                return false;
            }
            slot.team = static_cast<std::uint8_t>(value);
            return true;
        default:
            // A map that fixes the colours refuses random (0) too: there is nothing to choose.
            if ((m_map && m_map->blockColors) || value > net::kMaxLobbyColor || slot.color == value ||
                (value != 0 && (colorHeld(m_state, row, value) || !mapAllowsColor(value)))) {
                return false;
            }
            slot.color = static_cast<std::uint8_t>(value);
            return true;
        }
    }

    bool LobbyRoom::applyOwnerOnly(const net::LobbyRequest& request) {
        const bool rowValid = request.row < m_state.slots.size();
        switch (request.kind) {
        case net::LobbyRequestKind::SetSlotKind: {
            // Open and Closed only: a Human row is made by a join, and the room has no computer slots.
            if (m_save || !rowValid || isHuman(m_state.slots[request.row]) ||
                request.value > static_cast<std::uint32_t>(LobbySlotKind::Closed) ||
                m_state.slots[request.row].kind == static_cast<LobbySlotKind>(request.value)) {
                return false;
            }
            m_state.slots[request.row] = LobbySlotState{.kind = static_cast<LobbySlotKind>(request.value)};
            return true;
        }
        case net::LobbyRequestKind::SetSave:
            if (std::ranges::find(m_state.offeredSaves, request.text) == m_state.offeredSaves.end()) {
                return false;
            }
            m_saveRequest = request.text;
            return true;
        case net::LobbyRequestKind::SetMap: {
            std::optional<LobbyMap> map;
            if (!request.text.empty()) {
                map = request.text.size() <= net::kMaxLobbyText ? m_lookup(request.text) : std::nullopt;
                if (!map) {
                    return false;
                }
                if (map->hash != request.value) {
                    m_refusedMap = {.key = request.text, .offered = request.value, .held = map->hash};
                    return false;
                }
            }
            if (!m_save && !m_saveRequest && request.text == m_state.mapKey &&
                (!map || map->hash == m_state.mapHash)) {
                return false;
            }
            if (m_save) {
                m_save.reset();
                m_state.saveName.clear();
                m_state.saveTick = 0;
                m_state.savedHands.clear();
                m_state.fightMode = false;
                m_state.speedStep = 0;
                for (LobbySlotState& slot : m_state.slots) {
                    if (isHuman(slot)) {
                        setSavedHand(slot, nullptr);
                    } else {
                        slot = LobbySlotState{};
                    }
                }
            }
            m_saveRequest.reset();
            m_state.mapKey = request.text;
            adoptMap(std::move(map));
            return true;
        }
        case net::LobbyRequestKind::SetOptions: {
            const bool fight = (request.value & kFightBit) != 0;
            const bool fog = (request.value & kFogBit) != 0;
            const auto speed = static_cast<std::uint8_t>(request.value >> kSpeedShift);
            if (m_save || (request.value & ~kOptionBits) != 0 || speed > net::kMaxLobbySpeedStep ||
                (fight == m_state.fightMode && fog == m_state.fog && speed == m_state.speedStep) ||
                (fog != m_state.fog && m_map && m_map->fog && m_map->fog->locked)) {
                return false;
            }
            // The word carries the fog shown with every option, so only a change of it is the owner's choice.
            if (fog != m_state.fog) {
                m_ownerFog = fog;
            }
            m_state.fightMode = fight;
            m_state.fog = fog;
            m_state.speedStep = speed;
            unreadyGuests();
            return true;
        }
        case net::LobbyRequestKind::SetFlags: {
            const bool hostSets = (request.value & kHostSetsBit) != 0;
            const bool randomize = (request.value & kRandomizeBit) != 0;
            if (m_save || (request.value & ~kFlagBits) != 0 ||
                (hostSets == m_state.hostDoesSetup && randomize == m_state.randomizeTeamLocations)) {
                return false;
            }
            m_state.hostDoesSetup = hostSets;
            m_state.randomizeTeamLocations = randomize;
            return true;
        }
        case net::LobbyRequestKind::Kick:
        case net::LobbyRequestKind::Ban:
        case net::LobbyRequestKind::Promote: {
            if (!rowValid || !isHuman(m_state.slots[request.row]) ||
                m_state.slots[request.row].peer == m_owner ||
                (request.kind == net::LobbyRequestKind::Promote && !m_promoteAllowed)) {
                return false;
            }
            const net::PeerId target = m_state.slots[request.row].peer;
            if (request.kind == net::LobbyRequestKind::Promote) {
                // The owner's slot is always ready; the old owner becomes a guest who has to ready again.
                m_state.slots[*rowOf(*m_owner)].ready = false;
                setOwner(target);
                return true;
            }
            const bool ban = request.kind == net::LobbyRequestKind::Ban;
            if (ban) {
                m_banned.push_back(target);
            }
            dropAndReport(target, ban ? net::DisconnectReason::Banned : net::DisconnectReason::Kicked);
            return true;
        }
        case net::LobbyRequestKind::SetPassword:
            if (request.text.size() > net::kMaxLobbyText || request.text == m_password) {
                return false;
            }
            m_password = request.text;
            m_state.locked = !m_password.empty();
            return true;
        case net::LobbyRequestKind::Start:
            return start();
        default:
            return false;
        }
    }

    bool LobbyRoom::start() {
        if (m_saveRequest) {
            return false;
        }
        if (m_save) {
            return startSaved();
        }
        if (!m_map) {
            return false;
        }
        std::optional<LobbyMap> current = m_lookup(m_state.mapKey);
        if (!current) {
            return false;
        }
        // The map's files changed since it was chosen. The players checked the old ones, so instead of
        // starting, the room shows the new hash and they check and ready again.
        if (current->hash != m_state.mapHash) {
            adoptMap(std::move(current));
            return true;
        }
        std::vector<std::uint8_t> free = m_map->humanLocations;
        std::ranges::sort(free);
        free.erase(std::ranges::unique(free).begin(), free.end());
        std::size_t randomCount = 0;
        for (const LobbySlotState& slot : m_state.slots) {
            if (!isHuman(slot)) {
                continue;
            }
            if (!slot.ready || slot.mapBytesTotal != 0) {
                return false;
            }
            if (slot.location == net::kRandomLocation) {
                ++randomCount;
            } else {
                std::erase(free, slot.location);
            }
        }
        if (randomCount > free.size()) {
            return false;
        }

        // Keyed by the state version, so the same room history draws the same locations and seed. The draws
        // come in a fixed order, because reordering them changes every match's seed and layout: the free
        // locations, the team shuffles (team 1 up to the last, members in row order), the colours of the
        // players who chose none (rows in order, from the palette entries nobody holds, the map's computer
        // places included), the seed.
        core::RandomStream rng(
            {.seed = m_entropy, .domain = 0, .salt = 0, .subject = 0, .nonce = m_state.version});
        const auto shuffle = [&rng](auto& values) {
            for (std::size_t i = values.size(); i > 1; --i) {
                const auto j = static_cast<std::size_t>(rng.below(static_cast<std::int32_t>(i)));
                std::swap(values[i - 1], values[j]);
            }
        };
        shuffle(free);
        std::vector<std::size_t> humans;
        std::vector<std::uint8_t> locations(m_state.slots.size(), 0);
        std::size_t nextFree = 0;
        for (std::size_t row = 0; row < m_state.slots.size(); ++row) {
            if (isHuman(m_state.slots[row])) {
                humans.push_back(row);
                const std::uint8_t location = m_state.slots[row].location;
                locations[row] = location == net::kRandomLocation ? free[nextFree++] : location;
            }
        }
        if (m_state.randomizeTeamLocations) {
            // Each team's members trade locations among themselves; team 0 (no team) keeps its own.
            for (std::uint8_t team = 1; team <= net::kMaxLobbyTeam; ++team) {
                std::vector<std::size_t> members;
                std::vector<std::uint8_t> teamLocations;
                for (const std::size_t row : humans) {
                    if (m_state.slots[row].team == team) {
                        members.push_back(row);
                        teamLocations.push_back(locations[row]);
                    }
                }
                shuffle(teamLocations);
                for (std::size_t i = 0; i < members.size(); ++i) {
                    locations[members[i]] = teamLocations[i];
                }
            }
        }
        std::vector<std::uint8_t> colors(m_state.slots.size(), 0);
        std::vector<std::uint8_t> freeColors;
        for (std::uint8_t color = 1; color <= net::kMaxLobbyColor; ++color) {
            const bool taken = std::ranges::any_of(
                humans, [&](std::size_t row) { return m_state.slots[row].color == color; });
            if (!taken && mapAllowsColor(color)) {
                freeColors.push_back(color);
            }
        }
        for (const std::size_t row : humans) {
            colors[row] = m_state.slots[row].color;
            // A map that blocks colours keeps 0: each player then shows the map's own colour of their
            // location.
            if (colors[row] == 0 && !(m_map->blockColors) && !freeColors.empty()) {
                const auto pick =
                    static_cast<std::size_t>(rng.below(static_cast<std::int32_t>(freeColors.size())));
                colors[row] = freeColors[pick];
                freeColors.erase(freeColors.begin() + static_cast<std::ptrdiff_t>(pick));
            }
        }
        const std::uint64_t high = rng.nextU32();
        std::uint64_t seed = (high << 32U) | rng.nextU32();
        // A seed of 0 means "not drawn yet" to a match request.
        if (seed == 0) {
            seed = 1;
        }

        std::vector<net::PeerId> humanPeers;
        for (const std::size_t row : humans) {
            humanPeers.push_back(m_state.slots[row].peer);
        }
        const int speedTenths = kNormalSpeed + m_state.speedStep;
        const std::uint8_t delay = m_delaySource ? std::clamp(m_delaySource(speedTenths, humanPeers),
                                                              net::kMinInputDelay, net::kMaxInputDelay)
                                                 : net::kMinInputDelay;
        net::MatchStart matchStart{.mapKey = m_state.mapKey,
                                   .mapHash = m_state.mapHash,
                                   .seed = seed,
                                   .fightMode = m_state.fightMode,
                                   .fog = m_state.fog,
                                   .owner = m_owner.value_or(0),
                                   .inputDelay = delay,
                                   .speedTenths = static_cast<std::uint8_t>(speedTenths),
                                   .slots = {}};
        for (const std::size_t row : humans) {
            const LobbySlotState& slot = m_state.slots[row];
            matchStart.slots.push_back({.kind = LobbySlotKind::Human,
                                        .location = locations[row],
                                        .team = slot.team,
                                        .color = colors[row],
                                        .peer = slot.peer,
                                        .hand = locations[row],
                                        .name = slot.name});
        }
        return sendStart(std::move(matchStart));
    }

    bool LobbyRoom::startSaved() {
        net::MatchStart matchStart{.mapKey = m_save->mapKey,
                                   .mapHash = m_save->mapHash,
                                   .seed = m_save->seed,
                                   .fightMode = m_save->fightMode,
                                   .fog = m_save->fog,
                                   .owner = m_owner.value_or(0),
                                   .inputDelay = m_save->inputDelay,
                                   .speedTenths = m_save->speedTenths};
        for (const LobbySlotState& slot : m_state.slots) {
            if (!isHuman(slot)) {
                continue;
            }
            const auto saved = std::ranges::find(m_save->hands, slot.location, &net::LobbySavedHand::hand);
            if (!slot.ready || slot.mapBytesTotal != 0 || saved == m_save->hands.end()) {
                return false;
            }
            matchStart.slots.push_back({.kind = LobbySlotKind::Human,
                                        .location = saved->location,
                                        .team = saved->team,
                                        .color = saved->color,
                                        .peer = slot.peer,
                                        .hand = saved->hand,
                                        .name = slot.name});
        }
        // No saved hand has to be taken: a hand nobody plays stays in the match without a controller, so a
        // missing player does not keep the others from continuing.
        if (matchStart.slots.empty()) {
            return false;
        }
        return sendStart(std::move(matchStart));
    }

    bool LobbyRoom::sendStart(net::MatchStart matchStart) {
        matchStart.startId = ++m_startId;
        for (const LobbySlotState& slot : m_state.slots) {
            if (isHuman(slot)) {
                send(slot.peer, matchStart);
            }
        }
        m_start = std::move(matchStart);
        std::vector<net::PeerId> pending;
        for (const Peer& registered : m_peers) {
            if (!rowOf(registered.id)) {
                pending.push_back(registered.id);
            }
        }
        for (const net::PeerId peer : pending) {
            dropAndReport(peer, net::DisconnectReason::GameInProgress);
        }
        return true;
    }

    bool LobbyRoom::relay(net::PeerId peer, const net::LobbyChatPost& post) {
        return deliver(peer, post, nullptr);
    }

    bool LobbyRoom::relayInMatch(net::PeerId peer, const net::LobbyChatPost& post, std::uint64_t nowMs,
                                 std::span<const net::PeerId> reachable) {
        const auto registered = std::ranges::find(m_peers, peer, &Peer::id);
        if (!started() || registered == m_peers.end() ||
            (registered->lastPostMs && nowMs < *registered->lastPostMs + kMinPostGapMs) ||
            !deliver(peer, post, &reachable)) {
            ++m_refused;
            return false;
        }
        registered->lastPostMs = nowMs;
        keepPost(peer, post);
        return true;
    }

    bool LobbyRoom::relayInLobby(net::PeerId peer, const net::LobbyChatPost& post, std::uint64_t nowMs) {
        const auto registered = std::ranges::find(m_peers, peer, &Peer::id);
        if (started() || registered == m_peers.end() ||
            (registered->lastPostMs && nowMs < *registered->lastPostMs + kMinPostGapMs) ||
            !deliver(peer, post, nullptr)) {
            ++m_refused;
            return false;
        }
        registered->lastPostMs = nowMs;
        keepPost(peer, post);
        return true;
    }

    void LobbyRoom::keepPost(net::PeerId peer, const net::LobbyChatPost& post) {
        if (m_keepPosts) {
            m_relayedPosts.push_back({.peer = peer, .mode = post.mode, .text = post.text});
        }
    }

    bool LobbyRoom::deliver(net::PeerId peer, const net::LobbyChatPost& post,
                            const std::span<const net::PeerId>* reachable) {
        const auto isReachable = [reachable](net::PeerId id) {
            return reachable == nullptr || std::ranges::find(*reachable, id) != reachable->end();
        };
        if (!isReachable(peer)) {
            return false;
        }
        const std::optional<std::size_t> row = rowOf(peer);
        // Clients join chat lines with `|`, so a `|` here would let a sender forge a line of someone else.
        if (!row || post.text.empty() || post.text.size() > net::kMaxLobbyText ||
            post.text.find('|') != std::string::npos || !net::validLanText(post.text)) {
            return false;
        }
        if (post.mode == net::LobbyChatMode::Whisper &&
            (post.target >= m_state.slots.size() || post.target == *row ||
             !isHuman(m_state.slots[post.target]) || !isReachable(m_state.slots[post.target].peer))) {
            return false;
        }
        const std::uint8_t team = m_state.slots[*row].team;
        std::vector<net::PeerId> recipients;
        for (std::size_t i = 0; i < m_state.slots.size(); ++i) {
            const LobbySlotState& slot = m_state.slots[i];
            if (!isHuman(slot) || !isReachable(slot.peer)) {
                continue;
            }
            const bool to = i == *row || post.mode == net::LobbyChatMode::All ||
                            (post.mode == net::LobbyChatMode::Team && team != 0 && slot.team == team) ||
                            (post.mode == net::LobbyChatMode::Whisper && i == post.target);
            if (to) {
                recipients.push_back(slot.peer);
            }
        }
        const net::LobbyChatLine line{.senderRow = static_cast<std::uint8_t>(*row),
                                      .mode = post.mode,
                                      .text = post.text,
                                      .target = post.mode == net::LobbyChatMode::Whisper ? post.target
                                                                                         : std::uint8_t{0}};
        for (const net::PeerId recipient : recipients) {
            send(recipient, line);
        }
        return true;
    }

    void LobbyRoom::dropPeer(net::PeerId peer) {
        if (const std::optional<std::size_t> row = rowOf(peer)) {
            m_state.slots[*row] = LobbySlotState{};
        }
        std::erase_if(m_peers, [peer](const Peer& registered) { return registered.id == peer; });
        std::erase(m_joinOrder, peer);
    }

    void LobbyRoom::dropAndReport(net::PeerId peer, net::DisconnectReason reason) {
        if (const Peer* registered = findPeer(peer)) {
            m_dropped.push_back({.transport = registered->transport, .peer = peer, .reason = reason});
        }
        dropPeer(peer);
    }

    void LobbyRoom::noteRefusal(net::PeerId peer, JoinRefusal reason, const std::string& name) {
        Peer& member = *std::ranges::find(m_peers, peer, &Peer::id);
        const std::uint32_t bit = 1U << static_cast<unsigned>(reason);
        if ((member.notedRefusals & bit) == 0) {
            member.notedRefusals |= bit;
            m_refusedJoins.push_back({.peer = peer, .reason = reason, .name = name});
        }
    }

    void LobbyRoom::refuseJoin(net::PeerId peer, net::JoinRefusedReason reason, const std::string& name) {
        constexpr auto logged = [](net::JoinRefusedReason wire) {
            switch (wire) {
            case net::JoinRefusedReason::DataFiles:
                return JoinRefusal::DataFiles;
            case net::JoinRefusedReason::RoomFull:
                return JoinRefusal::RoomFull;
            case net::JoinRefusedReason::NameTaken:
                return JoinRefusal::NameTaken;
            case net::JoinRefusedReason::WrongVersion:
                break;
            }
            return JoinRefusal::WrongVersion;
        };
        noteRefusal(peer, logged(reason), name);
        send(peer,
             net::JoinRefused{.reason = reason, .hostLabel = m_policy ? m_policy->label : std::string{}});
        dropAndReport(peer, net::DisconnectReason::Closed);
    }

    void LobbyRoom::adoptMap(std::optional<LobbyMap> map) {
        m_map = std::move(map);
        m_state.fog = m_map && m_map->fog ? m_map->fog->dynamic : m_ownerFog;
        m_state.mapHash = m_map ? m_map->hash : 0;
        for (LobbySlotState& slot : m_state.slots) {
            slot.location = net::kRandomLocation;
            slot.mapBytesDone = 0;
            slot.mapBytesTotal = 0;
            if (!m_map || m_map->blockTeams) {
                slot.team = 0;
            }
            // A choice made on another map would otherwise override this map's colours at Start.
            if (slot.color != 0 && !mapAllowsColor(slot.color)) {
                slot.color = 0;
            }
        }
        unreadyGuests();
    }

    bool LobbyRoom::mapAllowsColor(std::uint32_t color) const noexcept {
        return !m_map || (!m_map->blockColors &&
                          std::ranges::find(m_map->takenColors, color) == m_map->takenColors.end());
    }

    void LobbyRoom::unreadyGuests() {
        for (LobbySlotState& slot : m_state.slots) {
            if (isHuman(slot) && slot.peer != m_owner) {
                slot.ready = false;
            }
        }
    }

    void LobbyRoom::setOwner(std::optional<net::PeerId> peer) {
        if (m_owner != peer) {
            m_saveRequest.reset();
        }
        m_owner = peer;
        m_state.owner = peer.value_or(0);
        if (const std::optional<std::size_t> row = peer ? rowOf(*peer) : std::nullopt) {
            m_state.slots[*row].ready = true;
        }
    }

    void LobbyRoom::passOwnership() {
        const auto next =
            std::ranges::find_if(m_joinOrder, [this](net::PeerId peer) { return !findPeer(peer)->away; });
        setOwner(next == m_joinOrder.end() ? std::nullopt : std::optional{*next});
    }

    void LobbyRoom::send(net::PeerId peer, const net::Message& message) const {
        if (const Peer* registered = findPeer(peer)) {
            static_cast<void>(registered->transport->send(registered->id, net::encodeMessage(message)));
        }
    }

    void LobbyRoom::broadcast() {
        if (started()) {
            return;
        }
        ++m_state.version;
        const net::Message message = net::LobbyStateMsg{.state = m_state};
        for (const LobbySlotState& slot : m_state.slots) {
            if (isHuman(slot)) {
                send(slot.peer, message);
            }
        }
    }

    void LobbyRoom::reopen(std::uint64_t entropy) {
        if (!m_start) {
            return;
        }
        m_start.reset();
        m_entropy = entropy;
        unreadyGuests();
        broadcast();
    }

    void LobbyRoom::handOver(Host& host, std::optional<net::PeerId> local,
                             std::span<const net::PeerId> standIns) const {
        if (!m_start) {
            return;
        }
        for (const net::MatchStartSlot& slot : m_start->slots) {
            if (local == slot.peer || std::ranges::find(standIns, slot.peer) != standIns.end()) {
                continue;
            }
            if (const Peer* registered = findPeer(slot.peer)) {
                host.addPeer(*registered->transport, registered->id, slot.hand, true, m_state.saveTick);
            }
        }
    }

}
