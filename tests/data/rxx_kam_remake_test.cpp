// Comparison with real KaM Remake data. Runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation
// (e.g. KR_KAM_REMAKE_DIR="D:\Games\KaM Remake"); otherwise the tests are skipped.
// Reference images come from the Remake's own sprite export (RXX editor), stored under
// Export\<archive>.rxx\<rx>_<index:4>.png with the pivot in <rx>_<index:4>.txt.

#include <kr/data/rxx_file.hpp>

#include <catch2/catch_test_macros.hpp>
#include <stb_image.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;

using kr::data::readRxx;
using kr::data::RxxLayout;
using kr::data::RxxSprite;

namespace {

    fs::path kamRemakeDir() {
        const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
        return dir != nullptr ? fs::path(dir) : fs::path();
    }

    std::vector<unsigned char> readFileBytes(const fs::path& path) {
        std::ifstream stream(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    }

    struct Image {
        int width = 0;
        int height = 0;
        std::vector<std::uint8_t> rgba;
    };

    Image loadPng(const fs::path& path) {
        const auto bytes = readFileBytes(path);
        REQUIRE_FALSE(bytes.empty());
        Image image;
        int channels = 0;
        stbi_uc* decoded = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &image.width,
                                                 &image.height, &channels, 4);
        const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(decoded, &stbi_image_free);
        REQUIRE(pixels != nullptr);
        const auto size = static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * 4;
        image.rgba.assign(pixels.get(), pixels.get() + size);
        return image;
    }

    std::string exportName(int rxNumber, std::int32_t index) {
        char name[32];
        std::snprintf(name, sizeof(name), "%d_%04d", rxNumber, static_cast<int>(index));
        return name;
    }

    // Every present sprite would be slow in a debug build; an even spread plus both ends covers the archive.
    std::vector<const RxxSprite*> sampleSprites(const std::vector<RxxSprite>& sprites,
                                                std::size_t sampleCount) {
        std::vector<const RxxSprite*> present;
        for (const auto& sprite : sprites) {
            if (sprite.present) {
                present.push_back(&sprite);
            }
        }
        std::vector<const RxxSprite*> samples;
        if (present.empty() || sampleCount < 2) {
            return present.empty() ? samples : std::vector<const RxxSprite*>{present.front()};
        }
        for (std::size_t i = 0; i < sampleCount; ++i) {
            samples.push_back(present[i * (present.size() - 1) / (sampleCount - 1)]);
        }
        return samples;
    }

}

TEST_CASE("Tileset.rxx matches the KaM Remake PNG export pixel for pixel", "[data][rxx][kam-remake]") {
    const fs::path root = kamRemakeDir();
    if (root.empty()) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const fs::path exportDir = root / "Export" / "Tileset.rxx";
    constexpr int kTilesetRx = 7; // Ord(rxTiles) + 1, the prefix of exported file names

    const auto result = readRxx(root / "data" / "sprites" / "Tileset.rxx", RxxLayout::Standard);
    REQUIRE(result.ok());
    REQUIRE_FALSE(result.file.sprites.empty());

    for (const RxxSprite* sprite : sampleSprites(result.file.sprites, 12)) {
        const std::string name = exportName(kTilesetRx, sprite->index);
        INFO("sprite " << name);

        const Image png = loadPng(exportDir / (name + ".png"));
        REQUIRE(png.width == sprite->width);
        REQUIRE(png.height == sprite->height);
        CHECK(png.rgba == sprite->rgba);

        std::ifstream pivot(exportDir / (name + ".txt"));
        if (pivot.peek() == 0xEF) {
            pivot.ignore(3); // UTF-8 BOM written by the Remake's exporter
        }
        int pivotX = 0;
        int pivotY = 0;
        REQUIRE(pivot >> pivotX >> pivotY);
        CHECK(pivotX == sprite->pivotX);
        CHECK(pivotY == sprite->pivotY);
    }
}

TEST_CASE("Every KaM Remake .rxx archive parses", "[data][rxx][kam-remake]") {
    const fs::path root = kamRemakeDir();
    if (root.empty()) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }

    std::vector<fs::path> archives;
    for (const auto& entry : fs::directory_iterator(root / "data" / "sprites")) {
        if (entry.path().extension() == ".rxx") {
            archives.push_back(entry.path());
        }
    }
    std::sort(archives.begin(), archives.end());
    REQUIRE_FALSE(archives.empty());

    for (const auto& path : archives) {
        INFO(path.filename().string());
        // Units.rxx and Units_a.rxx are the archives with body bounds.
        const bool units = path.stem().string().starts_with("Units");
        const auto result = readRxx(path, units ? RxxLayout::WithBodyBounds : RxxLayout::Standard);
        CHECK(result.ok());
        CHECK_FALSE(result.file.sprites.empty());
        const auto present = std::count_if(result.file.sprites.begin(), result.file.sprites.end(),
                                           [](const RxxSprite& sprite) { return sprite.present; });
        CHECK(present > 0);
    }
}

TEST_CASE("Units_a.rxx has the same sprite geometry as Units.rxx", "[data][rxx][kam-remake]") {
    const fs::path root = kamRemakeDir();
    if (root.empty()) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }

    const auto plain = readRxx(root / "data" / "sprites" / "Units.rxx", RxxLayout::WithBodyBounds);
    const auto shadowed = readRxx(root / "data" / "sprites" / "Units_a.rxx", RxxLayout::WithBodyBounds);
    REQUIRE(plain.ok());
    REQUIRE(shadowed.ok());
    REQUIRE(plain.file.sprites.size() == shadowed.file.sprites.size());

    std::size_t presenceDiffs = 0;
    std::size_t geometryDiffs = 0;
    std::string firstDiffs;
    for (std::size_t i = 0; i < plain.file.sprites.size(); ++i) {
        const RxxSprite& a = plain.file.sprites[i];
        const RxxSprite& b = shadowed.file.sprites[i];
        if (a.present != b.present) {
            ++presenceDiffs;
        } else if (a.present && (a.width != b.width || a.height != b.height || a.pivotX != b.pivotX ||
                                 a.pivotY != b.pivotY)) {
            ++geometryDiffs;
            if (geometryDiffs <= 5) {
                firstDiffs += "id " + std::to_string(a.index) + ": Units " + std::to_string(a.width) + "x" +
                              std::to_string(a.height) + " pivot " + std::to_string(a.pivotX) + "," +
                              std::to_string(a.pivotY) + " vs Units_a " + std::to_string(b.width) + "x" +
                              std::to_string(b.height) + " pivot " + std::to_string(b.pivotX) + "," +
                              std::to_string(b.pivotY) + "\n";
            }
        }
    }
    INFO("sprites: " << plain.file.sprites.size() << ", geometry differences: " << geometryDiffs << "\n"
                     << firstDiffs);
    CHECK(presenceDiffs == 0);
    CHECK(geometryDiffs == 0);
}
