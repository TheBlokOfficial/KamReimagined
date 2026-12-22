#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kr::data {

    enum class InflateStatus : std::uint8_t {
        Ok,
        Corrupt,     // the data is not a valid zlib stream
        Truncated,   // the input ended before the zlib stream did
        OutputLimit, // the stream inflates to more than the allowed number of bytes
    };

    struct InflateResult {
        InflateStatus status = InflateStatus::Ok;
        std::vector<std::byte> bytes; // the inflated data; empty unless status is Ok
        // Bytes of the input the stream took, when status is Ok: less than the input's size when more
        // follows the stream's end.
        std::size_t inputUsed = 0;

        [[nodiscard]] bool ok() const noexcept { return status == InflateStatus::Ok; }
    };

    // Compresses `raw` into one zlib stream (default level). Deterministic: the same input and zlib build
    // give the same bytes. An empty input gives a valid stream that inflates to nothing.
    [[nodiscard]] std::vector<std::byte> deflate(std::span<const std::byte> raw);

    // Inflates one zlib stream. `maxOutput` is the largest inflated size accepted, in bytes; a stream that
    // would produce more is refused as OutputLimit after at most `maxOutput` + 1 bytes of work, so untrusted
    // input cannot make the caller allocate more than the cap. Bytes after the end of the stream are ignored.
    // Errors are reported in the result, never thrown.
    [[nodiscard]] InflateResult inflate(std::span<const std::byte> compressed, std::size_t maxOutput);

}
