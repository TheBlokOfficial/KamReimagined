#include "zlib_inflater.hpp"

// Makes z_stream::next_in a pointer to const, so the read-only input needs no const_cast.
#define ZLIB_CONST
#include <zlib.h>

#include <algorithm>
#include <limits>

namespace kr::data {

namespace {
// zlib counts bytes in uInt; larger buffers are handed over in pieces of at most this size.
constexpr std::size_t kMaxZlibChunk = std::numeric_limits<uInt>::max();
} // namespace

struct ZlibInflater::Stream {
    z_stream z{};
    bool initialised = false;
};

ZlibInflater::ZlibInflater(std::span<const std::byte> compressed)
    : m_stream(std::make_unique<Stream>()), m_input(compressed) {
    if (inflateInit(&m_stream->z) == Z_OK) {
        m_stream->initialised = true;
    } else {
        m_error = InflateError::Corrupt;
    }
}

ZlibInflater::~ZlibInflater() {
    if (m_stream->initialised) {
        inflateEnd(&m_stream->z);
    }
}

void ZlibInflater::feedInput() noexcept {
    const std::size_t count = std::min(kMaxZlibChunk, m_input.size() - m_inputFed);
    m_stream->z.next_in = reinterpret_cast<const Bytef*>(m_input.data() + m_inputFed);
    m_stream->z.avail_in = static_cast<uInt>(count);
    m_inputFed += count;
}

bool ZlibInflater::read(std::span<std::byte> destination) noexcept {
    z_stream& z = m_stream->z;
    std::size_t filled = 0;
    while (m_error == InflateError::None && filled < destination.size()) {
        if (m_streamEnded) {
            m_error = InflateError::Truncated;
            break;
        }
        if (z.avail_in == 0 && m_inputFed < m_input.size()) {
            feedInput();
        }

        const std::size_t want = std::min(kMaxZlibChunk, destination.size() - filled);
        z.next_out = reinterpret_cast<Bytef*>(destination.data() + filled);
        z.avail_out = static_cast<uInt>(want);
        const int status = inflate(&z, Z_NO_FLUSH);
        filled += want - z.avail_out;

        if (status == Z_STREAM_END) {
            m_streamEnded = true;
        } else if (status == Z_BUF_ERROR) {
            // No progress possible: with output space left this means the input ran out mid-stream.
            // Any other cause would repeat forever, so it is treated as corrupt data.
            if (z.avail_in == 0 && m_inputFed == m_input.size()) {
                m_error = InflateError::Truncated;
            } else if (z.avail_in != 0) {
                m_error = InflateError::Corrupt;
            }
        } else if (status != Z_OK) {
            m_error = InflateError::Corrupt;
        }
    }
    return m_error == InflateError::None;
}

} // namespace kr::data
