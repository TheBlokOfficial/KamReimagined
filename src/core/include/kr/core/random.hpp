#pragma once

#include <kr/core/fixed.hpp>

#include <array>
#include <cstdint>

namespace kr::core {

    using PhiloxCounter = std::array<std::uint32_t, 4>;
    using PhiloxKey = std::array<std::uint32_t, 2>;

    namespace detail {

        inline constexpr std::uint32_t kPhiloxM0 = 0xD2511F53U;
        inline constexpr std::uint32_t kPhiloxM1 = 0xCD9E8D57U;
        inline constexpr std::uint32_t kPhiloxW0 = 0x9E3779B9U; // golden ratio
        inline constexpr std::uint32_t kPhiloxW1 = 0xBB67AE85U; // sqrt(3) - 1

        constexpr PhiloxCounter philoxRound(const PhiloxCounter& c, const PhiloxKey& k) noexcept {
            const std::uint64_t p0 = std::uint64_t{kPhiloxM0} * c[0];
            const std::uint64_t p1 = std::uint64_t{kPhiloxM1} * c[2];
            const auto hi = [](std::uint64_t p) { return static_cast<std::uint32_t>(p >> 32); };
            const auto lo = [](std::uint64_t p) { return static_cast<std::uint32_t>(p); };
            return {hi(p1) ^ c[1] ^ k[0], lo(p1), hi(p0) ^ c[3] ^ k[1], lo(p0)};
        }

    }

    // Philox4x32-10 block function (Salmon et al., SC'11 "Random123"): a pure function of (counter, key),
    // using only 32x32->64 multiplication, XOR and addition, so it is bit-identical on every compiler and
    // platform.
    [[nodiscard]] constexpr PhiloxCounter philox4x32_10(PhiloxCounter counter, PhiloxKey key) noexcept {
        counter = detail::philoxRound(counter, key);
        for (int round = 1; round < 10; ++round) {
            key[0] += detail::kPhiloxW0;
            key[1] += detail::kPhiloxW1;
            counter = detail::philoxRound(counter, key);
        }
        return counter;
    }

    // Identifies one random stream. The simulation derives it from the match seed and the current tick, so a
    // stream never has to be stored: the same key always replays the same numbers, independent of what else
    // drew before.
    struct RngKey {
        std::uint64_t seed = 0;    // match seed chosen by the host, stored in save/replay headers
        std::uint16_t domain = 0;  // sim::RngDomain; values are append-only (replays, saves)
        std::uint16_t salt = 0;    // optional sub-purpose within a domain
        std::uint32_t subject = 0; // entity slot index, tile index or 0
        std::uint32_t nonce = 0;   // tick number by default
    };

    // A cheap value type that lives on the stack for one update and is never stored in simulation state.
    // Block b of the stream is philox4x32_10({b, nonce, subject, domain << 16 | salt}, {seed lo, seed hi});
    // its four words are handed out in order. Every draw consumes exactly one u32, whatever the method, so
    // the number of draws never depends on the drawn values. Ranges use multiply-shift without rejection: the
    // bias is <= max / 2^32, far below anything a player could observe, and it keeps the draw count fixed.
    //
    // Never use std::uniform_*_distribution with this (or any) generator: its algorithm is
    // implementation-defined.
    class RandomStream {
    public:
        explicit RandomStream(const RngKey& key) noexcept;

        std::uint32_t nextU32() noexcept;

        // [0, max). Precondition: max > 0 (asserts; release returns 0).
        std::int32_t below(std::int32_t max) noexcept;

        // [lo, hi] inclusive, valid for the full int32 range. Precondition: lo <= hi (asserts; release
        // returns lo).
        std::int32_t between(std::int32_t lo, std::int32_t hi) noexcept;

        // [-range, range] inclusive (KaMRandomI2). Precondition: range >= 0 (asserts; release returns 0).
        std::int32_t signedRange(std::int32_t range) noexcept;

        // True with probability num / den: num <= 0 is never, num >= den is always.
        // Precondition: den > 0 (asserts; release returns false).
        bool chance(std::int32_t num, std::int32_t den) noexcept;

        // [0, 1) from the top 16 bits of one draw.
        Fixed unit() noexcept;

        // [0, max) at raw Fixed resolution (KaMRandomS1). Precondition: max > 0 (asserts; release returns 0).
        Fixed belowFixed(Fixed max) noexcept;

        // [-range, range] at raw Fixed resolution (KaMRandomS2). Precondition: range >= 0 (asserts; release
        // returns 0).
        Fixed signedFixed(Fixed range) noexcept;

        // Number of u32 consumed so far; for debug logs that pinpoint where two clients diverged.
        [[nodiscard]] std::uint32_t drawCount() const noexcept { return m_drawCount; }

    private:
        PhiloxKey m_key{};
        PhiloxCounter m_counter{}; // m_counter[0] is the block number, set on refill
        PhiloxCounter m_block{};
        std::uint32_t m_drawCount = 0;
    };

}
