#include <kr/data/anim_loop.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/pack_file.hpp>
#include <kr/data/palette.hpp>
#include <kr/data/sound_bank.hpp>
#include <kr/data/unit_dat.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

using kr::data::HouseDatFile;
using kr::data::MapElements;
using kr::data::Pack;
using kr::data::PackError;
using kr::data::PackKind;
using kr::data::Palette;
using kr::data::RxxSprite;
using kr::data::TileDefinition;
using kr::data::UnitDatFile;

namespace {

    // Byte positions in a pack whose first entry is named "palette" (7 bytes).
    constexpr std::size_t kVersionAt = 4;
    constexpr std::size_t kCountAt = 6;
    constexpr std::size_t kFirstKindAt = 12 + 7;
    constexpr std::size_t kFirstOffsetAt = kFirstKindAt + 2;
    constexpr std::size_t kFirstRawSizeAt = kFirstOffsetAt + 16;

    Palette samplePalette() {
        Palette palette{};
        for (std::size_t i = 0; i < palette.size(); ++i) {
            palette[i] = {static_cast<std::uint8_t>(i), static_cast<std::uint8_t>(255 - i),
                          static_cast<std::uint8_t>(i * 7)};
        }
        return palette;
    }

    const std::vector<std::byte> kOtherPayload{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{250}};

    std::vector<std::byte> samplePack() {
        kr::data::PackWriter writer;
        writer.add("palette", samplePalette());
        writer.addRaw("tiles", PackKind::Tiles, kOtherPayload);
        return writer.finish();
    }

    void putU64(std::vector<std::byte>& bytes, std::size_t at, std::uint64_t value) {
        for (std::size_t i = 0; i < 8; ++i) {
            bytes[at + i] = static_cast<std::byte>((value >> (8 * i)) & 0xFF);
        }
    }

    std::uint64_t getU64(const std::vector<std::byte>& bytes, std::size_t at) {
        std::uint64_t value = 0;
        for (std::size_t i = 0; i < 8; ++i) {
            value |= std::uint64_t{std::to_integer<std::uint8_t>(bytes[at + i])} << (8 * i);
        }
        return value;
    }

    MapElements sampleMapElements() {
        MapElements table{};
        table[5].steps[0] = -1;
        table[5].steps[29] = 300;
        table[5].frameCount = 2;
        table[5].canBeRemoved = true;
        table[200].stump = -1;
        table[200].allBlocked = true;
        return table;
    }

    kr::data::AnimLoop sampleLoop(std::int16_t first) {
        kr::data::AnimLoop loop;
        loop.steps[0] = first;
        loop.steps[29] = -1;
        loop.count = 30;
        loop.moveX = -70000;
        loop.moveY = 12;
        return loop;
    }

    HouseDatFile sampleHouses() {
        HouseDatFile file;
        file.beasts[1] = sampleLoop(9);
        kr::data::HouseDatRecord record;
        record.stonePic = -1;
        record.supplyOut[3][4] = 77;
        record.anims[18] = sampleLoop(-2);
        record.buildArea[9][0] = -3;
        record.buildSupply[1][5].moveY = -40;
        record.wareOutput[2] = 5;
        record.workerType = -1;
        file.records[2] = record;
        return file;
    }

    UnitDatFile sampleUnits() {
        UnitDatFile file;
        file.serfCarry[27][7] = sampleLoop(4);
        kr::data::UnitDatRecord record;
        record.stats.hitPoints = 3;
        record.stats.x10 = -8;
        record.anims[13][7] = sampleLoop(1000);
        file.records.push_back(record);
        return file;
    }

    std::vector<TileDefinition> sampleTiles() {
        std::vector<TileDefinition> tiles(2);
        tiles[0].walkable = true;
        tiles[0].stone = 3;
        tiles[0].cornerKinds = {1, 2, 3, 4};
        tiles[1].id = 1;
        tiles[1].wine = true;
        tiles[1].animLayers.push_back({.frames = 2, .anims = {5001, 5002}});
        return tiles;
    }

    // An empty slot, a sprite with body bounds and one with a mask.
    std::vector<RxxSprite> sampleSprites() {
        std::vector<RxxSprite> sprites(3);
        sprites[0].index = 1;
        sprites[1].index = 2;
        sprites[1].present = true;
        sprites[1].width = 2;
        sprites[1].height = 1;
        sprites[1].pivotX = -1;
        sprites[1].pivotY = -3;
        sprites[1].bodyBounds = kr::data::SpriteBounds{0, -2, 1, 1};
        sprites[1].rgba = {1, 2, 3, 255, 4, 5, 6, 0};
        sprites[2].index = 3;
        sprites[2].present = true;
        sprites[2].width = 1;
        sprites[2].height = 2;
        sprites[2].rgba = {9, 8, 7, 255, 6, 5, 4, 255};
        sprites[2].hasMask = true;
        sprites[2].mask = {200, 0};
        return sprites;
    }

    // Two 4 x 2 atlases; glyph 'A' sits in atlas 0, 'B' in atlas 1.
    kr::data::FntxFont sampleFont() {
        kr::data::FntxFont font;
        font.baseHeight = 9;
        font.wordSpacing = 4;
        font.charSpacing = -1;
        font.lineSpacing = 2;
        font.atlasWidth = 4;
        font.atlasHeight = 2;
        for (std::uint8_t atlas = 0; atlas < 2; ++atlas) {
            std::vector<std::uint8_t> pixels(4 * 2 * 4);
            for (std::size_t i = 0; i < pixels.size(); ++i) {
                pixels[i] = static_cast<std::uint8_t>(atlas * 100 + i);
            }
            font.atlases.push_back(std::move(pixels));
        }
        font.glyphs.push_back({'A', 3, 2, 1, 0, 0, 0, 2, 2});
        font.glyphs.push_back({'B', 4, 2, -1, 1, 1, 0, 3, 2});
        return font;
    }

    Pack parsedPack(std::vector<std::byte> bytes) {
        auto result = kr::data::parsePack(std::move(bytes));
        INFO(result.message);
        REQUIRE(result.ok());
        return std::move(result.pack);
    }

}

TEST_CASE("a pack round-trips its entries in write order", "[data][pack]") {
    const std::vector<std::byte> bytes = samplePack();
    CHECK(samplePack() == bytes); // same input, same bytes
    const Pack pack = parsedPack(bytes);
    REQUIRE(pack.entries.size() == 2);
    CHECK(pack.entries[0].name == "palette");
    CHECK(pack.entries[1].name == "tiles");

    const auto palette = kr::data::readPackValue<Palette>(pack, "palette");
    INFO(palette.message);
    REQUIRE(palette.ok());
    CHECK(palette.value == samplePalette());

    const auto raw = kr::data::readPackPayload(pack, "tiles", PackKind::Tiles);
    REQUIRE(raw.ok());
    CHECK(raw.bytes == kOtherPayload);
}

TEST_CASE("a bad pack is an error value", "[data][pack]") {
    std::vector<std::byte> bytes = samplePack();

    SECTION("magic") {
        bytes[0] = std::byte{'X'};
        CHECK(kr::data::parsePack(bytes).error == PackError::BadMagic);
    }
    SECTION("version") {
        bytes[kVersionAt] = std::byte{kr::data::kPackFormatVersion + 1};
        CHECK(kr::data::parsePack(bytes).error == PackError::UnsupportedVersion);
    }
    SECTION("truncated table") {
        bytes.resize(kFirstOffsetAt + 3);
        CHECK(kr::data::parsePack(bytes).error == PackError::BadTable);
    }
    SECTION("entry count over the table") {
        bytes[kCountAt] = std::byte{3};
        CHECK(kr::data::parsePack(bytes).error == PackError::BadTable);
    }
    SECTION("offset out of range") {
        putU64(bytes, kFirstOffsetAt, bytes.size());
        CHECK(kr::data::parsePack(bytes).error == PackError::EntryOutOfRange);
    }
    SECTION("raw size over the limit") {
        putU64(bytes, kFirstRawSizeAt, kr::data::kPackMaxRawBytes + 1);
        CHECK(kr::data::parsePack(bytes).error == PackError::EntryTooLarge);
    }
    SECTION("raw size smaller than the payload") {
        putU64(bytes, kFirstRawSizeAt, getU64(bytes, kFirstRawSizeAt) - 1);
        const Pack pack = parsedPack(bytes);
        CHECK(kr::data::readPackValue<Palette>(pack, "palette").error == PackError::SizeMismatch);
    }
    SECTION("raw size larger than the payload") {
        putU64(bytes, kFirstRawSizeAt, getU64(bytes, kFirstRawSizeAt) + 1);
        const Pack pack = parsedPack(bytes);
        CHECK(kr::data::readPackValue<Palette>(pack, "palette").error == PackError::SizeMismatch);
    }
    SECTION("corrupt payload") {
        const auto offset = static_cast<std::size_t>(getU64(bytes, kFirstOffsetAt));
        bytes[offset] = std::byte{0xFF};
        bytes[offset + 1] = std::byte{0xFF};
        const Pack pack = parsedPack(bytes);
        CHECK(kr::data::readPackValue<Palette>(pack, "palette").error == PackError::Corrupt);
    }
    SECTION("payload that does not decode") {
        const Pack pack = parsedPack(bytes);
        // The 4-byte tiles payload read as a palette: the stream is short.
        Pack relabelled = pack;
        relabelled.entries[1].kind = PackKind::PaletteColors;
        CHECK(kr::data::readPackValue<Palette>(relabelled, "tiles").error == PackError::BadPayload);
    }
    SECTION("unknown entry") {
        const Pack pack = parsedPack(bytes);
        CHECK(kr::data::readPackValue<Palette>(pack, "mapelem").error == PackError::MissingEntry);
    }
    SECTION("wrong kind") {
        bytes[kFirstKindAt] = std::byte{static_cast<std::uint8_t>(PackKind::Tiles)};
        const Pack pack = parsedPack(bytes);
        CHECK(kr::data::readPackValue<Palette>(pack, "palette").error == PackError::WrongKind);
    }
    SECTION("missing file") {
        CHECK(kr::data::readPack("does/not/exist/defines.krpk").error == PackError::CannotReadFile);
    }
}

namespace {

    // An empty slot between two clips, one 8-bit source and one 16-bit.
    kr::data::SoundBank sampleSounds() {
        kr::data::SoundBank bank;
        bank.clips.resize(3);
        bank.clips[0] = {22050, 8, {-32768, 0, 256}};
        bank.clips[2] = {11025, 16, {32767, -1}};
        return bank;
    }

}
TEST_CASE("pack payload layouts are pinned to the format version", "[data][pack]") {
    // A change here means a visit() used by the packs changed: bump kPackFormatVersion and re-pin.
    static_assert(kr::data::kPackFormatVersion == 1);
    CHECK(kr::data::packPayloadFingerprint(Palette{}) == 0x162a8ec37b050525ULL);
    CHECK(kr::data::packPayloadFingerprint(MapElements{}) == 0xf9f241a9d5ded325ULL);
    // Layouts follow the optional slots and the record count, so the samples hold one of each.
    CHECK(kr::data::packPayloadFingerprint(sampleHouses()) == 0xef0842e6414d8585ULL);
    CHECK(kr::data::packPayloadFingerprint(sampleUnits()) == 0x5f89d8b5ebf2705dULL);
    CHECK(kr::data::packPayloadFingerprint(sampleTiles()) == 0x7aafe2ade0a7148cULL);
    CHECK(kr::data::packPayloadFingerprint(sampleSprites()) == 0xcbeaa2cea744dabcULL);
    CHECK(kr::data::packPayloadFingerprint(sampleFont()) == 0x732503c089dd04eeULL);
    CHECK(kr::data::packPayloadFingerprint(std::vector<std::uint8_t>{}) == 0x08285607b4e2c672ULL);
    CHECK(kr::data::packPayloadFingerprint(sampleSounds()) == 0xf994c749abad07caULL);
}

TEST_CASE("font payloads round-trip, FirstOnly keeps atlas 0, bad glyphs are refused", "[data][pack]") {
    using kr::data::FntxAtlasSet;
    kr::data::PackWriter writer;
    kr::data::addFontToPack(writer, "game", sampleFont());
    const Pack pack = parsedPack(writer.finish());
    REQUIRE(pack.entries.size() == 3);
    CHECK(pack.entries[1].name == "game/atlas/0");

    const auto all = kr::data::readFontFromPack(pack, "game", FntxAtlasSet::All);
    REQUIRE(all.ok());
    CHECK(all.value == sampleFont());

    const auto first = kr::data::readFontFromPack(pack, "game", FntxAtlasSet::FirstOnly);
    REQUIRE(first.ok());
    CHECK(first.value.atlases.size() == 1);
    CHECK(first.value.atlases[0] == sampleFont().atlases[0]);
    REQUIRE(first.value.glyphs.size() == 1);
    CHECK(first.value.glyphs[0].codePoint == 'A');

    CHECK(kr::data::readFontFromPack(pack, "mini", FntxAtlasSet::All).error == PackError::MissingEntry);

    SECTION("a glyph outside its atlas") {
        auto bad = sampleFont();
        bad.glyphs[0].atlasWidth = 5;
        kr::data::PackWriter badWriter;
        kr::data::addFontToPack(badWriter, "game", bad);
        const Pack badPack = parsedPack(badWriter.finish());
        CHECK(kr::data::readFontFromPack(badPack, "game", FntxAtlasSet::All).error == PackError::BadPayload);
    }
    SECTION("glyphs out of code point order") {
        auto bad = sampleFont();
        std::swap(bad.glyphs[0], bad.glyphs[1]);
        kr::data::PackWriter badWriter;
        kr::data::addFontToPack(badWriter, "game", bad);
        const Pack badPack = parsedPack(badWriter.finish());
        CHECK(kr::data::readFontFromPack(badPack, "game", FntxAtlasSet::All).error == PackError::BadPayload);
    }
    SECTION("an atlas that does not match the declared size") {
        auto bad = sampleFont();
        bad.atlases[1].pop_back();
        kr::data::PackWriter badWriter;
        kr::data::addFontToPack(badWriter, "game", bad);
        const Pack badPack = parsedPack(badWriter.finish());
        CHECK(kr::data::readFontFromPack(badPack, "game", FntxAtlasSet::All).error == PackError::BadPayload);
        CHECK(kr::data::readFontFromPack(badPack, "game", FntxAtlasSet::FirstOnly).ok());
    }
}

TEST_CASE("define payloads round-trip and refuse out-of-range counts", "[data][pack]") {
    kr::data::PackWriter writer;
    writer.add("mapelem", sampleMapElements());
    writer.add("houses", sampleHouses());
    writer.add("units", sampleUnits());
    writer.add("tiles", sampleTiles());
    const Pack pack = parsedPack(writer.finish());

    const auto mapElements = kr::data::readPackValue<MapElements>(pack, "mapelem");
    REQUIRE(mapElements.ok());
    CHECK(mapElements.value == sampleMapElements());
    const auto houses = kr::data::readPackValue<HouseDatFile>(pack, "houses");
    REQUIRE(houses.ok());
    CHECK(houses.value == sampleHouses());
    const auto units = kr::data::readPackValue<UnitDatFile>(pack, "units");
    REQUIRE(units.ok());
    CHECK(units.value == sampleUnits());
    const auto tiles = kr::data::readPackValue<std::vector<TileDefinition>>(pack, "tiles");
    REQUIRE(tiles.ok());
    CHECK(tiles.value == sampleTiles());

    SECTION("a frame count above the maximum") {
        MapElements bad = sampleMapElements();
        bad[3].frameCount = static_cast<std::uint8_t>(kr::data::kMapElementMaxFrames + 1);
        kr::data::PackWriter badWriter;
        badWriter.add("mapelem", bad);
        const Pack badPack = parsedPack(badWriter.finish());
        CHECK(kr::data::readPackValue<MapElements>(badPack, "mapelem").error == PackError::BadPayload);
    }
    SECTION("an animation step count above the maximum") {
        HouseDatFile bad = sampleHouses();
        bad.beasts[2].count = static_cast<std::uint16_t>(kr::data::kAnimLoopMaxSteps + 1);
        kr::data::PackWriter badWriter;
        badWriter.add("houses", bad);
        const Pack badPack = parsedPack(badWriter.finish());
        CHECK(kr::data::readPackValue<HouseDatFile>(badPack, "houses").error == PackError::BadPayload);
    }
    SECTION("a tile whose id is not its index") {
        std::vector<TileDefinition> bad = sampleTiles();
        bad[1].id = 0;
        kr::data::PackWriter badWriter;
        badWriter.add("tiles", bad);
        const Pack badPack = parsedPack(badWriter.finish());
        CHECK(kr::data::readPackValue<std::vector<TileDefinition>>(badPack, "tiles").error ==
              PackError::BadPayload);
    }
}

TEST_CASE("sprite payloads round-trip and refuse pixel arrays that do not match the size", "[data][pack]") {
    kr::data::PackWriter writer;
    writer.add("sprites", sampleSprites());
    const Pack pack = parsedPack(writer.finish());
    const auto sprites = kr::data::readPackValue<std::vector<RxxSprite>>(pack, "sprites");
    REQUIRE(sprites.ok());
    CHECK(sprites.value == sampleSprites());

    SECTION("a pixel array shorter than the size") {
        auto bad = sampleSprites();
        bad[1].rgba.pop_back();
        kr::data::PackWriter badWriter;
        badWriter.add("sprites", bad);
        const Pack badPack = parsedPack(badWriter.finish());
        CHECK(kr::data::readPackValue<std::vector<RxxSprite>>(badPack, "sprites").error ==
              PackError::BadPayload);
    }
    SECTION("a mask on a sprite that declares none") {
        auto bad = sampleSprites();
        bad[2].hasMask = false;
        kr::data::PackWriter badWriter;
        badWriter.add("sprites", bad);
        const Pack badPack = parsedPack(badWriter.finish());
        CHECK(kr::data::readPackValue<std::vector<RxxSprite>>(badPack, "sprites").error ==
              PackError::BadPayload);
    }
    SECTION("a slot whose index is not its place") {
        auto bad = sampleSprites();
        bad[0].index = 5;
        kr::data::PackWriter badWriter;
        badWriter.add("sprites", bad);
        const Pack badPack = parsedPack(badWriter.finish());
        CHECK(kr::data::readPackValue<std::vector<RxxSprite>>(badPack, "sprites").error ==
              PackError::BadPayload);
    }
}

TEST_CASE("sound bank payloads round-trip and refuse a clip count above the maximum", "[data][pack]") {
    kr::data::PackWriter writer;
    writer.add("effects", sampleSounds());
    const Pack pack = parsedPack(writer.finish());
    const auto bank = kr::data::readPackValue<kr::data::SoundBank>(pack, "effects");
    REQUIRE(bank.ok());
    CHECK(bank.value == sampleSounds());
    CHECK(bank.value.clip(2) == nullptr);
    REQUIRE(bank.value.clip(3) != nullptr);

    // A hand-made stream whose count claims more clips than a pack may hold.
    kr::core::BinaryWriter raw;
    raw.writeU32(kr::data::kPackMaxSoundClips + 1);
    kr::data::PackWriter badWriter;
    badWriter.addRaw("effects", kr::data::PackKind::SoundEffects, raw.takeBuffer());
    const Pack badPack = parsedPack(badWriter.finish());
    CHECK(kr::data::readPackValue<kr::data::SoundBank>(badPack, "effects").error == PackError::BadPayload);
}