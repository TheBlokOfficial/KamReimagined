// loadLocalizedTexts: the text lookup order of KaM Remake (docs/research/kam-remake/gui-texts.md Q2):
// chosen language, its fallback from locales.txt, English, then the visible error text. Synthetic
// data directories, plus one opt-in test on the real installation (KR_KAM_REMAKE_DIR).

#include <kr/data/localized_texts.hpp>

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

using kr::data::loadLocalizedTexts;
using kr::data::LocalizedTextsError;

namespace {

    constexpr std::string_view kBom = "\xEF\xBB\xBF";

    // A data directory with locales.txt and text/text.<code>.libx, removed again on destruction.
    class DataDir {
    public:
        DataDir() {
            // ctest runs every test case in its own process, so std::rand() (never seeded) and the counter
            // alone give all of them the same directory; random_device keeps parallel runs apart.
            static std::atomic<int> counter{0};
            m_path = fs::temp_directory_path() / ("kr_localized_texts_" + std::to_string(counter++) + "_" +
                                                  std::to_string(std::random_device{}()));
            fs::create_directories(m_path / "text");
        }
        ~DataDir() {
            std::error_code ignored;
            fs::remove_all(m_path, ignored);
        }
        DataDir(const DataDir&) = delete;
        DataDir& operator=(const DataDir&) = delete;

        void write(const std::string& relative, std::string_view content) const {
            std::ofstream(m_path / relative, std::ios::binary) << content;
        }
        void writeLibx(const std::string& code, std::string_view content) const {
            write("text/text." + code + ".libx", content);
        }
        const fs::path& path() const { return m_path; }

    private:
        fs::path m_path;
    };

    constexpr std::string_view kLocales =
        "// Code, Title, Codepage, FullFonts, FlagSpriteID, Fallback, Credit\n"
        "eng, English, 1252, 0, 45, , \n"
        "pol, Polish, 1250, 0, 47, , Tiank\n"
        "cze, Czech, 1250, 0, 49, svk, A\n"
        "svk, Slovak, 1250, 0, 50, cze, B\n";

}

TEST_CASE("loadLocalizedTexts falls back from the chosen language to English", "[data][libx]") {
    const DataDir dir;
    dir.write("locales.txt", kLocales);
    dir.writeLibx("eng", std::string(kBom) + "1:Serf\n2:Only English\n3:English three\n");
    dir.writeLibx("pol", std::string(kBom) + "1:Pomocnik\n3:\n");

    const auto result = loadLocalizedTexts(dir.path(), "pol");
    REQUIRE(result.ok());
    CHECK(result.texts.text(1) == "Pomocnik");
    CHECK(result.texts.text(2) == "Only English");  // absent in pol
    CHECK(result.texts.text(3) == "English three"); // empty in pol
    CHECK(result.texts.text(4) == "~~~String 4 out of range!~~~");
    CHECK(result.texts.find(4) == nullptr);
}

TEST_CASE("loadLocalizedTexts reads the language fallback from locales.txt", "[data][libx]") {
    const DataDir dir;
    dir.write("locales.txt", kLocales);
    dir.writeLibx("eng", "1:English one\n2:English two\n3:English three\n");
    dir.writeLibx("svk", "1:Slovak one\n2:Slovak two\n");
    dir.writeLibx("cze", "1:Czech one\n");

    const auto cze = loadLocalizedTexts(dir.path(), "cze");
    REQUIRE(cze.ok());
    CHECK(cze.texts.text(1) == "Czech one");
    CHECK(cze.texts.text(2) == "Slovak two"); // the fallback goes before English
    CHECK(cze.texts.text(3) == "English three");

    // Polish has no fallback entry: svk must not leak into its chain.
    dir.writeLibx("pol", "1:Polish one\n");
    const auto pol = loadLocalizedTexts(dir.path(), "pol");
    REQUIRE(pol.ok());
    CHECK(pol.texts.text(2) == "English two");
}

TEST_CASE("loadLocalizedTexts names the file or language it fails on", "[data][libx]") {
    const DataDir dir;

    SECTION("no locales.txt") {
        CHECK(loadLocalizedTexts(dir.path(), "eng").error == LocalizedTextsError::CannotReadLocales);
    }
    SECTION("language not listed") {
        dir.write("locales.txt", kLocales);
        dir.writeLibx("eng", "1:x\n");
        const auto result = loadLocalizedTexts(dir.path(), "vie");
        CHECK(result.error == LocalizedTextsError::UnknownLanguage);
        CHECK(result.detail == "vie");
    }
    SECTION("library of the chosen language missing") {
        dir.write("locales.txt", kLocales);
        dir.writeLibx("eng", "1:x\n");
        const auto result = loadLocalizedTexts(dir.path(), "pol"); // no Polish file
        CHECK(result.error == LocalizedTextsError::CannotReadLibrary);
        CHECK_FALSE(result.detail.empty());
    }
}

TEST_CASE("loadLocalizedTexts skips missing files of the later languages", "[data][libx]") {
    const DataDir dir;
    dir.write("locales.txt", kLocales);
    dir.writeLibx("pol", "1:Polish one\n");

    const auto pol = loadLocalizedTexts(dir.path(), "pol"); // no English file
    REQUIRE(pol.ok());
    CHECK(pol.texts.text(1) == "Polish one");
    CHECK(pol.texts.find(2) == nullptr);

    dir.writeLibx("cze", "1:Czech one\n"); // svk and English files absent
    const auto cze = loadLocalizedTexts(dir.path(), "cze");
    REQUIRE(cze.ok());
    CHECK(cze.texts.text(1) == "Czech one");
}

TEST_CASE("KaM Remake serf unit name is text 58 in Polish and English", "[data][libx][kam-remake]") {
    const char* root = std::getenv("KR_KAM_REMAKE_DIR");
    if (root == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const fs::path dataDir = fs::path(root) / "data";

    const auto pol = loadLocalizedTexts(dataDir, "pol");
    REQUIRE(pol.ok());
    CHECK(pol.texts.text(58) == "Pomocnik");
    CHECK(pol.texts.text(72) == "Żołdak");

    const auto eng = loadLocalizedTexts(dataDir, "eng");
    REQUIRE(eng.ok());
    CHECK(eng.texts.text(58) == "Serf");
}

TEST_CASE("loadMapTexts resolves a mission text over the language chain", "[data][libx][kam-remake]") {
    const char* root = std::getenv("KR_KAM_REMAKE_DIR");
    if (root == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const fs::path folder = fs::path(root) / "Campaigns" / "The Shattered Kingdom" / "TSK04";
    const std::vector<std::string> chain{"zzz", "eng"}; // no file for the first code: eng answers
    const kr::data::LocalizedTexts texts = kr::data::loadMapTexts(folder, "TSK04", chain);
    CHECK(texts.text(0).starts_with("Thou hast made good progress"));
}

TEST_CASE("LocalizedTexts::text(id, arg) fills the first %s", "[data][libx]") {
    std::vector<kr::data::TextLibrary> chain;
    chain.push_back(kr::data::parseLibx("630:Error in %s|and %s\n631:No argument\n"));
    const kr::data::LocalizedTexts texts(std::move(chain));
    CHECK(texts.text(630, "map.dat") == "Error in map.dat|and %s");
    CHECK(texts.text(631, "map.dat") == "No argument");
}
