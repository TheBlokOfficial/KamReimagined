#include <kr/data/deflate.hpp>
#include <kr/host/map_receiver.hpp>

#include <exception>
#include <optional>

namespace kr::host {

    bool MapReceiver::start(const net::MapOffer& offer) {
        reset();
        if (offer.transferId == 0 || offer.packedBytes == 0 || offer.packedBytes > net::kMaxMapPackedBytes ||
            offer.rawBytes == 0 || offer.rawBytes > net::kMaxMapRawBytes) {
            return false;
        }
        m_offer = offer;
        return true;
    }

    MapReceiver::Chunk MapReceiver::take(const net::MapChunk& chunk) {
        if (m_offer.transferId == 0 || chunk.transferId != m_offer.transferId) {
            return Chunk::Ignored;
        }
        // The size is compared with what is left, so no sum can wrap.
        if (chunk.offset != m_bytes.size() || chunk.bytes.empty() ||
            chunk.bytes.size() > m_offer.packedBytes - m_bytes.size()) {
            reset();
            return Chunk::Refused;
        }
        m_bytes.insert(m_bytes.end(), chunk.bytes.begin(), chunk.bytes.end());
        return m_bytes.size() == m_offer.packedBytes ? Chunk::Complete : Chunk::Accepted;
    }

    content::MapInstallResult MapReceiver::install(const std::filesystem::path& downloadsDir,
                                                   std::string_view key, const content::KrMapRules& rules) {
        content::MapInstallResult result{.error = content::MapInstallError::BadMap};
        // Large sizes within the caps can still be more than the machine has.
        try {
            if (m_offer.transferId != 0 && m_bytes.size() == m_offer.packedBytes) {
                const data::InflateResult raw = data::inflate(m_bytes, m_offer.rawBytes);
                if (raw.ok() && raw.bytes.size() == m_offer.rawBytes && raw.inputUsed == m_bytes.size()) {
                    if (const auto bundle = content::unpackMapBundle(raw.bytes)) {
                        result =
                            content::installMapBundle(*bundle, downloadsDir, key, m_offer.mapHash, rules);
                    }
                }
            }
        } catch (const std::exception&) {
            result = {.error = content::MapInstallError::WriteFailed};
        }
        reset();
        return result;
    }

    void MapReceiver::reset() {
        m_offer = {};
        m_bytes = {};
    }

}
