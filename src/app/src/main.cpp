#include <kr/game/application.hpp>

#include <cstdio>
#include <string_view>
#include <vector>

int main(int argc, char** argv) {
    const std::vector<std::string_view> args(argv + (argc > 0 ? 1 : 0), argv + argc);
    const auto commandLine = kr::game::parseCommandLine(args);
    if (!commandLine.ok()) {
        std::fprintf(stderr, "error: %s\nusage: kam_reimagined [--frames N]\n", commandLine.error.c_str());
        return 2;
    }
    return kr::game::runApplication(commandLine.options);
}
