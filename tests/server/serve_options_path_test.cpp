#include <kr/server/serve_options.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>

namespace {

    namespace fs = std::filesystem;
    using namespace kr;

    // A CJK character, outside every single-byte Windows ANSI code page, and its UTF-8 spelling.
    const fs::path kWide = fs::path(L"\u4E2D\u6587");
    constexpr const char* kUtf8 = "\xE4\xB8\xAD\xE6\x96\x87";

    bool contains(const std::string& text, const std::string& part) {
        return text.find(part) != std::string::npos;
    }

}

// The server logs its config path and writes its directories into the config file it creates; a server
// unpacked into a folder named in another script must still start and read its own file back.
TEST_CASE("a path outside the ANSI code page converts to UTF-8 and survives the serve config file",
          "[server]") {
    std::string narrow;
    REQUIRE_NOTHROW(narrow = (fs::path("server") / kWide / "server.cfg").string());
    CHECK(contains(narrow, kUtf8));

    server::ServeOptions options;
    options.dataDir = fs::path("srv") / kWide / "data";
    options.mapsDir = kWide / fs::path("MapsMP");
    options.logFile = kWide / fs::path("server.log");
    std::string text;
    REQUIRE_NOTHROW(text = server::serveConfigText(options));
    CHECK(contains(text, kUtf8));
    const server::ParsedServeOptions back = server::applyServeConfig(text, {});
    REQUIRE(back.options);
    CHECK(back.options->dataDir == options.dataDir);
    CHECK(back.options->mapsDir == options.mapsDir);
    CHECK(back.options->logFile == options.logFile);

    // A missing config file under such a folder is an error naming it, not an exception.
    server::ParsedServeOptions missing;
    REQUIRE_NOTHROW(missing = server::loadServeConfig(fs::temp_directory_path() / kWide / "none.cfg", {}));
    CHECK_FALSE(missing.options);
    CHECK(contains(missing.error, kUtf8));
}
