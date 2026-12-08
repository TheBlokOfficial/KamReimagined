#include <kr/data/maturity.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>

using kr::data::MaturityLevel;

TEST_CASE("maturity.json parses levels and treats a missing area as in progress", "[game][maturity]") {
    const auto result =
        kr::data::parseMaturity(R"({"areas": {"campaigns": "open", "loadGame": "inProgress"}})");
    REQUIRE(result.ok());
    CHECK(result.table.campaigns == MaturityLevel::Open);
    CHECK(result.table.loadGame == MaturityLevel::InProgress);
    CHECK(result.table.singleMissions == MaturityLevel::InProgress);
    CHECK(result.table.skirmish == MaturityLevel::InProgress);
}

TEST_CASE("maturity.json rejects an unknown level, area or key", "[game][maturity]") {
    CHECK_FALSE(kr::data::parseMaturity(R"({"areas": {"campaigns": "done"}})").ok());
    CHECK_FALSE(kr::data::parseMaturity(R"({"areas": {"campaings": "open"}})").ok());
    CHECK_FALSE(kr::data::parseMaturity(R"({"areas": {}, "extra": 1})").ok());
    CHECK_FALSE(kr::data::parseMaturity(R"({"areas": {"campaigns": true}})").ok());
    CHECK_FALSE(kr::data::parseMaturity("{}").ok());
}

TEST_CASE("player mode offers only the open areas, developer mode all", "[game][maturity]") {
    kr::data::MaturityTable table;
    table.loadGame = MaturityLevel::Open;

    const auto player = kr::data::areaAccess(table, true);
    CHECK(player.loadGame);
    CHECK_FALSE(player.campaigns);
    CHECK_FALSE(player.singleMissions);
    CHECK_FALSE(player.multiplayer);
    CHECK_FALSE(player.skirmish);
    CHECK(player.anySinglePlayer());

    CHECK_FALSE(kr::data::areaAccess({}, true).anySinglePlayer());

    const auto developer = kr::data::areaAccess({}, false);
    CHECK(developer.campaigns);
    CHECK(developer.skirmish);
    CHECK(developer.anySinglePlayer());
}

TEST_CASE("the shipped maturity.json parses", "[game][maturity]") {
    const auto shipped =
        kr::data::readMaturity(std::filesystem::path(KR_ASSETS_DIR) / "ui" / "maturity.json");
    REQUIRE(shipped.ok());
}
