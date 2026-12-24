#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kr::host {

    // The sending side of map downloads: answers each peer's MapFetch for the room's map with a MapOffer and
    // MapChunks on the bulk lane, paced by the peer's MapProgress. A transfer runs one window ahead of what
    // the peer acknowledged, the windows together bounded, so a large map does not hold back the lobby.
    // Never throws for a map it cannot read. Not sim state.
    class MapSender {
    public:
        // The map of this machine for a lobby map key, null for none. The entry only has to stay valid during
        // the call.
        using Source = std::function<const content::MapEntry*(std::string_view key)>;

        // Bytes sent and not yet acknowledged: at most this per peer, and this across all of them, shared
        // equally; each transfer may always have one chunk on the way.
        static constexpr std::size_t kPeerWindowBytes = 4 * net::kMaxMapChunkBytes;
        static constexpr std::size_t kTotalWindowBytes = 12 * net::kMaxMapChunkBytes;

        explicit MapSender(Source source) : m_source(std::move(source)) {}

        // Whether fetch() can serve the map of `room`: this machine holds it with that hash. True for a room
        // without a map. Reads the files only when the room's map or hash differs from the last call's.
        [[nodiscard]] bool holds(const net::LobbyState& room);

        // `peer` asks for the map with content hash `mapHash`. Drops its running transfer, then offers the
        // map when it is the one of `room` and this machine's files still have that hash; otherwise answers
        // MapAbort{0, Unavailable}. `transport` must stay valid until the transfer ends or is dropped. The
        // chunks go out with pump().
        void fetch(net::Transport& transport, net::PeerId peer, std::uint32_t mapHash,
                   const net::LobbyState& room);

        // `peer` has received `received` bytes. A value beyond what was sent is ignored; the whole size ends
        // the transfer.
        void acknowledge(net::PeerId peer, std::uint32_t received);

        // `peer` gave up the transfer `transferId`; another of its transfers stays.
        void cancel(net::PeerId peer, std::uint32_t transferId);

        // Forgets the transfer of a peer that left, sending nothing.
        void drop(net::PeerId peer);

        // Ends every transfer, telling each peer.
        void clear();

        // Ends the transfers of a map `room` no longer holds, and those whose peer acknowledged nothing new
        // for net::kMapStallMs, telling their peers, and sends what the windows allow of the others. `nowMs`
        // is a never-decreasing clock reading in milliseconds; a transfer's time starts at its first pump.
        void pump(const net::LobbyState& room, std::uint64_t nowMs);

        [[nodiscard]] std::size_t transfers() const noexcept { return m_transfers.size(); }

    private:
        // A map as it travels, kept for the next peer that asks for the same one.
        struct Packed {
            std::string key;
            std::uint32_t hash = 0;
            std::uint32_t rawBytes = 0;
            std::vector<std::byte> bytes;
        };

        struct Transfer {
            net::Transport* transport;
            net::PeerId peer;
            std::uint32_t id;
            std::shared_ptr<const Packed> map;
            std::size_t sent = 0;
            std::size_t acknowledged = 0;
            // The clock reading of the last progress; empty until the next pump() takes one.
            std::optional<std::uint64_t> progressMs{};
        };

        // The answer holds() keeps.
        struct Held {
            std::string key;
            std::uint32_t hash = 0;
            bool held = false;
        };

        // This machine's map of `key` whose files have the content hash `hash`; null when it has none.
        [[nodiscard]] const content::MapEntry* find(std::string_view key, std::uint32_t hash) const;
        [[nodiscard]] std::shared_ptr<const Packed> pack(const std::string& key, std::uint32_t hash);

        Source m_source;
        std::shared_ptr<const Packed> m_packed;
        std::optional<Held> m_held;
        std::vector<Transfer> m_transfers; // at most one per peer, in the order they started
        std::uint32_t m_nextId = 1;
    };

}
