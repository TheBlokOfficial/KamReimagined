// speech_locale.hpp has no public header.
#include "speech_locale.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>
#include <vector>

TEST_CASE("the speech folder follows the language chain", "[game][audio]") {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "kr_speech_locale_test";
    fs::remove_all(root);
    fs::create_directories(root / "eng");
    fs::create_directories(root / "pol");

    const auto pick = [&](const std::vector<std::string>& chain) {
        return kr::game::speechFolder(root, chain);
    };
    CHECK(pick({"pol", "eng"}) == root / "pol");
    CHECK(pick({"dut", "eng"}) == root / "eng");
    CHECK(pick({"svk", "dut"}).empty());
    CHECK(pick({}).empty());

    fs::remove_all(root);
}
