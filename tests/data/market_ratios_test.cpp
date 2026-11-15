#include <kr/data/market_ratios.hpp>
#include <kr/data/ware_types.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <string>

using kr::data::parseMarketRatios;

namespace {
    // A valid table: every entry 1/1 unless `cell` replaces entry [row][col]; `wareCount` rows and columns.
    std::string ratiosJson(std::size_t wareCount = 28, std::size_t row = 99, std::size_t col = 99,
                           const std::string& cell = "") {
        std::string json = R"({"wares": [)";
        for (std::size_t i = 0; i < 28; ++i) {
            json += (i ? ", " : "") + std::string("\"w") + std::to_string(i) + "\"";
        }
        json += R"(], "ratios": [)";
        for (std::size_t r = 0; r < wareCount; ++r) {
            json += (r ? "," : "") + std::string("[");
            for (std::size_t c = 0; c < wareCount; ++c) {
                json += (c ? "," : "") + (r == row && c == col ? cell : std::string("[1,1]"));
            }
            json += "]";
        }
        return json + R"(], "nearTies": []})";
    }
}

TEST_CASE("market_ratios.json holds the hand-computed Remake trade ratios", "[data][market]") {
    const auto wares = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    REQUIRE(wares.ok());
    const auto read = kr::data::readMarketRatios(KR_WARES_ASSETS_DIR "/market_ratios.json");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& table = read.table;
    for (std::size_t id = 0; id < wares.table.types.size(); ++id) {
        REQUIRE(table.wareKeys[id] == wares.table.types[id].key);
    }
    const auto at = [&](const char* from, const char* to) {
        return table.ratio(*wares.table.idOfKey(from), *wares.table.idOfKey(to));
    };

    // economy-g5-market.md section 1.1 examples.
    CHECK((at("stone", "timber").from == 6 && at("stone", "timber").to == 1));
    CHECK((at("timber", "stone").from == 1 && at("timber", "stone").to == 1));
    CHECK((at("gold", "iron").from == 4 && at("gold", "iron").to == 1));
    CHECK((at("iron", "gold").from == 1 && at("iron", "gold").to == 1));
    CHECK((at("bread", "sword").from == 8 && at("bread", "sword").to == 1));
    CHECK((at("sword", "bread").from == 1 && at("sword", "bread").to == 2));
    CHECK((at("stone", "gold_ore").from == 8 && at("stone", "gold_ore").to == 1));
    CHECK((at("timber", "gold_ore").from == 3 && at("timber", "gold_ore").to == 1));
    // The Trunk rule (r15472) and the r16020 changes to gold ore.
    CHECK(at("trunk", "gold_ore").from == 3);
    CHECK(at("pig", "gold_ore").from == 1);
    CHECK(at("skin", "gold_ore").from == 1);
    CHECK(at("wooden_shield", "gold_ore").from == 2);
}

TEST_CASE("the market ratio loader rejects malformed tables", "[data][market]") {
    CHECK(parseMarketRatios(ratiosJson()).ok());
    CHECK_FALSE(parseMarketRatios(ratiosJson(27)).ok());
    CHECK_FALSE(parseMarketRatios(ratiosJson(28, 3, 4, "[0,1]")).ok());
    CHECK_FALSE(parseMarketRatios(ratiosJson(28, 3, 4, "[2,3]")).ok());
    CHECK_FALSE(parseMarketRatios(ratiosJson(28, 3, 3, "[2,1]")).ok());
    CHECK_FALSE(parseMarketRatios(ratiosJson(28, 3, 4, "[256,1]")).ok());
}
