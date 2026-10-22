#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace kr::data {

    enum class InflateError : std::uint8_t {
        None,
        Corrupt,     // zlib rejected the data (or could not initialise)
        Truncated,   // the compressed stream ended, or the input ran out, before the requested bytes
        OutputLimit, // the reads would exceed the output budget given to the constructor
    };

    // Pull-style zlib decompressor over an in-memory compressed buffer: callers ask for exactly the bytes
    // they need, so a large archive is never inflated into one big intermediate buffer. Errors are sticky,
    // like kr::core::BinaryReader: after the first failure every read() fails. The viewed bytes must outlive
    // the inflater.
    class ZlibInflater {
    public:
        // `maxOutput` caps the total bytes all read() calls together may produce (a guard against zip bombs).
        ZlibInflater(std::span<const std::byte> compressed, std::size_t maxOutput);
        ~ZlibInflater();

        ZlibInflater(const ZlibInflater&) = delete;
        ZlibInflater& operator=(const ZlibInflater&) = delete;
        ZlibInflater(ZlibInflater&&) = delete;
        ZlibInflater& operator=(ZlibInflater&&) = delete;

        // Fills `destination` completely; returns false (and records the error) if that is impossible.
        bool read(std::span<std::byte> destination) noexcept;

        // Inflates exactly `count` bytes into `out`, replacing its contents. The buffer grows in pieces, so a
        // corrupt size field cannot make the caller allocate much more than the stream really holds.
        bool readInto(std::vector<std::uint8_t>& out, std::size_t count);

        [[nodiscard]] InflateError error() const noexcept { return m_error; }

    private:
        void feedInput() noexcept;

        struct Stream; // wraps z_stream so zlib.h stays out of this header
        std::unique_ptr<Stream> m_stream;
        std::span<const std::byte> m_input;
        std::size_t m_inputFed = 0;
        std::size_t m_outputBudget = 0; // bytes read() may still produce
        bool m_streamEnded = false;
        InflateError m_error = InflateError::None;
    };

}
