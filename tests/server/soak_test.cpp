#include <kr/core/logger.hpp>
#include <kr/server/soak.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace {

    class MemorySink final : public kr::core::LogSink {
    public:
        explicit MemorySink(std::vector<std::string>& lines) : m_lines(lines) {}
        void write(std::string_view line) override { m_lines.emplace_back(line); }

    private:
        std::vector<std::string>& m_lines;
    };

    std::vector<std::string> soakLines(const kr::server::SoakOptions& options) {
        std::vector<std::string> lines;
        std::vector<std::unique_ptr<kr::core::LogSink>> sinks;
        sinks.push_back(std::make_unique<MemorySink>(lines));
        kr::core::Logger log(kr::core::LogLevel::Info, std::move(sinks));
        const kr::server::SoakResult result = kr::server::runSoak(options, log);
        REQUIRE(result.ok);
        CHECK(result.tick == options.ticks);
        return lines;
    }

    bool packsBuilt() {
        std::error_code error;
        return fs::is_regular_file(fs::path(KR_GAME_DATA_DIR) / "packs" / "manifest.json", error);
    }

}

TEST_CASE("the server's options keep the defaults and take every flag", "[server]") {
    kr::server::SoakOptions defaults;
    defaults.dataDir = "data";
    defaults.mapPath = "a.map";

    SECTION("no flags keep the defaults") {
        const auto parsed = kr::server::parseOptions({}, defaults);
        REQUIRE(parsed.options);
        CHECK(parsed.options->dataDir == "data");
        CHECK(parsed.options->mapPath == "a.map");
        CHECK(parsed.options->ticks == 12000);
        CHECK(parsed.options->hashEvery == 10);
    }
    SECTION("every flag") {
        const std::array<std::string_view, 13> args{
            "--data-dir",   "d", "--map", "m.map", "--seed",       "42", "--ticks", "300",
            "--hash-every", "5", "--log", "x.log", "--dynamic-fog"};
        const auto parsed = kr::server::parseOptions(args, defaults);
        REQUIRE(parsed.options);
        CHECK(parsed.options->dataDir == "d");
        CHECK(parsed.options->mapPath == "m.map");
        CHECK(parsed.options->seed == 42);
        CHECK(parsed.options->ticks == 300);
        CHECK(parsed.options->hashEvery == 5);
        CHECK(parsed.options->logFile == "x.log");
        CHECK(parsed.options->dynamicFog);
    }
    SECTION("--help") {
        const std::array<std::string_view, 3> help{"--ticks", "5", "--help"};
        const auto parsed = kr::server::parseOptions(help, defaults);
        CHECK(parsed.help);
        CHECK_FALSE(parsed.options);
    }
}

TEST_CASE("the server's options refuse a bad argument", "[server]") {
    const kr::server::SoakOptions defaults;
    const auto refused = [&](std::initializer_list<std::string_view> list) {
        const std::vector<std::string_view> args(list);
        const auto parsed = kr::server::parseOptions(args, defaults);
        return !parsed.options && !parsed.help && !parsed.error.empty();
    };
    CHECK(refused({"--speed", "2"}));
    CHECK(refused({"--ticks"}));
    CHECK(refused({"--ticks", "12x"}));
    CHECK(refused({"--ticks", "-1"}));
    CHECK(refused({"--seed", ""}));
    CHECK(refused({"--hash-every", "0"}));
}

TEST_CASE("a hash line is the tick and 16 lowercase hex digits", "[server]") {
    CHECK(kr::server::hashLineText(10, 0x0123456789abcdefULL) == "tick=10 event=hash hash=0123456789abcdef");
    CHECK(kr::server::hashLineText(12000, 0xa) == "tick=12000 event=hash hash=000000000000000a");
}

// The headless soak through the host on a campaign mission with three AI hands: two runs with the same seed
// write the same log, a hash every 10 ticks.
TEST_CASE("the headless soak logs the same hashes twice", "[server][determinism][kam][slow]") {
    if (std::getenv("KR_KAM_REMAKE_DIR") == nullptr || !packsBuilt()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    kr::server::SoakOptions options;
    options.dataDir = KR_GAME_DATA_DIR;
    options.mapPath = fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "Campaigns" / "The Shattered Kingdom" /
                      "TSK08" / "TSK08.map";
    options.seed = 20261214;
    options.ticks = 3000;

    const std::vector<std::string> first = soakLines(options);
    const std::vector<std::string> second = soakLines(options);
    const auto hashLines = std::ranges::count_if(
        first, [](const std::string& line) { return line.find(" event=hash ") != std::string::npos; });
    CHECK(hashLines == 300);
    CHECK(std::ranges::none_of(first, [](const std::string& line) { return line.starts_with("error:"); }));
    const auto mismatch = std::ranges::mismatch(first, second);
    INFO("first differing line: " << (mismatch.in1 == first.end() ? std::string("none") : *mismatch.in1));
    CHECK(first == second);
}
