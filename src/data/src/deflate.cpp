#include "kr/data/deflate.hpp"

// Makes z_stream::next_in a pointer to const, so the read-only input needs no const_cast.
#define ZLIB_CONST
#include <zlib.h>

#include <algorithm>
#include <limits>

namespace kr::data {

    namespace {
        // zlib counts bytes in uInt; larger buffers are handed over in pieces of at most this size.
        constexpr std::size_t kMaxZlibChunk = std::numeric_limits<uInt>::max();

        // The output buffer grows in pieces of at most this size, so a small stream never reserves the whole
        // cap.
        constexpr std::size_t kOutputChunk = std::size_t{1} << 16;
    }

    std::vector<std::byte> deflate(std::span<const std::byte> raw) {
        z_stream z{};
        std::vector<std::byte> out;
        if (deflateInit(&z, Z_DEFAULT_COMPRESSION) != Z_OK) {
            return out;
        }
        out.resize(static_cast<std::size_t>(deflateBound(&z, static_cast<uLong>(raw.size()))));

        std::size_t consumed = 0;
        std::size_t produced = 0;
        int status = Z_OK;
        while (status != Z_STREAM_END) {
            const std::size_t inCount = std::min(kMaxZlibChunk, raw.size() - consumed);
            z.next_in = reinterpret_cast<const Bytef*>(raw.data() + consumed);
            z.avail_in = static_cast<uInt>(inCount);
            const std::size_t outCount = std::min(kMaxZlibChunk, out.size() - produced);
            z.next_out = reinterpret_cast<Bytef*>(out.data() + produced);
            z.avail_out = static_cast<uInt>(outCount);

            const bool lastInput = consumed + inCount == raw.size();
            status = ::deflate(&z, lastInput ? Z_FINISH : Z_NO_FLUSH);
            consumed += inCount - z.avail_in;
            produced += outCount - z.avail_out;
            if (status != Z_OK && status != Z_STREAM_END && status != Z_BUF_ERROR) {
                break;
            }
        }
        deflateEnd(&z);
        out.resize(produced);
        return out;
    }

    InflateResult inflate(std::span<const std::byte> compressed, std::size_t maxOutput) {
        InflateResult result;
        z_stream z{};
        if (inflateInit(&z) != Z_OK) {
            result.status = InflateStatus::Corrupt;
            return result;
        }

        // One byte beyond the cap is enough to tell "exactly at the cap" from "over it".
        const std::size_t limit =
            maxOutput == std::numeric_limits<std::size_t>::max() ? maxOutput : maxOutput + 1;
        std::vector<std::byte> out;
        std::size_t consumed = 0;
        InflateStatus outcome = InflateStatus::Ok;
        bool ended = false;

        while (!ended && outcome == InflateStatus::Ok) {
            if (z.avail_in == 0 && consumed < compressed.size()) {
                const std::size_t count = std::min(kMaxZlibChunk, compressed.size() - consumed);
                z.next_in = reinterpret_cast<const Bytef*>(compressed.data() + consumed);
                z.avail_in = static_cast<uInt>(count);
                consumed += count;
            }

            const std::size_t used = out.size();
            const std::size_t room = std::min(kOutputChunk, limit - used);
            if (room == 0) {
                outcome = InflateStatus::OutputLimit;
                break;
            }
            out.resize(used + room);
            z.next_out = reinterpret_cast<Bytef*>(out.data() + used);
            z.avail_out = static_cast<uInt>(room);

            const int status = ::inflate(&z, Z_NO_FLUSH);
            out.resize(used + room - z.avail_out);

            if (status == Z_STREAM_END) {
                ended = true;
            } else if (status == Z_BUF_ERROR) {
                // No progress was possible. With output room left, that means the input ran out mid-stream.
                outcome = z.avail_in == 0 && consumed == compressed.size() ? InflateStatus::Truncated
                                                                           : InflateStatus::Corrupt;
            } else if (status != Z_OK) {
                outcome = InflateStatus::Corrupt;
            }
        }
        result.inputUsed = consumed - z.avail_in;
        inflateEnd(&z);

        if (outcome == InflateStatus::Ok && out.size() > maxOutput) {
            outcome = InflateStatus::OutputLimit;
        }
        result.status = outcome;
        if (outcome == InflateStatus::Ok) {
            result.bytes = std::move(out);
        }
        return result;
    }

}
