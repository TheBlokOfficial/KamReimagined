#pragma once

#include <kr/core/archive.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/anim_loop.hpp>
#include <kr/data/fntx_file.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/palette.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/sound_bank.hpp>
#include <kr/data/unit_dat.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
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

    // Upper bound of UnitDatFile::records in a pack; the reader always yields exactly this many.
    inline constexpr std::uint32_t kPackMaxUnitDatRecords = kUnitDatRecordCount;

    namespace detail {

        // Fixed-size arrays (nested or not) carry no count: their size is part of the layout.
        template <class Ar, class Array> void visitPackArray(Ar& ar, Array& array) {
            for (auto& element : array) {
                if constexpr (core::ArchiveValue<std::remove_cvref_t<decltype(element)>>) {
                    ar.value(element);
                } else {
                    visitPackArray(ar, element);
                }
            }
        }

        template <class Ar, class Self> void visitPackAnimLoop(Ar& ar, Self& loop) {
            visitPackArray(ar, loop.steps);
            ar.value(loop.count);
            ar.value(loop.moveX);
            ar.value(loop.moveY);
            ar.check(loop.count <= kAnimLoopMaxSteps);
        }

        template <class Ar, class Loops> void visitPackAnimLoops(Ar& ar, Loops& loops) {
            for (auto& loop : loops) {
                visitPackAnimLoop(ar, loop);
            }
        }

        template <class Ar, class Self> void visitPackHouseRecord(Ar& ar, Self& record) {
            ar.value(record.stonePic);
            ar.value(record.woodPic);
            ar.value(record.woodPal);
            ar.value(record.stonePal);
            visitPackArray(ar, record.supplyIn);
            visitPackArray(ar, record.supplyOut);
            visitPackAnimLoops(ar, record.anims);
            ar.value(record.woodPicSteps);
            ar.value(record.stonePicSteps);
            ar.value(record.entranceOffsetX);
            ar.value(record.entranceOffsetY);
            ar.value(record.entranceOffsetXpx);
            ar.value(record.entranceOffsetYpx);
            visitPackArray(ar, record.buildArea);
            ar.value(record.woodCost);
            ar.value(record.stoneCost);
            for (auto& levels : record.buildSupply) {
                for (auto& offset : levels) {
                    ar.value(offset.moveX);
                    ar.value(offset.moveY);
                }
            }
            ar.value(record.workerWork);
            ar.value(record.workerRest);
            visitPackArray(ar, record.wareInput);
            visitPackArray(ar, record.wareOutput);
            ar.value(record.resProductionX);
            ar.value(record.maxHealth);
            ar.value(record.sight);
            ar.value(record.workerType);
        }

        template <class Ar, class Self> void visitPackUnitRecord(Ar& ar, Self& record) {
            ar.value(record.stats.hitPoints);
            ar.value(record.stats.attack);
            ar.value(record.stats.attackHorse);
            ar.value(record.stats.x4);
            ar.value(record.stats.defence);
            ar.value(record.stats.speed);
            ar.value(record.stats.x7);
            ar.value(record.stats.sight);
            ar.value(record.stats.x9);
            ar.value(record.stats.x10);
            ar.value(record.stats.canWalkOut);
            ar.value(record.stats.x11);
            for (auto& directions : record.anims) {
                visitPackAnimLoops(ar, directions);
            }
        }

    }

    template <> struct PackPayload<MapElements> {
        static constexpr PackKind kKind = PackKind::MapElementTable;

        template <class Ar, class Self> static void visit(Ar& ar, Self& table) {
            for (auto& element : table) {
                detail::visitPackArray(ar, element.steps);
                ar.value(element.frameCount);
                ar.value(element.diagonalBlocked);
                ar.value(element.allBlocked);
                ar.value(element.wineOrCorn);
                ar.value(element.dontPlantNear);
                ar.value(element.canBeRemoved);
                ar.value(element.stump);
                ar.check(element.frameCount <= kMapElementMaxFrames);
            }
        }
    };

    template <> struct PackPayload<HouseDatFile> {
        static constexpr PackKind kKind = PackKind::HouseDat;

        template <class Ar, class Self> static void visit(Ar& ar, Self& file) {
            detail::visitPackAnimLoops(ar, file.beasts);
            for (auto& slot : file.records) {
                bool present = slot.has_value();
                ar.value(present);
                if constexpr (Ar::kLoading) {
                    if (!ar.ok()) {
                        return;
                    }
                    if (present) {
                        slot.emplace();
                    } else {
                        slot.reset();
                    }
                }
                if (slot) {
                    detail::visitPackHouseRecord(ar, *slot);
                }
            }
        }
    };

    template <> struct PackPayload<UnitDatFile> {
        static constexpr PackKind kKind = PackKind::UnitDat;

        template <class Ar, class Self> static void visit(Ar& ar, Self& file) {
            for (auto& directions : file.serfCarry) {
                detail::visitPackAnimLoops(ar, directions);
            }
            auto recordCount = static_cast<std::uint32_t>(file.records.size());
            ar.count(recordCount, kPackMaxUnitDatRecords);
            if constexpr (Ar::kLoading) {
                if (!ar.ok()) {
                    return;
                }
                file.records.resize(recordCount);
            }
            for (auto& record : file.records) {
                detail::visitPackUnitRecord(ar, record);
            }
        }
    };

    // Upper bounds of the tile table in a pack: ids are u16, layer and frame lists are tiny in practice.
    inline constexpr std::uint32_t kPackMaxTiles = 65536;
    inline constexpr std::uint32_t kPackMaxTileAnimLayers = 255;
    inline constexpr std::uint32_t kPackMaxTileAnims = 65535;

    // Corner kinds are indices into terrain_kinds.json as resolved at import; the loader checks them
    // against the runtime table. Tile i must have id i, as parseKamTiles guarantees.
    template <> struct PackPayload<std::vector<TileDefinition>> {
        static constexpr PackKind kKind = PackKind::Tiles;

        template <class Ar, class Self> static void visit(Ar& ar, Self& tiles) {
            auto tileCount = static_cast<std::uint32_t>(tiles.size());
            ar.count(tileCount, kPackMaxTiles);
            if constexpr (Ar::kLoading) {
                if (!ar.ok()) {
                    return;
                }
                tiles.resize(tileCount);
            }
            std::size_t index = 0;
            for (auto& tile : tiles) {
                ar.value(tile.id);
                ar.check(tile.id == index);
                ++index;
                ar.value(tile.walkable);
                ar.value(tile.roadable);
                ar.value(tile.stone);
                ar.value(tile.coal);
                ar.value(tile.iron);
                ar.value(tile.gold);
                ar.value(tile.ironMinable);
                ar.value(tile.goldMinable);
                ar.value(tile.water);
                ar.value(tile.hasWater);
                ar.value(tile.ice);
                ar.value(tile.snow);
                ar.value(tile.sand);
                ar.value(tile.soil);
                ar.value(tile.corn);
                ar.value(tile.wine);
                detail::visitPackArray(ar, tile.cornerKinds);
                auto layerCount = static_cast<std::uint32_t>(tile.animLayers.size());
                ar.count(layerCount, kPackMaxTileAnimLayers);
                if constexpr (Ar::kLoading) {
                    if (!ar.ok()) {
                        return;
                    }
                    tile.animLayers.resize(layerCount);
                }
                for (auto& layer : tile.animLayers) {
                    ar.value(layer.frames);
                    auto animCount = static_cast<std::uint32_t>(layer.anims.size());
                    ar.count(animCount, kPackMaxTileAnims);
                    if constexpr (Ar::kLoading) {
                        if (!ar.ok()) {
                            return;
                        }
                        layer.anims.resize(animCount);
                    }
                    for (auto& anim : layer.anims) {
                        ar.value(anim);
                    }
                }
            }
        }
    };

    // Upper bounds of a sprite pack: the Remake reader's own defaults (RxxLimits), so every archive it reads
    // fits.
    inline constexpr std::uint32_t kPackMaxSprites = RxxLimits{}.maxSpriteCount;
    inline constexpr std::uint16_t kPackMaxSpriteSide = RxxLimits{}.maxSpriteSide;
    inline constexpr std::size_t kPackMaxSpriteBytes =
        std::size_t{kPackMaxSpriteSide} * kPackMaxSpriteSide * 4;

    // Slots keep their place (sprites[i].index == i + 1, empty ones included); the sprite's pixel arrays must
    // match its size, as the Remake reader guarantees.
    template <> struct PackPayload<std::vector<RxxSprite>> {
        static constexpr PackKind kKind = PackKind::Sprites;

        template <class Ar, class Self> static void visit(Ar& ar, Self& sprites) {
            auto spriteCount = static_cast<std::uint32_t>(sprites.size());
            ar.count(spriteCount, kPackMaxSprites);
            if constexpr (Ar::kLoading) {
                if (!ar.ok()) {
                    return;
                }
                sprites.resize(spriteCount);
            }
            std::int32_t expectedIndex = 1;
            for (auto& sprite : sprites) {
                if (!ar.ok()) {
                    return;
                }
                ar.value(sprite.index);
                ar.check(sprite.index == expectedIndex);
                ++expectedIndex;
                ar.value(sprite.present);
                if (!sprite.present) {
                    continue;
                }
                ar.value(sprite.width);
                ar.value(sprite.height);
                ar.check(sprite.width <= kPackMaxSpriteSide && sprite.height <= kPackMaxSpriteSide);
                ar.value(sprite.pivotX);
                ar.value(sprite.pivotY);
                bool hasBounds = sprite.bodyBounds.has_value();
                ar.value(hasBounds);
                if constexpr (Ar::kLoading) {
                    if (hasBounds) {
                        sprite.bodyBounds.emplace();
                    } else {
                        sprite.bodyBounds.reset();
                    }
                }
                if (sprite.bodyBounds) {
                    ar.value(sprite.bodyBounds->left);
                    ar.value(sprite.bodyBounds->top);
                    ar.value(sprite.bodyBounds->right);
                    ar.value(sprite.bodyBounds->bottom);
                }
                ar.bytes(sprite.rgba, kPackMaxSpriteBytes);
                ar.value(sprite.hasMask);
                ar.bytes(sprite.mask, kPackMaxSpriteBytes);
                const std::size_t pixels = std::size_t{sprite.width} * sprite.height;
                ar.check(sprite.rgba.size() == pixels * 4);
                ar.check(sprite.mask.size() == (sprite.hasMask ? pixels : 0));
            }
        }
    };

    // Upper bounds of a font pack, from FntxLimits' defaults: every font the Remake reader accepts fits.
    inline constexpr std::uint32_t kPackMaxGlyphs = 65536;
    inline constexpr std::size_t kPackMaxFontAtlasBytes =
        std::size_t{FntxLimits{}.maxAtlasSide} * FntxLimits{}.maxAtlasSide * 4;

    // The font without its pixels: metrics, the atlas size, the number of atlases (the loaded font gets that
    // many empty ones) and every glyph. The atlases are separate entries (kind FontAtlas) so that FirstOnly
    // inflates only atlas 0. Glyphs stay sorted by code point, point at a declared atlas and lie inside it.
    template <> struct PackPayload<FntxFont> {
        static constexpr PackKind kKind = PackKind::Font;

        template <class Ar, class Self> static void visit(Ar& ar, Self& font) {
            ar.value(font.baseHeight);
            ar.value(font.wordSpacing);
            ar.value(font.charSpacing);
            ar.value(font.lineSpacing);
            ar.value(font.atlasWidth);
            ar.value(font.atlasHeight);
            auto atlasCount = static_cast<std::uint8_t>(font.atlases.size());
            ar.value(atlasCount);
            auto glyphCount = static_cast<std::uint32_t>(font.glyphs.size());
            ar.count(glyphCount, kPackMaxGlyphs);
            if constexpr (Ar::kLoading) {
                if (!ar.ok()) {
                    return;
                }
                font.atlases.resize(atlasCount);
                font.glyphs.resize(glyphCount);
            }
            std::uint32_t previous = 0;
            bool first = true;
            for (auto& glyph : font.glyphs) {
                ar.value(glyph.codePoint);
                ar.value(glyph.width);
                ar.value(glyph.height);
                ar.value(glyph.yOffset);
                ar.value(glyph.atlasIndex);
                ar.value(glyph.atlasX);
                ar.value(glyph.atlasY);
                ar.value(glyph.atlasWidth);
                ar.value(glyph.atlasHeight);
                ar.check(first || glyph.codePoint > previous);
                ar.check(glyph.atlasIndex < atlasCount);
                ar.check(std::size_t{glyph.atlasX} + glyph.atlasWidth <= font.atlasWidth &&
                         std::size_t{glyph.atlasY} + glyph.atlasHeight <= font.atlasHeight);
                previous = glyph.codePoint;
                first = false;
            }
        }
    };

    // RGBA pixels of one font atlas; the size is checked against the font entry by readFontFromPack.
    template <> struct PackPayload<std::vector<std::uint8_t>> {
        static constexpr PackKind kKind = PackKind::FontAtlas;

        template <class Ar, class Self> static void visit(Ar& ar, Self& pixels) {
            ar.bytes(pixels, kPackMaxFontAtlasBytes);
        }
    };

    // Upper bounds of a sound bank pack: sounds.dat holds a few hundred clips of at most a few seconds.
    inline constexpr std::uint32_t kPackMaxSoundClips = 4096;
    inline constexpr std::uint32_t kPackMaxClipSamples = std::uint32_t{1} << 26;

    // clips[i] is sound i + 1, empty slots included, each with the rate it plays at (the props table applied
    // at import). headerRates is not stored: only the data tests read it.
    template <> struct PackPayload<SoundBank> {
        static constexpr PackKind kKind = PackKind::SoundEffects;

        template <class Ar, class Self> static void visit(Ar& ar, Self& bank) {
            auto clipCount = static_cast<std::uint32_t>(bank.clips.size());
            ar.count(clipCount, kPackMaxSoundClips);
            if constexpr (Ar::kLoading) {
                if (!ar.ok()) {
                    return;
                }
                bank.clips.resize(clipCount);
            }
            for (auto& clip : bank.clips) {
                ar.value(clip.sampleRate);
                ar.value(clip.sourceBits);
                auto sampleCount = static_cast<std::uint32_t>(clip.samples.size());
                ar.count(sampleCount, kPackMaxClipSamples);
                if constexpr (Ar::kLoading) {
                    if (!ar.ok()) {
                        return;
                    }
                    clip.samples.resize(sampleCount);
                }
                for (auto& sample : clip.samples) {
                    ar.value(sample);
                }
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

    // A sprite pack (sprites/<name>.krpk) holds the one entry "sprites"; the message names the file.
    [[nodiscard]] inline PackValueResult<std::vector<RxxSprite>>
    readSpritePack(const std::filesystem::path& path) {
        PackValueResult<std::vector<RxxSprite>> out;
        PackResult pack = readPack(path);
        if (pack.ok()) {
            out = readPackValue<std::vector<RxxSprite>>(pack.pack, "sprites");
            if (!out.ok()) {
                out.message = path.generic_string() + ": " + out.message;
            }
        } else {
            out.error = pack.error;
            out.message = std::move(pack.message);
        }
        return out;
    }

    // sounds.krpk holds the one entry "effects"; the message names the file.
    [[nodiscard]] PackValueResult<SoundBank> readSoundPack(const std::filesystem::path& path);
    // Entries `<name>` (kind Font) and `<name>/atlas/<n>` (kind FontAtlas) for every atlas, in that order.
    void addFontToPack(PackWriter& writer, std::string_view name, const FntxFont& font);

    // The font `name` of a pack written by addFontToPack. FirstOnly inflates atlas 0 alone and keeps only its
    // glyphs, as readFntx does.
    [[nodiscard]] PackValueResult<FntxFont> readFontFromPack(const Pack& pack, std::string_view name,
                                                             FntxAtlasSet atlasSet);

}
