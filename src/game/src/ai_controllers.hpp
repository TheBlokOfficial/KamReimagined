#pragma once

#include <kr/ai/controller.hpp>
#include <kr/content/command_loop.hpp>

#include <vector>

namespace kr::game {

    // The command source that runs `controllers` in order, each with its hand's PlayerView and a sink that
    // enqueues as that hand (ADR-0030): the adapter between `content`'s loop, which hands out the World, and
    // `ai`, which must not see it. Empty for no controllers.
    [[nodiscard]] content::CommandSource controllerSource(std::vector<ai::Assignment> controllers);

}
