#pragma once

#include <kr/core/fixed.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace kr::core {

    // Exactly the <cstdint> fixed-width aliases. Plain `long`, `char` and friends are rejected because their
    // width or signedness differs between platforms, which would make hashes (and streams)
    // platform-dependent.
    template <class T>
    concept FixedWidthInteger =
        std::same_as<T, std::int8_t> || std::same_as<T, std::uint8_t> || std::same_as<T, std::int16_t> ||
        std::same_as<T, std::uint16_t> || std::same_as<T, std::int32_t> || std::same_as<T, std::uint32_t> ||
        std::same_as<T, std::int64_t> || std::same_as<T, std::uint64_t>;

    // Streaming 64-bit FNV-1a over a canonical byte sequence, for desync checks and regression tests.
    // Every value is fed as its two's complement bytes in little-endian order regardless of the host, so the
    // hash depends only on the sequence of add() calls (values AND their types: add(int16_t{1}) and
    // add(int32_t{1}) differ). Not cryptographic; it only has to make accidental collisions unlikely.
    class StateHasher {
    public:
        static constexpr std::uint64_t kOffsetBasis = 14695981039346656037ULL;
        static constexpr std::uint64_t kPrime = 1099511628211ULL;

        template <FixedWidthInteger T> constexpr void add(T value) noexcept {
            auto bits = static_cast<std::make_unsigned_t<T>>(value);
            for (std::size_t i = 0; i < sizeof(T); ++i) {
                addByte(static_cast<std::uint8_t>(bits & 0xFFU));
                bits = static_cast<std::make_unsigned_t<T>>(bits >> 8U);
            }
        }

        // One byte, 0 or 1.
        constexpr void add(bool value) noexcept { addByte(value ? 1U : 0U); }

        constexpr void add(Fixed value) noexcept { add(value.raw()); }

        // Hashed as the underlying type, so give hashed enums a fixed-width underlying type.
        template <class E>
            requires std::is_enum_v<E>
        constexpr void add(E value) noexcept {
            add(static_cast<std::underlying_type_t<E>>(value));
        }

        // Any other type (long, char, floating point, ...) must not silently convert to bool or an integer.
        template <class T> void add(T value) = delete;

        // Raw bytes without a length prefix; add the length first if adjacent spans could be ambiguous.
        void addBytes(std::span<const std::byte> bytes) noexcept;

        [[nodiscard]] constexpr std::uint64_t value() const noexcept { return m_state; }

    private:
        constexpr void addByte(std::uint8_t byte) noexcept {
            m_state ^= byte;
            m_state *= kPrime;
        }

        std::uint64_t m_state = kOffsetBasis;
    };

}
