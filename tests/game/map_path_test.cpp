#include "map_path.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>

namespace {

    namespace fs = std::filesystem;

    const fs::path kBase = fs::absolute(fs::temp_directory_path() / "kr_map_path_test");

    kr::game::MapRoots roots() {
        return {.maps = kBase / "Maps",
                .mapsMp = kBase / "MapsMP",
                .campaigns = kBase / "Campaigns",
                .mapsDl = kBase / "MapsDL"};
    }

    std::string under(const char* folder, const char* rest) {
        return (kBase / folder / rest).string();
    }

}

TEST_CASE("map paths round trip through every prefix", "[game][save]") {
    using kr::game::resolveMapPath;
    using kr::game::storeMapPath;

    CHECK(storeMapPath(under("Maps", "a/a.map"), roots()) == "maps:a/a.map");
    CHECK(storeMapPath(under("MapsMP", "b/b.map"), roots()) == "mapsmp:b/b.map");
    CHECK(storeMapPath(under("Campaigns", "c/c1.map"), roots()) == "campaigns:c/c1.map");
    CHECK(storeMapPath(under("MapsDL", "d/d.map"), roots()) == "mapsdl:d/d.map");
    for (const char* stored : {"maps:a/a.map", "mapsmp:b/b.map", "campaigns:c/c1.map", "mapsdl:d/d.map"}) {
        const auto resolved = resolveMapPath(stored, roots());
        REQUIRE(resolved.has_value());
        CHECK(storeMapPath(*resolved, roots()) == stored);
    }
    CHECK(*resolveMapPath("maps:a/a.map", roots()) == (kBase / "Maps" / "a" / "a.map").string());
}

TEST_CASE("map paths: a root is not a prefix of a longer sibling name, outside paths stay as given",
          "[game][save]") {
    using kr::game::resolveMapPath;
    using kr::game::storeMapPath;

    const kr::game::MapRoots same{
        .maps = kBase / "Maps", .mapsMp = kBase / "Maps2", .campaigns = kBase / "C", .mapsDl = kBase / "D"};
    CHECK(storeMapPath((kBase / "Maps2" / "x.map").string(), same) == "mapsmp:x.map");

    const std::string outside = (kBase / "Other" / "x.map").string();
    CHECK(storeMapPath(outside, roots()) == outside);
    CHECK(storeMapPath("", roots()).empty());
    CHECK(*resolveMapPath(outside, roots()) == outside);
    CHECK(storeMapPath(under("Maps", ""), roots()) == under("Maps", "")); // the folder itself is no map file
}

#ifdef _WIN32
TEST_CASE("map paths: a root written in another case still matches on Windows", "[game][save]") {
    const kr::game::MapRoots lower{
        .maps = kBase / "maps", .mapsMp = kBase / "mapsmp", .campaigns = kBase / "c", .mapsDl = kBase / "d"};
    CHECK(kr::game::storeMapPath(under("MAPS", "a/a.map"), lower) == "maps:a/a.map");
}
#endif

TEST_CASE("map paths: a prefix cannot reach outside its folder", "[game][save]") {
    using kr::game::resolveMapPath;

    CHECK_FALSE(resolveMapPath("maps:../Other/x.map", roots()).has_value());
    CHECK_FALSE(resolveMapPath("maps:a/../../x.map", roots()).has_value());
    CHECK_FALSE(resolveMapPath("campaigns:..", roots()).has_value());
    CHECK_FALSE(resolveMapPath("maps:", roots()).has_value());
    CHECK_FALSE(resolveMapPath("maps:.", roots()).has_value());
    CHECK_FALSE(resolveMapPath("mapsmp:/etc/x.map", roots()).has_value());
    CHECK_FALSE(resolveMapPath("maps:C:/x.map", roots()).has_value());
    CHECK_FALSE(resolveMapPath("maps:C:x.map", roots()).has_value());
    CHECK(resolveMapPath("maps:a/../b/x.map", roots()).has_value()); // stays inside
}
