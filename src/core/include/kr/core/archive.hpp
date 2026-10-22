#pragma once

#include <kr/core/binary_stream.hpp>
#include <kr/core/fixed.hpp>
#include <kr/core/state_hasher.hpp>

#include <algorithm>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace kr::core {

    // One description of a state type serves save, load and the desync hash (ADR-0002, points 9-10). Every
    // state type provides
    //
    //     template <class Ar, class Self> static void visit(Ar& ar, Self& self);
    //
    // called with SaveArchive, HashArchive or SchemaArchive (Self = const T) and LoadArchive (Self = T). A
    // field added to visit() is therefore saved, loaded and hashed; the three can never drift apart. Rules
    // for visit():
    // - plain fields go through ar.value(), byte arrays through ar.bytes(), nested state through
    //   Nested::visit(ar, self.nested);
    // - a container writes its size with ar.count() and resizes under `if constexpr (Ar::kLoading)`;
    // - invariants are stated with ar.check(); it acts only when loading, so put O(n) scans under
    //   `if constexpr (Ar::kLoading)` to keep per-tick hashing cheap;
    // - return once !ar.ok() before using a loaded value as a size or an index;
    // - a failed load sets the reader's sticky error; a type that must stay usable after it loads into a
    //   scratch object and commits only if ar.ok().
    // Wire format: BinaryWriter's (binary_stream.hpp). The hash sees the same values, without markers.

    // Values with one canonical encoding: fixed-width integers, bool, Fixed and enums over a fixed-width
    // type.
    template <class T>
    concept ArchiveValue = FixedWidthInteger<T> || std::same_as<T, bool> || std::same_as<T, Fixed> ||
                           (std::is_enum_v<T> && FixedWidthInteger<std::underlying_type_t<T>>);

    namespace detail {

        template <FixedWidthInteger T> void writeInteger(BinaryWriter& writer, T value) {
            const auto bits = static_cast<std::make_unsigned_t<T>>(value);
            if constexpr (sizeof(T) == 1) {
                writer.writeU8(bits);
            } else if constexpr (sizeof(T) == 2) {
                writer.writeU16(bits);
            } else if constexpr (sizeof(T) == 4) {
                writer.writeU32(bits);
            } else {
                writer.writeU64(bits);
            }
        }

        // Unsigned -> signed conversion is modular since C++20, so the two's complement pattern survives.
        template <FixedWidthInteger T> T readInteger(BinaryReader& reader) noexcept {
            if constexpr (sizeof(T) == 1) {
                return static_cast<T>(reader.readU8());
            } else if constexpr (sizeof(T) == 2) {
                return static_cast<T>(reader.readU16());
            } else if constexpr (sizeof(T) == 4) {
                return static_cast<T>(reader.readU32());
            } else {
                return static_cast<T>(reader.readU64());
            }
        }

    }

    class SaveArchive {
    public:
        static constexpr bool kLoading = false;

        explicit SaveArchive(BinaryWriter& writer) noexcept : m_writer(writer) {}

        template <ArchiveValue T> void value(const T& v) {
            if constexpr (std::is_enum_v<T>) {
                detail::writeInteger(m_writer, static_cast<std::underlying_type_t<T>>(v));
            } else if constexpr (std::same_as<T, bool>) {
                m_writer.writeBool(v);
            } else if constexpr (std::same_as<T, Fixed>) {
                m_writer.writeFixed(v);
            } else {
                detail::writeInteger(m_writer, v);
            }
        }
        template <class T> void value(const T& v) = delete;

        void marker(std::string_view name) { m_writer.writeMarker(name); }

        // Precondition: data.size() <= maxSize (asserted); the loader rejects anything longer.
        void bytes(const std::vector<std::uint8_t>& data, std::size_t maxSize) {
            assert(data.size() <= maxSize && "SaveArchive: byte array over its limit");
            static_cast<void>(maxSize);
            m_writer.writeBytes(std::as_bytes(std::span{data}));
        }

        // Precondition: n <= maxCount (asserted).
        void count(std::uint32_t n, std::uint32_t maxCount) {
            assert(n <= maxCount && "SaveArchive: count over its limit");
            static_cast<void>(maxCount);
            m_writer.writeU32(n);
        }

        void check(bool /*condition*/) const noexcept {}
        [[nodiscard]] bool ok() const noexcept { return true; }

    private:
        BinaryWriter& m_writer;
    };

    // Reads what SaveArchive wrote. Errors follow BinaryReader's sticky model: after the first one every
    // value reads as zero, so visit() may run to the end and the caller checks ok() once.
    class LoadArchive {
    public:
        static constexpr bool kLoading = true;

        explicit LoadArchive(BinaryReader& reader) noexcept : m_reader(reader) {}

        template <ArchiveValue T> void value(T& v) noexcept {
            if constexpr (std::is_enum_v<T>) {
                v = static_cast<T>(detail::readInteger<std::underlying_type_t<T>>(m_reader));
            } else if constexpr (std::same_as<T, bool>) {
                v = m_reader.readBool();
            } else if constexpr (std::same_as<T, Fixed>) {
                v = m_reader.readFixed();
            } else {
                v = detail::readInteger<T>(m_reader);
            }
        }
        template <class T> void value(T& v) = delete;

        void marker(std::string_view name) noexcept { m_reader.expectMarker(name); }

        // An array longer than maxSize is InvalidValue and leaves `data` empty.
        void bytes(std::vector<std::uint8_t>& data, std::size_t maxSize) {
            const auto raw = m_reader.readBytes();
            if (raw.size() > maxSize) {
                m_reader.fail(ReadError::InvalidValue);
                data.clear();
                return;
            }
            data.resize(raw.size());
            std::ranges::transform(raw, data.begin(),
                                   [](std::byte b) { return std::to_integer<std::uint8_t>(b); });
        }

        // A count over maxCount, or over the bytes left (every element takes at least one byte), is
        // InvalidValue and reads as 0, so a corrupt count can never drive a huge allocation.
        void count(std::uint32_t& n, std::uint32_t maxCount) noexcept {
            n = m_reader.readU32();
            if (n > maxCount || n > m_reader.remaining()) {
                m_reader.fail(ReadError::InvalidValue);
                n = 0;
            }
        }

        void check(bool condition) noexcept {
            if (!condition) {
                m_reader.fail(ReadError::InvalidValue);
            }
        }
        [[nodiscard]] bool ok() const noexcept { return m_reader.ok(); }

    private:
        BinaryReader& m_reader;
    };

    class HashArchive {
    public:
        static constexpr bool kLoading = false;

        explicit HashArchive(StateHasher& hasher) noexcept : m_hasher(hasher) {}

        template <ArchiveValue T> void value(const T& v) noexcept { m_hasher.add(v); }
        template <class T> void value(const T& v) = delete;

        // Markers only guard stream layout; the state they frame is hashed anyway.
        void marker(std::string_view /*name*/) const noexcept {}

        // Length first, so adjacent arrays cannot trade bytes without changing the hash.
        void bytes(const std::vector<std::uint8_t>& data, std::size_t /*maxSize*/) noexcept {
            m_hasher.add(static_cast<std::uint32_t>(data.size()));
            m_hasher.addBytes(std::as_bytes(std::span{data}));
        }

        void count(std::uint32_t n, std::uint32_t /*maxCount*/) noexcept { m_hasher.add(n); }

        void check(bool /*condition*/) const noexcept {}
        [[nodiscard]] bool ok() const noexcept { return true; }

    private:
        StateHasher& m_hasher;
    };

    // Fingerprints the stream layout a visit() produces, never its values: the kind and width of every
    // value, the name of every marker and the place of every byte array and count. A save format version
    // must change exactly when the layout does; a simulation behaviour change alters values only, so it
    // leaves the fingerprint alone. The layout still follows the visited state where visit() branches on it
    // (container sizes, variant alternatives, free slots), so compare fingerprints of the same state.
    class SchemaArchive {
    public:
        static constexpr bool kLoading = false;

        explicit SchemaArchive(StateHasher& hasher) noexcept : m_hasher(hasher) {}

        // Widths are the wire widths (binary_stream.hpp), not the host's sizeof of bool or Fixed.
        template <ArchiveValue T> void value(const T& /*v*/) noexcept {
            if constexpr (std::is_enum_v<T>) {
                addTag(Tag::Enum, sizeof(std::underlying_type_t<T>));
            } else if constexpr (std::same_as<T, bool>) {
                addTag(Tag::Bool, 1);
            } else if constexpr (std::same_as<T, Fixed>) {
                addTag(Tag::Fixed, sizeof(std::int32_t));
            } else if constexpr (std::is_signed_v<T>) {
                addTag(Tag::Signed, sizeof(T));
            } else {
                addTag(Tag::Unsigned, sizeof(T));
            }
        }
        template <class T> void value(const T& v) = delete;

        // Length first, so adjacent names cannot trade characters.
        void marker(std::string_view name) noexcept {
            addTag(Tag::Marker, 0);
            m_hasher.add(static_cast<std::uint32_t>(name.size()));
            m_hasher.addBytes(std::as_bytes(std::span{name}));
        }

        void bytes(const std::vector<std::uint8_t>& /*data*/, std::size_t /*maxSize*/) noexcept {
            addTag(Tag::Bytes, 0);
        }

        void count(std::uint32_t /*n*/, std::uint32_t /*maxCount*/) noexcept { addTag(Tag::Count, 0); }

        void check(bool /*condition*/) const noexcept {}
        [[nodiscard]] bool ok() const noexcept { return true; }

        [[nodiscard]] std::uint64_t fingerprint() const noexcept { return m_hasher.value(); }

    private:
        enum class Tag : std::uint8_t { Signed = 1, Unsigned, Bool, Fixed, Enum, Marker, Bytes, Count };

        void addTag(Tag tag, std::size_t width) noexcept {
            m_hasher.add(tag);
            m_hasher.add(static_cast<std::uint8_t>(width));
        }

        StateHasher& m_hasher;
    };

}
