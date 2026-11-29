// moveToRecycleBin: the file leaves its path and is not deleted for good (the bin content is not checked).

#include <kr/platform/recycle.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>

// Hidden ([.]): it really sends a file to the user's recycle bin, so it runs only on request.
TEST_CASE("moveToRecycleBin takes a file away from its path and refuses a missing one",
          "[.][platform][recycle]") {
    const std::filesystem::path file = std::filesystem::temp_directory_path() / "kr_recycle_test.krsave";
    {
        std::ofstream out(file);
        out << "x";
    }
    REQUIRE(std::filesystem::exists(file));
#ifdef _WIN32
    CHECK(kr::platform::moveToRecycleBin(file));
    CHECK_FALSE(std::filesystem::exists(file));
    CHECK_FALSE(kr::platform::moveToRecycleBin(file));
#else
    CHECK_FALSE(kr::platform::moveToRecycleBin(file));
    CHECK(std::filesystem::exists(file));
    std::filesystem::remove(file);
#endif
}
