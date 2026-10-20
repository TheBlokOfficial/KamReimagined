#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

using kr::data::UnitAction;
using kr::data::UnitDirection;

namespace {

    struct Loaded {
        kr::data::UnitTypeTable table;
        kr::data::UnitDatFile dat;
        std::vector<std::string> warnings;
    };

    // Reads units.json and the installation's unit.dat with the patches applied; false when the test must
    // skip.
    bool load(Loaded& out) {
        const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
        if (dir == nullptr) {
            return false;
        }
        auto types = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
        INFO(types.error.toString());
        REQUIRE(types.ok());
        auto dat = kr::data::readUnitDat(fs::path(dir) / "data" / "defines" / "unit.dat");
        INFO(dat.message);
        REQUIRE(dat.ok());
        out.table = std::move(types.table);
        out.dat = std::move(dat.file);
        out.warnings = kr::data::applyStatPatches(out.table, out.dat);
        return true;
    }

    const kr::data::UnitDatRecord& recordOf(const Loaded& loaded, std::string_view key) {
        for (const auto& type : loaded.table.types) {
            if (type.key == key) {
                return loaded.dat.records.at(type.datRecord);
            }
        }
        FAIL("no unit type " << key);
        return loaded.dat.records.front();
    }

}

// Opt-in: runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation.
TEST_CASE("unit.dat stats after units.json patches match KaM Remake (T2)", "[data][units][kam-remake]") {
    Loaded loaded;
    if (!load(loaded)) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    CHECK(loaded.warnings.empty());
    CHECK(recordOf(loaded, "scout").stats.sight == 13);
    CHECK(recordOf(loaded, "vagabond").stats.attack == 35);
    CHECK(recordOf(loaded, "rebel").stats.attackHorse == 50);
    CHECK(recordOf(loaded, "lance_carrier").stats.attackHorse == 60);
    for (const std::string_view key : {"scout", "knight", "vagabond"}) {
        INFO(key);
        CHECK(recordOf(loaded, key).stats.speed == 40);
    }
    // Unpatched values stay as in the file.
    CHECK(recordOf(loaded, "pikeman").stats.attackHorse == 80);
    CHECK(recordOf(loaded, "wolf").stats.speed == 39);

    // A second pass finds every patched field at `to`, not `from`: one warning per patch, values kept.
    const auto again = kr::data::applyStatPatches(loaded.table, loaded.dat);
    CHECK(again.size() == 7);
    CHECK(recordOf(loaded, "scout").stats.sight == 13);
}

TEST_CASE("unit.dat walk loops and standing frames (T3)", "[data][units][kam-remake]") {
    Loaded loaded;
    if (!load(loaded)) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    // sprites-units.md §2: walk Count per type, the same in every direction.
    const std::map<std::string_view, int> walkCounts{
        {"serf", 8},      {"recruit", 8},  {"wolf", 8}, {"seastar", 8},    {"scout", 6},
        {"knight", 6},    {"vagabond", 6}, {"fish", 6}, {"watersnake", 6}, {"waterflower", 6},
        {"waterleaf", 6}, {"crab", 4},     {"duck", 1}};
    for (const auto& [key, count] : walkCounts) {
        for (const auto& loop : recordOf(loaded, key).anims[static_cast<std::size_t>(UnitAction::Walk)]) {
            INFO(key);
            CHECK(loop.count == count);
        }
    }

    // A standing unit shows Step[stillFrames[d] mod Count] of its walk loop; -1 would draw nothing (O3).
    // The fish is drawn with the action of its stage, so all its stage actions are checked too.
    std::vector<std::string> invisible;
    const auto checkAction = [&](const kr::data::UnitTypeDefinition& type, UnitAction action) {
        const auto& record = loaded.dat.records.at(type.datRecord);
        for (std::size_t d = 0; d < kr::data::kUnitDirectionCount; ++d) {
            const auto& loop = record.anim(action, static_cast<UnitDirection>(d));
            if (kr::data::stillStep(loop, loaded.table.render.stillFrames[d]) == -1) {
                invisible.push_back(type.key + "/" + std::to_string(static_cast<int>(action)) + "/" +
                                    std::to_string(d));
            }
        }
    };
    for (const auto& type : loaded.table.types) {
        checkAction(type, UnitAction::Walk);
        if (type.key == "fish") {
            for (const auto& stage : loaded.table.render.fishStages) {
                if (stage.action != UnitAction::Walk) {
                    checkAction(type, stage.action);
                }
            }
        }
    }
    const std::vector<std::string> expected{};
    CHECK(invisible == expected);
}
