#include <kr/data/market_look.hpp>
#include <kr/data/ware_types.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <string>

using kr::data::parseMarketLook;

namespace {
    // A valid file; `wareEntry` replaces the entry of ware 0 when not empty.
    std::string lookJson(const std::string& wareEntry = "") {
        std::string json = R"({"stonePic": 150, "woodPic": 151, "sight": 10, "buildSupply": {"timber": [)";
        const std::string offsets = "[0,0],[0,0],[0,0],[0,0],[0,0],[0,0]";
        json += offsets + R"(], "stone": [)" + offsets + R"(]}, "wareBase": 1724, "wareOffsetX": -93, )";
        json += R"("wareOffsetY": -88, "wares": [)";
        for (std::size_t i = 0; i < 28; ++i) {
            json += i ? "," : "";
            json += i == 0 && !wareEntry.empty()
                        ? wareEntry
                        : R"({"ware": "w)" + std::to_string(i) + R"(", "off": 1, "count": 3})";
        }
        return json + "]}";
    }
}

TEST_CASE("market.json holds the Remake marketplace look in wares.json order", "[data][market]") {
    const auto wares = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    REQUIRE(wares.ok());
    const auto read = kr::data::readMarketLook(KR_HOUSES_ASSETS_DIR "/market.json");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    for (std::size_t id = 0; id < wares.table.types.size(); ++id) {
        REQUIRE(read.look.wares[id].key == wares.table.types[id].key);
    }
    // sprites-houses.md section 3: wine's first stack frame is id 1725 = slot 1724, stone has 36 frames,
    // and a count past the table shows the last frame.
    CHECK(read.look.wareSlot(*wares.table.idOfKey("wine"), 1) == 1724);
    CHECK(read.look.wareSlot(*wares.table.idOfKey("stone"), 99) == 1805); // id 1806, the last of 1771..1806
    CHECK(read.look.wareSlot(*wares.table.idOfKey("wine"), 0) == -1);
    CHECK(read.look.sight == 10); // Remake's override; the marketplace has no houses.dat record
}

TEST_CASE("market.json parser accepts a valid file and rejects a malformed entry", "[data][market]") {
    const auto good = parseMarketLook(lookJson());
    INFO(good.error.toString());
    REQUIRE(good.ok());
    CHECK(good.look.stonePic == 150);
    CHECK(good.look.sight == 10);
    CHECK(good.look.wareSlot(0, 2) == 1724 + 1 + 2 - 1);

    CHECK_FALSE(parseMarketLook(lookJson(R"({"ware": "w0", "off": 1})")).ok()); // no count
    CHECK_FALSE(parseMarketLook(lookJson(R"({"ware": "w0", "off": -1, "count": 3})")).ok());
    CHECK_FALSE(parseMarketLook(lookJson(R"({"ware": "w1", "off": 1, "count": 3})")).ok()); // repeated key
    CHECK_FALSE(parseMarketLook(R"({"stonePic": 150})").ok());
}
