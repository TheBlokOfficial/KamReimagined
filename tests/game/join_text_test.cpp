#include "join_text.hpp"

#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>
#include <vector>

namespace {

    using namespace kr;

    data::LocalizedTexts texts() {
        std::vector<data::TextLibrary> chain;
        chain.push_back(data::parseLibx("602:ver %s vs %s\n742:progress\n743:full\n744:name\n747:files\n"
                                        "751:timeout\n759:kicked\n760:stopped\n767:banned\n"));
        return data::LocalizedTexts(std::move(chain));
    }

}

TEST_CASE("every join failure shows the text Remake gives its reason", "[game][join]") {
    const data::LocalizedTexts t = texts();
    const auto text = [&](game::JoinFailure kind) { return game::joinFailureText({.kind = kind}, t, "own"); };
    CHECK(text(game::JoinFailure::DataFiles) == "files");
    CHECK(text(game::JoinFailure::RoomFull) == "full");
    CHECK(text(game::JoinFailure::NameTaken) == "name");
    CHECK(text(game::JoinFailure::GameInProgress) == "progress");
    CHECK(text(game::JoinFailure::TimedOut) == "timeout");
    CHECK(text(game::JoinFailure::Kicked) == "kicked");
    CHECK(text(game::JoinFailure::Banned) == "banned");
    CHECK(text(game::JoinFailure::ServerStopped) == "stopped");
}

TEST_CASE("a version mismatch names this side first and the host second", "[game][join]") {
    const data::LocalizedTexts t = texts();
    CHECK(game::joinFailureText({.kind = game::JoinFailure::WrongBuild, .hostLabel = "r2"}, t, "r1") ==
          "ver r1 vs r2");
    CHECK(game::joinFailureText({.kind = game::JoinFailure::WrongProtocol, .remoteVersion = 9}, t, "r1")
              .ends_with(" vs 9"));
}
