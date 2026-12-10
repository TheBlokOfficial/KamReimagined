// CampaignCatalog::scan over a temporary Campaigns folder: malformed info.cmp, missing mission files and
// duplicate ids.
#include "test_logger.hpp"

#include <kr/content/campaign_catalog.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

    namespace fs = std::filesystem;

    // One mission, no nodes: id length, id, count 1, flag (0, 0), node count 0, corner 0.
    void writeInfo(const fs::path& folder, const std::string& id, bool valid = true) {
        fs::create_directories(folder);
        std::ofstream out(folder / "info.cmp", std::ios::binary);
        const char length[2] = {static_cast<char>(id.size()), 0};
        out.write(length, 2);
        out << id;
        const char rest[] = {1, 0, 0, 0, 0, 0, 0};
        out.write(rest, valid ? 7 : 3); // a cut file when not valid
    }

    void addMission(const fs::path& folder, const std::string& id) {
        const fs::path dir = folder / (id + "01");
        fs::create_directories(dir);
        std::ofstream(dir / (id + "01.dat")) << "!SET_MAX_PLAYER 1\n";
    }

    fs::path freshDir() {
        return fs::temp_directory_path() /
               ("kr_campaign_catalog_" +
                std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    }

}

TEST_CASE("CampaignCatalog skips malformed, incomplete and duplicate-id campaigns", "[content][campaign]") {
    const fs::path root = freshDir();
    writeInfo(root / "A_good", "AAA");
    addMission(root / "A_good", "AAA");
    writeInfo(root / "B_copy", "AAA"); // same id as the first: dropped
    addMission(root / "B_copy", "AAA");
    writeInfo(root / "C_cut", "CCC", false);
    addMission(root / "C_cut", "CCC");
    writeInfo(root / "D_nomission", "DDD"); // mission .dat missing
    writeInfo(root / "E_evil", "../x");
    addMission(root / "E_evil", "../x");

    const std::vector<std::string> chain{"eng"};
    const kr::content::CampaignCatalog catalog =
        kr::content::CampaignCatalog::scan(root, chain, kr::content::testing::testLogger());
    REQUIRE(catalog.campaigns().size() == 1);
    CHECK(catalog.campaigns()[0].id == "AAA");
    CHECK(catalog.campaigns()[0].folder.filename() == "A_good");
    fs::remove_all(root);
}
