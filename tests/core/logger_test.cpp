#include <kr/core/logger.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

using namespace kr::core;

namespace {

    // Collects lines into a vector owned by the test, so they can be read after the Logger takes the sink.
    class MemorySink final : public LogSink {
    public:
        explicit MemorySink(std::vector<std::string>& lines) : m_lines(lines) {}

        void write(std::string_view line) override { m_lines.emplace_back(line); }

    private:
        std::vector<std::string>& m_lines;
    };

    std::vector<std::unique_ptr<LogSink>> oneSink(std::vector<std::string>& lines) {
        std::vector<std::unique_ptr<LogSink>> sinks;
        sinks.push_back(std::make_unique<MemorySink>(lines));
        return sinks;
    }

}

TEST_CASE("Logger drops lines below the minimum level and prefixes the rest", "[core][logger]") {
    std::vector<std::string> lines;
    Logger logger(LogLevel::Warning, oneSink(lines));
    logger.log(LogLevel::Debug, "debug {}", 1);
    logger.log(LogLevel::Info, "info {}", 2);
    logger.log(LogLevel::Warning, "cannot write {}", "x");
    logger.log(LogLevel::Error, "broken");
    REQUIRE(lines == std::vector<std::string>{"warning: cannot write x", "error: broken"});
}

TEST_CASE("Logger keeps lines whole when several threads log", "[core][logger]") {
    constexpr int kPerThread = 1000;
    std::vector<std::string> lines;
    Logger logger(LogLevel::Info, oneSink(lines));
    auto work = [&logger](int id) {
        for (int i = 0; i < kPerThread; ++i) {
            logger.log(LogLevel::Info, "thread {} line {}", id, i);
        }
    };
    {
        std::jthread a(work, 0);
        std::jthread b(work, 1);
    }
    REQUIRE(lines.size() == 2 * kPerThread);
    std::vector<int> next(2, 0);
    for (const std::string& line : lines) {
        const int id = line == "info: thread 0 line " + std::to_string(next[0]) ? 0 : 1;
        REQUIRE(line == "info: thread " + std::to_string(id) + " line " + std::to_string(next[id]));
        ++next[id];
    }
    REQUIRE(next[0] == kPerThread);
    REQUIRE(next[1] == kPerThread);
}

TEST_CASE("File sink flushes each line and truncates per run", "[core][logger]") {
    const auto path = std::filesystem::temp_directory_path() / "kr_logger_test.log";
    auto readAll = [&path] {
        std::ifstream in(path);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    {
        std::vector<std::unique_ptr<LogSink>> sinks;
        sinks.push_back(fileSink(path));
        REQUIRE(sinks.back() != nullptr);
        Logger logger(LogLevel::Info, std::move(sinks));
        logger.log(LogLevel::Info, "first");
        REQUIRE(readAll() == "info: first\n"); // on disk while the sink is still open
    }
    {
        std::vector<std::unique_ptr<LogSink>> sinks;
        sinks.push_back(fileSink(path));
        Logger logger(LogLevel::Info, std::move(sinks));
        logger.log(LogLevel::Error, "second");
    }
    REQUIRE(readAll() == "error: second\n");
    std::filesystem::remove(path);
    REQUIRE(fileSink(std::filesystem::temp_directory_path() / "kr_no_such_dir" / "x.log") == nullptr);
}
