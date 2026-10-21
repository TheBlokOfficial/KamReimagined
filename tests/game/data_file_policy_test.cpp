#include <kr/game/data_file_policy.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>

using kr::game::classifyDataFile;
using kr::game::DataFileState;

TEST_CASE("a data file that parsed is loaded", "[game][data]") {
    CHECK(classifyDataFile("does/not/matter.json", true) == DataFileState::Loaded);
}

TEST_CASE("an absent data file is missing, not invalid", "[game][data]") {
    const auto path = std::filesystem::temp_directory_path() / "kr_data_file_policy_absent.json";
    std::filesystem::remove(path);
    CHECK(classifyDataFile(path, false) == DataFileState::Missing);
}

TEST_CASE("a present data file that failed to parse is invalid", "[game][data]") {
    const auto path = std::filesystem::temp_directory_path() / "kr_data_file_policy_broken.json";
    {
        std::ofstream out(path, std::ios::binary);
        out << "{ not json";
    }
    CHECK(classifyDataFile(path, false) == DataFileState::Invalid);
    std::filesystem::remove(path);
}
