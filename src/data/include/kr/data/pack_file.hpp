#pragma once

#include <kr/core/archive.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/palette.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::data {

    // KRPK, the container of the runtime packs the importer builds (docs/design/runtime-packs.md, ADR-0035).
    // Header: char[4] "KRPK", u16 format version, u32 entry count. Entry table, in write order: u16 name
    // length, UTF-8 name, u16 kind, u64 offset (from file start), u64 stored size, u64 raw size. Each payload
    // is zlib-compressed on its own; the raw payload is the core::SaveArchive stream of the kind's type.
    // Integers use core::BinaryWriter's wire format.

    // One version for the container and every payload layout: any change to a visit() used here bumps it.
    // Packs are build products, so an older pack is rebuilt, never migrated.
    inline constexpr std::uint16_t kPackFormatVersion = 1;
    inline constexpr std::size_t kPackMagicBytes = 4;
    // Readers refuse a payload that inflates to more than this (as RxxLimits::maxDecompressedBytes).
    inline constexpr std::uint64_t kPackMaxRawBytes = std::uint64_t{1} << 30;
    inline constexpr std::uint32_t kPackMaxEntries = 4096;
    inline constexpr std::size_t kPackMaxNameLength = 255;
    // Fixed so the same input gives the same bytes; changing it changes no raw payload.
    inline constexpr int kPackZlibLevel = 6;

    enum class PackKind : std::uint16_t {
        Sprites = 1,
        MapElementTable = 2,
        HouseDat = 3,
        UnitDat = 4,
        Tiles = 5,
        PaletteColors = 6,
        Font = 7,
        FontAtlas = 8,
        SoundEffects = 9,
    };

    enum class PackError : std::uint8_t {
        None,
        CannotReadFile,     // missing or unreadable
        BadMagic,           // not a KRPK file
        UnsupportedVersion, // another format version: rebuild the data
        BadTable,           // header or entry table truncated or malformed (count, name, duplicate name)
        EntryOutOfRange,    // offset + stored size past the end of the file
        EntryTooLarge,      // raw size over kPackMaxRawBytes
        Corrupt,            // zlib rejected the payload
        SizeMismatch,       // the payload does not inflate to exactly its raw size
        BadPayload,         // the raw payload is not a valid stream of the kind's type
        MissingEntry,       // no entry of that name
        WrongKind,          // the entry holds another kind
    };

    [[nodiscard]] std::string_view toString(PackError error) noexcept;

    struct PackEntry {
        std::string name;
        PackKind kind = PackKind::PaletteColors;
        std::uint64_t offset = 0;
        std::uint64_t storedSize = 0;
        std::uint64_t rawSize = 0;
    };

    // A whole pack held in memory with its parsed entry table; payloads are inflated on request.
    struct Pack {
        std::vector<std::byte> bytes;
        std::vector<PackEntry> entries;
    };

    struct PackResult {
        PackError error = PackError::None;
        std::string message; // empty on success
        Pack pack;           // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == PackError::None; }
    };

    // Checks the header and the entry table; payloads are checked when read.
    [[nodiscard]] PackResult parsePack(std::vector<std::byte> fileBytes);
    [[nodiscard]] PackResult readPack(const std::filesystem::path& path);

    struct PackPayloadResult {
        PackError error = PackError::None;
        std::string message;          // empty on success
        std::vector<std::byte> bytes; // the raw (inflated) payload

        [[nodiscard]] bool ok() const noexcept { return error == PackError::None; }
    };

    // The raw payload of entry `name`, which must hold `kind`.
    [[nodiscard]] PackPayloadResult readPackPayload(const Pack& pack, std::string_view name, PackKind kind);

    // Collects entries in the order they are added (the order the importer writes, never a hashed order)
    // and lays them out as a pack. Names must be unique (asserted).
    class PackWriter {
    public:
        void addRaw(std::string name, PackKind kind, std::span<const std::byte> rawPayload);

        template <class T> void add(std::string name, const T& value);

        [[nodiscard]] std::vector<std::byte> finish() const;

    private:
        struct Item {
            std::string name;
            PackKind kind;
            std::uint64_t rawSize;
            std::vector<std::byte> stored;
        };
        std::vector<Item> m_items;
    };

    // Payload types: each specialisation names its kind and the visit() that encodes it.
    template <class T> struct PackPayload;

    // Palette is a std::array alias, so its visit lives here rather than on the type.
    template <> struct PackPayload<Palette> {
        static constexpr PackKind kKind = PackKind::PaletteColors;

        template <class Ar, class Self> static void visit(Ar& ar, Self& palette) {
            for (auto& color : palette) {
                ar.value(color.r);
                ar.value(color.g);
                ar.value(color.b);
            }
        }
    };

    template <class T> [[nodiscard]] std::vector<std::byte> encodePackPayload(const T& value) {
        core::BinaryWriter writer;
        core::SaveArchive archive(writer);
        PackPayload<T>::visit(archive, value);
        return writer.takeBuffer();
    }

    // Layout fingerprint of the kind's payload (core::SchemaArchive), pinned by the pack tests so a layout
    // change cannot slip past kPackFormatVersion.
    template <class T> [[nodiscard]] std::uint64_t packPayloadFingerprint(const T& sample) {
        core::StateHasher hasher;
        core::SchemaArchive archive(hasher);
        PackPayload<T>::visit(archive, sample);
        return archive.fingerprint();
    }

    template <class T> struct PackValueResult {
        PackError error = PackError::None;
        std::string message; // empty on success
        T value{};           // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == PackError::None; }
    };

    // Entry `name` decoded as T; the stream must be consumed exactly.
    template <class T>
    [[nodiscard]] PackValueResult<T> readPackValue(const Pack& pack, std::string_view name) {
        PackValueResult<T> out;
        PackPayloadResult payload = readPackPayload(pack, name, PackPayload<T>::kKind);
        if (!payload.ok()) {
            out.error = payload.error;
            out.message = std::move(payload.message);
            return out;
        }
        core::BinaryReader reader(payload.bytes);
        core::LoadArchive archive(reader);
        T value{};
        PackPayload<T>::visit(archive, value);
        if (!archive.ok() || reader.remaining() != 0) {
            out.error = PackError::BadPayload;
            out.message = "entry '" + std::string(name) + "' does not decode";
            return out;
        }
        out.value = std::move(value);
        return out;
    }

    template <class T> void PackWriter::add(std::string name, const T& value) {
        addRaw(std::move(name), PackPayload<T>::kKind, encodePackPayload(value));
    }

}
