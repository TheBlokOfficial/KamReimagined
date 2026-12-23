#include <kr/data/object_groups.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>

using namespace kr::data;

namespace {

    // A whole file whose first group and only row are given.
    std::string fileWith(const std::string& flowers, const std::string& row) {
        std::string groups = flowers;
        for (const char* name : {"mushrooms", "stumps", "deadwood", "stones", "bushes", "cactus", "ruins"}) {
            groups += std::string(R"(,{"name": ")") + name + R"(", "ground": "walkable", "objects": [1]})";
        }
        return R"({"groups": [)" + groups + R"(], "byKind": [)" + row + "]}";
    }

    const std::string kFlowers = R"({"name": "flowers", "ground": "kinds", "kinds": [1], "objects": [22]})";
    const std::string kRow = R"({"kind": 1, "objects": [3]})";

}

TEST_CASE("Object groups reject a bad id, kind or ground", "[data]") {
    REQUIRE(parseObjectGroups(fileWith(kFlowers, kRow), 25).ok());

    for (const char* flowers : {
             R"({"name": "flowers", "ground": "walkable", "objects": [255]})",
             R"({"name": "flowers", "ground": "walkable", "objects": []})",
             R"({"name": "flowers", "ground": "kinds", "kinds": [25], "objects": [22]})",
             R"({"name": "flowers", "ground": "kinds", "objects": [22]})",
             R"({"name": "flowers", "ground": "walkable", "kinds": [1], "objects": [22]})",
             R"({"name": "flowers", "ground": "water", "objects": [22]})",
             R"({"name": "ruins", "ground": "walkable", "objects": [22]})",
         }) {
        INFO(flowers);
        CHECK_FALSE(parseObjectGroups(fileWith(flowers, kRow), 25).ok());
    }
    for (const std::string& row : {std::string(R"({"kind": 25, "objects": [3]})"),
                                   std::string(R"({"kind": 1, "objects": [256]})"), kRow + "," + kRow}) {
        INFO(row);
        CHECK_FALSE(parseObjectGroups(fileWith(kFlowers, row), 25).ok());
    }
}

TEST_CASE("The shipped object groups parse", "[data]") {
    const ObjectGroupsResult result =
        readObjectGroups(std::filesystem::path(KR_OBJECTS_ASSETS_DIR) / "object_groups.json", 25);
    INFO(result.error.toString());
    CHECK(result.ok());
}
