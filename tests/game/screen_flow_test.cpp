#include "screen_flow.hpp"
#include "transition_latch.hpp"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace kr::game;

namespace {

    using Log = std::vector<std::string>;

    class FakeScreen final : public Screen {
    public:
        FakeScreen(std::string name, Log& log) : m_name(std::move(name)), m_log(log) {}

        Transition frame() override { return Transition::none(); }
        void onEnter() override { ++entered; }
        int entered = 0;
        void showLoading(const std::string&) override { m_log.push_back(m_name + " loading"); }
        void showLaunchError(const std::string& text) override { m_log.push_back(m_name + " error " + text); }

    private:
        std::string m_name;
        Log& m_log;
    };

    std::string name(Destination destination) {
        switch (destination) {
        case Destination::SinglePlayer:
            return "single";
        case Destination::MainMenu:
            return "main";
        case Destination::CampaignMap:
            return "campaignMap";
        case Destination::Lobby:
            return "lobby";
        case Destination::Editor:
            return "editor";
        }
        return "?";
    }

    // Logs every call. closeMatch() pops the match screen as the shell's does.
    struct FakeRun final : FlowActions {
        FakeRun() {
            auto screen = std::make_unique<FakeScreen>("menu", log);
            menuScreen = screen.get();
            stack.push(std::move(screen));
        }

        void startMatch() { stack.push(std::make_unique<FakeScreen>("match", log)); }

        bool canShowMenu() const override { return menu; }
        bool launch(MatchSource source, std::string& pageText) override {
            log.push_back("launch");
            launched.emplace(std::move(source));
            pageText = "broken";
            return launchWorks;
        }
        void closeMatch() override {
            log.push_back("closeMatch");
            if (stack.size() > 1) {
                stack.pop();
            }
        }
        void releaseRoom() override { log.push_back("releaseRoom"); }
        void leaveLobby() override { log.push_back("leaveLobby"); }
        void reopenLobby(const kr::net::ReturnToLobby& notice) override {
            log.push_back("reopenLobby " + notice.saveName);
        }
        void show(Destination destination, const std::string& campaignId) override {
            log.push_back("show " + name(destination) + (campaignId.empty() ? "" : " " + campaignId));
        }
        void recordCampaignWin(const kr::menu::CampaignRef& campaign) override {
            log.push_back("win " + campaign.id);
        }
        void setLastSave(const std::string& save) override { log.push_back("lastSave " + save); }
        void reloadMaps() override { log.push_back("reloadMaps"); }
        std::unique_ptr<Screen> makeEditor(const kr::menu::EditorSource& source) override {
            log.push_back("makeEditor " + source.mapPath.string());
            return std::make_unique<FakeScreen>("editor", log);
        }

        Log log;
        FakeScreen* menuScreen = nullptr;
        ScreenStack stack;
        ScreenFlow flow{stack, *this};
        std::optional<MatchSource> launched;
        bool menu = true;
        bool launchWorks = true;
    };

    const kr::menu::CampaignRef kCampaign{.id = "tsk", .mission = 2};

    // Opens the editor and lets the frame after its loading page build it.
    void openEditor(FakeRun& run) {
        CHECK_FALSE(run.flow.apply(Transition::openEditor({.mapPath = "a.map"}), std::nullopt));
        CHECK_FALSE(run.flow.apply(Transition::none(), std::nullopt));
    }

    Log endOf(MatchExit exit, MatchResult result = MatchResult::Quit, bool toCampaign = false) {
        FakeRun run;
        run.startMatch();
        CHECK_FALSE(run.flow.apply(Transition::endMatch(result, toCampaign), exit));
        return run.log;
    }

}

TEST_CASE("The end of a match goes where its origin says", "[game][screen-flow]") {
    // Only a match that lands on the single player page takes an open lobby down with it.
    CHECK(endOf({.origin = MatchOrigin::Menu, .campaign = {}}) ==
          Log{"closeMatch", "show single", "leaveLobby"});
    CHECK(endOf({.origin = MatchOrigin::CommandLine, .campaign = {}}) ==
          Log{"closeMatch", "show single", "leaveLobby"});
    CHECK(endOf({.origin = MatchOrigin::Lobby, .campaign = {}}) ==
          Log{"releaseRoom", "closeMatch", "reopenLobby "});
    CHECK(endOf({.origin = MatchOrigin::Editor, .campaign = {}}) == Log{"closeMatch"});
    CHECK(endOf({.origin = MatchOrigin::Menu, .campaign = kCampaign}, MatchResult::Won, true) ==
          Log{"win tsk", "closeMatch", "show campaignMap tsk"});
    CHECK(endOf({.origin = MatchOrigin::Menu, .campaign = kCampaign}, MatchResult::Lost) ==
          Log{"closeMatch", "show main tsk"});
}

TEST_CASE("Restart and Load inside an editor match keep it an editor match", "[game][screen-flow]") {
    for (const Transition& transition : {Transition::restart(std::filesystem::path("a.krsave")),
                                         Transition::loadSave(std::filesystem::path("a.krsave"))}) {
        FakeRun run;
        run.startMatch();
        CHECK_FALSE(run.flow.apply(transition, MatchExit{.origin = MatchOrigin::Editor, .campaign = {}}));
        CHECK(run.flow.launching());
        CHECK_FALSE(run.flow.apply(Transition::none(), std::nullopt));
        REQUIRE(run.launched);
        const auto* save = std::get_if<FromSave>(&*run.launched);
        REQUIRE(save);
        CHECK(save->origin == MatchOrigin::Editor);
        CHECK(save->path == std::filesystem::path("a.krsave"));
    }
}

TEST_CASE("A lobby Restart releases the room before the close and keeps its origin", "[game][screen-flow]") {
    FakeRun run;
    run.startMatch();
    CHECK_FALSE(run.flow.apply(Transition::restart(kr::content::MatchRequest{}),
                               MatchExit{.origin = MatchOrigin::Lobby, .campaign = kCampaign}));
    CHECK(run.log == Log{"releaseRoom", "closeMatch", "menu loading"});
    CHECK_FALSE(run.flow.apply(Transition::none(), std::nullopt));
    REQUIRE(run.launched);
    const auto* map = std::get_if<FromMap>(&*run.launched);
    REQUIRE(map);
    CHECK(map->origin == MatchOrigin::Lobby);
    REQUIRE(map->campaign);
    CHECK(map->campaign->id == "tsk");
}

TEST_CASE("A Load closes the match before it leaves the lobby", "[game][screen-flow]") {
    FakeRun run;
    run.startMatch();
    CHECK_FALSE(run.flow.apply(Transition::loadSave(std::filesystem::path("Saves/a.krsave")),
                               MatchExit{.origin = MatchOrigin::Menu, .campaign = {}}));
    CHECK(run.log == Log{"closeMatch", "leaveLobby", "lastSave a", "menu loading"});
}

TEST_CASE("A failed launch reports on the top screen and pops nothing", "[game][screen-flow]") {
    FakeRun run;
    run.launchWorks = false;
    run.flow.queue(FromMap{.request = {}});
    CHECK_FALSE(run.flow.apply(Transition::none(), std::nullopt));
    CHECK(run.log == Log{"launch", "leaveLobby", "menu error broken"});
    CHECK(run.stack.size() == 1);
    CHECK_FALSE(run.flow.launching());

    // A save that cannot be loaded leaves the lobby alone.
    run.log.clear();
    run.flow.queue(FromSave{.path = "a.krsave"});
    CHECK_FALSE(run.flow.apply(Transition::none(), std::nullopt));
    CHECK(run.log == Log{"launch", "menu error broken"});
}

TEST_CASE("The editor opens over the menu and closing it uncovers the menu", "[game][screen-flow]") {
    FakeRun run;
    CHECK_FALSE(run.flow.apply(Transition::openEditor({.mapPath = "a.map"}), std::nullopt));
    CHECK(run.log == Log{"menu loading"});
    CHECK(run.stack.size() == 1);
    CHECK_FALSE(run.flow.apply(Transition::none(), std::nullopt));
    CHECK(run.log == Log{"menu loading", "makeEditor a.map"});
    CHECK(run.stack.size() == 2);
    CHECK(&run.stack.top() != run.menuScreen);
    CHECK_FALSE(run.flow.apply(Transition::closeEditor(), std::nullopt));
    CHECK(run.stack.size() == 1);
    CHECK(&run.stack.top() == run.menuScreen);
    CHECK(run.menuScreen->entered == 2);
}

TEST_CASE("Quick play launches above the editor and every end returns to it", "[game][screen-flow]") {
    const MatchExit exit{.origin = MatchOrigin::Editor, .campaign = {}};
    FakeRun run;
    openEditor(run);
    Screen* editor = &run.stack.top();
    kr::content::MatchRequest request;
    request.mapPath = "a.map";

    for (const MatchResult result : {MatchResult::Won, MatchResult::Lost, MatchResult::Quit}) {
        run.log.clear();
        CHECK_FALSE(run.flow.apply(Transition::playMap(request), std::nullopt));
        CHECK(run.log == Log{"editor loading"});
        CHECK_FALSE(run.flow.apply(Transition::none(), std::nullopt));
        REQUIRE(run.launched);
        const auto* map = std::get_if<FromMap>(&*run.launched);
        REQUIRE(map);
        CHECK(map->origin == MatchOrigin::Editor);
        CHECK(map->request.mapPath == std::filesystem::path("a.map"));

        run.startMatch();
        run.log.clear();
        CHECK_FALSE(run.flow.apply(Transition::endMatch(result), exit));
        CHECK(run.log == Log{"closeMatch"});
        CHECK(&run.stack.top() == editor);
    }
}

TEST_CASE("A failed Quick play or Restart shows its error on the editor", "[game][screen-flow]") {
    FakeRun run;
    openEditor(run);
    run.launchWorks = false;

    run.log.clear();
    CHECK_FALSE(run.flow.apply(Transition::playMap(kr::content::MatchRequest{}), std::nullopt));
    CHECK_FALSE(run.flow.apply(Transition::none(), std::nullopt));
    CHECK(run.log == Log{"editor loading", "launch", "editor error broken"});

    run.startMatch();
    run.log.clear();
    CHECK_FALSE(run.flow.apply(Transition::restart(kr::content::MatchRequest{}),
                               MatchExit{.origin = MatchOrigin::Editor, .campaign = {}}));
    CHECK_FALSE(run.flow.apply(Transition::none(), std::nullopt));
    CHECK(run.log == Log{"closeMatch", "editor loading", "launch", "editor error broken"});
    CHECK(run.stack.size() == 2);
    REQUIRE(run.launched);
    const auto* map = std::get_if<FromMap>(&*run.launched);
    REQUIRE(map);
    CHECK(map->origin == MatchOrigin::Editor);
}

TEST_CASE("Cancel drops the queued launch", "[game][screen-flow]") {
    FakeRun run;
    run.flow.queue(FromMap{.request = {}});
    run.flow.cancel();
    CHECK_FALSE(run.flow.apply(Transition::none(), std::nullopt));
    CHECK(run.log.empty());
}

TEST_CASE("Ends from the session close the match before the lobby", "[game][screen-flow]") {
    const MatchExit guest{.origin = MatchOrigin::Menu, .campaign = {}};
    const MatchExit host{.origin = MatchOrigin::Lobby, .campaign = {}};
    FakeRun run;
    run.startMatch();
    CHECK_FALSE(run.flow.apply(Transition::showError("lost"), guest));
    CHECK(run.log == Log{"closeMatch", "leaveLobby", "menu error lost"});

    run.log.clear();
    CHECK_FALSE(run.flow.apply(Transition::returnToLobby({.saveName = "paused"}), host));
    CHECK(run.log == Log{"closeMatch", "reopenLobby paused"});

    run.log.clear();
    CHECK_FALSE(run.flow.apply(Transition::returnToLobby({}), guest));
    CHECK(run.log == Log{"closeMatch", "show lobby"});
}

TEST_CASE("Without UI files an ended match ends the run", "[game][screen-flow]") {
    FakeRun run;
    run.menu = false;
    const MatchExit exit{.origin = MatchOrigin::CommandLine, .campaign = {}};
    CHECK(run.flow.apply(Transition::endMatch(MatchResult::Won), exit) == std::optional<int>(0));
    CHECK(run.flow.apply(Transition::showError("lost"), exit) == std::optional<int>(1));
    CHECK(run.flow.apply(Transition::quit(), exit) == std::optional<int>(0));
    CHECK(run.log.empty());
}

TEST_CASE("The latch keeps the first end, and a session end replaces a player's", "[game][screen-flow]") {
    TransitionLatch latch;
    latch.set(Transition::none());
    CHECK_FALSE(latch.get());
    latch.set(Transition::endMatch(MatchResult::Won));
    latch.set(Transition::quit());
    REQUIRE(latch.get());
    CHECK(latch.get()->kind == Transition::Kind::EndMatch);
    latch.set(Transition::showError("lost"));
    CHECK(latch.get()->kind == Transition::Kind::ShowError);
    latch.set(Transition::endMatch(MatchResult::Quit));
    latch.set(Transition::returnToLobby({}));
    CHECK(latch.get()->kind == Transition::Kind::ShowError);
}

TEST_CASE("Closing the editor after a save reads the maps again", "[game][screen-flow]") {
    FakeRun run;
    openEditor(run);
    run.log.clear();
    CHECK_FALSE(run.flow.apply(Transition::closeEditor(true), std::nullopt));
    CHECK(run.log.back() == "reloadMaps");
    CHECK(run.stack.size() == 1);
}
