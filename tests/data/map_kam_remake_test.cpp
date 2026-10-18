// Reads every campaign map of a real KaM Remake installation. Runs only when KR_KAM_REMAKE_DIR points at one
// (e.g. KR_KAM_REMAKE_DIR="D:\Games\KaM Remake"); otherwise the test is skipped.
// Maps live in Campaigns\<campaign>\<ID>NN\<ID>NN.map, in both the KaM and the KaM Remake format.

#include <kr/data/map_file.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <vector>

namespace fs = std::filesystem;

using kr::data::kMapRevisionLegacyLayers;
using kr::data::kMapRevisionNoOverlay;
using kr::data::MapFormat;
using kr::data::readMap;

namespace {

    fs::path kamRemakeDir() {
        const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
        return dir != nullptr ? fs::path(dir) : fs::path();
    }

    struct Stats {
        int kamFormat = 0;
        int remakeFormat = 0;
        std::int32_t minRevision = std::numeric_limits<std::int32_t>::max();
        std::int32_t maxRevision = 0;
        int legacyLayers = 0; // revision <= 10745
        int noOverlay = 0;    // revision <= 10968
        int maxLayers = 0;
        int withAddn = 0;
        int minHeight = 255;
        int maxHeight = 0;
    };

}

TEST_CASE("Every KaM Remake campaign map parses", "[data][map][kam-remake]") {
    const fs::path root = kamRemakeDir();
    if (root.empty()) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }

    std::vector<fs::path> maps;
    for (const auto& entry : fs::recursive_directory_iterator(root / "Campaigns")) {
        if (entry.is_regular_file() && entry.path().extension() == ".map") {
            maps.push_back(entry.path());
        }
    }
    std::sort(maps.begin(), maps.end());
    CHECK(maps.size() == 148);

    Stats stats;
    for (const auto& path : maps) {
        INFO(path.string());
        const auto result = readMap(path);
        INFO(result.message);
        REQUIRE(result.ok());
        const auto& file = result.file;
        // A successful read has consumed every tile record (Remake: exactly mapDataSize bytes; KaM: the
        // footer that follows the records was found).
        REQUIRE(file.tiles.size() == static_cast<std::size_t>(file.verticesX) * file.verticesY);
        CHECK((file.vertexKinds.empty() || file.vertexKinds.size() == file.tiles.size()));

        if (file.format == MapFormat::KaM) {
            ++stats.kamFormat;
        } else {
            ++stats.remakeFormat;
            stats.minRevision = std::min(stats.minRevision, file.revision);
            stats.maxRevision = std::max(stats.maxRevision, file.revision);
            stats.legacyLayers += file.revision <= kMapRevisionLegacyLayers ? 1 : 0;
            stats.noOverlay += file.revision <= kMapRevisionNoOverlay ? 1 : 0;
        }
        stats.withAddn += file.vertexKinds.empty() ? 0 : 1;
        for (const auto& tile : file.tiles) {
            stats.maxLayers = std::max<int>(stats.maxLayers, tile.layerCount);
            stats.minHeight = std::min<int>(stats.minHeight, tile.height);
            stats.maxHeight = std::max<int>(stats.maxHeight, tile.height);
        }
    }
    CHECK(stats.kamFormat == 9);
    CHECK(stats.remakeFormat == 139);

    std::cout << "campaign maps: " << maps.size() << " (KaM format " << stats.kamFormat << ", Remake format "
              << stats.remakeFormat << ")\n"
              << "revisions: " << stats.minRevision << ".." << stats.maxRevision
              << ", <= 10745: " << stats.legacyLayers << ", <= 10968: " << stats.noOverlay << "\n"
              << "max layers: " << stats.maxLayers << ", maps with ADDN: " << stats.withAddn
              << ", heights: " << stats.minHeight << ".." << stats.maxHeight << "\n";
}
