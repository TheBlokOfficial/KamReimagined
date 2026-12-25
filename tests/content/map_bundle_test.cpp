#include <kr/content/map_bundle.hpp>
#include <kr/data/json.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

    namespace fs = std::filesystem;
    using kr::content::MapBundle;
    using kr::content::MapFileKind;
    using kr::content::MapInstallError;

    const std::vector<kr::data::TileDefinition> kTiles(300);

    template <class Result> Result checked(Result result) {
        INFO(result.error.toString());
        REQUIRE(result.ok());
        return result;
    }

    const kr::content::KrMapRules& rules() {
        static const auto houses = checked(kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json"));
        static const auto units = checked(kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json"));
        static const auto wares = checked(kr::data::readWares(KR_ASSETS_DIR "/wares/wares.json"));
        static const auto objects =
            checked(kr::data::readMapObjectRules(KR_OBJECTS_ASSETS_DIR "/map_objects.json"));
        static const kr::content::KrMapRules result{.tiles = kTiles,
                                                    .houses = houses.table,
                                                    .units = units.table,
                                                    .wares = wares.table,
                                                    .fieldStages = objects.table.fields,
                                                    .playerColors = {}};
        return result;
    }

    fs::path freshDir(const char* name) {
        const fs::path dir = fs::temp_directory_path() / name;
        fs::remove_all(dir);
        fs::create_directories(dir);
        return dir;
    }

    void write(const fs::path& path, const std::string& text) {
        fs::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary) << text;
    }

    std::string read(const fs::path& path) {
        const auto text = kr::data::readTextFile(path);
        REQUIRE(text);
        return *text;
    }

    // A KaM-format .map of 2 x 2 tiles (23 bytes each) and an empty resource footer (22 bytes), all zero.
    std::string mapBytes() {
        std::string bytes(8 + 4 * 23 + 22, '\0');
        bytes[0] = 2;
        bytes[4] = 2;
        return bytes;
    }

    kr::content::MapEntry remakeMap(const fs::path& root) {
        const fs::path folder = root / "Duel";
        write(folder / "Duel.map", mapBytes());
        write(folder / "Duel.dat", "!SET_MAX_PLAYER 2\n");
        write(folder / "Duel.eng.libx", "MaxID:0\n");
        write(folder / "Duel.script", "begin end.");
        kr::content::MapEntry entry;
        entry.name = "Duel";
        entry.mapPath = folder / "Duel.map";
        return entry;
    }

    // The bundle of `map` as the receiver reads it.
    MapBundle bundleOf(const kr::content::MapEntry& map) {
        const auto raw = kr::content::packMapBundle(map);
        REQUIRE(raw);
        auto bundle = kr::content::unpackMapBundle(*raw);
        REQUIRE(bundle);
        return *bundle;
    }

}

TEST_CASE("A map of either format installs with the hash it was sent with", "[content][maps]") {
    const fs::path root = freshDir("kr_map_bundle_test");

    const kr::content::MapEntry remake = remakeMap(root / "source");
    const std::uint32_t remakeHash = *kr::content::mapContentHash(remake);
    const MapBundle sent = bundleOf(remake);
    CHECK(sent.size() == 3); // no script
    const auto first = kr::content::installMapBundle(sent, root / "dl", "Duel", remakeHash, rules());
    REQUIRE(first.error == MapInstallError::None);
    CHECK(first.folder == kr::content::downloadedMapName("Duel", remakeHash));
    kr::content::MapEntry installed;
    installed.name = first.folder;
    installed.mapPath = root / "dl" / first.folder / (first.folder + ".map");
    CHECK(kr::content::mapContentHash(installed) == remakeHash);
    CHECK(fs::exists(root / "dl" / first.folder / (first.folder + ".eng.libx")));
    CHECK_FALSE(fs::exists(root / "dl" / ".incoming"));

    kr::content::MapDocument document{.map = {.terrain = kr::sim::Terrain(32, 32),
                                              .look = {},
                                              .houses = {},
                                              .playerColors = {},
                                              .units = {},
                                              .groups = {},
                                              .groupOrders = {},
                                              .alliances = {},
                                              .houseLocks = {},
                                              .fields = {}}};
    document.meta.locations = {{.human = true}};
    REQUIRE(kr::content::writeKrMap(root / "source" / "Own", "Own", document, rules()).empty());
    kr::content::MapEntry own;
    own.name = "Own";
    own.mapPath = root / "source" / "Own" / "Own.krmap";
    const std::uint32_t ownHash = *kr::content::mapContentHash(own);
    const auto second = kr::content::installMapBundle(bundleOf(own), root / "dl", "Own", ownHash, rules());
    REQUIRE(second.error == MapInstallError::None);
    installed.name = second.folder;
    installed.mapPath = root / "dl" / second.folder / (second.folder + ".krmap");
    CHECK(kr::content::mapContentHash(installed) == ownHash);
    fs::remove_all(root);
}

TEST_CASE("A bundle that is not a whole map of known files is refused", "[content][maps]") {
    const fs::path root = freshDir("kr_map_bundle_refusal_test");
    const auto raw = *kr::content::packMapBundle(remakeMap(root / "source"));
    REQUIRE(kr::content::unpackMapBundle(raw));

    const auto refused = [](std::vector<std::byte> bytes) {
        return !kr::content::unpackMapBundle(bytes).has_value();
    };
    CHECK(refused({raw.begin(), raw.end() - 1})); // truncated
    auto bytes = raw;
    bytes.push_back(std::byte{0});
    CHECK(refused(bytes)); // trailing
    bytes = raw;
    bytes[0] = std::byte{41}; // too many files
    CHECK(refused(bytes));
    bytes = raw;
    bytes[1] = std::byte{6}; // no such kind
    CHECK(refused(bytes));
    bytes = raw;
    bytes[2] = std::byte{'.'}; // a language on a file that has none
    CHECK(refused(bytes));
    bytes = raw;
    bytes[8] = std::byte{0x7F}; // a size far above the file's limit
    CHECK(refused(bytes));
    fs::remove_all(root);
}

TEST_CASE("Installation refuses a bad key or hash and never overwrites a folder", "[content][maps]") {
    const fs::path root = freshDir("kr_map_bundle_install_test");
    const kr::content::MapEntry map = remakeMap(root / "source");
    const std::uint32_t hash = *kr::content::mapContentHash(map);
    const MapBundle bundle = bundleOf(map);
    const auto install = [&](const std::string& key, std::uint32_t asked) {
        return kr::content::installMapBundle(bundle, root / "dl", key, asked, rules()).error;
    };

    for (const char* key : {"", "..", ".hidden", "a/b", "a\\b", "C:x", "con", "\xFF"}) {
        CHECK(install(key, hash) != MapInstallError::None);
    }
    CHECK(install("Duel", hash + 1) == MapInstallError::HashMismatch);
    const std::string name = kr::content::downloadedMapName("Duel", hash);
    CHECK_FALSE(fs::exists(root / "dl" / name));
    CHECK_FALSE(fs::exists(root / "dl" / ".incoming"));

    // A folder of the same name edited by hand is kept beside the new one.
    write(root / "dl" / name / (name + ".map"), "mine");
    REQUIRE(install("Duel", hash) == MapInstallError::None);
    CHECK(read(root / "dl" / (name + ".old") / (name + ".map")) == "mine");
    CHECK(read(root / "dl" / name / (name + ".map")) == mapBytes());
    fs::remove_all(root);
}
