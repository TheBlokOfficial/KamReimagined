// Gives every test process its own system temp directory.
//
// Test runs from several checkouts, and the cases of one run, execute at the same time against one shared
// %TEMP%. Tests that name files there with fixed names would delete or overwrite each other's files mid-test.
// This listener points the temp variables at a fresh directory with a random name before the first case and
// removes it after the last, so std::filesystem::temp_directory_path() is private to the process and fixed
// names inside it cannot collide.

#include <catch2/catch_test_case_info.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>

#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>

namespace {

    namespace fs = std::filesystem;

    void setEnv(const char* name, const std::string& value) {
#ifdef _WIN32
        _putenv_s(name, value.c_str());
#else
        setenv(name, value.c_str(), 1);
#endif
    }

    class UniqueTempDirListener : public Catch::EventListenerBase {
    public:
        using Catch::EventListenerBase::EventListenerBase;

        void testRunStarting(const Catch::TestRunInfo&) override {
            std::error_code error;
            const fs::path base = fs::temp_directory_path(error);
            if (error) {
                return;
            }
            std::random_device random;
            const fs::path dir = base / ("kr_test_" + std::to_string(random()) + std::to_string(random()));
            if (!fs::create_directories(dir, error) || error) {
                return;
            }
            m_dir = dir;
            // Windows reads TMP/TEMP, POSIX reads TMPDIR; setting all keeps temp_directory_path() consistent.
            setEnv("TMP", dir.string());
            setEnv("TEMP", dir.string());
            setEnv("TMPDIR", dir.string());
        }

        void testRunEnded(const Catch::TestRunStats&) override {
            if (m_dir.empty()) {
                return;
            }
            std::error_code ignored;
            fs::remove_all(m_dir, ignored);
        }

    private:
        fs::path m_dir;
    };

}

CATCH_REGISTER_LISTENER(UniqueTempDirListener)
