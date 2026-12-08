#include "zlib_inflater.hpp"

#include <kr/data/pack_file.hpp>

#include <zlib.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <fstream>
#include <iterator>
#include <limits>

namespace kr::data {

    namespace {

        constexpr std::array<std::uint8_t, kPackMagicBytes> kMagic{'K', 'R', 'P', 'K'};
        // Name, kind and the three sizes, without the name's bytes.
        constexpr std::size_t kEntryFixedBytes = 2 + 2 + 8 + 8 + 8;
        constexpr std::size_t kHeaderBytes = kPackMagicBytes + 2 + 4;

        PackResult packFailure(PackError error, std::string message) {
            PackResult out;
            out.error = error;
            out.message = std::move(message);
            return out;
        }

        PackPayloadResult payloadFailure(PackError error, std::string message) {
            PackPayloadResult out;
            out.error = error;
            out.message = std::move(message);
            return out;
        }

        std::vector<std::byte> deflate(std::span<const std::byte> raw) {
            uLongf storedSize = compressBound(static_cast<uLong>(raw.size()));
            std::vector<std::byte> stored(storedSize);
            const int status = compress2(reinterpret_cast<Bytef*>(stored.data()), &storedSize,
                                         reinterpret_cast<const Bytef*>(raw.data()),
                                         static_cast<uLong>(raw.size()), kPackZlibLevel);
            assert(status == Z_OK && "PackWriter: zlib compress2 failed");
            static_cast<void>(status);
            stored.resize(storedSize);
            return stored;
        }

    }

    std::string_view toString(PackError error) noexcept {
        switch (error) {
        case PackError::None:
            return "no error";
        case PackError::CannotReadFile:
            return "cannot read the file";
        case PackError::BadMagic:
            return "not a KRPK pack";
        case PackError::UnsupportedVersion:
            return "unsupported pack format version";
        case PackError::BadTable:
            return "malformed entry table";
        case PackError::EntryOutOfRange:
            return "entry outside the file";
        case PackError::EntryTooLarge:
            return "entry too large";
        case PackError::Corrupt:
            return "corrupt compressed entry";
        case PackError::SizeMismatch:
            return "entry size mismatch";
        case PackError::BadPayload:
            return "entry does not decode";
        case PackError::MissingEntry:
            return "missing entry";
        case PackError::WrongKind:
            return "entry of another kind";
        }
        return "unknown error";
    }

    PackResult parsePack(std::vector<std::byte> fileBytes) {
        core::BinaryReader reader(fileBytes);
        for (const std::uint8_t expected : kMagic) {
            if (reader.readU8() != expected) {
                return packFailure(PackError::BadMagic,
                                   "not a KRPK pack; rebuild the data (kam_reimagined_data)");
            }
        }
        const std::uint16_t version = reader.readU16();
        const std::uint32_t entryCount = reader.readU32();
        if (!reader.ok()) {
            return packFailure(PackError::BadTable, "truncated header");
        }
        if (version != kPackFormatVersion) {
            return packFailure(PackError::UnsupportedVersion, "pack format " + std::to_string(version) +
                                                                  ", expected " +
                                                                  std::to_string(kPackFormatVersion) +
                                                                  "; rebuild the data (kam_reimagined_data)");
        }
        if (entryCount > kPackMaxEntries) {
            return packFailure(PackError::BadTable,
                               "entry count " + std::to_string(entryCount) + " over the limit");
        }

        std::vector<PackEntry> entries;
        entries.reserve(entryCount);
        for (std::uint32_t i = 0; i < entryCount; ++i) {
            PackEntry entry;
            const std::uint16_t nameLength = reader.readU16();
            if (!reader.ok() || nameLength == 0 || nameLength > kPackMaxNameLength ||
                nameLength > reader.remaining()) {
                return packFailure(PackError::BadTable, "entry " + std::to_string(i) + ": bad name");
            }
            entry.name.resize(nameLength);
            for (char& c : entry.name) {
                c = static_cast<char>(reader.readU8());
            }
            entry.kind = static_cast<PackKind>(reader.readU16());
            entry.offset = reader.readU64();
            entry.storedSize = reader.readU64();
            entry.rawSize = reader.readU64();
            if (!reader.ok()) {
                return packFailure(PackError::BadTable, "entry " + std::to_string(i) + ": truncated table");
            }
            const bool duplicate = std::ranges::any_of(
                entries, [&](const PackEntry& other) { return other.name == entry.name; });
            if (duplicate) {
                return packFailure(PackError::BadTable, "entry '" + entry.name + "' appears twice");
            }
            const std::uint64_t size = fileBytes.size();
            if (entry.offset > size || entry.storedSize > size - entry.offset) {
                return packFailure(PackError::EntryOutOfRange,
                                   "entry '" + entry.name + "' lies outside the file");
            }
            if (entry.rawSize > kPackMaxRawBytes) {
                return packFailure(PackError::EntryTooLarge, "entry '" + entry.name + "' is over 1 GiB raw");
            }
            entries.push_back(std::move(entry));
        }

        PackResult out;
        out.pack.bytes = std::move(fileBytes);
        out.pack.entries = std::move(entries);
        return out;
    }

    PackResult readPack(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            return packFailure(PackError::CannotReadFile, path.generic_string() + ": cannot read the file");
        }
        const std::vector<char> chars((std::istreambuf_iterator<char>(file)),
                                      std::istreambuf_iterator<char>());
        if (file.bad()) {
            return packFailure(PackError::CannotReadFile, path.generic_string() + ": cannot read the file");
        }
        std::vector<std::byte> bytes(chars.size());
        std::ranges::transform(chars, bytes.begin(), [](char c) { return static_cast<std::byte>(c); });
        PackResult out = parsePack(std::move(bytes));
        if (!out.ok()) {
            out.message = path.generic_string() + ": " + out.message;
        }
        return out;
    }

    PackPayloadResult readPackPayload(const Pack& pack, std::string_view name, PackKind kind) {
        const auto found = std::ranges::find(pack.entries, name, &PackEntry::name);
        if (found == pack.entries.end()) {
            return payloadFailure(PackError::MissingEntry, "no entry '" + std::string(name) + "'");
        }
        if (found->kind != kind) {
            return payloadFailure(PackError::WrongKind, "entry '" + std::string(name) + "' holds kind " +
                                                            std::to_string(static_cast<int>(found->kind)) +
                                                            ", expected " +
                                                            std::to_string(static_cast<int>(kind)));
        }
        const auto stored = std::span(pack.bytes)
                                .subspan(static_cast<std::size_t>(found->offset),
                                         static_cast<std::size_t>(found->storedSize));
        const auto rawSize = static_cast<std::size_t>(found->rawSize);
        // One byte of budget past the raw size, so a payload that inflates to more is told from one that
        // ends.
        ZlibInflater inflater(stored, rawSize + 1);
        std::vector<std::uint8_t> raw;
        if (!inflater.readInto(raw, rawSize)) {
            return payloadFailure(inflater.error() == InflateError::Corrupt ? PackError::Corrupt
                                                                            : PackError::SizeMismatch,
                                  "entry '" + std::string(name) + "' does not inflate to its raw size");
        }
        std::array<std::byte, 1> extra{};
        if (inflater.read(extra) || inflater.error() != InflateError::Truncated) {
            return payloadFailure(inflater.error() == InflateError::Corrupt ? PackError::Corrupt
                                                                            : PackError::SizeMismatch,
                                  "entry '" + std::string(name) + "' inflates past its raw size");
        }
        PackPayloadResult out;
        out.bytes.resize(raw.size());
        std::ranges::transform(raw, out.bytes.begin(),
                               [](std::uint8_t b) { return static_cast<std::byte>(b); });
        return out;
    }

    void PackWriter::addRaw(std::string name, PackKind kind, std::span<const std::byte> rawPayload) {
        assert(!name.empty() && name.size() <= kPackMaxNameLength && "PackWriter: bad entry name");
        assert(std::ranges::none_of(m_items, [&](const Item& item) { return item.name == name; }) &&
               "PackWriter: duplicate entry name");
        assert(rawPayload.size() <= kPackMaxRawBytes && "PackWriter: payload over kPackMaxRawBytes");
        assert(m_items.size() < kPackMaxEntries && "PackWriter: too many entries");
        m_items.push_back({std::move(name), kind, rawPayload.size(), deflate(rawPayload)});
    }

    std::vector<std::byte> PackWriter::finish() const {
        std::uint64_t offset = kHeaderBytes;
        for (const Item& item : m_items) {
            offset += kEntryFixedBytes + item.name.size();
        }
        core::BinaryWriter writer;
        for (const std::uint8_t c : kMagic) {
            writer.writeU8(c);
        }
        writer.writeU16(kPackFormatVersion);
        writer.writeU32(static_cast<std::uint32_t>(m_items.size()));
        for (const Item& item : m_items) {
            writer.writeU16(static_cast<std::uint16_t>(item.name.size()));
            for (const char c : item.name) {
                writer.writeU8(static_cast<std::uint8_t>(c));
            }
            writer.writeU16(static_cast<std::uint16_t>(item.kind));
            writer.writeU64(offset);
            writer.writeU64(item.stored.size());
            writer.writeU64(item.rawSize);
            offset += item.stored.size();
        }
        std::vector<std::byte> bytes = writer.takeBuffer();
        for (const Item& item : m_items) {
            bytes.insert(bytes.end(), item.stored.begin(), item.stored.end());
        }
        return bytes;
    }

    PackValueResult<SoundBank> readSoundPack(const std::filesystem::path& path) {
        PackValueResult<SoundBank> out;
        PackResult pack = readPack(path);
        if (!pack.ok()) {
            out.error = pack.error;
            out.message = std::move(pack.message);
            return out;
        }
        out = readPackValue<SoundBank>(pack.pack, "effects");
        if (!out.ok()) {
            out.message = path.generic_string() + ": " + out.message;
        }
        return out;
    }
    namespace {

        std::string atlasEntryName(std::string_view name, std::size_t index) {
            return std::string(name) + "/atlas/" + std::to_string(index);
        }

    }

    void addFontToPack(PackWriter& writer, std::string_view name, const FntxFont& font) {
        writer.add(std::string(name), font);
        for (std::size_t i = 0; i < font.atlases.size(); ++i) {
            writer.add(atlasEntryName(name, i), font.atlases[i]);
        }
    }

    PackValueResult<FntxFont> readFontFromPack(const Pack& pack, std::string_view name,
                                               FntxAtlasSet atlasSet) {
        PackValueResult<FntxFont> out = readPackValue<FntxFont>(pack, name);
        if (!out.ok()) {
            return out;
        }
        FntxFont& font = out.value;
        const std::size_t declared = font.atlases.size();
        const std::size_t kept =
            atlasSet == FntxAtlasSet::FirstOnly ? std::min<std::size_t>(declared, 1) : declared;
        const std::size_t atlasBytes = std::size_t{font.atlasWidth} * font.atlasHeight * 4;
        for (std::size_t i = 0; i < kept; ++i) {
            const std::string entry = atlasEntryName(name, i);
            auto atlas = readPackValue<std::vector<std::uint8_t>>(pack, entry);
            if (!atlas.ok() || atlas.value.size() != atlasBytes) {
                out.error = atlas.ok() ? PackError::BadPayload : atlas.error;
                out.message = atlas.ok() ? "entry '" + entry + "' does not match the font's atlas size"
                                         : std::move(atlas.message);
                return out;
            }
            font.atlases[i] = std::move(atlas.value);
        }
        font.atlases.resize(kept);
        std::erase_if(font.glyphs, [kept](const FntxGlyph& glyph) { return glyph.atlasIndex >= kept; });
        return out;
    }

}
