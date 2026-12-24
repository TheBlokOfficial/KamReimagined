#pragma once

#include <kr/content/map_bundle.hpp>
#include <kr/net/message.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

namespace kr::host {

    // The receiving side of one map download. Every byte it takes is untrusted: the sizes of the offer are
    // capped, chunks are taken only in order and never past the offered size, and nothing reaches the disk
    // before the whole map arrived. Not sim state.
    class MapReceiver {
    public:
        enum class Chunk : std::uint8_t {
            Ignored,  // of another transfer, or none runs
            Accepted, // appended, more to come
            Complete, // appended, the map is whole
            Refused,  // out of order or past the offered size; the transfer is dropped
        };

        // Starts the transfer of `offer`, dropping a running one. False, running none, for an id of 0 or a
        // size that is 0 or over net::kMaxMapPackedBytes / net::kMaxMapRawBytes. Reserves nothing.
        [[nodiscard]] bool start(const net::MapOffer& offer);

        [[nodiscard]] Chunk take(const net::MapChunk& chunk);

        // Installs the whole map under `downloadsDir` as content::installMapBundle does, with the offer's
        // hash and the lobby key `key`, and ends the transfer. BadMap for bytes that are not a map bundle of
        // the offered size, and when the map is not whole. Never throws.
        [[nodiscard]] content::MapInstallResult install(const std::filesystem::path& downloadsDir,
                                                        std::string_view key,
                                                        const content::KrMapRules& rules);

        // Drops the transfer and its bytes.
        void reset();

        // The running transfer's id, 0 when none runs.
        [[nodiscard]] std::uint32_t transferId() const noexcept { return m_offer.transferId; }
        [[nodiscard]] std::uint32_t received() const noexcept {
            return static_cast<std::uint32_t>(m_bytes.size());
        }
        [[nodiscard]] std::uint32_t total() const noexcept { return m_offer.packedBytes; }

    private:
        net::MapOffer m_offer{}; // all zero while none runs
        std::vector<std::byte> m_bytes;
    };

}
