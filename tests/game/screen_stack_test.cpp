#include "screen_stack.hpp"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace kr::game;

namespace {

    using Log = std::vector<std::string>;

    class FakeScreen final : public Screen {
    public:
        FakeScreen(std::string name, Log& log) : m_name(std::move(name)), m_log(log) {}
        ~FakeScreen() override { m_log.push_back("destroy " + m_name); }

        Transition frame() override { return Transition::none(); }
        void onEnter() override { m_log.push_back("enter " + m_name); }
        void onLeave() override { m_log.push_back("leave " + m_name); }

    private:
        std::string m_name;
        Log& m_log;
    };

    std::unique_ptr<Screen> fake(const std::string& name, Log& log) {
        return std::make_unique<FakeScreen>(name, log);
    }

}

TEST_CASE("Push leaves the covered screen; pop destroys the top before resuming below", "[game][screen]") {
    Log log;
    ScreenStack stack;
    stack.push(fake("menu", log));
    stack.push(fake("match", log));
    CHECK(stack.size() == 2);
    CHECK(log == Log{"enter menu", "leave menu", "enter match"});

    log.clear();
    stack.pop();
    CHECK(stack.size() == 1);
    CHECK(log == Log{"leave match", "destroy match", "enter menu"});
}

TEST_CASE("Replacing the sole screen leaves and destroys it before the new one enters", "[game][screen]") {
    Log log;
    ScreenStack stack;
    stack.replaceBottom(fake("match", log));
    CHECK(log == Log{"enter match"});

    log.clear();
    stack.replaceBottom(fake("menu", log));
    CHECK(stack.size() == 1);
    CHECK(log == Log{"leave match", "destroy match", "enter menu"});
}

TEST_CASE("Clear destroys from the top down and resumes nothing", "[game][screen]") {
    Log log;
    ScreenStack stack;
    stack.push(fake("menu", log));
    stack.push(fake("match", log));

    log.clear();
    stack.clear();
    CHECK(stack.empty());
    CHECK(log == Log{"leave match", "destroy match", "destroy menu"});
}
