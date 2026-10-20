#include <kr/data/unit_dat.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <set>
#include <span>
#include <string>

namespace fs = std::filesystem;

using kr::data::AnimLoop;
using kr::data::kUnitActionCount;
using kr::data::UnitAction;
using kr::data::UnitDatRecord;
using kr::data::UnitDirectionLoops;

namespace {

    constexpr int kUnitsRxxSprites = 9270; // highest sprite number in Units.rxx

    // What a set of loops references. A loop counts as an animation the way KaM Remake's exporter decides it:
    // count > 0 and Step[0] != -1; the file marks a missing animation with count 1 and Step[0] == -1.
    struct LoopSummary {
        int animations = 0;
        int placeholders = 0;  // count > 0 but Step[0] == -1
        int holes = 0;         // Step[k] == -1 with 0 < k < count inside an animation
        int otherNegative = 0; // Step[k] < -1 inside an animation
        std::set<int> sprites; // sprite numbers (step + 1)

        void add(const AnimLoop& loop) {
            if (loop.count == 0) {
                return;
            }
            if (loop.steps[0] == -1) {
                ++placeholders;
                return;
            }
            ++animations;
            for (std::size_t k = 0; k < loop.count; ++k) {
                const int step = loop.steps[k];
                if (step == -1) {
                    ++holes;
                } else if (step < -1) {
                    ++otherNegative;
                } else {
                    sprites.insert(step + 1);
                }
            }
        }

        void add(const UnitDirectionLoops& loops) {
            for (const auto& loop : loops) {
                add(loop);
            }
        }

        [[nodiscard]] std::string range() const {
            if (sprites.empty()) {
                return "-";
            }
            return std::to_string(*sprites.begin()) + ".." + std::to_string(*sprites.rbegin()) + " (" +
                   std::to_string(sprites.size()) + " ids)";
        }

        [[nodiscard]] std::string str() const {
            return std::to_string(animations) + " anims, " + std::to_string(placeholders) +
                   " placeholders, sprites " + range() + ", holes " + std::to_string(holes) +
                   ", other negative " + std::to_string(otherNegative);
        }
    };

    LoopSummary summarize(std::span<const UnitDirectionLoops> loops) {
        LoopSummary summary;
        for (const auto& action : loops) {
            summary.add(action);
        }
        return summary;
    }

    const UnitDirectionLoops& loopsOf(const UnitDatRecord& record, UnitAction action) {
        return record.anims[static_cast<std::size_t>(action)];
    }

    // Every sprite a loop references (within count) must exist in Units.rxx.
    void checkSpriteRange(const AnimLoop& loop) {
        for (std::size_t k = 0; k < loop.count; ++k) {
            if (loop.steps[k] != -1) {
                CHECK(loop.steps[k] + 1 <= kUnitsRxxSprites);
            }
        }
    }

}

// Opt-in: runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation. Besides the assertions it
// prints the answers to sprites-units.md §9 (items 2, 4-7) and the stats table, so they can be read off the
// test log.
TEST_CASE("KaM Remake unit.dat parses and its tables are in range", "[data][units][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const fs::path path = fs::path(dir) / "data" / "defines" / "unit.dat";
    CHECK(fs::file_size(path) == kr::data::kUnitDatFileBytes);
    const auto dat = kr::data::readUnitDat(path);
    INFO(dat.message);
    REQUIRE(dat.ok());
    const auto& file = dat.file;
    REQUIRE(file.records.size() == kr::data::kUnitDatRecordCount);

    for (const auto& ware : file.serfCarry) {
        for (const auto& loop : ware) {
            checkSpriteRange(loop);
        }
    }
    for (const auto& record : file.records) {
        for (const auto& action : record.anims) {
            for (const auto& loop : action) {
                checkSpriteRange(loop);
            }
        }
    }

    std::ostream& out = std::cout;
    out << "\n[unit.dat] stats: slot hitPoints attack attackHorse defence speed sight canWalkOut x4 x7 x9 "
           "x10 x11\n";
    for (std::size_t slot = 0; slot < file.records.size(); ++slot) {
        const auto& s = file.records[slot].stats;
        out << "  " << slot << ": " << s.hitPoints << ' ' << s.attack << ' ' << s.attackHorse << ' '
            << s.defence << ' ' << s.speed << ' ' << s.sight << ' ' << s.canWalkOut << ' ' << s.x4 << ' '
            << s.x7 << ' ' << int{s.x9} << ' ' << int{s.x10} << ' ' << s.x11 << '\n';
    }

    // §9.5 and §9.6: whole records, including the slots KaM Remake skips.
    out << "[unit.dat] per slot: walk counts N..NW | walk sprites | whole record\n";
    for (std::size_t slot = 0; slot < file.records.size(); ++slot) {
        const auto& record = file.records[slot];
        out << "  " << slot << ':';
        for (const auto& loop : loopsOf(record, UnitAction::Walk)) {
            out << ' ' << loop.count;
        }
        out << " | " << summarize({&loopsOf(record, UnitAction::Walk), 1}).range() << " | "
            << summarize(record.anims).str() << '\n';
    }
    for (const std::size_t slot :
         {std::size_t{28}, std::size_t{29}, std::size_t{38}, std::size_t{39}, std::size_t{40}}) {
        out << "[unit.dat] slot " << slot << " by action:";
        for (std::size_t action = 0; action < kUnitActionCount; ++action) {
            const auto summary = summarize({&file.records[slot].anims[action], 1});
            if (summary.animations > 0) {
                out << ' ' << action << '=' << file.records[slot].anims[action][0].count << "x"
                    << summary.range();
            }
        }
        out << '\n';
    }

    // §9.2: the spare actions.
    for (const UnitAction action : {UnitAction::WorkEnd, UnitAction::Unknown}) {
        out << "[unit.dat] action " << static_cast<int>(action) << " animations per slot:";
        for (std::size_t slot = 0; slot < file.records.size(); ++slot) {
            const auto summary = summarize({&loopsOf(file.records[slot], action), 1});
            if (summary.animations > 0 || summary.holes > 0) {
                out << ' ' << slot << "(" << summary.str() << ")";
            }
        }
        out << '\n';
    }

    // §9.4: serf carry counts against serf walk.
    std::set<int> carryCounts;
    for (const auto& ware : file.serfCarry) {
        for (const auto& loop : ware) {
            carryCounts.insert(loop.count);
        }
    }
    out << "[unit.dat] serf carry counts:";
    for (const int count : carryCounts) {
        out << ' ' << count;
    }
    out << " | carry total: " << summarize(file.serfCarry).str() << '\n';

    // §9.7: does eat use the same sprites in all eight directions?
    out << "[unit.dat] eat:";
    for (std::size_t slot = 0; slot < file.records.size(); ++slot) {
        const auto& eat = loopsOf(file.records[slot], UnitAction::Eat);
        const auto summary = summarize({&eat, 1});
        if (summary.animations == 0) {
            continue;
        }
        const bool same =
            std::all_of(eat.begin(), eat.end(), [&](const AnimLoop& loop) { return loop == eat[0]; });
        out << ' ' << slot << "(count " << eat[0].count << ", " << summary.range()
            << (same ? ", same" : ", differs") << ", N first ids " << eat[0].steps[0] + 1 << ','
            << eat[0].steps[1] + 1 << ',' << eat[0].steps[2] + 1 << ")";
    }
    out << '\n';
}
