#include <kr/core/state_hasher.hpp>

namespace kr::core {

void StateHasher::addBytes(std::span<const std::byte> bytes) noexcept {
    for (const std::byte byte : bytes) {
        addByte(static_cast<std::uint8_t>(byte));
    }
}

} // namespace kr::core
