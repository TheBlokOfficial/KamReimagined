#include <kr/content/map_bundle.hpp>
#include <kr/data/deflate.hpp>
#include <kr/host/map_sender.hpp>

#include <algorithm>
#include <exception>
#include <optional>
#include <utility>

namespace kr::host {

    static_assert(net::kMaxMapRawBytes == content::kMaxMapBundleBytes);

    namespace {

        void send(net::Transport& transport, net::PeerId peer, const net::Message& message) {
            // On the bulk lane like the offer and the chunks, so an abort cannot overtake them.
            static_cast<void>(transport.send(peer, net::encodeMessage(message), net::Lane::Bulk));
        }

    }

    const content::MapEntry* MapSender::find(std::string_view key, std::uint32_t hash) const {
        const content::MapEntry* map = m_source ? m_source(key) : nullptr;
        // A file name without a UTF-8 form throws from the path conversions.
        try {
            return map != nullptr && content::mapContentHash(*map) == hash ? map : nullptr;
        } catch (const std::exception&) {
            return nullptr;
        }
    }

    bool MapSender::holds(const net::LobbyState& room) {
        if (room.mapKey.empty()) {
            return true;
        }
        if (!m_held || m_held->key != room.mapKey || m_held->hash != room.mapHash) {
            m_held = Held{
                .key = room.mapKey, .hash = room.mapHash, .held = find(room.mapKey, room.mapHash) != nullptr};
        }
        return m_held->held;
    }

    std::shared_ptr<const MapSender::Packed> MapSender::pack(const std::string& key, std::uint32_t hash) {
        if (m_packed && m_packed->key == key && m_packed->hash == hash) {
            return m_packed;
        }
        const content::MapEntry* map = find(key, hash);
        if (map == nullptr) {
            return nullptr;
        }
        // A file name without a UTF-8 form throws from the path conversions.
        try {
            const std::optional<std::vector<std::byte>> raw = content::packMapBundle(*map);
            if (!raw || raw->empty()) {
                return nullptr;
            }
            auto packed = std::make_shared<Packed>(Packed{.key = key,
                                                          .hash = hash,
                                                          .rawBytes = static_cast<std::uint32_t>(raw->size()),
                                                          .bytes = data::deflate(*raw)});
            if (packed->bytes.size() > net::kMaxMapPackedBytes) {
                return nullptr;
            }
            m_packed = std::move(packed);
            return m_packed;
        } catch (const std::exception&) {
            return nullptr;
        }
    }

    void MapSender::fetch(net::Transport& transport, net::PeerId peer, std::uint32_t mapHash,
                          const net::LobbyState& room) {
        drop(peer);
        std::shared_ptr<const Packed> map;
        if (!room.mapKey.empty() && room.mapHash == mapHash) {
            map = pack(room.mapKey, mapHash);
        }
        if (!map) {
            send(transport, peer, net::MapAbort{.transferId = 0, .reason = net::MapAbortReason::Unavailable});
            return;
        }
        const std::uint32_t id = m_nextId++;
        send(transport, peer,
             net::MapOffer{.transferId = id,
                           .mapHash = mapHash,
                           .packedBytes = static_cast<std::uint32_t>(map->bytes.size()),
                           .rawBytes = map->rawBytes});
        m_transfers.push_back({.transport = &transport, .peer = peer, .id = id, .map = std::move(map)});
    }

    void MapSender::acknowledge(net::PeerId peer, std::uint32_t received) {
        std::erase_if(m_transfers, [&](Transfer& transfer) {
            if (transfer.peer != peer || received > transfer.sent || received <= transfer.acknowledged) {
                return false;
            }
            transfer.acknowledged = received;
            transfer.progressMs.reset();
            return transfer.acknowledged == transfer.map->bytes.size();
        });
    }

    void MapSender::cancel(net::PeerId peer, std::uint32_t transferId) {
        std::erase_if(m_transfers, [&](const Transfer& transfer) {
            return transfer.peer == peer && transfer.id == transferId;
        });
    }

    void MapSender::drop(net::PeerId peer) {
        std::erase_if(m_transfers, [peer](const Transfer& transfer) { return transfer.peer == peer; });
    }

    void MapSender::clear() {
        for (const Transfer& transfer : m_transfers) {
            send(*transfer.transport, transfer.peer,
                 net::MapAbort{.transferId = transfer.id, .reason = net::MapAbortReason::Failed});
        }
        m_transfers.clear();
    }

    void MapSender::pump(const net::LobbyState& room, std::uint64_t nowMs) {
        std::erase_if(m_transfers, [&](Transfer& transfer) {
            const bool changed = transfer.map->hash != room.mapHash || transfer.map->key != room.mapKey;
            if (!transfer.progressMs) {
                transfer.progressMs = nowMs;
            }
            if (!changed && nowMs - *transfer.progressMs < net::kMapStallMs) {
                return false;
            }
            send(*transfer.transport, transfer.peer,
                 net::MapAbort{.transferId = transfer.id,
                               .reason =
                                   changed ? net::MapAbortReason::MapChanged : net::MapAbortReason::Failed});
            return true;
        });
        if (m_transfers.empty()) {
            return;
        }
        const std::size_t window =
            std::clamp(kTotalWindowBytes / m_transfers.size(), net::kMaxMapChunkBytes, kPeerWindowBytes);
        std::erase_if(m_transfers, [&](Transfer& transfer) {
            const std::vector<std::byte>& bytes = transfer.map->bytes;
            while (transfer.sent < bytes.size()) {
                const std::size_t size = std::min(net::kMaxMapChunkBytes, bytes.size() - transfer.sent);
                if (transfer.sent - transfer.acknowledged + size > window) {
                    break;
                }
                const auto first = bytes.begin() + static_cast<std::ptrdiff_t>(transfer.sent);
                const net::MapChunk chunk{.transferId = transfer.id,
                                          .offset = static_cast<std::uint32_t>(transfer.sent),
                                          .bytes = {first, first + static_cast<std::ptrdiff_t>(size)}};
                // A link that takes no more is gone; its loss is reported by the transport.
                if (!transfer.transport->send(transfer.peer, net::encodeMessage(chunk), net::Lane::Bulk)) {
                    return true;
                }
                transfer.sent += size;
            }
            return false;
        });
    }

}
